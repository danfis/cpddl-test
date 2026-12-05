#include "test.h"
#include "context.h"
#include <assert.h>
#include <sys/wait.h>

static void printState(const char *prefix,
                       const pddl_iset_t *state,
                       const pddl_strips_maker_t *smaker)
{
    printf("%s", prefix);
    PDDL_ISET_FOR_EACH(state, fact){
        const pddl_ground_atom_t *ga;
        ga = pddlStripsMakerGroundAtomConst(smaker, fact);
        printf(" (%s", C.pddl.pred.pred[ga->pred].name);
        for (int i = 0; i < ga->arity; ++i){
            printf(" %s", C.pddl.obj.obj[ga->arg[i]].name);
        }
        printf(")");
    }
    printf("\n");
}

static void testSuccGen(pddl_lifted_app_action_backend_t backend)
{
    pddl_strips_maker_t smaker;
    pddlStripsMakerInit(&smaker, &C.pddl);

    PDDL_ISET(init);
    pddlStripsMakerAddInitAndCollect(&smaker, &init, NULL);

    pddl_lifted_app_action_t *aa;
    aa = pddlLiftedAppActionNew(&C.pddl, backend, &C.err);
    if (aa == NULL){
        pddlErrPrint(&C.err, 1, stderr);
        assert(0 && "pddlLiftedAppActionNew failed");
    }
    assert(pddlLiftedAppActionSize(aa) == 0);

    int ret;
    pddlLiftedAppActionClearState(aa);

    PDDL_ISET(cur_state);
    pddlISetUnion(&cur_state, &init);
    int num_state_size = pddlStripsMakerNonStaticFluentSize(&smaker);
    pddl_num_t *cur_num_state = NULL;
    if (num_state_size > 0){
        cur_num_state = PDDL_ZALLOC_ARR(pddl_num_t, num_state_size);
        pddlStripsMakerInitNumState(&smaker, cur_num_state);
    }
    for (int step = 0; step < 10; ++step){
        char prefix[32];
        sprintf(prefix, "Step %d", step);
        printState(prefix, &cur_state, &smaker);

        ret = pddlLiftedAppActionSetStripsState(aa, &smaker, &cur_state);
        assert(ret == 0);
        ret = pddlLiftedAppActionFindAppActions(aa);
        assert(ret == 0);
        pddlLiftedAppActionSort(aa, &C.pddl);

        int size = pddlLiftedAppActionSize(aa);
        printf("size: %d\n", size);
        if (size == 0)
            break;

        PDDL_ISET(next_state);
        pddl_strips_maker_eff_t eff = PDDL_STRIPS_MAKER_EFF_INIT;
        for (int i = 0; i < size; ++i){
            int aid = pddlLiftedAppActionId(aa, i);
            const pddl_action_t *action = C.pddl.action.action + aid;
            const int *args = pddlLiftedAppActionArgs(aa, i);

            if (num_state_size > 0){
                int sat = pddlStripsMakerIsNumCondSatisfied(&smaker,
                                                            action->pre,
                                                            cur_num_state,
                                                            args, &C.err);
                if (sat < 0){
                    pddlErrPrint(&C.err, 1, stderr);
                    assert(0 && "Error checking numeric precondition");
                }
                if (!sat)
                    continue;
            }

            ret = pddlStripsMakerActionEffInState(&smaker, action, args,
                                                  &cur_state, cur_num_state,
                                                  &eff, &C.err);
            if (ret < 0)
                pddlErrPrint(&C.err, 1, stderr);
            assert(ret == 0);

            printf("%s", action->name);
            for (int j = 0; j < action->param.param_size; ++j){
                printf(" %s", C.pddl.obj.obj[args[j]].name);
            }
            printf(" :: cost:");
            char num_buf[32];
            switch (eff.cost_type){
            case PDDL_STRIPS_MAKER_EFF_INT_ACTION_COST:
                printf(" %d", eff.cost.val.i);
                break;
            case PDDL_STRIPS_MAKER_EFF_GENERAL_ACTION_COST:
                printf(" %s", pddlNumFmt(&eff.cost, num_buf, 32));
                break;
            case PDDL_STRIPS_MAKER_EFF_STATE_METRIC:
                printf(" metric:%s", pddlNumFmt(&eff.cost, num_buf, 32));
                break;
            }
            printf("\n");
            printState("    add:", &eff.add_eff, &smaker);
            printState("    del:", &eff.del_eff, &smaker);
            if (num_state_size > 0){
                printf("    num:");
                for (int j = 0; j < num_state_size; ++j){
                    char buf[32];
                    printf(" %s", pddlNumFmt(&eff.num_eff[j], buf, 32));
                }
                printf("\n");
            }

            if (i == step % size){
                pddlISetMinusTo(&next_state, &cur_state, &eff.del_eff);
                pddlISetUnion(&next_state, &eff.add_eff);
                if (num_state_size > 0){
                    memcpy(cur_num_state, eff.num_eff,
                           sizeof(pddl_num_t) * num_state_size);
                }
            }
        }
        pddlStripsMakerEffFree(&eff);
        pddlISetClear(&cur_state);
        pddlISetUnion(&cur_state, &next_state);
        pddlISetFree(&next_state);
    }
    pddlISetFree(&cur_state);

    pddlLiftedAppActionDel(aa);
    pddlISetFree(&init);
    pddlStripsMakerFree(&smaker);
}

