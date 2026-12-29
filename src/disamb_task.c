#include "test.h"
#include "context.h"
#include <assert.h>
#include <string.h>

/** All variants of the disambiguation of operators */
static const pddl_disamb_task_ops_t ops_all[] = {
    PDDL_DISAMB_TASK_OPS_PRE,
    PDDL_DISAMB_TASK_OPS_RES,
    PDDL_DISAMB_TASK_OPS_BOTH,
};
#define OPS_ALL_SIZE 3

/** Adds the set of facts given as a string of single-digit numbers. */
static void exSet(pddl_iset_t *set, const char *facts)
{
    for (const char *c = facts; *c != 0x0; ++c)
        pddlISetAdd(set, *c - '0');
}

/** Sets facts given in the format of exSet() by their global IDs */
static void exPartState(pddl_fdr_part_state_t *ps,
                        const pddl_fdr_vars_t *vars,
                        const char *facts)
{
    PDDL_ISET(set);
    exSet(&set, facts);
    PDDL_ISET_FOR_EACH(&set, fact){
        const pddl_fdr_val_t *val = vars->global_id_to_val[fact];
        pddlFDRPartStateSet(ps, val->var_id, val->val_id);
    }
    pddlISetFree(&set);
}

/** Initializes a task without operators. var_sizes is a string of digits with
 *  sizes of variables. */
static void exFDRInit(pddl_fdr_t *fdr, const char *var_sizes, const char *goal)
{
    memset(fdr, 0, sizeof(*fdr));
    int var_size = strlen(var_sizes);
    for (int var = 0; var < var_size; ++var)
        pddlFDRVarsAdd(&fdr->var, var_sizes[var] - '0');
    fdr->init = PDDL_ZALLOC_ARR(int, var_size);
    pddlFDROpsInit(&fdr->op);
    pddlFDRPartStateInit(&fdr->goal);
    exPartState(&fdr->goal, &fdr->var, goal);
}

static pddl_fdr_op_t *exFDRAddOp(pddl_fdr_t *fdr,
                                 const char *pre,
                                 const char *eff)
{
    pddl_fdr_op_t *op = pddlFDROpNewEmpty();
    op->name = PDDL_STRDUP("op");
    op->cost = 1;
    exPartState(&op->pre, &fdr->var, pre);
    exPartState(&op->eff, &fdr->var, eff);
    pddlFDROpsAddSteal(&fdr->op, op);
    return op;
}

/** Initializes mutex pairs from the space-separated list of pairs */
static void exMutex(pddl_mutex_pairs_t *mx, int fact_size, const char *desc)
{
    pddlMutexPairsInit(mx, fact_size);
    for (const char *c = desc; *c != 0x0; c += (c[2] == ' ' ? 3 : 2)){
        int ret = pddlMutexPairsAdd(mx, c[0] - '0', c[1] - '0');
        assert(ret == 0);
    }
}

/** Expected result for one operator or the goal */
struct ex_cond {
    pddl_bool_t is_dead;
    const char *implied;
    /** Space-separated list of disambiguations */
    const char *disamb;
};

#define EX_EMPTY (struct ex_cond){ pddl_false, "", "" }
#define EX_DEAD (struct ex_cond){ pddl_true, "", "" }

/** Checks that the result for one operator or the goal is as expected */
static void exCheckCond(const pddl_disamb_task_t *dt,
                        const pddl_disamb_task_cond_t *cond,
                        struct ex_cond expected)
{
    assert(cond->is_dead == expected.is_dead);

    PDDL_ISET(implied);
    exSet(&implied, expected.implied);
    assert(pddlISetEq(&cond->implied_facts, &implied));
    pddlISetFree(&implied);

    pddl_set_iset_t dset;
    pddlSetISetInitCopy(&dset, &dt->disamb);
    PDDL_ISET(ids);
    char buf[128];
    assert(strlen(expected.disamb) < sizeof(buf));
    strcpy(buf, expected.disamb);
    for (char *tok = strtok(buf, " "); tok != NULL; tok = strtok(NULL, " ")){
        PDDL_ISET(set);
        exSet(&set, tok);
        int id = pddlSetISetFind(&dset, &set);
        assert(id >= 0);
        assert(!pddlISetIn(id, &ids));
        pddlISetAdd(&ids, id);
        pddlISetFree(&set);
    }
    assert(pddlISetEq(&cond->disamb_ids, &ids));
    pddlISetFree(&ids);
    pddlSetISetFree(&dset);
}

