/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * TEMPORARY comparison tests of the two implementations of the lifted
 * search: the existing one (pddl/lifted_search.h) and the one on the
 * search core with the PDDL backend (pddlSearchNew() with
 * pddl_search_config_t.pddl). Each test runs the same configuration with
 * both implementations in lock-step and asserts that they behave in
 * exactly the same way: the same status of every step, the same
 * statistics after every step, plans of the same cost (the plan of the new
 * implementation is also validated), and byte-equal dumps of the state
 * spaces at every found plan and at the end of the search or after
 * CMP_MAX_STEPS steps, whichever comes first.
 *
 * The plans themselves may differ, because the new implementation
 * re-finds the actions between consecutive states, whereas the existing
 * one records them.
 *
 * The tests are removed together with the existing lifted search. They
 * print nothing.
 */

#include "test.h"
#include "context.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/** Maximum number of steps of the compared searches */
#define CMP_MAX_STEPS 20000

/** Creates a new lifted heuristic */
typedef pddl_lifted_heur_t *(*cmp_heur_new_fn)(void);

static pddl_lifted_heur_t *heurBlind(void)
{
    return pddlLiftedHeurBlind();
}

static pddl_lifted_heur_t *heurHMax(void)
{
    return pddlLiftedHeurHMax(&C.pddl, &C.err);
}

static pddl_lifted_heur_t *heurHAdd(void)
{
    return pddlLiftedHeurHAdd(&C.pddl, &C.err);
}

static pddl_lifted_heur_t *heurHFFAdd(void)
{
    return pddlLiftedHeurHFFAdd(&C.pddl, &C.err);
}

/** Compared configuration */
struct cmp {
    /** Algorithm of the existing lifted search */
    pddl_lifted_search_alg_t lifted_alg;
    /** The same algorithm of the search core */
    pddl_search_alg_t alg;
    /** Constructor of the heuristic */
    cmp_heur_new_fn heur;
    /** Successor generator */
    pddl_lifted_app_action_backend_t succ_gen;
    /** See pddl_search_pddl_config_t.enforce_non_decreasing_state_metric */
    pddl_bool_t enforce_non_decreasing_state_metric;
    /** Upper bound on the plan cost */
    pddl_num_t bound;
    /** If true, the search continues after every found plan with the
     *  upper bound lowered to the plan cost minus epsilon */
    pddl_bool_t anytime;
};
typedef struct cmp cmp_t;

/** Initializes C with the algorithm ALG, the heuristic HEUR and the
 *  successor generator SUCC_GEN */
static void cmpInit(cmp_t *c,
                    pddl_search_alg_t alg,
                    cmp_heur_new_fn heur,
                    pddl_lifted_app_action_backend_t succ_gen)
{
    memset(c, 0, sizeof(*c));
    c->alg = alg;
    switch (alg){
    case PDDL_SEARCH_ASTAR:
        c->lifted_alg = PDDL_LIFTED_SEARCH_ASTAR;
        break;
    case PDDL_SEARCH_GBFS:
        c->lifted_alg = PDDL_LIFTED_SEARCH_GBFS;
        break;
    case PDDL_SEARCH_LAZY:
        c->lifted_alg = PDDL_LIFTED_SEARCH_LAZY;
        break;
    case PDDL_SEARCH_WEIGHTED_ASTAR:
        assert(0 && "Weighted A* is not supported by the lifted search");
        break;
    }
    c->heur = heur;
    c->succ_gen = succ_gen;
    pddlNumSetInf(&c->bound);
}

/** Creates the heuristic of C and asserts it was created */
static pddl_lifted_heur_t *cmpHeurNew(const cmp_t *c)
{
    pddl_lifted_heur_t *heur = c->heur();
    if (heur == NULL && pddlErrIsSet(&C.err))
        pddlErrPrint(&C.err, 1, stderr);
    assert(heur != NULL);
    return heur;
}

