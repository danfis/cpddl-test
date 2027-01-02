#include "test.h"
#include "context.h"
#include <assert.h>


static void _test_fdr(const pddl_fdr_config_t *cfg)
{
    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInit(&mutex, C.strips.fact.fact_size);
    pddlMutexPairsAddMGroups(&mutex, &C.mg);

    int ret = pddlFDRInitFromStrips(&C.fdr, &C.strips, &C.mg, &mutex,
                                    cfg, &C.err);
    assert(ret == 0);
    C.fdr_set = 1;
    pddlFDRPrintFD(&C.fdr, &C.mg, 0, stdout);
    pddlMutexPairsFree(&mutex);
}

TEST(fdr_largest, strips_pruned)
{
    pddl_fdr_config_t cfg = PDDL_FDR_CONFIG_INIT;
    cfg.var.alg = PDDL_FDR_VARS_ALG_LARGEST_FIRST;
    _test_fdr(&cfg);
}

TEST(fdr_essential, strips_pruned)
{
    pddl_fdr_config_t cfg = PDDL_FDR_CONFIG_INIT;
    cfg.var.alg = PDDL_FDR_VARS_ALG_ESSENTIAL_FIRST;
    _test_fdr(&cfg);
}

TEST(fdr_largest_multi, strips_pruned)
{
    pddl_fdr_config_t cfg = PDDL_FDR_CONFIG_INIT;
    cfg.var.alg = PDDL_FDR_VARS_ALG_LARGEST_FIRST_MULTI;
    _test_fdr(&cfg);
}

TEST(fdr_h2, strips_pruned)
{
    pddl_fdr_config_t cfg = PDDL_FDR_CONFIG_INIT;
    cfg.var.alg = PDDL_FDR_VARS_ALG_LARGEST_FIRST;

    pddlFDRInitFromStrips(&C.fdr, &C.strips, &C.mg, &C.mutex, &cfg, &C.err);
    C.fdr_set = 1;

    PDDL_ISET(unreach_op);
    PDDL_ISET(unreach_fact);
    assert(C.mutex_set);
    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, &C.fdr);
    pddlMutexPairsFree(&C.mutex);
    pddlMutexPairsInitStrips(&C.mutex, &mg_strips.strips);
    pddlMutexPairsAddMGroups(&C.mutex, &mg_strips.mg);
    pddlH2FwMutexFactsOps(&mg_strips.strips, &C.mutex, &unreach_fact,
                          &unreach_op, &C.err);
    pddlMGStripsFree(&mg_strips);

    pddlFDRReduce(&C.fdr, NULL, &unreach_fact, &unreach_op);
    if (pddlISetSize(&unreach_fact) > 0){
        pddl_mg_strips_t mg_strips;
        pddlMGStripsInitFDR(&mg_strips, &C.fdr);
        pddlMutexPairsFree(&C.mutex);
        pddlMutexPairsInitStrips(&C.mutex, &mg_strips.strips);
        pddlMutexPairsAddMGroups(&C.mutex, &mg_strips.mg);
        pddlH2FwMutex(&mg_strips.strips, &C.mutex, &C.err);
        pddlMGStripsFree(&mg_strips);
    }

    pddlISetFree(&unreach_fact);
    pddlISetFree(&unreach_op);
}


TEST(fdr_app_op, fdr_largest)
{
    pddlFDRAppOpInitDefault(&C.fdr_app_op, &C.fdr.var, &C.fdr.op, &C.fdr.goal);
    C.fdr_app_op_set = 1;
}

TEST(fdr, fdr_app_op)
{
}

TEST(fdr_app_op_essential, fdr_essential)
{
    pddlFDRAppOpInitDefault(&C.fdr_app_op, &C.fdr.var, &C.fdr.op, &C.fdr.goal);
    C.fdr_app_op_set = 1;
}


static void _tnf_flow_eq(const pddl_fdr_t *fdr, const pddl_fdr_t *tnf)
{
    pddl_hflow_t fdr_flow;
    pddlHFlowInit(&fdr_flow, fdr, 0);

    pddl_hflow_t tnf_flow;
    pddlHFlowInit(&tnf_flow, tnf, 0);

    int fdr_cost = pddlHFlow(&fdr_flow, fdr->init, NULL);
    int tnf_cost = pddlHFlow(&tnf_flow, tnf->init, NULL);
    assert(fdr_cost == tnf_cost);
    if (fdr_cost != tnf_cost)
        fprintf(stderr, "Flow failed. fdr: %d tnf: %d\n", fdr_cost, tnf_cost);

    pddlHFlowFree(&fdr_flow);
    pddlHFlowFree(&tnf_flow);
}