/** Constructs the structure for the given task, and checks that it has
 *  num_disamb distinct disambiguations and that the results for the goal and
 *  for all operators are as expected. */
static void exCheck(const pddl_fdr_t *fdr,
                    const pddl_mg_strips_t *mg_strips,
                    const pddl_mutex_pairs_t *mx,
                    pddl_disamb_task_ops_t ops,
                    pddl_disamb_alg_t alg,
                    int num_disamb,
                    struct ex_cond goal,
                    const struct ex_cond *op)
{
    pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;
    cfg.ops = ops;
    cfg.ops_alg = alg;
    cfg.goal_alg = alg;
    pddl_disamb_task_t dt;
    int ret;
    int op_size;
    if (fdr != NULL){
        ret = pddlDisambTaskInitFDR(&dt, fdr, mx, &cfg, &C.err);
        op_size = fdr->op.op_size;
    }else{
        ret = pddlDisambTaskInit(&dt, mg_strips, mx, &cfg, &C.err);
        op_size = mg_strips->strips.op.op_size;
    }
    assert(ret == 0);
    assert(dt.fact_size == mx->fact_size);
    assert(dt.op_size == op_size);
    assert(pddlSetISetSize(&dt.disamb) == num_disamb);
    exCheckCond(&dt, &dt.goal, goal);
    for (int op_id = 0; op_id < op_size; ++op_id)
        exCheckCond(&dt, dt.op + op_id, op[op_id]);
    pddlDisambTaskFree(&dt);
}

/** Checks that the construction fails with an error */
static void exCheckError(const pddl_fdr_t *fdr,
                         const pddl_mutex_pairs_t *mx,
                         const pddl_disamb_task_config_t *cfg)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_disamb_task_t dt;
    int ret = pddlDisambTaskInitFDR(&dt, fdr, mx, cfg, &err);
    assert(ret == -1);
    assert(pddlErrIsSet(&err));
}

/** Variables X = {0, 1, 2}, Y = {3, 4}, and E = {5, 6}. The first operator
 *  changes E from 5 to 6, 0 is mutex with its precondition, 1 is mutex with
 *  its add effect, and 2 is mutex with 3. */
static void disambTaskEx(pddl_disamb_alg_t alg)
{
    pddl_fdr_t fdr;
    exFDRInit(&fdr, "322", "5");
    exFDRAddOp(&fdr, "5", "6");
    exFDRAddOp(&fdr, "5", "4");
    pddl_mutex_pairs_t mx;
    exMutex(&mx, 7, "05 16 23");

    // {1, 2} is stored only once for the goal and the operators
    struct ex_cond only_12 = { pddl_false, "", "12" };
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_NONE, alg, 1, only_12,
            (struct ex_cond[]){ EX_EMPTY, EX_EMPTY });
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_PRE, alg, 1, only_12,
            (struct ex_cond[]){ only_12, only_12 });
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_RES, alg, 2, only_12,
            (struct ex_cond[]){ { pddl_false, "", "02" }, only_12 });
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_BOTH, alg, 1, only_12,
            (struct ex_cond[]){ { pddl_false, "24", "" }, only_12 });

    pddlMutexPairsFree(&mx);
    pddlFDRFree(&fdr);
}

/*
 * Hand-made example: exact results for the precondition, for the residual set,
 * and for their combination.
 */
TEST_ONCE(disamb_task_ex)
{
    disambTaskEx(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_task_ex but with the minimal algorithm.
 */
TEST_COND(disamb_task_ex_min, disamb_task_ex, CADICAL)
{
    disambTaskEx(PDDL_DISAMB_MINIMAL);
}

/*
 * The operator sets the variable {5, 6} to 6, and this variable is not in the
 * precondition. The residual set contains 6, but it must not be reported as an
 * implied fact, because it does not have to be true before the operator is
 * applied.
 */
TEST_ONCE(disamb_task_ex_eff_only)
{
    pddl_fdr_t fdr;
    exFDRInit(&fdr, "322", "");
    exFDRAddOp(&fdr, "3", "6");
    pddl_mutex_pairs_t mx;
    exMutex(&mx, 7, "16 23");

    pddl_disamb_alg_t alg = PDDL_DISAMB_ARC_CONSISTENCY;
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_PRE, alg, 1, EX_EMPTY,
            (struct ex_cond[]){ { pddl_false, "", "01" } });
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_RES, alg, 0, EX_EMPTY,
            (struct ex_cond[]){ { pddl_false, "0", "" } });
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_BOTH, alg, 0, EX_EMPTY,
            (struct ex_cond[]){ { pddl_false, "0", "" } });

    pddlMutexPairsFree(&mx);
    pddlFDRFree(&fdr);
}

