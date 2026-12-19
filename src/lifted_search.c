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

/* Extracts the plan found by SEARCH into PLAN (initialized by the caller)
 * and validates it */
static void extractValidPlan(pddl_search_t *search, pddl_plan_op_names_t *plan)
{
    int ret = pddlSearchExtractPlanOpNames(search, plan, &C.err);
    if (ret != 0)
        pddlErrPrint(&C.err, 1, stderr);
    assert(ret == 0);
    fflush(stdout);
    int val = validatePlanOpNames(plan);
    assert(val == 0);
}

/* Asserts the identities of the statistics STAT of the lifted
 * transition-based search ALG that ended with STATUS with no upper bound on
 * the plan cost (see checkTransStat() in search_trans.c) */
static void checkLiftedTransStat(const pddl_search_stat_t *stat,
                                 pddl_search_status_t status,
                                 pddl_search_alg_t alg)
{
    assert(stat->closed == stat->generated);
    assert(stat->pruned_by_upper_bound == 0);
    assert(stat->popped_duplicates <= stat->dropped_duplicates);
    size_t popped = stat->generated - 1 + stat->reopen
                        + stat->popped_duplicates;
    if (stat->steps == 0){
        assert(stat->generated == 1);
    }else if (status == PDDL_SEARCH_FOUND){
        assert(stat->steps == popped);
    }else if (status == PDDL_SEARCH_EXHAUSTED){
        assert(stat->open == 0);
        assert(stat->steps == popped + 1);
    }
    // Lazy evaluation, also with preferred operators
    pddl_bool_t lazy = (alg == PDDL_SEARCH_TRANS_LAZY
                            || alg == PDDL_SEARCH_TRANS_LAZY_PO);
    if (lazy){
        assert(stat->evaluated <= stat->generated + stat->reopen);
        assert(stat->popped_duplicates == stat->dropped_duplicates);
    }
    if (alg == PDDL_SEARCH_TRANS_LAZY_PO)
        assert(stat->pref_open <= stat->open);
    // Eager evaluation by all other algorithms
    if (!lazy && stat->steps == 0){
        assert(stat->evaluated <= 1);
    }else if (!lazy){
        assert(stat->evaluated == stat->dead_end + stat->generated
                                    + stat->reopen + stat->popped_duplicates
                                    + stat->open);
    }
}

/* Asserts the statistics STAT of preferred operators of the search ALG
 * that ended with STATUS: only the searches with preferred operators boost
 * (at least once if they found a goal in a step) and have entries in the
 * preferred open list (none if they are exhausted) */
static void checkPOStat(const pddl_search_stat_t *stat,
                        pddl_search_status_t status,
                        pddl_search_alg_t alg)
{
    if (alg == PDDL_SEARCH_LAZY_PO || alg == PDDL_SEARCH_TRANS_LAZY_PO){
        if (status == PDDL_SEARCH_FOUND && stat->steps >= 1)
            assert(stat->boosts >= 1);
        if (status == PDDL_SEARCH_EXHAUSTED)
            assert(stat->pref_open == 0);
    }else{
        assert(stat->boosts == 0);
        assert(stat->pref_open == 0);
    }
}

/* Returns true if ALG is a transition-based search */
static pddl_bool_t isTransAlg(pddl_search_alg_t alg)
{
    return alg == PDDL_SEARCH_TRANS_LAZY
            || alg == PDDL_SEARCH_TRANS_LAZY_PO
            || alg == PDDL_SEARCH_TRANS_GBFS
            || alg == PDDL_SEARCH_TRANS_ASTAR
            || alg == PDDL_SEARCH_TRANS_WEIGHTED_ASTAR;
}

/* Returns true if ALG finds optimal plans (with an admissible heuristic) */
static pddl_bool_t isOptimalAlg(pddl_search_alg_t alg)
{
    return alg == PDDL_SEARCH_ASTAR || alg == PDDL_SEARCH_TRANS_ASTAR;
}