/** Asserts that the statistics of the two implementations are equal */
static void assertStatEq(const pddl_lifted_search_stat_t *a,
                         const pddl_search_stat_t *b)
{
    assert(a->steps == b->steps);
    assert(a->expanded == b->expanded);
    assert(a->expanded_before_last_f_layer == b->expanded_before_last_f_layer);
    assert(a->evaluated == b->evaluated);
    assert(a->generated == b->generated);
    assert(a->open == b->open);
    assert(a->closed == b->closed);
    assert(a->reopen == b->reopen);
    assert(a->dead_end == b->dead_end);
    assert(a->dead_end_before_last_f_layer == b->dead_end_before_last_f_layer);
    assert(pddlNumEq(&a->last_f_value, &b->last_f_value));
    assert(a->pruned_by_upper_bound == b->pruned_by_upper_bound);
}

/** Asserts that the statistics of the two searches are equal */
static void assertSearchStatEq(const pddl_lifted_search_t *a,
                               const pddl_search_t *b)
{
    pddl_lifted_search_stat_t sa;
    pddl_search_stat_t sb;
    pddlLiftedSearchStat(a, &sa);
    pddlSearchStat(b, &sb);
    assertStatEq(&sa, &sb);
}

/** Asserts that the contents of the files A and B are equal and closes
 *  them */
static void assertFilesEq(FILE *fa, FILE *fb)
{
    rewind(fa);
    rewind(fb);
    char bufa[4096], bufb[4096];
    size_t sizea, sizeb;
    do {
        sizea = fread(bufa, 1, sizeof(bufa), fa);
        sizeb = fread(bufb, 1, sizeof(bufb), fb);
        assert(sizea == sizeb);
        assert(memcmp(bufa, bufb, sizea) == 0);
    } while (sizea > 0);
    fclose(fa);
    fclose(fb);
}

/** Asserts that the dumps of the state spaces of A and B are byte-equal */
static void assertDumpEq(pddl_lifted_search_t *a, pddl_search_t *b)
{
    FILE *fa = tmpfile();
    FILE *fb = tmpfile();
    assert(fa != NULL && fb != NULL);
    int ret = pddlLiftedSearchWriteStateSpace(a, fa, &C.err);
    assert(ret == 0);
    ret = pddlSearchWriteStateSpace(b, fb, &C.err);
    assert(ret == 0);
    assertFilesEq(fa, fb);
}

/** Asserts that the plans of both searches have the same cost, that the
 *  plan of the new implementation is valid, and stores the cost in COST */
static void assertPlansEq(pddl_lifted_search_t *a,
                          pddl_search_t *b,
                          pddl_num_t *cost)
{
    const pddl_plan_op_names_t *plan_a = pddlLiftedSearchPlan(a);
    pddl_plan_op_names_t plan_b;
    pddlPlanOpNamesInit(&plan_b);
    int ret = pddlSearchExtractPlanOpNames(b, &plan_b, &C.err);
    assert(ret == 0);
    assert(pddlNumExactEq(&plan_a->cost, &plan_b.cost));
    assert(plan_a->op_size == plan_b.op_size);
    int val = validatePlanOpNames(&plan_b);
    assert(val == 0);
    pddlNumSet(cost, &plan_b.cost);
    pddlPlanOpNamesFree(&plan_b);
}

/** Performs one step of both searches and asserts the statuses are the
 *  same */
static pddl_search_status_t stepBoth(pddl_lifted_search_t *a,
                                     pddl_search_t *b)
{
    pddl_lifted_search_status_t sta = pddlLiftedSearchStep(a, &C.err);
    pddl_search_status_t stb = pddlSearchStep(b, &C.err);
    assert((int)sta == (int)stb);
    assertSearchStatEq(a, b);
    return stb;
}

/*
 * Runs the configuration C with both implementations in lock-step, see the
 * top of this file.
 */