TEST_COND(lifted_succ_gen_sql, pddl, SQLITE)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }

    testSuccGen(PDDL_LIFTED_APP_ACTION_SQL);
}

TEST(lifted_succ_gen_dl, pddl)
{
    testSuccGen(PDDL_LIFTED_APP_ACTION_DL);
}

TEST(lifted_search, pddl)
{
    int st = pddlCompileAwayDisjunctiveGoalsWithAuxActions(&C.pddl, &C.err);
    assert(st == 0);

    pddl_compile_metric_into_action_costs_status_t st2;
    st2 = pddlCompileMetricIntoActionCosts(&C.pddl, &C.err);
    if (st2 == PDDL_COMPILE_METRIC_INTO_ACTION_COSTS_ERR){
        pddlErrPrint(&C.err, 1, stderr);
        assert(0 && "pddlCompileMetricIntoActionCosts failed");
    }
}

TEST(lifted_search_heur, lifted_search)
{
}

TEST(lifted_search_unit_cost, pddl_unit_cost)
{
    int st = pddlCompileAwayDisjunctiveGoalsWithAuxActions(&C.pddl, &C.err);
    assert(st == 0);
}

static void _lifted_search(pddl_lifted_heur_t *heur,
                           pddl_lifted_search_alg_t search_alg,
                           pddl_lifted_app_action_backend_t app_action,
                           int compare_to_optimal_cost,
                           pddl_bool_t enforce_non_decreasing_state_metric)
{
    if (heur == NULL){
        if (pddlErrIsSet(&C.err))
            pddlErrPrint(&C.err, 1, stderr);
        assert(heur != NULL && "Could not create a lifted heuristic");
        return;
    }

    pddl_lifted_search_config_t cfg = PDDL_LIFTED_SEARCH_CONFIG_INIT;
    cfg.pddl = &C.pddl;
    cfg.alg = search_alg;
    cfg.heur = heur;
    cfg.succ_gen = app_action;
    cfg.enforce_non_decreasing_state_metric
        = enforce_non_decreasing_state_metric;
    //pddlErrLogEnable(&C.err, stdout);

    pddl_lifted_search_t *search = pddlLiftedSearchNew(&cfg, &C.err);
    if (search == NULL){
        pddlErrPrint(&C.err, 1, stderr);
        assert(0 && "pddlLiftedSearchNew failed");
    }
    pddl_lifted_search_status_t st = pddlLiftedSearchInitStep(search, &C.err);
    while (st == PDDL_LIFTED_SEARCH_CONT)
        st = pddlLiftedSearchStep(search, &C.err);

    if (st == PDDL_LIFTED_SEARCH_FOUND
            && search_alg != PDDL_LIFTED_SEARCH_ASTAR){
        pddl_lifted_search_stat_t stat;
        pddlLiftedSearchStat(search, &stat);
        printf("Expanded: %lu\n", (unsigned long)stat.expanded);
    }

    switch (st){
    case PDDL_LIFTED_SEARCH_FOUND: {
        const pddl_lifted_plan_t *plan = pddlLiftedSearchPlan(search);
        char cost[64];
        if (search_alg == PDDL_LIFTED_SEARCH_ASTAR){
            printf("Cost: %s\n",
                   pddlNumFmt(&plan->plan_cost, cost, sizeof(cost)));
        }
        fflush(stdout);
        int val = validateLiftedPlan(plan);
        assert(val == 0);
        if (compare_to_optimal_cost && C.optimal_cost >= 0){
            // Compared by value, so a float cost can match as well
            pddl_num_t opt;
            pddlNumSetInt(&opt, C.optimal_cost);
            int cmp = pddlNumCmp(&plan->plan_cost, &opt);
            if (search_alg == PDDL_LIFTED_SEARCH_ASTAR)
                assert(cmp == 0);
            assert(cmp >= 0);
        }
        break;
    }
    case PDDL_LIFTED_SEARCH_EXHAUSTED:
        assert(C.optimal_cost < 0);
        printf("Unsolvable\n");
        break;
    case PDDL_LIFTED_SEARCH_ERR:
        assert(pddlErrIsSet(&C.err));
        pddlErrPrint(&C.err, 1, stderr);
        // An error is the expected outcome of a violated enforcement
        if (enforce_non_decreasing_state_metric){
            printf("Error\n");
            break;
        }
        assert(0 && "ERR status");
        break;
    case PDDL_LIFTED_SEARCH_CONT:
        assert(0);
        break;
    }
    fflush(stdout);
    pddlLiftedSearchDel(search);
    pddlLiftedHeurDel(heur);
}