static void disambTaskExDead(pddl_disamb_alg_t alg)
{
    // 5 is mutex with all values of the variable {0, 1, 2}
    pddl_fdr_t fdr;
    exFDRInit(&fdr, "322", "5");
    exFDRAddOp(&fdr, "5", "4");
    exFDRAddOp(&fdr, "6", "3");
    pddl_mutex_pairs_t mx;
    exMutex(&mx, 7, "05 15 25");
    for (int i = 0; i < OPS_ALL_SIZE; ++i){
        exCheck(&fdr, NULL, &mx, ops_all[i], alg, 0, EX_DEAD,
                (struct ex_cond[]){ EX_DEAD, EX_EMPTY });
    }
    pddlMutexPairsFree(&mx);
    pddlFDRFree(&fdr);

    // The add effect of the first operator contains two mutex facts, so no plan
    // uses it, but this is not detected.
    exFDRInit(&fdr, "322", "");
    exFDRAddOp(&fdr, "0", "36");
    exFDRAddOp(&fdr, "0", "1");
    exMutex(&mx, 7, "36");
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_PRE, alg, 0, EX_EMPTY,
            (struct ex_cond[]){ EX_EMPTY, EX_EMPTY });
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_BOTH, alg, 0, EX_EMPTY,
            (struct ex_cond[]){ EX_EMPTY, EX_EMPTY });
    pddlMutexPairsFree(&mx);
    pddlFDRFree(&fdr);

    // Same add effect, but the variable {7, 8} can be disambiguated using the
    // residual set {0, 3, 6}. The minimal algorithm then finds that the
    // residual set is dead, but the combination with the precondition does not
    // find it, because it does not assume that 3 and 6 are true.
    exFDRInit(&fdr, "3222", "");
    exFDRAddOp(&fdr, "0", "36");
    exMutex(&mx, 9, "36");
    struct ex_cond res = (alg == PDDL_DISAMB_MINIMAL ? EX_DEAD : EX_EMPTY);
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_RES, alg, 0, EX_EMPTY, &res);
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_BOTH, alg, 0, EX_EMPTY,
            (struct ex_cond[]){ EX_EMPTY });
    pddlMutexPairsFree(&mx);
    pddlFDRFree(&fdr);
}

/*
 * Hand-made examples with a dead goal, a dead operator, and operators whose add
 * effect contains two mutex facts. These are not detected as dead from the
 * precondition combined with the add effect.
 */