static void _lifted_search(pddl_lifted_heur_t *heur,
                           pddl_search_alg_t search_alg,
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

    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.pddl.task = &C.pddl;
    cfg.pddl.heur = heur;
    cfg.pddl.succ_gen = app_action;
    cfg.pddl.enforce_non_decreasing_state_metric
        = enforce_non_decreasing_state_metric;
    cfg.alg = search_alg;
    // The main heuristic provides the preferred operators
    if (search_alg == PDDL_SEARCH_LAZY_PO
            || search_alg == PDDL_SEARCH_TRANS_LAZY_PO){
        cfg.pddl.pref_heur = heur;
    }
    //pddlErrLogEnable(&C.err, stdout);

    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    if (search == NULL){
        pddlErrPrint(&C.err, 1, stderr);
        assert(0 && "pddlSearchNew failed");
    }
    pddl_search_status_t st = pddlSearchInitStep(search, &C.err);
    while (st == PDDL_SEARCH_CONT)
        st = pddlSearchStep(search, &C.err);

    // The number of expanded states is printed only for the greedy
    // state-based searches.
    // Transition-based searches check the identities of their statistics
    // instead
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);
    if (st == PDDL_SEARCH_FOUND
            && (search_alg == PDDL_SEARCH_GBFS
                    || search_alg == PDDL_SEARCH_LAZY
                    || search_alg == PDDL_SEARCH_LAZY_PO)){
        printf("Expanded: %lu\n", (unsigned long)stat.expanded);
    }
    if (isTransAlg(search_alg) && st != PDDL_SEARCH_ERR)
        checkLiftedTransStat(&stat, st, search_alg);
    if (st != PDDL_SEARCH_ERR)
        checkPOStat(&stat, st, search_alg);

    switch (st){
    case PDDL_SEARCH_FOUND: {
        pddl_plan_op_names_t plan;
        pddlPlanOpNamesInit(&plan);
        extractValidPlan(search, &plan);
        char cost[64];
        if (isOptimalAlg(search_alg)){
            printf("Cost: %s\n", pddlNumFmt(&plan.cost, cost, sizeof(cost)));
            fflush(stdout);
        }
        if (compare_to_optimal_cost && C.optimal_cost >= 0){
            // Compared by value, so a float cost can match as well
            pddl_num_t opt;
            pddlNumSetInt(&opt, C.optimal_cost);
            int cmp = pddlNumCmp(&plan.cost, &opt);
            if (isOptimalAlg(search_alg))
                assert(cmp == 0);
            assert(cmp >= 0);
        }
        pddlPlanOpNamesFree(&plan);
        break;
    }
    case PDDL_SEARCH_EXHAUSTED:
        assert(C.optimal_cost < 0);
        printf("Unsolvable\n");
        break;
    case PDDL_SEARCH_ERR:
        assert(pddlErrIsSet(&C.err));
        pddlErrPrint(&C.err, 1, stderr);
        // An error is the expected outcome of a violated enforcement
        if (enforce_non_decreasing_state_metric){
            printf("Error\n");
            break;
        }
        assert(0 && "ERR status");
        break;
    case PDDL_SEARCH_CONT:
        assert(0);
        break;
    }
    fflush(stdout);
    pddlSearchDel(search);
    pddlLiftedHeurDel(heur);
}

TEST_COND(lifted_blind_search_sql, lifted_search, SQLITE)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_SQL, 1, pddl_false);
}

TEST(lifted_blind_search_dl, lifted_search)
{
    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

/*
 * Lifted blind transition-based A* finds an optimal plan (with the same
 * output as lifted_blind_search_dl), and its statistics satisfy the
 * identities of checkLiftedTransStat().
 */
TEST(lifted_blind_search_trans_astar_dl, lifted_search)
{
    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_SEARCH_TRANS_ASTAR,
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
                   PDDL_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_true);
}

TEST_COND(lifted_search_astar_hmax_sql, lifted_search_heur, SQLITE)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurHMax(&C.pddl, &C.err),
                   PDDL_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_SQL, 1, pddl_false);
}