TEST_COND(lifted_blind_search_sql, lifted_search, SQLITE)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_LIFTED_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_SQL, 1, pddl_false);
}

TEST(lifted_blind_search_dl, lifted_search)
{
    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_LIFTED_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_blind_search_enforce_metric_dl, lifted_search)
{
    // The enforcement matters only if the costs are given by the state
    // metric; all other tasks finish immediately without any output
    pddl_strips_maker_t smaker;
    pddlStripsMakerInit(&smaker, &C.pddl);
    pddl_strips_maker_eff_cost_type_t cost_type;
    cost_type = pddlStripsMakerEffCostType(&smaker);
    pddlStripsMakerFree(&smaker);
    if (cost_type != PDDL_STRIPS_MAKER_EFF_STATE_METRIC)
        return;

    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_LIFTED_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_true);
}

TEST_COND(lifted_search_astar_hmax_sql, lifted_search_heur, SQLITE)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurHMax(&C.pddl, &C.err),
                   PDDL_LIFTED_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_SQL, 1, pddl_false);
}

TEST(lifted_search_astar_hmax_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHMax(&C.pddl, &C.err),
                   PDDL_LIFTED_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_gbfs_hadd_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHAdd(&C.pddl, &C.err),
                   PDDL_LIFTED_SEARCH_GBFS,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_gbfs_hff_add_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFAdd(&C.pddl, &C.err),
                   PDDL_LIFTED_SEARCH_GBFS,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_gbfs_hff_max_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFMax(&C.pddl, &C.err),
                   PDDL_LIFTED_SEARCH_GBFS,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_lazy_hadd_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHAdd(&C.pddl, &C.err),
                   PDDL_LIFTED_SEARCH_LAZY,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_lazy_hff_add_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFAdd(&C.pddl, &C.err),
                   PDDL_LIFTED_SEARCH_LAZY,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST_COND(lifted_blind_search_unit_cost_sql, lifted_search_unit_cost, SQLITE)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_LIFTED_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_SQL, 0, pddl_false);
}

