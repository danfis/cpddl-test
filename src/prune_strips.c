#include "test.h"
#include "context.h"
#include "rand_task.h"
#include <assert.h>

struct names {
    char **name;
    int size;
};
typedef struct names names_t;

static int cmpNames(const void *a, const void *b)
{
    const char *n1 = *(const char **)a;
    const char *n2 = *(const char **)b;
    return strcmp(n1, n2);
}

static void namesInitFacts(names_t *n, const pddl_strips_t *strips)
{
    n->size = strips->fact.fact_size;
    n->name = PDDL_ALLOC_ARR(char *, n->size);
    for (int i = 0; i < n->size; ++i)
        n->name[i] = PDDL_STRDUP(strips->fact.fact[i]->name);
    qsort(n->name, n->size, sizeof(char *), cmpNames);
}

static void namesInitOps(names_t *n, const pddl_strips_t *strips)
{
    n->size = strips->op.op_size;
    n->name = PDDL_ALLOC_ARR(char *, n->size);
    for (int i = 0; i < n->size; ++i)
        n->name[i] = PDDL_STRDUP(strips->op.op[i]->name);
    qsort(n->name, n->size, sizeof(char *), cmpNames);
}

static void namesFree(names_t *n)
{
    for (int i = 0; i < n->size; ++i)
        PDDL_FREE(n->name[i]);
    if (n->name != NULL)
        PDDL_FREE(n->name);
}

/** Prints names from BEFORE that are missing in AFTER; both are sorted, and
 *  duplicated names are matched one-to-one. */
static void printRemoved(const char *label,
                         const names_t *before,
                         const names_t *after)
{
    if (before->size == after->size)
        return;
    printf("%s [%d]:\n", label, before->size - after->size);
    int ai = 0;
    for (int bi = 0; bi < before->size; ++bi){
        if (ai < after->size
                && strcmp(before->name[bi], after->name[ai]) == 0){
            ++ai;
        }else{
            printf("  (%s)\n", before->name[bi]);
        }
    }
}

/** Prints the summary of the current C.strips along with the sorted lists
 *  of facts and operators removed since FACTS_BEFORE/OPS_BEFORE snapshots
 *  were taken. Frees both snapshots. */
static void printSummary(const char *prefix,
                         names_t *facts_before,
                         names_t *ops_before)
{
    printf("%s facts: %d, ops: %d, goal-unreachable: %d\n",
           prefix, C.strips.fact.fact_size, C.strips.op.op_size,
           (int)C.strips.goal_is_unreachable);

    names_t facts_after, ops_after;
    namesInitFacts(&facts_after, &C.strips);
    namesInitOps(&ops_after, &C.strips);
    printRemoved("removed facts", facts_before, &facts_after);
    printRemoved("removed ops", ops_before, &ops_after);
    namesFree(&facts_after);
    namesFree(&ops_after);
    namesFree(facts_before);
    namesFree(ops_before);
    fflush(stdout);
}

static void assertSameStrips(const pddl_strips_t *a, const pddl_strips_t *b)
{
    assert(a->fact.fact_size == b->fact.fact_size);
    assert(a->op.op_size == b->op.op_size);
    assert(a->goal_is_unreachable == b->goal_is_unreachable);

    for (int i = 0; i < a->fact.fact_size; ++i)
        assert(strcmp(a->fact.fact[i]->name, b->fact.fact[i]->name) == 0);

    assert(pddlISetEq(&a->init, &b->init));
    assert(pddlISetEq(&a->goal, &b->goal));

    for (int i = 0; i < a->op.op_size; ++i){
        const pddl_strips_op_t *op1 = a->op.op[i];
        const pddl_strips_op_t *op2 = b->op.op[i];
        assert(strcmp(op1->name, op2->name) == 0);
        assert(op1->cost == op2->cost);
        assert(pddlISetEq(&op1->pre, &op2->pre));
        assert(pddlISetEq(&op1->add_eff, &op2->add_eff));
        assert(pddlISetEq(&op1->del_eff, &op2->del_eff));

        assert(op1->cond_eff_size == op2->cond_eff_size);
        for (int ci = 0; ci < op1->cond_eff_size; ++ci){
            const pddl_strips_op_cond_eff_t *ce1 = op1->cond_eff + ci;
            const pddl_strips_op_cond_eff_t *ce2 = op2->cond_eff + ci;
            assert(pddlISetEq(&ce1->pre, &ce2->pre));
            assert(pddlISetEq(&ce1->add_eff, &ce2->add_eff));
            assert(pddlISetEq(&ce1->del_eff, &ce2->del_eff));
        }
    }
}