TEST_ONCE(disamb_task_ex_dead)
{
    disambTaskExDead(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_task_ex_dead but with the minimal algorithm.
 */
TEST_COND(disamb_task_ex_dead_min, disamb_task_ex_dead, CADICAL)
{
    disambTaskExDead(PDDL_DISAMB_MINIMAL);
}

/*
 * The algorithms for operators and for the goal are selected independently.
 * No values of the variables {0, 1}, {2, 3}, and {4, 5} are pairwise
 * consistent, but every value is consistent with some value of each of the
 * other two variables. So, only the minimal algorithm finds that both the goal
 * and the operator are dead.
 */
TEST_COND(disamb_task_ex_algs_min, disamb_task_ex, CADICAL)
{
    pddl_fdr_t fdr;
    exFDRInit(&fdr, "2222", "6");
    exFDRAddOp(&fdr, "6", "7");
    pddl_mutex_pairs_t mx;
    exMutex(&mx, 8, "02 13 24 35 04 15");

    pddl_disamb_alg_t algs[2] = {
        PDDL_DISAMB_ARC_CONSISTENCY,
        PDDL_DISAMB_MINIMAL,
    };
    for (int goal = 0; goal < 2; ++goal){
        for (int ops = 0; ops < 2; ++ops){
            pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;
            cfg.goal_alg = algs[goal];
            cfg.ops_alg = algs[ops];
            pddl_disamb_task_t dt;
            int ret = pddlDisambTaskInitFDR(&dt, &fdr, &mx, &cfg, &C.err);
            assert(ret == 0);
            exCheckCond(&dt, &dt.goal, (goal == 1 ? EX_DEAD : EX_EMPTY));
            exCheckCond(&dt, dt.op + 0, (ops == 1 ? EX_DEAD : EX_EMPTY));
            pddlDisambTaskFree(&dt);
        }
    }
    pddlMutexPairsFree(&mx);
    pddlFDRFree(&fdr);
}

/*
 * With conditional effects, only the precondition can be used for operators.
 */
TEST_ONCE(disamb_task_ex_cond_eff)
{
    pddl_fdr_t fdr;
    exFDRInit(&fdr, "322", "5");
    pddl_fdr_op_t *op = exFDRAddOp(&fdr, "5", "6");
    pddl_fdr_op_cond_eff_t *ce = pddlFDROpAddEmptyCondEff(op);
    exPartState(&ce->pre, &fdr.var, "3");
    exPartState(&ce->eff, &fdr.var, "0");
    fdr.has_cond_eff = pddl_true;
    pddl_mutex_pairs_t mx;
    exMutex(&mx, 7, "05 16 23");

    pddl_disamb_alg_t alg = PDDL_DISAMB_ARC_CONSISTENCY;
    struct ex_cond only_12 = { pddl_false, "", "12" };
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_NONE, alg, 1, only_12,
            (struct ex_cond[]){ EX_EMPTY });
    exCheck(&fdr, NULL, &mx, PDDL_DISAMB_TASK_OPS_PRE, alg, 1, only_12,
            (struct ex_cond[]){ only_12 });

    pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;
    cfg.ops = PDDL_DISAMB_TASK_OPS_RES;
    exCheckError(&fdr, &mx, &cfg);
    cfg.ops = PDDL_DISAMB_TASK_OPS_BOTH;
    exCheckError(&fdr, &mx, &cfg);

    pddlMutexPairsFree(&mx);
    pddlFDRFree(&fdr);
}

/*
 * Invalid input is reported as an error.
 */
TEST_ONCE(disamb_task_ex_invalid_input)
{
    pddl_fdr_t fdr;
    exFDRInit(&fdr, "322", "5");
    exFDRAddOp(&fdr, "5", "6");
    pddl_mutex_pairs_t mx;
    pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;

    // Different number of facts
    exMutex(&mx, 6, "");
    exCheckError(&fdr, &mx, &cfg);
    pddlMutexPairsFree(&mx);
    exMutex(&mx, 8, "");
    exCheckError(&fdr, &mx, &cfg);
    pddlMutexPairsFree(&mx);

    // Unknown values in the configuration
    exMutex(&mx, 7, "");
    cfg.ops = (pddl_disamb_task_ops_t)100;
    exCheckError(&fdr, &mx, &cfg);
    cfg.ops = PDDL_DISAMB_TASK_OPS_BOTH;
    cfg.ops_alg = (pddl_disamb_alg_t)100;
    exCheckError(&fdr, &mx, &cfg);
    cfg.ops_alg = PDDL_DISAMB_ARC_CONSISTENCY;
    cfg.goal_alg = (pddl_disamb_alg_t)100;
    exCheckError(&fdr, &mx, &cfg);
    pddlMutexPairsFree(&mx);

    pddlFDRFree(&fdr);
}

/*
 * No variable has at least two values, so nothing can be disambiguated. The
 * structure is empty but valid.
 */
TEST_ONCE(disamb_task_ex_no_mgroup)
{
    pddl_fdr_t fdr;
    exFDRInit(&fdr, "11", "1");
    exFDRAddOp(&fdr, "0", "1");
    pddl_mutex_pairs_t mx;
    exMutex(&mx, 2, "");
    for (int i = 0; i < OPS_ALL_SIZE; ++i){
        exCheck(&fdr, NULL, &mx, ops_all[i], PDDL_DISAMB_ARC_CONSISTENCY, 0,
                EX_EMPTY, (struct ex_cond[]){ EX_EMPTY });
    }
    pddlMutexPairsFree(&mx);
    pddlFDRFree(&fdr);
}

static void exStripsAddOp(pddl_strips_t *strips,
                          const char *name,
                          const char *pre,
                          const char *add_eff,
                          const char *del_eff)
{
    pddl_strips_op_t op;
    pddlStripsOpInit(&op);
    op.name = PDDL_STRDUP(name);
    op.cost = 1;
    exSet(&op.pre, pre);
    exSet(&op.add_eff, add_eff);
    exSet(&op.del_eff, del_eff);
    pddlStripsOpsAdd(&strips->op, &op);
    pddlStripsOpFree(&op);
}

/*
 * MG-Strips task that cannot be obtained from FDR: the mutex groups {0, 1, 2}
 * and {2, 3, 4} overlap, and the second operator deletes 5 from the mutex
 * group {5, 6} without adding 6.
 */
TEST_ONCE(disamb_task_ex_mg_strips)
{
    pddl_mg_strips_t mg_strips;
    pddlStripsInit(&mg_strips.strips);
    for (int i = 0; i < 7; ++i){
        char name[16];
        sprintf(name, "f%d", i);
        pddl_fact_t fact;
        pddlFactInit(&fact);
        fact.name = name;
        int id = pddlFactsAdd(&mg_strips.strips.fact, &fact);
        assert(id == i);
        fact.name = NULL;
        pddlFactFree(&fact);
    }
    exSet(&mg_strips.strips.goal, "6");
    exStripsAddOp(&mg_strips.strips, "op1", "6", "5", "6");
    exStripsAddOp(&mg_strips.strips, "op2", "05", "", "5");

    pddlMGroupsInitEmpty(&mg_strips.mg);
    const char *mgroups[3] = { "012", "234", "56" };
    for (int i = 0; i < 3; ++i){
        PDDL_ISET(mg);
        exSet(&mg, mgroups[i]);
        pddlMGroupsAdd(&mg_strips.mg, &mg)->is_exactly_one = pddl_true;
        pddlISetFree(&mg);
    }

    pddl_mutex_pairs_t mx;
    exMutex(&mx, 7, "06 16");
    pddl_disamb_alg_t alg = PDDL_DISAMB_ARC_CONSISTENCY;
    struct ex_cond only_2 = { pddl_false, "2", "" };
    struct ex_cond only_34 = { pddl_false, "", "34" };
    exCheck(NULL, &mg_strips, &mx, PDDL_DISAMB_TASK_OPS_PRE, alg, 1, only_2,
            (struct ex_cond[]){ only_2, only_34 });
    // The residual set of the second operator is {0}, which implies 5, but 5
    // is already in the precondition
    exCheck(NULL, &mg_strips, &mx, PDDL_DISAMB_TASK_OPS_RES, alg, 1, only_2,
            (struct ex_cond[]){ EX_EMPTY, only_34 });
    exCheck(NULL, &mg_strips, &mx, PDDL_DISAMB_TASK_OPS_BOTH, alg, 1, only_2,
            (struct ex_cond[]){ only_2, only_34 });
    pddlMutexPairsFree(&mx);
    pddlMGStripsFree(&mg_strips);
}


/** Mutex pairs over the facts of C.fdr */
static pddl_mutex_pairs_t fdr_mutex;

TEST(disamb_task_root, fdr)
{
    pddlFDRMutexPairsInitCopy(&fdr_mutex, &C.mutex, &C.fdr);
    pddlMutexPairsAddFDRVars(&fdr_mutex, &C.fdr.var);
}

TEST_TEAR_DOWN(disamb_task_root)
{
    pddlMutexPairsFree(&fdr_mutex);
}

/** Returns true if set is a proper subset of some mutex group */
static pddl_bool_t isProperSubsetOfMGroup(const pddl_iset_t *set,
                                          const pddl_mgroups_t *mgs)
{
    for (int i = 0; i < mgs->mgroup_size; ++i){
        const pddl_iset_t *mg = &mgs->mgroup[i].mgroup;
        if (pddlISetSize(set) < pddlISetSize(mg) && pddlISetIsSubset(set, mg))
            return pddl_true;
    }
    return pddl_false;
}

/** Checks one result. cond_set is the goal or the precondition. Adds IDs of
 *  its disambiguations to used_ids. */
static void checkCondInvariants(const pddl_disamb_task_t *dt,
                                const pddl_disamb_task_cond_t *cond,
                                const pddl_iset_t *cond_set,
                                pddl_iset_t *used_ids)
{
    if (cond->is_dead){
        assert(pddlISetIsEmpty(&cond->implied_facts));
        assert(pddlISetIsEmpty(&cond->disamb_ids));
    }
    assert(pddlISetIsDisjoint(&cond->implied_facts, cond_set));
    PDDL_ISET_FOR_EACH(&cond->implied_facts, fact)
        assert(fact >= 0 && fact < dt->fact_size);
    PDDL_ISET_FOR_EACH(&cond->disamb_ids, id)
        assert(id >= 0 && id < pddlSetISetSize(&dt->disamb));
    pddlISetUnion(used_ids, &cond->disamb_ids);
}

static void checkInvariants(const pddl_disamb_task_t *dt,
                            const pddl_mg_strips_t *mg_strips)
{
    const pddl_strips_t *strips = &mg_strips->strips;
    assert(dt->fact_size == strips->fact.fact_size);
    assert(dt->op_size == strips->op.op_size);

    PDDL_ISET(used_ids);
    checkCondInvariants(dt, &dt->goal, &strips->goal, &used_ids);
    for (int op_id = 0; op_id < dt->op_size; ++op_id){
        checkCondInvariants(dt, dt->op + op_id, &strips->op.op[op_id]->pre,
                            &used_ids);
    }
    // Every disambiguation is referred to
    assert(pddlISetSize(&used_ids) == pddlSetISetSize(&dt->disamb));
    pddlISetFree(&used_ids);

    PDDL_SET_ISET_FOR_EACH(&dt->disamb, set){
        assert(pddlISetSize(set) >= 2);
        assert(isProperSubsetOfMGroup(set, &mg_strips->mg));
    }
}

static pddl_bool_t condIsEmpty(const pddl_disamb_task_cond_t *cond)
{
    return !cond->is_dead
            && pddlISetIsEmpty(&cond->implied_facts)
            && pddlISetIsEmpty(&cond->disamb_ids);
}

/** Returns true if both results are the same. The same disambiguation can have
 *  different IDs in dt1 and dt2. */
static pddl_bool_t condIsEq(const pddl_disamb_task_t *dt1,
                            const pddl_disamb_task_cond_t *cond1,
                            const pddl_disamb_task_t *dt2,
                            const pddl_disamb_task_cond_t *cond2)
{
    if (cond1->is_dead != cond2->is_dead
            || !pddlISetEq(&cond1->implied_facts, &cond2->implied_facts)
            || pddlISetSize(&cond1->disamb_ids)
                    != pddlISetSize(&cond2->disamb_ids)){
        return pddl_false;
    }
    PDDL_ISET_FOR_EACH(&cond1->disamb_ids, id1){
        const pddl_iset_t *set1 = pddlSetISetGet(&dt1->disamb, id1);
        pddl_bool_t found = pddl_false;
        PDDL_ISET_FOR_EACH(&cond2->disamb_ids, id2){
            if (pddlISetEq(set1, pddlSetISetGet(&dt2->disamb, id2))){
                found = pddl_true;
                break;
            }
        }
        if (!found)
            return pddl_false;
    }
    return pddl_true;
}

/** Returns the number of the first operators with the same result */
static int numEqOps(const pddl_disamb_task_t *dt1,
                    const pddl_disamb_task_t *dt2)
{
    assert(dt1->op_size == dt2->op_size);
    int op_id = 0;
    while (op_id < dt1->op_size
            && condIsEq(dt1, dt1->op + op_id, dt2, dt2->op + op_id)){
        ++op_id;
    }
    return op_id;
}

static void taskInit(pddl_disamb_task_t *dt,
                     const pddl_fdr_t *fdr,
                     const pddl_disamb_task_config_t *cfg)
{
    int ret = pddlDisambTaskInitFDR(dt, fdr, &fdr_mutex, cfg, &C.err);
    assert(ret == 0);
}

/** Checks the structure for the given task and the given source. */
static void testTask(const pddl_fdr_t *fdr,
                     pddl_disamb_task_ops_t ops,
                     pddl_disamb_alg_t alg)
{
    pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;
    cfg.ops = ops;
    cfg.ops_alg = alg;
    cfg.goal_alg = alg;
    pddl_disamb_task_t dt;
    taskInit(&dt, fdr, &cfg);

    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, fdr);
    checkInvariants(&dt, &mg_strips);

    // Without the goal
    pddl_disamb_task_t dt2;
    cfg.goal = pddl_false;
    taskInit(&dt2, fdr, &cfg);
    checkInvariants(&dt2, &mg_strips);
    assert(condIsEmpty(&dt2.goal));
    assert(numEqOps(&dt, &dt2) == dt.op_size);
    pddlDisambTaskFree(&dt2);
    cfg.goal = pddl_true;

    // Without the operators
    cfg.ops = PDDL_DISAMB_TASK_OPS_NONE;
    taskInit(&dt2, fdr, &cfg);
    checkInvariants(&dt2, &mg_strips);
    assert(condIsEq(&dt, &dt.goal, &dt2, &dt2.goal));
    for (int op_id = 0; op_id < dt2.op_size; ++op_id)
        assert(condIsEmpty(dt2.op + op_id));
    pddlDisambTaskFree(&dt2);
    cfg.ops = ops;

    // This time limit is always reached before the first operator, but the goal
    // is processed regardless of it.
    cfg.time_limit = 1E-9;
    taskInit(&dt2, fdr, &cfg);
    checkInvariants(&dt2, &mg_strips);
    assert(condIsEq(&dt, &dt.goal, &dt2, &dt2.goal));
    for (int op_id = 0; op_id < dt2.op_size; ++op_id)
        assert(condIsEmpty(dt2.op + op_id));
    pddlDisambTaskFree(&dt2);

    // How many operators are processed within this limit depends on the speed
    // of the computer, but it must be the first operators.
    cfg.time_limit = 1E-4;
    taskInit(&dt2, fdr, &cfg);
    checkInvariants(&dt2, &mg_strips);
    assert(condIsEq(&dt, &dt.goal, &dt2, &dt2.goal));
    for (int op_id = numEqOps(&dt, &dt2); op_id < dt2.op_size; ++op_id)
        assert(condIsEmpty(dt2.op + op_id));
    pddlDisambTaskFree(&dt2);

    pddlMGStripsFree(&mg_strips);
    pddlDisambTaskFree(&dt);
}