static void cmpRun(const cmp_t *c)
{
    pddl_lifted_heur_t *heur_a = cmpHeurNew(c);
    pddl_lifted_heur_t *heur_b = cmpHeurNew(c);

    pddl_lifted_search_config_t cfg_a = PDDL_LIFTED_SEARCH_CONFIG_INIT;
    cfg_a.pddl = &C.pddl;
    cfg_a.alg = c->lifted_alg;
    cfg_a.succ_gen = c->succ_gen;
    cfg_a.heur = heur_a;
    cfg_a.enforce_non_decreasing_state_metric
        = c->enforce_non_decreasing_state_metric;
    pddlNumSet(&cfg_a.plan_cost_upper_bound, &c->bound);

    pddl_search_config_t cfg_b = PDDL_SEARCH_CONFIG_INIT;
    cfg_b.pddl.task = &C.pddl;
    cfg_b.alg = c->alg;
    cfg_b.pddl.succ_gen = c->succ_gen;
    cfg_b.pddl.heur = heur_b;
    cfg_b.pddl.enforce_non_decreasing_state_metric
        = c->enforce_non_decreasing_state_metric;
    pddlNumSet(&cfg_b.plan_cost_upper_bound, &c->bound);
    // The existing lifted search does not stop on f-values above the bound
    cfg_b.astar_stop_on_f_above_upper_bound = pddl_false;

    pddl_lifted_search_t *a = pddlLiftedSearchNew(&cfg_a, &C.err);
    if (a == NULL){
        // An unsupported task fails in both
        assert(pddlErrIsSet(&C.err));
        pddlErrClear(&C.err);
        pddl_search_t *b = pddlSearchNew(&cfg_b, &C.err);
        assert(b == NULL);
        assert(pddlErrIsSet(&C.err));
        pddlErrClear(&C.err);
        pddlLiftedHeurDel(heur_a);
        pddlLiftedHeurDel(heur_b);
        return;
    }
    pddl_search_t *b = pddlSearchNew(&cfg_b, &C.err);
    assert(b != NULL);

    pddl_lifted_search_status_t sta = pddlLiftedSearchInitStep(a, &C.err);
    pddl_search_status_t st = pddlSearchInitStep(b, &C.err);
    assert((int)sta == (int)st);
    assertSearchStatEq(a, b);
    int steps = 0;
    for (;;){
        while (st == PDDL_SEARCH_CONT && steps < CMP_MAX_STEPS){
            st = stepBoth(a, b);
            ++steps;
        }
        if (st != PDDL_SEARCH_FOUND)
            break;

        pddl_num_t cost;
        assertPlansEq(a, b, &cost);
        assertDumpEq(a, b);
        if (!c->anytime || steps >= CMP_MAX_STEPS)
            break;

        // The anytime mode: search for a cheaper plan
        pddl_num_t bound;
        pddlNumSet(&bound, &cost);
        pddlNumSetDelta(&bound, -1);
        pddlLiftedSearchSetPlanCostUpperBound(a, &bound);
        pddlSearchSetPlanCostUpperBound(b, &bound);
        st = stepBoth(a, b);
        ++steps;
    }
    if (st == PDDL_SEARCH_ERR){
        assert(pddlErrIsSet(&C.err));
        pddlErrClear(&C.err);
    }

    assertSearchStatEq(a, b);
    assertDumpEq(a, b);

    pddlLiftedSearchDel(a);
    pddlSearchDel(b);
    pddlLiftedHeurDel(heur_a);
    pddlLiftedHeurDel(heur_b);
}

/** Compares ALG with HEUR and SUCC_GEN */
static void cmpAlg(pddl_search_alg_t alg,
                   cmp_heur_new_fn heur,
                   pddl_lifted_app_action_backend_t succ_gen)
{
    cmp_t c;
    cmpInit(&c, alg, heur, succ_gen);
    cmpRun(&c);
}

/* Blind A* with the SQL successor generator */
TEST_COND(lifted_search_cmp_blind_sql, lifted_search, SQLITE)
{
    if (pddlIsNumeric(&C.pddl))
        return;
    cmpAlg(PDDL_SEARCH_ASTAR, heurBlind, PDDL_LIFTED_APP_ACTION_SQL);
}

/* Blind A* with the datalog successor generator */
TEST(lifted_search_cmp_blind_dl, lifted_search)
{
    cmpAlg(PDDL_SEARCH_ASTAR, heurBlind, PDDL_LIFTED_APP_ACTION_DL);
}

/* Blind A* with the enforced non-decreasing state metric (only for tasks
 * with the costs given by the metric evaluated in states) */
TEST(lifted_search_cmp_blind_enforce_metric_dl, lifted_search)
{
    pddl_strips_maker_t smaker;
    pddlStripsMakerInit(&smaker, &C.pddl);
    pddl_strips_maker_eff_cost_type_t cost_type;
    cost_type = pddlStripsMakerEffCostType(&smaker);
    pddlStripsMakerFree(&smaker);
    if (cost_type != PDDL_STRIPS_MAKER_EFF_STATE_METRIC)
        return;

    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, heurBlind, PDDL_LIFTED_APP_ACTION_DL);
    c.enforce_non_decreasing_state_metric = pddl_true;
    cmpRun(&c);
}