TEST(prune_strips, lmg)
{
    pddl_ground_config_t ground_cfg = PDDL_GROUND_CONFIG_INIT;
    int ret = pddlStripsGroundDatalog(&C.strips, &C.pddl, &ground_cfg, &C.err);
    assert(ret == 0);
    C.strips_set = 1;

    if (C.strips.has_cond_eff){
        ret = pddlStripsCompileAwayCondEff(&C.strips, &C.err);
        assert(ret == 0);
    }
    assert(!C.strips.has_cond_eff);

    pddlMGroupsGround(&C.mg, &C.pddl, &C.lmg, &C.strips);
    C.mg_set = 1;
    pddlMGroupsSetExactlyOne(&C.mg, &C.strips);
    pddlMGroupsSetGoal(&C.mg, &C.strips);

    pddlMutexPairsInitStrips(&C.mutex, &C.strips);
    C.mutex_set = 1;

    if (C.strips.op.op_size == 0){
        pddlStripsMakeUnsolvable(&C.strips);
        pddlMutexPairsFree(&C.mutex);
        pddlMutexPairsInitStrips(&C.mutex, &C.strips);
        pddlMGroupsFree(&C.mg);
        pddlMGroupsInitEmpty(&C.mg);
    }

    printf("facts: %d, ops: %d, mgroups: %d\n",
           C.strips.fact.fact_size, C.strips.op.op_size, C.mg.mgroup_size);
    fflush(stdout);
}

TEST(prune_strips_irr, prune_strips)
{
    names_t facts_before, ops_before;
    namesInitFacts(&facts_before, &C.strips);
    namesInitOps(&ops_before, &C.strips);

    PDDL_ISET(irr_fact);
    PDDL_ISET(irr_op);
    int ret = pddlIrrelevanceAnalysis(&C.strips, &irr_fact, &irr_op,
                                      NULL, &C.err);
    assert(ret == 0);
    int want_facts = C.strips.fact.fact_size - pddlISetSize(&irr_fact);
    int want_ops = C.strips.op.op_size - pddlISetSize(&irr_op);
    pddlISetFree(&irr_fact);
    pddlISetFree(&irr_op);

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddIrr(&prune);
    ret = pddlPruneStripsExecute(&prune, &C.strips, NULL, NULL, NULL, &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    assert(C.strips.fact.fact_size == want_facts);
    assert(C.strips.op.op_size == want_ops);
    printSummary("irr:", &facts_before, &ops_before);
}

TEST(prune_strips_h2fw, prune_strips)
{
    names_t facts_before, ops_before;
    namesInitFacts(&facts_before, &C.strips);
    namesInitOps(&ops_before, &C.strips);

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddIrr(&prune);
    pddlPruneStripsAddH2Fw(&prune, -1);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, NULL, NULL, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);
    printSummary("h2fw:", &facts_before, &ops_before);
}

