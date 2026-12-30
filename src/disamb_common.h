/*
 * Functions shared by the tests of disambiguations of tasks. The functions with
 * the prefix ex are for hand-made tasks.
 */

#ifndef TEST_DISAMB_COMMON_H
#define TEST_DISAMB_COMMON_H

#include "context.h"
#include <assert.h>
#include <string.h>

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

static void exAddCondEff(pddl_fdr_t *fdr,
                         pddl_fdr_op_t *op,
                         const char *pre,
                         const char *eff)
{
    pddl_fdr_op_cond_eff_t *ce = pddlFDROpAddEmptyCondEff(op);
    exPartState(&ce->pre, &fdr->var, pre);
    exPartState(&ce->eff, &fdr->var, eff);
    fdr->has_cond_eff = pddl_true;
}

/** Description of one condition in a hand-made structure */
struct dt_cond {
    pddl_bool_t is_dead;
    const char *implied;
    /** IDs of disambiguations */
    const char *disamb_ids;
};

#define DT_NONE (struct dt_cond){ pddl_false, "", "" }
#define DT_DEAD (struct dt_cond){ pddl_true, "", "" }

static void exCondInit(pddl_disamb_task_cond_t *cond, struct dt_cond src)
{
    memset(cond, 0, sizeof(*cond));
    cond->is_dead = src.is_dead;
    exSet(&cond->implied_facts, src.implied);
    exSet(&cond->disamb_ids, src.disamb_ids);
}

/** Creates the structure with the given content. disamb is a space-separated
 *  list of disambiguations. */
static void exDisambInit(pddl_disamb_task_t *dt,
                         const pddl_fdr_t *fdr,
                         const char *disamb,
                         struct dt_cond goal,
                         const struct dt_cond *op)
{
    memset(dt, 0, sizeof(*dt));
    dt->fact_size = fdr->var.global_id_size;
    dt->op_size = fdr->op.op_size;
    pddlSetISetInit(&dt->disamb);
    char buf[128];
    assert(strlen(disamb) < sizeof(buf));
    strcpy(buf, disamb);
    for (char *tok = strtok(buf, " "); tok != NULL; tok = strtok(NULL, " ")){
        PDDL_ISET(set);
        exSet(&set, tok);
        pddlSetISetAdd(&dt->disamb, &set);
        pddlISetFree(&set);
    }
    exCondInit(&dt->goal, goal);
    dt->op = PDDL_ZALLOC_ARR(pddl_disamb_task_cond_t, dt->op_size);
    for (int op_id = 0; op_id < dt->op_size; ++op_id)
        exCondInit(dt->op + op_id, op[op_id]);
}

/** Returns the cost of an optimal plan found by A* with the given admissible
 *  heuristic, or -1 if the task is unsolvable. It deletes the heuristic. */
static int optimalPlanCost(const pddl_fdr_t *fdr, pddl_heur_t *heur)
{
    assert(heur != NULL);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = fdr;
    cfg.fdr.heur = heur;
    cfg.alg = PDDL_SEARCH_ASTAR;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    int st = pddlSearchInitStep(search, &C.err);
    while (st == PDDL_SEARCH_CONT)
        st = pddlSearchStep(search, &C.err);

    int cost = -1;
    if (st == PDDL_SEARCH_FOUND){
        pddl_plan_op_ids_t plan;
        pddlPlanOpIDsInit(&plan);
        int ret = pddlSearchExtractPlanOpIDs(search, &plan, &C.err);
        assert(ret == 0);
        assert(pddlNumIsPlainInt(&plan.cost) && plan.cost.delta == 0);
        cost = plan.cost.val.i;
        pddlPlanOpIDsFree(&plan);
    }else{
        assert(st == PDDL_SEARCH_EXHAUSTED);
    }
    pddlSearchDel(search);
    pddlHeurDel(heur);
    return cost;
}

#endif