/*
 * Properties of the structure for all operators: invariants of the stored
 * data, leaving out the goal or the operators, and the time limit. It is
 * checked also for an MG-Strips task with overlapping mutex groups.
 */
TEST(disamb_task, disamb_task_root)
{
    pddl_mg_strips_t mg_strips;
    int ret = pddlMGStripsInit(&mg_strips, &C.strips, &C.mg, &C.err);
    assert(ret == 0);
    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
    pddlMutexPairsCopy(&mutex, &C.mutex);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);

    for (int i = 0; i < OPS_ALL_SIZE; ++i){
        if (C.fdr.has_cond_eff && ops_all[i] != PDDL_DISAMB_TASK_OPS_PRE)
            continue;
        testTask(&C.fdr, ops_all[i], PDDL_DISAMB_ARC_CONSISTENCY);

        pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;
        cfg.ops = ops_all[i];
        pddl_disamb_task_t dt;
        ret = pddlDisambTaskInit(&dt, &mg_strips, &mutex, &cfg, &C.err);
        assert(ret == 0);
        checkInvariants(&dt, &mg_strips);
        pddlDisambTaskFree(&dt);
    }

    pddlMutexPairsFree(&mutex);
    pddlMGStripsFree(&mg_strips);
}

/** Creates a copy of C.fdr with the given operators only. IDs of facts are
 *  preserved, and the operators keep their order. */