TEST(prune_strips_h2fwbw, prune_strips)
{
    names_t facts_before, ops_before;
    namesInitFacts(&facts_before, &C.strips);
    namesInitOps(&ops_before, &C.strips);

    pddlMutexPairsAddMGroups(&C.mutex, &C.mg);

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddUnreachOps(&prune);
    pddlPruneStripsAddIrrPreHm(&prune);
    pddlPruneStripsAddFAMGroupDeadEnd(&prune);
    pddlPruneStripsAddH2FwBw(&prune, PDDL_HM_MUTEX_TASK_MG_STRIPS,
                             pddl_true, pddl_false, pddl_false, -1);
    pddlPruneStripsAddIrr(&prune);
    pddlPruneStripsAddRmUselessDelEffs(&prune);
    pddlPruneStripsAddDedup(&prune);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, &C.mg, &C.mutex, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    assert(C.mutex.fact_size == C.strips.fact.fact_size);
    for (int mi = 0; mi < C.mg.mgroup_size; ++mi){
        PDDL_ISET_FOR_EACH(&C.mg.mgroup[mi].mgroup, fact_id)
            assert(fact_id >= 0 && fact_id < C.strips.fact.fact_size);
    }

    printSummary("h2fwbw:", &facts_before, &ops_before);
    printf("num mutex pairs: %lu\n",
           (unsigned long)C.mutex.num_mutex_pairs);
    fflush(stdout);
}

TEST(prune_strips_dtg, prune_strips)
{
    names_t facts_before, ops_before;
    namesInitFacts(&facts_before, &C.strips);
    namesInitOps(&ops_before, &C.strips);

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddUnreachableInDTGs(&prune);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, &C.mg, NULL, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);
    printSummary("dtg:", &facts_before, &ops_before);
}

TEST(prune_strips_misc, prune_strips)
{
    names_t facts_before, ops_before;
    namesInitFacts(&facts_before, &C.strips);
    namesInitOps(&ops_before, &C.strips);

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddRmOpsEmptyAddEff(&prune);
    pddlPruneStripsAddDedup(&prune);
    pddlPruneStripsAddSortOpsByName(&prune);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, NULL, NULL, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    for (int i = 1; i < C.strips.op.op_size; ++i){
        assert(strcmp(C.strips.op.op[i - 1]->name,
                      C.strips.op.op[i]->name) <= 0);
    }
    printSummary("misc:", &facts_before, &ops_before);
}

TEST(prune_strips_h3fw, prune_strips)
{
    names_t facts_before, ops_before;
    namesInitFacts(&facts_before, &C.strips);
    namesInitOps(&ops_before, &C.strips);

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddIrr(&prune);
    pddlPruneStripsAddH3Fw(&prune, -1, 0);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, NULL, NULL, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);
    printSummary("h3fw:", &facts_before, &ops_before);
}