TEST(lifted_blind_search_unit_cost_dl, lifted_search_unit_cost)
{
    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_LIFTED_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 0, pddl_false);
}

TEST_COND(lifted_search_astar_unit_cost_hmax_sql, lifted_search_unit_cost, SQLITE)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurHMax(&C.pddl, &C.err),
                   PDDL_LIFTED_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_SQL, 0, pddl_false);
}

TEST(lifted_search_astar_unit_cost_hmax_dl, lifted_search_unit_cost)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurHMax(&C.pddl, &C.err),
                   PDDL_LIFTED_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 0, pddl_false);
}

/*
 * pddlHasNonNegativeActionCosts() holds exactly when the lifted search uses
 * action costs, i.e., the costs are not given by a metric evaluated in
 * states.
 */
TEST(pddl_non_negative_action_costs, pddl)
{
    pddl_strips_maker_t smaker;
    pddlStripsMakerInit(&smaker, &C.pddl);
    pddl_strips_maker_eff_cost_type_t cost_type;
    cost_type = pddlStripsMakerEffCostType(&smaker);
    pddlStripsMakerFree(&smaker);
    pddl_bool_t nonneg = pddlHasNonNegativeActionCosts(&C.pddl);
    assert(nonneg == (cost_type != PDDL_STRIPS_MAKER_EFF_STATE_METRIC));
}

/* Asserts that HEUR was created, printing the error otherwise */
static void assertLiftedHeur(const pddl_lifted_heur_t *heur)
{
    if (heur == NULL && pddlErrIsSet(&C.err))
        pddlErrPrint(&C.err, 1, stderr);
    assert(heur != NULL && "Could not create a lifted heuristic");
}

/* Creates a lifted search with the algorithm ALG guided by HEUR using the
 * datalog-based successor generator and the plan cost bound BOUND (NULL
 * for no bound). */
static pddl_lifted_search_t *liftedSearchNew(pddl_lifted_heur_t *heur,
                                             pddl_lifted_search_alg_t alg,
                                             const pddl_num_t *bound)
{
    pddl_lifted_search_config_t cfg = PDDL_LIFTED_SEARCH_CONFIG_INIT;
    cfg.pddl = &C.pddl;
    cfg.alg = alg;
    cfg.heur = heur;
    cfg.succ_gen = PDDL_LIFTED_APP_ACTION_DL;
    if (bound != NULL)
        pddlNumSet(&cfg.plan_cost_upper_bound, bound);
    pddl_lifted_search_t *search = pddlLiftedSearchNew(&cfg, &C.err);
    if (search == NULL)
        pddlErrPrint(&C.err, 1, stderr);
    assert(search != NULL && "pddlLiftedSearchNew failed");
    return search;
}

/* Runs the lifted search ALG guided by HEUR in the anytime mode: after
 * every found plan, it validates the plan (which also checks that the plan
 * replaced the previous one instead of being appended to it), asserts that
 * it is strictly cheaper than the previous one, lowers the upper bound on
 * the plan cost to cost - eps, and continues the search. It asserts that
 * the search ends with PDDL_LIFTED_SEARCH_EXHAUSTED, stores the number of
 * found plans in *NUM_PLANS and the cost of the last plan in *LAST_COST. */
