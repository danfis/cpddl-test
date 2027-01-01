#include "rand_task.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/** Returns a random number from {from, ..., to} */
static int randInt(pddl_rand_t *rnd, int from, int to)
{
    int val = pddlRand(rnd, from, to + 1);
    return PDDL_MIN(val, to);
}

static int maskSize(int mask)
{
    int size = 0;
    for (; mask != 0; mask &= mask - 1)
        ++size;
    return size;
}

/** Returns a mask with one randomly selected bit from mask */
static int randBit(pddl_rand_t *rnd, int mask)
{
    int pos = randInt(rnd, 0, maskSize(mask) - 1);
    for (; pos > 0; --pos)
        mask &= mask - 1;
    return mask & -mask;
}

void randTaskMaskToISet(int mask, pddl_iset_t *set)
{
    for (int fact = 0; (1 << fact) <= mask; ++fact){
        if (mask & (1 << fact))
            pddlISetAdd(set, fact);
    }
}

int randTaskISetToMask(const pddl_iset_t *set)
{
    int mask = 0;
    PDDL_ISET_FOR_EACH(set, fact)
        mask |= (1 << fact);
    return mask;
}

pddl_bool_t randTaskOpIsApplicable(const rand_task_op_t *op, int state)
{
    return (state & op->pre) == op->pre;
}

int randTaskOpApply(const rand_task_op_t *op, int state)
{
    return (state & ~op->del) | op->add;
}

static void genGroups(rand_task_t *t, pddl_rand_t *rnd)
{
    // Sizes of groups, 0 means no group
    static const int sizes[][RAND_TASK_MAX_GROUPS] = {
        { 2, 2, 2, 0 },
        { 3, 3, 0, 0 },
        { 2, 2, 2, 2 },
        { 3, 3, 2, 0 },
        { 3, 3, 3, 0 },
        { 2, 2, 2, 3 },
        { 4, 3, 2, 0 },
    };
    const int num_sizes = sizeof(sizes) / sizeof(sizes[0]);
    const int *size = sizes[randInt(rnd, 0, num_sizes - 1)];
    for (int i = 0; i < RAND_TASK_MAX_GROUPS && size[i] > 0; ++i){
        t->group[t->group_size++] = ((1 << size[i]) - 1) << t->fact_size;
        t->fact_size += size[i];
    }
    assert(t->fact_size <= RAND_TASK_MAX_FACTS);
}

static void genInitAndGoal(rand_task_t *t, pddl_rand_t *rnd)
{
    for (int gi = 0; gi < t->group_size; ++gi){
        if (t->kind == RAND_TASK_FDR || pddlRand01(rnd) < .9)
            t->init |= randBit(rnd, t->group[gi]);
        if (pddlRand01(rnd) < .5)
            t->goal |= randBit(rnd, t->group[gi]);
    }
    if (t->goal == 0)
        t->goal = randBit(rnd, t->group[0]);
}

/** Sets precondition and effects of the operator over one group */
static void genOpOnGroup(const rand_task_t *t,
                         int group,
                         rand_task_op_t *op,
                         pddl_rand_t *rnd)
{
    int fact = randBit(rnd, group);
    double r = pddlRand01(rnd);
    if (r < .15){
        // prevail
        op->pre |= fact;
    }else if (r < .4){
        // change the fact
        op->pre |= fact;
        op->del |= fact;
        op->add |= randBit(rnd, group & ~fact);
    }else if (r < .5){
        // set the fact without having the group in the precondition
        op->add |= fact;
        op->del |= group & ~fact;
    }else if (t->kind == RAND_TASK_FDR){
        // All the other cases can result in a state without any true fact
        return;
    }else if (r < .6){
        // delete the fact from the precondition
        op->pre |= fact;
        op->del |= fact;
    }else if (r < .75){
        // delete the fact that may not be true
        op->del |= fact;
    }
}

static void genOps(rand_task_t *t, pddl_rand_t *rnd)
{
    t->op_size = randInt(rnd, 3, RAND_TASK_MAX_OPS);
    for (int oi = 0; oi < t->op_size; ++oi){
        for (int gi = 0; gi < t->group_size; ++gi)
            genOpOnGroup(t, t->group[gi], t->op + oi, rnd);
    }
}

static void findStates(rand_task_t *t)
{
    t->reachable[t->init] = pddl_true;
    pddl_bool_t changed = pddl_true;
    while (changed){
        changed = pddl_false;
        for (int s = 0; s < (1 << t->fact_size); ++s){
            if (!t->reachable[s])
                continue;
            if (!t->alive[s] && (s & t->goal) == t->goal)
                changed = t->alive[s] = pddl_true;
            for (int oi = 0; oi < t->op_size; ++oi){
                if (!randTaskOpIsApplicable(t->op + oi, s))
                    continue;
                int next = randTaskOpApply(t->op + oi, s);
                if (!t->reachable[next])
                    changed = t->reachable[next] = pddl_true;
                if (t->alive[next] && !t->alive[s])
                    changed = t->alive[s] = pddl_true;
            }
        }
    }
    t->is_solvable = t->alive[t->init];
}