TEST(prune_strips_apply_each_h2fw, prune_strips)
{
    pddl_strips_t strips2;
    pddlStripsInitCopy(&strips2, &C.strips);

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsSetAlwaysApply(&prune, pddl_false);
    pddlPruneStripsAddIrr(&prune);
    pddlPruneStripsAddH2Fw(&prune, -1);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, NULL, NULL, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    pddlPruneStripsInit(&prune);
    pddlPruneStripsSetAlwaysApply(&prune, pddl_true);
    pddlPruneStripsAddIrr(&prune);
    pddlPruneStripsAddH2Fw(&prune, -1);
    ret = pddlPruneStripsExecute(&prune, &strips2, NULL, NULL, NULL, &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    assertSameStrips(&C.strips, &strips2);
    pddlStripsFree(&strips2);
}

static void addH2FwBwPipeline(pddl_prune_strips_t *prune)
{
    pddlPruneStripsAddUnreachOps(prune);
    pddlPruneStripsAddIrrPreHm(prune);
    pddlPruneStripsAddFAMGroupDeadEnd(prune);
    pddlPruneStripsAddH2FwBw(prune, PDDL_HM_MUTEX_TASK_MG_STRIPS,
                             pddl_true, pddl_false, pddl_false, -1);
    pddlPruneStripsAddIrr(prune);
    pddlPruneStripsAddRmUselessDelEffs(prune);
    pddlPruneStripsAddDedup(prune);
}

TEST(prune_strips_apply_each_h2fwbw, prune_strips)
{
    pddl_strips_t strips2;
    pddlStripsInitCopy(&strips2, &C.strips);
    pddl_mgroups_t mg2;
    pddlMGroupsInitCopy(&mg2, &C.mg);
    pddl_mutex_pairs_t mutex2;
    pddlMutexPairsInitStrips(&mutex2, &strips2);

    pddlMutexPairsAddMGroups(&C.mutex, &C.mg);
    pddlMutexPairsAddMGroups(&mutex2, &mg2);

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsSetAlwaysApply(&prune, pddl_false);
    addH2FwBwPipeline(&prune);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, &C.mg, &C.mutex, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    pddlPruneStripsInit(&prune);
    pddlPruneStripsSetAlwaysApply(&prune, pddl_true);
    addH2FwBwPipeline(&prune);
    ret = pddlPruneStripsExecute(&prune, &strips2, &mg2, &mutex2, NULL, &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    assertSameStrips(&C.strips, &strips2);
    assert(C.mutex.fact_size == mutex2.fact_size);
    assert(C.mutex.num_mutex_pairs == mutex2.num_mutex_pairs);

    pddlMutexPairsFree(&mutex2);
    pddlMGroupsFree(&mg2);
    pddlStripsFree(&strips2);
}

static void condEffAddFact(pddl_facts_t *fs, const char *name)
{
    pddl_fact_t f;
    pddlFactInit(&f);
    f.name = (char *)name;
    pddlFactsAdd(fs, &f);
}

static void condEffAddCE(pddl_strips_op_t *op,
                         int pre_fact,
                         int add_fact)
{
    pddl_strips_op_t ce;
    pddlStripsOpInit(&ce);
    pddlISetAdd(&ce.pre, pre_fact);
    pddlISetAdd(&ce.add_eff, add_fact);
    pddlStripsOpAddCondEff(op, &ce);
    pddlStripsOpFree(&ce);
}

TEST_ONCE(prune_strips_cond_eff)
{
    pddl_err_t err;
    pddlErrInit(&err);

    // The op-id invariant of the set: at most one element per op_id
    pddl_strips_op_ce_ids_set_t set;
    pddlStripsOpCEIdsSetInit(&set);
    pddlStripsOpCEIdsSetAdd(&set, 5, 1);
    pddlStripsOpCEIdsSetAdd(&set, 5, 2);
    pddlStripsOpCEIdsSetAdd(&set, 5, 1);
    pddlStripsOpCEIdsSetAdd(&set, 7, 0);
    assert(pddlStripsOpCEIdsSetSize(&set) == 2);
    assert(pddlStripsOpCEIdsSetNumCEIds(&set) == 3);
    pddlStripsOpCEIdsSetFree(&set);

    // Synthetic task with facts f0..f4 and mutex (f1,f2)
    pddl_strips_t strips;
    pddlStripsInit(&strips);
    condEffAddFact(&strips.fact, "f0");
    condEffAddFact(&strips.fact, "f1");
    condEffAddFact(&strips.fact, "f2");
    condEffAddFact(&strips.fact, "f3");
    condEffAddFact(&strips.fact, "f4");
    pddlISetAdd(&strips.init, 0);
    pddlISetAdd(&strips.goal, 4);

    // op0: pre={f1}, add={f0,f3};
    //      ce0: pre={f2}, add={f3} -> {f1,f2} is mutex -> unreachable
    //      ce1: pre={f3}, add={f4} -> {f1,f3} is not mutex -> stays
    pddl_strips_op_t op;
    pddlStripsOpInit(&op);
    op.name = PDDL_STRDUP("op-keep-ce");
    pddlISetAdd(&op.pre, 1);
    pddlISetAdd(&op.add_eff, 0);
    pddlISetAdd(&op.add_eff, 3);
    condEffAddCE(&op, 2, 3);
    condEffAddCE(&op, 3, 4);
    pddlStripsOpsAdd(&strips.op, &op);
    pddlStripsOpFree(&op);

    // op1: pre={f1}, no unconditional effects;
    //      ce0: pre={f2}, add={f4} -> unreachable -> op1 becomes useless
    pddlStripsOpInit(&op);
    op.name = PDDL_STRDUP("op-useless");
    pddlISetAdd(&op.pre, 1);
    condEffAddCE(&op, 2, 4);
    pddlStripsOpsAdd(&strips.op, &op);
    pddlStripsOpFree(&op);

    // op2: pre={f0}, add={f1}, no conditional effects
    pddlStripsOpInit(&op);
    op.name = PDDL_STRDUP("op-no-ce");
    pddlISetAdd(&op.pre, 0);
    pddlISetAdd(&op.add_eff, 1);
    pddlStripsOpsAdd(&strips.op, &op);
    pddlStripsOpFree(&op);

    strips.has_cond_eff = pddl_true;

    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &strips);
    pddlMutexPairsAdd(&mutex, 1, 2);

    // Direct check of pddlStripsFindUnreachableCondEffs()
    pddl_strips_op_ce_ids_set_t unreach;
    pddlStripsOpCEIdsSetInit(&unreach);
    int ret = pddlStripsFindUnreachableCondEffs(&strips, &mutex,
                                                &unreach, &err);
    assert(ret == 0);
    assert(pddlStripsOpCEIdsSetSize(&unreach) == 2);
    assert(pddlStripsOpCEIdsSetNumCEIds(&unreach) == 2);
    const pddl_strips_op_ce_ids_t *e = pddlStripsOpCEIdsSetGet(&unreach, 0);
    assert(e->op_id == 0);
    assert(pddlISetSize(&e->ce_id) == 1);
    assert(pddlISetGet(&e->ce_id, 0) == 0);
    e = pddlStripsOpCEIdsSetGet(&unreach, 1);
    assert(e->op_id == 1);
    assert(pddlISetSize(&e->ce_id) == 1);
    assert(pddlISetGet(&e->ce_id, 0) == 0);
    pddlStripsOpCEIdsSetFree(&unreach);

    // The same through the pruning pipeline
    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddUnreachOps(&prune);
    ret = pddlPruneStripsExecute(&prune, &strips, NULL, &mutex, NULL, &err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    assert(strips.op.op_size == 2);
    assert(strcmp(strips.op.op[0]->name, "op-keep-ce") == 0);
    assert(strips.op.op[0]->cond_eff_size == 1);
    assert(pddlISetGet(&strips.op.op[0]->cond_eff[0].pre, 0) == 3);
    assert(strcmp(strips.op.op[1]->name, "op-no-ce") == 0);
    assert(strips.op.op[1]->cond_eff_size == 0);
    assert(strips.has_cond_eff);

    printf("ops: %d\n", strips.op.op_size);
    for (int i = 0; i < strips.op.op_size; ++i){
        printf("  (%s) cond-effs: %d\n",
               strips.op.op[i]->name, strips.op.op[i]->cond_eff_size);
    }
    fflush(stdout);

    pddlMutexPairsFree(&mutex);
    pddlStripsFree(&strips);
}

TEST(prune_strips_ce_unreach, strips_ce)
{
    // Skip tasks without conditional effects
    if (!C.strips.has_cond_eff)
        return;

    pddlMutexPairsFree(&C.mutex);
    pddlMutexPairsInitStrips(&C.mutex, &C.strips);
    C.mutex_set = 1;
    pddlMutexPairsAddMGroups(&C.mutex, &C.mg);

    int ces_before = 0;
    for (int i = 0; i < C.strips.op.op_size; ++i)
        ces_before += C.strips.op.op[i]->cond_eff_size;

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddUnreachOps(&prune);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, &C.mg, &C.mutex, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    int ces_after = 0;
    for (int i = 0; i < C.strips.op.op_size; ++i)
        ces_after += C.strips.op.op[i]->cond_eff_size;
    assert(ces_after <= ces_before);

    printf("facts: %d, ops: %d, cond-effs: %d -> %d\n",
           C.strips.fact.fact_size, C.strips.op.op_size,
           ces_before, ces_after);
    fflush(stdout);
}

TEST_COND(prune_strips_op_mutex, prune_strips, BLISS)
{
    names_t facts_before, ops_before;
    namesInitFacts(&facts_before, &C.strips);
    namesInitOps(&ops_before, &C.strips);

    pddl_prune_strips_op_mutex_config_t cfg
        = PDDL_PRUNE_STRIPS_OP_MUTEX_CONFIG_INIT;
    cfg.method = PDDL_PRUNE_STRIPS_OP_MUTEX_TS;
    cfg.ts_merge_size = 1;

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddOpMutex(&prune, &cfg);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, &C.mg, NULL, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);
    printSummary("op-mutex:", &facts_before, &ops_before);
}

TEST_COND(prune_strips_endo, prune_strips, CPOPTIMIZER)
{
    int op_size_before = C.strips.op.op_size;

    pddl_endomorphism_config_t cfg = PDDL_ENDOMORPHISM_CONFIG_INIT;
    cfg.run_in_subprocess = 1;

    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    pddlPruneStripsAddEndomorphism(&prune, PDDL_PRUNE_STRIPS_ENDO_FDR, &cfg);
    int ret = pddlPruneStripsExecute(&prune, &C.strips, &C.mg, &C.mutex, NULL,
                                     &C.err);
    assert(ret == 0);
    pddlPruneStripsFree(&prune);

    assert(C.strips.op.op_size <= op_size_before);
}

/*
 * MUTEX and FW_MUTEX of pddlPruneStripsExecute() must be different objects.
 */
TEST_PANIC_ONCE(prune_strips_fw_mutex_alias)
{
    pddl_strips_t strips;
    pddlStripsInit(&strips);
    condEffAddFact(&strips.fact, "f0");
    condEffAddFact(&strips.fact, "f1");
    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &strips);
    pddl_prune_strips_t prune;
    pddlPruneStripsInit(&prune);
    int ret = pddlPruneStripsExecute(&prune, &strips, NULL, &mutex, &mutex,
                                     &C.err);
    assert(ret == 0);
}