static void runLiftedAnytime(pddl_lifted_heur_t *heur,
                             pddl_lifted_search_alg_t alg,
                             int *num_plans,
                             pddl_num_t *last_cost)
{
    assertLiftedHeur(heur);
    pddl_lifted_search_t *search = liftedSearchNew(heur, alg, NULL);
    *num_plans = 0;
    pddlNumSetInf(last_cost);
    pddl_lifted_search_status_t st = pddlLiftedSearchInitStep(search, &C.err);
    for (;;){
        while (st == PDDL_LIFTED_SEARCH_CONT)
            st = pddlLiftedSearchStep(search, &C.err);
        if (st != PDDL_LIFTED_SEARCH_FOUND)
            break;

        const pddl_lifted_plan_t *plan = pddlLiftedSearchPlan(search);
        int val = validateLiftedPlan(plan);
        assert(val == 0);
        assert(pddlNumLT(&plan->plan_cost, last_cost));
        pddlNumSet(last_cost, &plan->plan_cost);
        ++*num_plans;

        pddl_num_t bound;
        int ret = pddlNumSubToErr(&bound, last_cost, &pddl_num_eps, &C.err);
        assert(ret == 0);
        pddlLiftedSearchSetPlanCostUpperBound(search, &bound);
        st = pddlLiftedSearchStep(search, &C.err);
    }
    switch (st){
    case PDDL_LIFTED_SEARCH_CONT:
    case PDDL_LIFTED_SEARCH_FOUND:
        assert(0);
        break;
    case PDDL_LIFTED_SEARCH_ERR:
        assert(pddlErrIsSet(&C.err));
        pddlErrPrint(&C.err, 1, stderr);
        assert(0 && "ERR status");
        break;
    case PDDL_LIFTED_SEARCH_EXHAUSTED:
        break;
    }
    pddlLiftedSearchDel(search);
    pddlLiftedHeurDel(heur);
}

/* Runs the anytime greedy lifted search ALG with FF (based on h^add) and
 * checks that it finds at least one plan and that the last plan is not
 * cheaper than the optimal one. Only tasks with a known optimal cost are
 * used. */
static void liftedAnytimeGreedy(pddl_lifted_search_alg_t alg)
{
    if (C.optimal_cost < 0)
        return;

    int num_plans;
    pddl_num_t cost;
    runLiftedAnytime(pddlLiftedHeurHFFAdd(&C.pddl, &C.err), alg,
                     &num_plans, &cost);
    assert(num_plans >= 1);
    pddl_num_t opt;
    pddlNumSetInt(&opt, C.optimal_cost);
    assert(pddlNumGE(&cost, &opt));
}

/*
 * Anytime lifted GBFS with FF finds plans with strictly decreasing costs,
 * never cheaper than the optimal cost, and ends with
 * PDDL_LIFTED_SEARCH_EXHAUSTED. Only tasks with a known optimal cost are
 * used (the same holds for all lifted_search_anytime_* tests).
 */
TEST(lifted_search_anytime_gbfs_hff_add_dl, lifted_search_heur)
{
    liftedAnytimeGreedy(PDDL_LIFTED_SEARCH_GBFS);
}

/*
 * Anytime lazy lifted GBFS with FF: the same as
 * lifted_search_anytime_gbfs_hff_add_dl. The goal states found in the
 * middle of an expansion must not lose the rest of the expansion.
 */
TEST(lifted_search_anytime_lazy_hff_add_dl, lifted_search_heur)
{
    liftedAnytimeGreedy(PDDL_LIFTED_SEARCH_LAZY);
}

/*
 * Anytime lifted A* with h^max finds exactly one plan, which is optimal,
 * and then ends with PDDL_LIFTED_SEARCH_EXHAUSTED.
 */
TEST(lifted_search_anytime_astar_hmax_dl, lifted_search_heur)
{
    if (C.optimal_cost < 0)
        return;

    int num_plans;
    pddl_num_t cost;
    runLiftedAnytime(pddlLiftedHeurHMax(&C.pddl, &C.err),
                     PDDL_LIFTED_SEARCH_ASTAR, &num_plans, &cost);
    assert(num_plans == 1);
    pddl_num_t opt;
    pddlNumSetInt(&opt, C.optimal_cost);
    assert(pddlNumEq(&cost, &opt));
}