static void fdrWithOps(pddl_fdr_t *fdr, const pddl_iset_t *ops)
{
    PDDL_ISET(del_ops);
    for (int op_id = 0; op_id < C.fdr.op.op_size; ++op_id){
        if (!pddlISetIn(op_id, ops))
            pddlISetAdd(&del_ops, op_id);
    }
    pddlFDRInitCopy(fdr, &C.fdr);
    pddlFDRReduce(fdr, NULL, NULL, &del_ops);
    assert(fdr->op.op_size == pddlISetSize(ops));
    assert(fdr->var.global_id_size == C.fdr.var.global_id_size);
    pddlISetFree(&del_ops);
}

/*
 * Same as disamb_task but with the minimal algorithm and at most 100
 * operators. Also checks that the algorithms for operators and for the goal can
 * be selected independently.
 */
TEST_COND(disamb_task_min, disamb_task_root, CADICAL)
{
    PDDL_ISET(ops);
    for (int op_id = 0; op_id < C.fdr.op.op_size && op_id < 300; op_id += 3)
        pddlISetAdd(&ops, op_id);
    pddl_fdr_t fdr;
    fdrWithOps(&fdr, &ops);
    pddlISetFree(&ops);

    for (int i = 0; i < OPS_ALL_SIZE; ++i){
        if (fdr.has_cond_eff && ops_all[i] != PDDL_DISAMB_TASK_OPS_PRE)
            continue;
        testTask(&fdr, ops_all[i], PDDL_DISAMB_MINIMAL);

        pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;
        cfg.ops = ops_all[i];
        pddl_disamb_task_t ac, min, mix;
        taskInit(&ac, &fdr, &cfg);
        cfg.goal_alg = PDDL_DISAMB_MINIMAL;
        taskInit(&mix, &fdr, &cfg);
        cfg.ops_alg = PDDL_DISAMB_MINIMAL;
        taskInit(&min, &fdr, &cfg);
        assert(condIsEq(&min, &min.goal, &mix, &mix.goal));
        assert(numEqOps(&ac, &mix) == ac.op_size);
        pddlDisambTaskFree(&ac);
        pddlDisambTaskFree(&min);
        pddlDisambTaskFree(&mix);
    }
    pddlFDRFree(&fdr);
}