/** Checks that every plan of the pruned task is also a plan of the original
 *  one, and that the pruned task is solvable if the original one is. Also,
 *  checks that no reachable state of the pruned task contains a pair from
 *  fw_mutex. */
static void checkPrunedPlans(const rand_task_t *t,
                             const pddl_strips_t *strips,
                             const pddl_mutex_pairs_t *fw_mutex)
{
    assert(fw_mutex->fact_size == strips->fact.fact_size);
    if (strips->goal_is_unreachable){
        assert(!t->is_solvable);
        return;
    }

    rand_task_op_t op[RAND_TASK_MAX_OPS];
    int op_id[RAND_TASK_MAX_OPS];
    assert(strips->op.op_size <= t->op_size);
    for (int oi = 0; oi < strips->op.op_size; ++oi){
        const pddl_strips_op_t *sop = strips->op.op[oi];
        op[oi].pre = randTaskISetToMask(&sop->pre);
        op[oi].add = randTaskISetToMask(&sop->add_eff);
        op[oi].del = randTaskISetToMask(&sop->del_eff);
        op_id[oi] = atoi(sop->name);
    }
    int goal = randTaskISetToMask(&strips->goal);

    // Run both tasks at the same time. The last column is for the case where
    // the sequence of operators is not applicable in the original task.
    const int invalid = RAND_TASK_MAX_STATES;
    static pddl_bool_t visited[RAND_TASK_MAX_STATES][RAND_TASK_MAX_STATES + 1];
    static int queue[RAND_TASK_MAX_STATES * (RAND_TASK_MAX_STATES + 1)][2];
    memset(visited, 0, sizeof(visited));
    int queue_size = 0;
    queue[queue_size][0] = randTaskISetToMask(&strips->init);
    queue[queue_size++][1] = t->init;
    visited[queue[0][0]][t->init] = pddl_true;
    pddl_bool_t solvable = pddl_false;
    for (int qi = 0; qi < queue_size; ++qi){
        int s = queue[qi][0];
        int orig = queue[qi][1];
        PDDL_ISET(facts);
        randTaskMaskToISet(s, &facts);
        assert(!pddlMutexPairsIsMutexSet(fw_mutex, &facts));
        pddlISetFree(&facts);
        if ((s & goal) == goal){
            assert(orig != invalid && (orig & t->goal) == t->goal);
            solvable = pddl_true;
        }
        for (int oi = 0; oi < strips->op.op_size; ++oi){
            if (!randTaskOpIsApplicable(op + oi, s))
                continue;
            const rand_task_op_t *orig_op = t->op + op_id[oi];
            int next = randTaskOpApply(op + oi, s);
            int orig_next = invalid;
            if (orig != invalid && randTaskOpIsApplicable(orig_op, orig))
                orig_next = randTaskOpApply(orig_op, orig);
            if (!visited[next][orig_next]){
                visited[next][orig_next] = pddl_true;
                queue[queue_size][0] = next;
                queue[queue_size++][1] = orig_next;
            }
        }
    }
    assert(solvable == t->is_solvable);
}