static void initStrips(rand_task_t *t)
{
    pddlStripsInit(&t->strips);
    for (int i = 0; i < t->fact_size; ++i){
        char name[16];
        sprintf(name, "f%d", i);
        pddl_fact_t fact;
        pddlFactInit(&fact);
        fact.name = name;
        int id = pddlFactsAdd(&t->strips.fact, &fact);
        assert(id == i);
    }
    randTaskMaskToISet(t->init, &t->strips.init);
    randTaskMaskToISet(t->goal, &t->strips.goal);

    for (int oi = 0; oi < t->op_size; ++oi){
        char name[16];
        sprintf(name, "%d", oi);
        pddl_strips_op_t op;
        pddlStripsOpInit(&op);
        op.name = PDDL_STRDUP(name);
        op.cost = 1;
        randTaskMaskToISet(t->op[oi].pre, &op.pre);
        randTaskMaskToISet(t->op[oi].add, &op.add_eff);
        randTaskMaskToISet(t->op[oi].del & ~t->op[oi].add, &op.del_eff);
        pddlStripsOpsAdd(&t->strips.op, &op);
        pddlStripsOpFree(&op);
    }
}

static void initMGroups(rand_task_t *t)
{
    pddlMGroupsInitEmpty(&t->mgroup);
    for (int gi = 0; gi < t->group_size; ++gi){
        PDDL_ISET(set);
        randTaskMaskToISet(t->group[gi], &set);
        pddl_mgroup_t *mg = pddlMGroupsAdd(&t->mgroup, &set);
        pddlISetFree(&set);

        mg->is_fw_exactly_one = pddl_true;
        mg->is_alive_exactly_one = pddl_true;
        for (int s = 0; s < (1 << t->fact_size); ++s){
            if (!t->reachable[s])
                continue;
            int num = maskSize(s & t->group[gi]);
            assert(num <= 1);
            if (num == 0){
                mg->is_fw_exactly_one = pddl_false;
                if (t->alive[s])
                    mg->is_alive_exactly_one = pddl_false;
            }
        }
        assert(t->kind != RAND_TASK_FDR || mg->is_fw_exactly_one);
        if (t->is_solvable
                && mg->is_alive_exactly_one
                && !mg->is_fw_exactly_one){
            t->has_alive_only_mgroup = pddl_true;
        }
    }
}

void randTaskInit(rand_task_t *t, rand_task_kind_t kind, pddl_rand_t *rnd)
{
    memset(t, 0, sizeof(*t));
    t->kind = kind;
    genGroups(t, rnd);
    genInitAndGoal(t, rnd);
    genOps(t, rnd);
    findStates(t);
    initStrips(t);
    initMGroups(t);
}

void randTaskFree(rand_task_t *t)
{
    pddlMGroupsFree(&t->mgroup);
    pddlStripsFree(&t->strips);
}

static void maskToPartState(int mask,
                            const pddl_fdr_vars_t *vars,
                            pddl_fdr_part_state_t *ps)
{
    for (int fact = 0; fact < vars->global_id_size; ++fact){
        if (mask & (1 << fact)){
            const pddl_fdr_val_t *val = vars->global_id_to_val[fact];
            pddlFDRPartStateSet(ps, val->var_id, val->val_id);
        }
    }
}

void randTaskInitFDR(const rand_task_t *t, pddl_fdr_t *fdr)
{
    assert(t->kind == RAND_TASK_FDR);
    memset(fdr, 0, sizeof(*fdr));
    for (int gi = 0; gi < t->group_size; ++gi)
        pddlFDRVarsAdd(&fdr->var, maskSize(t->group[gi]));
    assert(fdr->var.global_id_size == t->fact_size);

    fdr->init = PDDL_ZALLOC_ARR(int, fdr->var.var_size);
    for (int fact = 0; fact < t->fact_size; ++fact){
        const pddl_fdr_val_t *val = fdr->var.global_id_to_val[fact];
        if (t->init & (1 << fact))
            fdr->init[val->var_id] = val->val_id;
    }
    pddlFDRPartStateInit(&fdr->goal);
    maskToPartState(t->goal, &fdr->var, &fdr->goal);

    pddlFDROpsInit(&fdr->op);
    for (int oi = 0; oi < t->op_size; ++oi){
        pddl_fdr_op_t *op = pddlFDROpNewEmpty();
        op->name = PDDL_STRDUP(t->strips.op.op[oi]->name);
        op->cost = 1;
        maskToPartState(t->op[oi].pre, &fdr->var, &op->pre);
        maskToPartState(t->op[oi].add, &fdr->var, &op->eff);
        pddlFDROpsAddSteal(&fdr->op, op);
    }
}

void randTaskSelectMutex(const rand_task_t *t,
                         const pddl_bool_t *states,
                         double prob,
                         pddl_rand_t *rnd,
                         pddl_mutex_pairs_t *mutex,
                         pddl_iset_t *unreachable_fact)
{
    for (int f1 = 0; f1 < t->fact_size; ++f1){
        for (int f2 = f1; f2 < t->fact_size; ++f2){
            int pair = (1 << f1) | (1 << f2);
            pddl_bool_t found = pddl_false;
            for (int s = 0; s < (1 << t->fact_size) && !found; ++s)
                found = (states[s] && (s & pair) == pair);
            if (found || pddlRand01(rnd) >= prob)
                continue;
            if (f1 == f2){
                pddlISetAdd(unreachable_fact, f1);
            }else{
                int ret = pddlMutexPairsAdd(mutex, f1, f2);
                assert(ret == 0);
            }
        }
    }
}

void randTaskCheckMutex(const rand_task_t *t,
                        const pddl_bool_t *states,
                        const pddl_mutex_pairs_t *mutex,
                        const pddl_iset_t *unreachable_fact)
{
    for (int s = 0; s < (1 << t->fact_size); ++s){
        if (!states[s])
            continue;
        PDDL_ISET(facts);
        randTaskMaskToISet(s, &facts);
        assert(!pddlMutexPairsIsMutexSet(mutex, &facts));
        assert(pddlISetIsDisjoint(&facts, unreachable_fact));
        pddlISetFree(&facts);
    }
}