/** Checks that the result is valid in the given state */
static void checkCondInState(const pddl_disamb_task_t *dt,
                             const pddl_disamb_task_cond_t *cond,
                             const pddl_fdr_vars_t *vars,
                             const int *state)
{
    PDDL_ISET(facts);
    for (int var = 0; var < vars->var_size; ++var)
        pddlISetAdd(&facts, vars->var[var].val[state[var]].global_id);

    assert(!cond->is_dead);
    assert(pddlISetIsSubset(&cond->implied_facts, &facts));
    PDDL_ISET_FOR_EACH(&cond->disamb_ids, id){
        const pddl_iset_t *set = pddlSetISetGet(&dt->disamb, id);
        assert(!pddlISetIsDisjoint(set, &facts));
    }
    pddlISetFree(&facts);
}

static void testPlan(pddl_disamb_alg_t alg)
{
    // Not every task has a known plan
    if (C.plan_file_path[0] == 0x0)
        return;

    pddl_plan_file_fdr_t plan;
    int ret = pddlPlanFileFDRInit(&plan, &C.fdr, C.plan_file_path, &C.err);
    assert(ret == 0);
    int plan_size = pddlIVecSize(&plan.op);
    assert(plan.state_size == plan_size + 1);

    // Use only operators from the plan so that it is fast on all tasks. The
    // result for one operator does not depend on the other ones.
    PDDL_ISET(plan_ops);
    for (int i = 0; i < plan_size; ++i)
        pddlISetAdd(&plan_ops, pddlIVecGet(&plan.op, i));
    pddl_fdr_t fdr;
    fdrWithOps(&fdr, &plan_ops);
    // Mapping from C.fdr to fdr
    int *op_map = PDDL_ZALLOC_ARR(int, C.fdr.op.op_size);
    for (int i = 0; i < pddlISetSize(&plan_ops); ++i)
        op_map[pddlISetGet(&plan_ops, i)] = i;

    for (int i = 0; i < OPS_ALL_SIZE; ++i){
        if (fdr.has_cond_eff && ops_all[i] != PDDL_DISAMB_TASK_OPS_PRE)
            continue;
        pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;
        cfg.ops = ops_all[i];
        cfg.ops_alg = alg;
        cfg.goal_alg = alg;
        pddl_disamb_task_t dt;
        taskInit(&dt, &fdr, &cfg);
        for (int si = 0; si < plan_size; ++si){
            int op_id = op_map[pddlIVecGet(&plan.op, si)];
            checkCondInState(&dt, dt.op + op_id, &fdr.var, plan.state[si]);
        }
        checkCondInState(&dt, &dt.goal, &fdr.var, plan.state[plan_size]);
        pddlDisambTaskFree(&dt);
    }

    PDDL_FREE(op_map);
    pddlISetFree(&plan_ops);
    pddlFDRFree(&fdr);
    pddlPlanFileFDRFree(&plan);
}

/*
 * The results are valid along the known plan: implied facts and some fact from
 * each disambiguation are true in the state where the operator is applied, and
 * the same holds for the goal and the last state.
 */
TEST(disamb_task_plan, disamb_task_root)
{
    testPlan(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_task_plan but with the minimal algorithm.
 */
TEST_COND(disamb_task_plan_min, disamb_task_min, CADICAL)
{
    testPlan(PDDL_DISAMB_MINIMAL);
}