static void _tnf_flow_lt(const pddl_fdr_t *fdr, const pddl_fdr_t *tnf)
{
    pddl_hflow_t fdr_flow;
    pddlHFlowInit(&fdr_flow, fdr, 0);

    pddl_hflow_t tnf_flow;
    pddlHFlowInit(&tnf_flow, tnf, 0);

    int fdr_cost = pddlHFlow(&fdr_flow, fdr->init, NULL);
    int tnf_cost = pddlHFlow(&tnf_flow, tnf->init, NULL);
    if (fdr_cost > tnf_cost)
        fprintf(stderr, "Flow failed. fdr: %d tnf: %d\n", fdr_cost, tnf_cost);
    assert(fdr_cost <= tnf_cost);

    pddlHFlowFree(&fdr_flow);
    pddlHFlowFree(&tnf_flow);
}

static pddl_fdr_t tnf;

TEST(tnf, fdr)
{
    pddlFDRInitTransitionNormalForm(&tnf, &C.fdr, NULL, 0, &C.err);
    pddlFDRPrintFD(&tnf, &C.mg, 0, stdout);
}

TEST_TEAR_DOWN(tnf)
{
    pddlFDRFree(&tnf);
}

TEST_COND(tnf_heur, tnf, LP)
{
    _tnf_flow_eq(&C.fdr, &tnf);
}

/*
 * The transition normal form is normalized.
 */
TEST(tnf_is_normalized, tnf)
{
    assert(pddlFDRIsNormalized(&tnf));
}

TEST(mtnf, fdr)
{
    unsigned flag = PDDL_FDR_TNF_MULTIPLY_OPS;
    pddlFDRInitTransitionNormalForm(&tnf, &C.fdr, NULL, flag, &C.err);
    pddlFDRPrintFD(&tnf, &C.mg, 0, stdout);
}

TEST_TEAR_DOWN(mtnf)
{
    pddlFDRFree(&tnf);
}

TEST_COND(mtnf_heur, mtnf, LP)
{
    _tnf_flow_lt(&C.fdr, &tnf);
}

/*
 * The transition normal form with multiplied operators is normalized.
 */
TEST(mtnf_is_normalized, mtnf)
{
    assert(pddlFDRIsNormalized(&tnf));
}

static int _part_state_has_var(const pddl_fdr_part_state_t *ps, int var)
{
    for (int i = 0; i < ps->fact_size; ++i){
        if (ps->fact[i].var == var)
            return 1;
    }
    return 0;
}

static int _eff_vars_in_pre(const pddl_fdr_part_state_t *pre,
                            const pddl_fdr_part_state_t *eff)
{
    for (int i = 0; i < eff->fact_size; ++i){
        if (!_part_state_has_var(pre, eff->fact[i].var))
            return 0;
    }
    return 1;
}

/*
 * pddlFDRIsNormalized() returns true if and only if every effect variable
 * of every operator (and of every conditional effect) is set in the
 * corresponding precondition.
 */
TEST(fdr_is_normalized, fdr)
{
    int expected = 1;
    for (int oi = 0; oi < C.fdr.op.op_size && expected; ++oi){
        const pddl_fdr_op_t *op = C.fdr.op.op[oi];
        if (!_eff_vars_in_pre(&op->pre, &op->eff))
            expected = 0;
        for (int cei = 0; cei < op->cond_eff_size && expected; ++cei){
            const pddl_fdr_op_cond_eff_t *ce = op->cond_eff + cei;
            if (!_eff_vars_in_pre(&ce->pre, &ce->eff))
                expected = 0;
        }
    }
    assert(!!pddlFDRIsNormalized(&C.fdr) == expected);
}

static void _check_unsolvable(const pddl_fdr_t *fdr)
{
    assert(fdr->goal_is_unreachable);
    assert(!fdr->has_cond_eff);
    assert(!fdr->is_shallow_copy);
    assert(fdr->var.var_size == 1);
    assert(fdr->var.global_id_size == 3);
    assert(fdr->var.strips_id_size == 0);
    for (int id = 0; id < fdr->var.global_id_size; ++id){
        assert(fdr->var.global_id_to_val[id]->global_id == id);
        assert(fdr->var.global_id_to_val[id]->strips_id == -1);
        assert(fdr->var.global_id_to_val[id]->name != NULL);
    }

    // The goal does not hold in the initial state, and no operator is
    // applicable there
    assert(fdr->goal.fact_size == 1);
    assert(!pddlFDRPartStateIsConsistentWithState(&fdr->goal, fdr->init));
    assert(fdr->op.op_size == 1);
    assert(fdr->op.op[0]->id == 0);
    assert(!pddlFDROpIsApplicable(fdr->op.op[0], fdr->init));

    // It is in TNF
    assert(fdr->op.op[0]->pre.fact_size == fdr->var.var_size);
    assert(pddlFDRIsNormalized(fdr));
}

/*
 * pddlFDRMakeUnsolvable() replaces the task with an unsolvable one that can be
 * further processed (copied, translated to MG-STRIPS, made unsolvable again),
 * and it does not change the original task if it is called on a shallow copy.
 */