/* Runs lifted A* with h^max and the plan cost bound BOUND until it
 * terminates and returns the final status; the cost of the found plan, if
 * any, is stored in COST. */
static pddl_lifted_search_status_t
liftedAStarWithBound(const pddl_num_t *bound, pddl_num_t *cost)
{
    pddl_lifted_heur_t *heur = pddlLiftedHeurHMax(&C.pddl, &C.err);
    assertLiftedHeur(heur);
    pddl_lifted_search_t *search
            = liftedSearchNew(heur, PDDL_LIFTED_SEARCH_ASTAR, bound);
    pddl_lifted_search_status_t st = pddlLiftedSearchInitStep(search, &C.err);
    while (st == PDDL_LIFTED_SEARCH_CONT)
        st = pddlLiftedSearchStep(search, &C.err);
    if (st == PDDL_LIFTED_SEARCH_FOUND){
        const pddl_lifted_plan_t *plan = pddlLiftedSearchPlan(search);
        int val = validateLiftedPlan(plan);
        assert(val == 0);
        pddlNumSet(cost, &plan->plan_cost);
    }
    pddlLiftedSearchDel(search);
    pddlLiftedHeurDel(heur);
    return st;
}

/*
 * Lifted A* with h^max and the plan cost bound set to the optimal cost
 * finds an optimal plan, and with the bound set to the optimal cost - eps
 * it ends with PDDL_LIFTED_SEARCH_EXHAUSTED.
 */
TEST(lifted_search_astar_hmax_bound_dl, lifted_search_heur)
{
    if (C.optimal_cost < 0)
        return;

    pddl_num_t opt;
    pddlNumSetInt(&opt, C.optimal_cost);
    pddl_num_t cost;
    pddl_lifted_search_status_t st = liftedAStarWithBound(&opt, &cost);
    assert(st == PDDL_LIFTED_SEARCH_FOUND);
    assert(pddlNumEq(&cost, &opt));

    pddl_num_t bound;
    pddlNumSetIntDelta(&bound, C.optimal_cost, -1);
    st = liftedAStarWithBound(&bound, &cost);
    assert(st == PDDL_LIFTED_SEARCH_EXHAUSTED);
}

/* Asserts that the admissibility of HEUR is ADMISSIBLE and deletes it */
static void assertLiftedHeurAdmissible(pddl_lifted_heur_t *heur,
                                       pddl_bool_t admissible)
{
    assertLiftedHeur(heur);
    assert(pddlLiftedHeurIsAdmissible(heur) == admissible);
    pddlLiftedHeurDel(heur);
}

/*
 * pddlLiftedHeurIsAdmissible() reports the admissibility of the lifted
 * heuristics; the plan length lower bound of the gaifman heuristic is
 * checked only for unit-cost tasks, where it is admissible.
 */
TEST(lifted_heur_admissible, lifted_search_heur)
{
    assertLiftedHeurAdmissible(pddlLiftedHeurBlind(), pddl_true);
    assertLiftedHeurAdmissible(pddlLiftedHeurHMax(&C.pddl, &C.err), pddl_true);
    assertLiftedHeurAdmissible(pddlLiftedHeurHAdd(&C.pddl, &C.err), pddl_false);
    assertLiftedHeurAdmissible(pddlLiftedHeurHFFMax(&C.pddl, &C.err),
                               pddl_false);
    assertLiftedHeurAdmissible(pddlLiftedHeurHFFAdd(&C.pddl, &C.err),
                               pddl_false);
    assertLiftedHeurAdmissible(
            pddlLiftedHeurGaifmanMax(&C.pddl, pddl_false, &C.err), pddl_false);
    assertLiftedHeurAdmissible(pddlLiftedHeurGaifmanAdd(&C.pddl, &C.err),
                               pddl_false);
    if (pddlIsUnitCost(&C.pddl)){
        assertLiftedHeurAdmissible(
                pddlLiftedHeurGaifmanMax(&C.pddl, pddl_true, &C.err),
                pddl_true);
    }
}