/*
 * Removing useless delete effects after h^2 fw/bw does not introduce any new
 * plans in small random tasks, and the forward mutexes on the output are not
 * in any reachable state of the pruned task.
 */
TEST_ONCE(prune_strips_useless_del_effs_rand)
{
    static const pddl_hm_mutex_task_t tasks[] = {
        PDDL_HM_MUTEX_TASK_STRIPS, PDDL_HM_MUTEX_TASK_MG_STRIPS
    };
    pddl_rand_t rnd;
    pddlRandInit(&rnd, 7937);
    int num_alive_only = 0;
    for (int i = 0; i < 20000; ++i){
        rand_task_t t;
        randTaskInit(&t, RAND_TASK_STRIPS, &rnd);
        num_alive_only += t.has_alive_only_mgroup;
        // Variants 2 and 3 run also the forward h^2 after the backward one, so
        // its results depend on the backward direction
        for (int variant = 0; variant < 4; ++variant){
            pddl_strips_t strips;
            pddlStripsInitCopy(&strips, &t.strips);
            pddl_mgroups_t mgs;
            pddlMGroupsInitCopy(&mgs, &t.mgroup);

            pddl_prune_strips_t prune;
            pddlPruneStripsInit(&prune);
            pddlPruneStripsAddH2FwBw(&prune, tasks[variant & 1], pddl_true,
                                     pddl_false, pddl_false, -1);
            if (variant & 2)
                pddlPruneStripsAddH2Fw(&prune, -1);
            pddlPruneStripsAddRmUselessDelEffs(&prune);
            pddl_mutex_pairs_t fw_mutex;
            pddlMutexPairsInitStrips(&fw_mutex, &strips);
            int ret = pddlPruneStripsExecute(&prune, &strips, &mgs, NULL,
                                             &fw_mutex, &C.err);
            assert(ret == 0);
            pddlPruneStripsFree(&prune);

            checkPrunedPlans(&t, &strips, &fw_mutex);
            pddlMutexPairsFree(&fw_mutex);
            pddlMGroupsFree(&mgs);
            pddlStripsFree(&strips);
        }
        randTaskFree(&t);
    }
    // Make sure that the interesting cases are really tested
    assert(num_alive_only > 1000);
    pddlRandFree(&rnd);
}