/* A* with h^max with the SQL successor generator */
TEST_COND(lifted_search_cmp_astar_hmax_sql, lifted_search_heur, SQLITE)
{
    if (pddlIsNumeric(&C.pddl))
        return;
    cmpAlg(PDDL_SEARCH_ASTAR, heurHMax, PDDL_LIFTED_APP_ACTION_SQL);
}

/* A* with h^max */
TEST(lifted_search_cmp_astar_hmax_dl, lifted_search_heur)
{
    cmpAlg(PDDL_SEARCH_ASTAR, heurHMax, PDDL_LIFTED_APP_ACTION_DL);
}

/* GBFS with h^add */
TEST(lifted_search_cmp_gbfs_hadd_dl, lifted_search_heur)
{
    cmpAlg(PDDL_SEARCH_GBFS, heurHAdd, PDDL_LIFTED_APP_ACTION_DL);
}

/* GBFS with h^FF (additive) */
TEST(lifted_search_cmp_gbfs_hff_add_dl, lifted_search_heur)
{
    cmpAlg(PDDL_SEARCH_GBFS, heurHFFAdd, PDDL_LIFTED_APP_ACTION_DL);
}

/* Lazy GBFS with h^add */
TEST(lifted_search_cmp_lazy_hadd_dl, lifted_search_heur)
{
    cmpAlg(PDDL_SEARCH_LAZY, heurHAdd, PDDL_LIFTED_APP_ACTION_DL);
}

/* Lazy GBFS with h^FF (additive) */
TEST(lifted_search_cmp_lazy_hff_add_dl, lifted_search_heur)
{
    cmpAlg(PDDL_SEARCH_LAZY, heurHFFAdd, PDDL_LIFTED_APP_ACTION_DL);
}

/* Anytime GBFS with h^FF (additive); only for tasks with a known optimal
 * cost, as lifted_search_anytime_gbfs_hff_add_dl */
TEST(lifted_search_cmp_anytime_gbfs_hff_add_dl, lifted_search_heur)
{
    if (C.optimal_cost < 0)
        return;

    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_GBFS, heurHFFAdd, PDDL_LIFTED_APP_ACTION_DL);
    c.anytime = pddl_true;
    cmpRun(&c);
}

/* Anytime lazy GBFS with h^FF (additive); only for tasks with a known
 * optimal cost, as lifted_search_anytime_lazy_hff_add_dl */
TEST(lifted_search_cmp_anytime_lazy_hff_add_dl, lifted_search_heur)
{
    if (C.optimal_cost < 0)
        return;

    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_LAZY, heurHFFAdd, PDDL_LIFTED_APP_ACTION_DL);
    c.anytime = pddl_true;
    cmpRun(&c);
}

/* Anytime A* with h^max; only for tasks with a known optimal cost, as
 * lifted_search_anytime_astar_hmax_dl */
TEST(lifted_search_cmp_anytime_astar_hmax_dl, lifted_search_heur)
{
    if (C.optimal_cost < 0)
        return;

    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, heurHMax, PDDL_LIFTED_APP_ACTION_DL);
    c.anytime = pddl_true;
    cmpRun(&c);
}

/* A* with h^max and the upper bound on the plan cost set to the optimal
 * cost minus epsilon (only for tasks with a known optimal cost) */
TEST(lifted_search_cmp_astar_hmax_bound_dl, lifted_search_heur)
{
    if (C.optimal_cost < 0)
        return;
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, heurHMax, PDDL_LIFTED_APP_ACTION_DL);
    pddlNumSetIntDelta(&c.bound, C.optimal_cost, -1);
    cmpRun(&c);
}

/* A* with h^max on the task with unit costs */
TEST(lifted_search_cmp_astar_unit_cost_hmax_dl, lifted_search_unit_cost)
{
    if (pddlIsNumeric(&C.pddl))
        return;
    cmpAlg(PDDL_SEARCH_ASTAR, heurHMax, PDDL_LIFTED_APP_ACTION_DL);
}