TEST(fdr_make_unsolvable, fdr)
{
    pddl_fdr_t fdr;
    pddlFDRInitCopy(&fdr, &C.fdr);
    pddlFDRMakeUnsolvable(&fdr);
    _check_unsolvable(&fdr);
    pddlFDRMakeUnsolvable(&fdr);
    _check_unsolvable(&fdr);

    pddl_fdr_t copy;
    pddlFDRInitCopy(&copy, &fdr);
    _check_unsolvable(&copy);
    pddlFDRFree(&copy);

    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, &fdr);
    assert(mg_strips.strips.goal_is_unreachable);
    assert(mg_strips.strips.fact.fact_size == 3);
    assert(mg_strips.strips.op.op_size == 1);
    pddlMGStripsFree(&mg_strips);
    pddlFDRFree(&fdr);

    int var_size = C.fdr.var.var_size;
    int op_size = C.fdr.op.op_size;
    pddlFDRInitShallowCopyWithDifferentInitState(&fdr, &C.fdr, C.fdr.init);
    pddlFDRMakeUnsolvable(&fdr);
    _check_unsolvable(&fdr);
    pddlFDRFree(&fdr);
    assert(C.fdr.var.var_size == var_size);
    assert(C.fdr.op.op_size == op_size);
}

static pddl_fdr_conj_exact_t fdrpc;
static int fdrpc_set = 0;
TEST(fdr_conj_exact, fdr_h2)
{
    pddl_fdr_conj_exact_config_t cfg;
    pddlFDRConjExactConfigInit(&cfg);

    int f0 = -1, f1 = -1, f2 = -1, f3 = -1;
    for (f0 = 0; f0 < C.fdr.var.global_id_size && f1 < 0; ++f0){
        PDDL_ISET(notmutex);
        pddlMutexPairsGetNotMutexWith(&C.mutex, f0, &notmutex);
        if (pddlISetSize(&notmutex) >= 2){
            f1 = pddlISetGet(&notmutex, 0);
            f2 = pddlISetGet(&notmutex, pddlISetSize(&notmutex) - 1);
            pddlISetFree(&notmutex);
            break;
        }
        pddlISetFree(&notmutex);
    }

    for (f3 = 0; f3 < C.fdr.var.global_id_size; ++f3){
        if (f3 == f0 || f3 == f1 || f3 == f2)
            continue;
        if (!pddlMutexPairsIsMutex(&C.mutex, f1, f3))
            break;
    }
    if (f3 >= C.fdr.var.global_id_size)
        f3 = -1;

    if (f1 < 0)
        return;

    PDDL_ISET(set);
    pddlISetAdd(&set, f0);
    pddlISetAdd(&set, f1);
    pddlFDRConjExactConfigAddConj(&cfg, &set);
    if (pddlMutexPairsIsMutexSet(&C.mutex, &set))
        fprintf(stderr, "mutex f0, f1: (%s) (%s)\n",
                C.fdr.var.global_id_to_val[f0]->name,
                C.fdr.var.global_id_to_val[f1]->name);

    pddlISetClear(&set);
    pddlISetAdd(&set, f0);
    pddlISetAdd(&set, f2);
    pddlFDRConjExactConfigAddConj(&cfg, &set);
    if (pddlMutexPairsIsMutexSet(&C.mutex, &set))
        fprintf(stderr, "mutex f0, f2: (%s) (%s)\n",
                C.fdr.var.global_id_to_val[f0]->name,
                C.fdr.var.global_id_to_val[f2]->name);

    pddlISetClear(&set);
    pddlISetAdd(&set, f0);
    pddlISetAdd(&set, f1);
    pddlISetAdd(&set, f2);
    if (!pddlMutexPairsIsMutexSet(&C.mutex, &set))
        pddlFDRConjExactConfigAddConj(&cfg, &set);

    if (f3 >= 0 && f3 < C.fdr.var.global_id_size){
        pddlISetClear(&set);
        pddlISetAdd(&set, f1);
        pddlISetAdd(&set, f3);
        pddlFDRConjExactConfigAddConj(&cfg, &set);
        if (pddlMutexPairsIsMutexSet(&C.mutex, &set))
            fprintf(stderr, "mutex f1, f3: (%s) (%s)\n",
                    C.fdr.var.global_id_to_val[f1]->name,
                    C.fdr.var.global_id_to_val[f3]->name);

        pddlISetClear(&set);
        pddlISetAdd(&set, f0);
        pddlISetAdd(&set, f1);
        pddlISetAdd(&set, f2);
        pddlISetAdd(&set, f3);
        if (!pddlMutexPairsIsMutexSet(&C.mutex, &set))
            pddlFDRConjExactConfigAddConj(&cfg, &set);
    }
    pddlISetFree(&set);

    cfg.mutex = &C.mutex;
    int ret = pddlFDRConjExactInit(&fdrpc, &C.fdr, &cfg, &C.err);
    assert(ret == 0);
    fdrpc_set = 1;

    //pddlFDRPrintFD(&C.fdr, NULL, 0, stdout);
    //fprintf(stdout, "=============================\n");
    pddlFDRPrintFD(&fdrpc.fdr, NULL, 0, stdout);

    pddlFDRConjExactConfigFree(&cfg);
}

TEST_TEAR_DOWN(fdr_conj_exact)
{
    if (fdrpc_set)
        pddlFDRConjExactFree(&fdrpc);
}