TEST(lifted_search_astar_hmax_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHMax(&C.pddl, &C.err),
                   PDDL_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_gbfs_hadd_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_GBFS,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_gbfs_hff_add_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_GBFS,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_gbfs_hff_max_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFMax(&C.pddl, &C.err),
                   PDDL_SEARCH_GBFS,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_lazy_hadd_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_LAZY,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_lazy_hff_add_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_LAZY,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

/*
 * Lifted lazy GBFS with preferred operators of FF (based on h^add, the
 * main heuristic) finds a valid plan (not cheaper than the optimal one)
 * iff the task is solvable; it boosts the preferred open list at least
 * once if it finds a plan in a step.
 */
TEST(lifted_search_lazy_po_hff_add_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_LAZY_PO,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

/*
 * Lifted transition-based lazy GBFS with preferred operators of FF: the
 * same as lifted_search_lazy_po_hff_add_dl, and its statistics satisfy
 * the identities of checkLiftedTransStat().
 */
TEST(lifted_search_trans_lazy_po_hff_add_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_TRANS_LAZY_PO,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

/*
 * Lifted transition-based lazy GBFS with h^add finds a valid plan (not
 * cheaper than the optimal one) iff the task is solvable, and its
 * statistics satisfy the identities of checkLiftedTransStat().
 */
TEST(lifted_search_trans_lazy_hadd_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_TRANS_LAZY,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

/*
 * Lifted transition-based lazy GBFS with FF (based on h^add): the same as
 * lifted_search_trans_lazy_hadd_dl.
 */
TEST(lifted_search_trans_lazy_hff_add_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_TRANS_LAZY,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

/*
 * Lifted transition-based eager GBFS with h^add: the same as
 * lifted_search_trans_lazy_hadd_dl.
 */
TEST(lifted_search_trans_gbfs_hadd_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_TRANS_GBFS,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

/*
 * Lifted transition-based eager GBFS with FF (based on h^add): the same as
 * lifted_search_trans_lazy_hadd_dl.
 */
TEST(lifted_search_trans_gbfs_hff_add_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHFFAdd(&C.pddl, &C.err),
                   PDDL_SEARCH_TRANS_GBFS,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST_COND(lifted_blind_search_unit_cost_sql, lifted_search_unit_cost, SQLITE)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_SQL, 0, pddl_false);
}

TEST(lifted_blind_search_unit_cost_dl, lifted_search_unit_cost)
{
    _lifted_search(pddlLiftedHeurBlind(),
                   PDDL_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 0, pddl_false);
}

TEST_COND(lifted_search_astar_unit_cost_hmax_sql, lifted_search_unit_cost, SQLITE)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurHMax(&C.pddl, &C.err),
                   PDDL_SEARCH_ASTAR,
                   PDDL_LIFTED_APP_ACTION_SQL, 0, pddl_false);
}

/*
 * Lifted transition-based A* with h^max: the same as
 * lifted_blind_search_trans_astar_dl (with the same output as
 * lifted_search_astar_hmax_dl).
 */
TEST(lifted_search_trans_astar_hmax_dl, lifted_search_heur)
{
    _lifted_search(pddlLiftedHeurHMax(&C.pddl, &C.err),
                   PDDL_SEARCH_TRANS_ASTAR,
                   PDDL_LIFTED_APP_ACTION_DL, 1, pddl_false);
}

TEST(lifted_search_astar_unit_cost_hmax_dl, lifted_search_unit_cost)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
    _lifted_search(pddlLiftedHeurHMax(&C.pddl, &C.err),
                   PDDL_SEARCH_ASTAR,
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
static pddl_search_t *liftedSearchNew(pddl_lifted_heur_t *heur,
                                      pddl_search_alg_t alg,
                                      const pddl_num_t *bound)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.pddl.task = &C.pddl;
    cfg.pddl.heur = heur;
    cfg.pddl.succ_gen = PDDL_LIFTED_APP_ACTION_DL;
    cfg.alg = alg;
    if (bound != NULL)
        pddlNumSet(&cfg.plan_cost_upper_bound, bound);
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    if (search == NULL)
        pddlErrPrint(&C.err, 1, stderr);
    assert(search != NULL && "pddlSearchNew failed");
    return search;
}

/* Runs the lifted search ALG guided by HEUR in the anytime mode: after
 * every found plan, it validates the plan (which also checks that the plan
 * replaced the previous one instead of being appended to it), asserts that
 * it is strictly cheaper than the previous one, lowers the upper bound on
 * the plan cost to cost - eps, and continues the search. It asserts that
 * the search ends with PDDL_SEARCH_EXHAUSTED, stores the number of found
 * plans in *NUM_PLANS and the cost of the last plan in *LAST_COST. */
static void runLiftedAnytime(pddl_lifted_heur_t *heur,
                             pddl_search_alg_t alg,
                             int *num_plans,
                             pddl_num_t *last_cost)
{
    assertLiftedHeur(heur);
    pddl_search_t *search = liftedSearchNew(heur, alg, NULL);
    *num_plans = 0;
    pddlNumSetInf(last_cost);
    pddl_plan_op_names_t plan;
    pddlPlanOpNamesInit(&plan);
    pddl_search_status_t st = pddlSearchInitStep(search, &C.err);
    for (;;){
        while (st == PDDL_SEARCH_CONT)
            st = pddlSearchStep(search, &C.err);
        if (st != PDDL_SEARCH_FOUND)
            break;

        extractValidPlan(search, &plan);
        assert(pddlNumLT(&plan.cost, last_cost));
        pddlNumSet(last_cost, &plan.cost);
        ++*num_plans;

        pddl_num_t bound;
        int ret = pddlNumSubToErr(&bound, last_cost, &pddl_num_eps, &C.err);
        assert(ret == 0);
        pddlSearchSetPlanCostUpperBound(search, &bound);
        st = pddlSearchStep(search, &C.err);
    }
    switch (st){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_FOUND:
        assert(0);
        break;
    case PDDL_SEARCH_ERR:
        assert(pddlErrIsSet(&C.err));
        pddlErrPrint(&C.err, 1, stderr);
        assert(0 && "ERR status");
        break;
    case PDDL_SEARCH_EXHAUSTED:
        break;
    }
    pddlPlanOpNamesFree(&plan);
    pddlSearchDel(search);
    pddlLiftedHeurDel(heur);
}

/* Runs the anytime greedy lifted search ALG with FF (based on h^add) and
 * checks that it finds at least one plan and that the last plan is not
 * cheaper than the optimal one. Only tasks with a known optimal cost are
 * used. */
static void liftedAnytimeGreedy(pddl_search_alg_t alg)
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
 * never cheaper than the optimal cost, and ends with PDDL_SEARCH_EXHAUSTED.
 * Only tasks with a known optimal cost are
 * used (the same holds for all lifted_search_anytime_* tests).
 */
TEST(lifted_search_anytime_gbfs_hff_add_dl, lifted_search_heur)
{
    liftedAnytimeGreedy(PDDL_SEARCH_GBFS);
}

/*
 * Anytime lazy lifted GBFS with FF: the same as
 * lifted_search_anytime_gbfs_hff_add_dl. The goal states found in the
 * middle of an expansion must not lose the rest of the expansion.
 */
TEST(lifted_search_anytime_lazy_hff_add_dl, lifted_search_heur)
{
    liftedAnytimeGreedy(PDDL_SEARCH_LAZY);
}

/*
 * Anytime lifted transition-based lazy GBFS with FF: the same as
 * lifted_search_anytime_gbfs_hff_add_dl. The goal states, which are not
 * expanded, must not lose any plan within the bound.
 */
TEST(lifted_search_anytime_trans_lazy_hff_add_dl, lifted_search_heur)
{
    liftedAnytimeGreedy(PDDL_SEARCH_TRANS_LAZY);
}

/*
 * Anytime lifted transition-based eager GBFS with FF: the same as
 * lifted_search_anytime_trans_lazy_hff_add_dl.
 */
TEST(lifted_search_anytime_trans_gbfs_hff_add_dl, lifted_search_heur)
{
    liftedAnytimeGreedy(PDDL_SEARCH_TRANS_GBFS);
}

/* Runs the anytime lifted A* ALG with h^max, see
 * lifted_search_anytime_astar_hmax_dl */
static void liftedAnytimeAStar(pddl_search_alg_t alg)
{
    if (C.optimal_cost < 0)
        return;

    int num_plans;
    pddl_num_t cost;
    runLiftedAnytime(pddlLiftedHeurHMax(&C.pddl, &C.err),
                     alg, &num_plans, &cost);
    assert(num_plans == 1);
    pddl_num_t opt;
    pddlNumSetInt(&opt, C.optimal_cost);
    assert(pddlNumEq(&cost, &opt));
}

/*
 * Anytime lifted A* with h^max finds exactly one plan, which is optimal,
 * and then ends with PDDL_SEARCH_EXHAUSTED.
 */
TEST(lifted_search_anytime_astar_hmax_dl, lifted_search_heur)
{
    liftedAnytimeAStar(PDDL_SEARCH_ASTAR);
}

/*
 * Anytime lifted transition-based A* with h^max: the same as
 * lifted_search_anytime_astar_hmax_dl.
 */
TEST(lifted_search_anytime_trans_astar_hmax_dl, lifted_search_heur)
{
    liftedAnytimeAStar(PDDL_SEARCH_TRANS_ASTAR);
}

/* Runs lifted A* ALG with h^max and the plan cost bound BOUND until it
 * terminates and returns the final status; the cost of the found plan, if
 * any, is stored in COST. */
static pddl_search_status_t liftedAStarWithBound(pddl_search_alg_t alg,
                                                 const pddl_num_t *bound,
                                                 pddl_num_t *cost)
{
    pddl_lifted_heur_t *heur = pddlLiftedHeurHMax(&C.pddl, &C.err);
    assertLiftedHeur(heur);
    pddl_search_t *search = liftedSearchNew(heur, alg, bound);
    pddl_search_status_t st = pddlSearchInitStep(search, &C.err);
    while (st == PDDL_SEARCH_CONT)
        st = pddlSearchStep(search, &C.err);
    if (st == PDDL_SEARCH_FOUND){
        pddl_plan_op_names_t plan;
        pddlPlanOpNamesInit(&plan);
        extractValidPlan(search, &plan);
        pddlNumSet(cost, &plan.cost);
        pddlPlanOpNamesFree(&plan);
    }
    pddlSearchDel(search);
    pddlLiftedHeurDel(heur);
    return st;
}

/* Runs lifted A* ALG with h^max and bounds, see
 * lifted_search_astar_hmax_bound_dl */
static void liftedAStarBound(pddl_search_alg_t alg)
{
    if (C.optimal_cost < 0)
        return;

    pddl_num_t opt;
    pddlNumSetInt(&opt, C.optimal_cost);
    pddl_num_t cost;
    pddl_search_status_t st = liftedAStarWithBound(alg, &opt, &cost);
    assert(st == PDDL_SEARCH_FOUND);
    assert(pddlNumEq(&cost, &opt));

    pddl_num_t bound;
    pddlNumSetIntDelta(&bound, C.optimal_cost, -1);
    st = liftedAStarWithBound(alg, &bound, &cost);
    assert(st == PDDL_SEARCH_EXHAUSTED);
}

/*
 * Lifted A* with h^max and the plan cost bound set to the optimal cost
 * finds an optimal plan, and with the bound set to the optimal cost - eps
 * it ends with PDDL_SEARCH_EXHAUSTED.
 */
TEST(lifted_search_astar_hmax_bound_dl, lifted_search_heur)
{
    liftedAStarBound(PDDL_SEARCH_ASTAR);
}

/*
 * Lifted transition-based A* with h^max and bounds: the same as
 * lifted_search_astar_hmax_bound_dl.
 */
TEST(lifted_search_trans_astar_hmax_bound_dl, lifted_search_heur)
{
    liftedAStarBound(PDDL_SEARCH_TRANS_ASTAR);
}

/* Runs lifted A* ALG with h^max and two tie-breaking heuristics, see
 * lifted_search_astar_hmax_tb_dl */
static void liftedAStarTB(pddl_search_alg_t alg)
{
    pddl_lifted_heur_t *heur = pddlLiftedHeurHMax(&C.pddl, &C.err);
    assertLiftedHeur(heur);
    pddl_lifted_heur_t *tb_ff = pddlLiftedHeurHFFAdd(&C.pddl, &C.err);
    assertLiftedHeur(tb_ff);
    pddl_lifted_heur_t *tb_add = pddlLiftedHeurHAdd(&C.pddl, &C.err);
    assertLiftedHeur(tb_add);

    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.pddl.task = &C.pddl;
    cfg.pddl.heur = heur;
    cfg.pddl.tb_heurs[0] = tb_ff;
    cfg.pddl.tb_heurs[1] = tb_add;
    cfg.pddl.tb_heurs_size = 2;
    cfg.pddl.succ_gen = PDDL_LIFTED_APP_ACTION_DL;
    cfg.alg = alg;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    if (search == NULL)
        pddlErrPrint(&C.err, 1, stderr);
    assert(search != NULL && "pddlSearchNew failed");

    pddl_search_status_t st = pddlSearchInitStep(search, &C.err);
    while (st == PDDL_SEARCH_CONT)
        st = pddlSearchStep(search, &C.err);
    switch (st){
    case PDDL_SEARCH_FOUND: {
        pddl_plan_op_names_t plan;
        pddlPlanOpNamesInit(&plan);
        extractValidPlan(search, &plan);
        if (C.optimal_cost >= 0){
            // Compared by value, so a float cost can match as well
            pddl_num_t opt;
            pddlNumSetInt(&opt, C.optimal_cost);
            assert(pddlNumCmp(&plan.cost, &opt) == 0);
        }
        pddlPlanOpNamesFree(&plan);
        break;
    }
    case PDDL_SEARCH_EXHAUSTED:
        assert(C.optimal_cost < 0);
        break;
    case PDDL_SEARCH_ERR:
        pddlErrPrint(&C.err, 1, stderr);
        assert(0 && "ERR status");
        break;
    case PDDL_SEARCH_CONT:
        assert(0);
        break;
    }

    pddlSearchDel(search);
    pddlLiftedHeurDel(heur);
    pddlLiftedHeurDel(tb_ff);
    pddlLiftedHeurDel(tb_add);
}

/*
 * Lifted A* with h^max and the tie-breaking heuristics h^FF (based on
 * h^add) and h^add finds a valid plan, which is optimal if the optimal cost
 * is known, or proves the task unsolvable.
 */
TEST(lifted_search_astar_hmax_tb_dl, lifted_search_heur)
{
    liftedAStarTB(PDDL_SEARCH_ASTAR);
}

/*
 * Lifted transition-based A* with h^max and the tie-breaking heuristics
 * h^FF and h^add: the same as lifted_search_astar_hmax_tb_dl.
 */
TEST(lifted_search_trans_astar_hmax_tb_dl, lifted_search_heur)
{
    liftedAStarTB(PDDL_SEARCH_TRANS_ASTAR);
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

/** Writes the state space of SEARCH into a string; the caller frees it */
static char *dumpStateSpace(pddl_search_t *search)
{
    FILE *fout = tmpfile();
    assert(fout != NULL);
    int ret = pddlSearchWriteStateSpace(search, fout, &C.err);
    assert(ret == 0);
    long size = ftell(fout);
    assert(size >= 0);
    rewind(fout);
    char *buf = malloc(size + 1);
    size_t rsize = fread(buf, 1, size, fout);
    assert(rsize == (size_t)size);
    buf[size] = '\0';
    fclose(fout);
    return buf;
}

/** Asserts that the state space of SEARCH is written as EXPECTED */
static void assertDump(pddl_search_t *search, const char *expected)
{
    char *dump = dumpStateSpace(search);
    if (strcmp(dump, expected) != 0){
        fprintf(stderr, "Unexpected dump:\n%s\nExpected:\n%s\n",
                dump, expected);
        fflush(stderr);
    }
    assert(strcmp(dump, expected) == 0);
    free(dump);
}

/** Performs the init step (if INIT) or one step of SEARCH and asserts
 *  that it returns ST and that the statistics of preferred operators are
 *  BOOSTS and PREF_OPEN */
static void stepAssertPO(pddl_search_t *search,
                         pddl_bool_t init,
                         pddl_search_status_t st,
                         size_t boosts,
                         size_t pref_open)
{
    pddl_search_status_t ret;
    if (init){
        ret = pddlSearchInitStep(search, &C.err);
    }else{
        ret = pddlSearchStep(search, &C.err);
    }
    assert(ret == st);
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);
    assert(stat.boosts == boosts);
    assert(stat.pref_open == pref_open);
}

/** Lifted detour task with a lifted heuristic */
struct detour {
    pddl_t pddl;
    pddl_lifted_heur_t *heur;
};
typedef struct detour detour_t;

/** Loads the detour task (tests/pddl/various/pref-detour) into D and
 *  creates the search ALG on it with lifted FF (based on h^add) as the
 *  main heuristic, which also provides the preferred operators of the
 *  algorithms with preferred operators */
static pddl_search_t *detourSearchNew(detour_t *d, pddl_search_alg_t alg)
{
    pddl_files_t files;
    int ret = pddlFiles(&files, "pddl/", "various/pref-detour/p01", &C.err);
    assert(ret == 0);
    pddl_config_t pcfg = PDDL_CONFIG_INIT;
    pcfg.normalize = 1;
    ret = pddlInit(&d->pddl, files.domain_pddl, files.problem_pddl, &pcfg,
                   &C.err);
    assert(ret == 0);
    d->heur = pddlLiftedHeurHFFAdd(&d->pddl, &C.err);
    assert(d->heur != NULL);

    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.pddl.task = &d->pddl;
    cfg.alg = alg;
    cfg.pddl.heur = d->heur;
    if (alg == PDDL_SEARCH_LAZY_PO || alg == PDDL_SEARCH_TRANS_LAZY_PO)
        cfg.pddl.pref_heur = d->heur;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);
    return search;
}

/** Deletes SEARCH and frees D */
static void detourFree(detour_t *d, pddl_search_t *search)
{
    pddlSearchDel(search);
    pddlLiftedHeurDel(d->heur);
    pddlFree(&d->pddl);
}

/*
 * The lifted counterpart of search_dump_detour_lazy_po (tests/src/search.c)
 * on tests/pddl/various/pref-detour: lazy GBFS expands (at l0), then the
 * dead end (at l1), then (at l2), whose successor (at l3) is the goal;
 * with preferred operators of lifted FF (useful atoms (at l2), (at l3)),
 * (at l2) is expanded right after (at l0) and (at l1) stays open.
 */
TEST_ONCE(lifted_search_detour_lazy_po)
{
    pddlErrInit(&C.err);
    detour_t d;
    pddl_search_t *search = detourSearchNew(&d, PDDL_SEARCH_LAZY);
    stepAssertPO(search, pddl_true, PDDL_SEARCH_CONT, 0, 0);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_CONT, 0, 0);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_CONT, 0, 0);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_FOUND, 0, 0);
    assertDump(search, ";; states: 4\n"
                       "0 -1 0 closed (at l0)\n"
                       "1 0 1 closed (at l1)\n"
                       "2 0 1 closed (at l2)\n"
                       "3 2 2 open (at l3)\n");
    detourFree(&d, search);

    search = detourSearchNew(&d, PDDL_SEARCH_LAZY_PO);
    stepAssertPO(search, pddl_true, PDDL_SEARCH_CONT, 0, 0);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_CONT, 1, 1);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_FOUND, 2, 1);
    assertDump(search, ";; states: 4\n"
                       "0 -1 0 closed (at l0)\n"
                       "1 0 1 open (at l1)\n"
                       "2 0 1 closed (at l2)\n"
                       "3 2 2 open (at l3)\n");
    detourFree(&d, search);
}

/*
 * The lifted counterpart of search_dump_detour_tlazy_po
 * (tests/src/search.c): the transition-based lazy GBFS stores the dead end
 * (at l1) first; with preferred operators, the preferred transition to
 * (at l2) is popped first and (at l1) is never stored.
 */
TEST_ONCE(lifted_search_detour_tlazy_po)
{
    pddlErrInit(&C.err);
    detour_t d;
    pddl_search_t *search = detourSearchNew(&d, PDDL_SEARCH_TRANS_LAZY);
    stepAssertPO(search, pddl_true, PDDL_SEARCH_CONT, 0, 0);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_CONT, 0, 0);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_CONT, 0, 0);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_FOUND, 0, 0);
    assertDump(search, ";; states: 4\n"
                       "0 -1 0 closed (at l0)\n"
                       "1 0 1 closed (at l1)\n"
                       "2 0 1 closed (at l2)\n"
                       "3 2 2 closed (at l3)\n");
    detourFree(&d, search);

    search = detourSearchNew(&d, PDDL_SEARCH_TRANS_LAZY_PO);
    stepAssertPO(search, pddl_true, PDDL_SEARCH_CONT, 1, 1);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_CONT, 2, 1);
    stepAssertPO(search, pddl_false, PDDL_SEARCH_FOUND, 2, 0);
    assertDump(search, ";; states: 3\n"
                       "0 -1 0 closed (at l0)\n"
                       "1 0 1 closed (at l2)\n"
                       "2 1 2 closed (at l3)\n");
    detourFree(&d, search);
}
