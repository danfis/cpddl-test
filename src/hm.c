#include "test.h"
#include "context.h"
#include <assert.h>

/* Shared state between the h1 root test and its children */
static pddl_mutex_pairs_t h1_mutex;
static pddl_iset_t h1_unreachable_fact;
static pddl_iset_t h1_unreachable_op;

/* Shared state between h2_fw and its children */
static pddl_mutex_pairs_t h2fw_mutex;
static pddl_iset_t h2fw_unreachable_fact;
static pddl_iset_t h2fw_unreachable_op;

/* Shared state between h2_fwbw and its children */
static pddl_mutex_pairs_t h2fwbw_mutex;
static pddl_iset_t h2fwbw_unreachable_fact;
static pddl_iset_t h2fwbw_unreachable_op;

/*
 * Assert that result A is at least as strong as result B:
 * every mutex pair in B is also in A, and every unreachable fact/op in B
 * is also unreachable in A.  NULL arguments for the mutex or unreachable
 * sets are silently skipped.
 */
static void assertStronger(const pddl_mutex_pairs_t *a_mutex,
                            const pddl_iset_t *a_fact,
                            const pddl_iset_t *a_op,
                            const pddl_mutex_pairs_t *b_mutex,
                            const pddl_iset_t *b_fact,
                            const pddl_iset_t *b_op)
{
    if (b_mutex != NULL && a_mutex != NULL){
        PDDL_MUTEX_PAIRS_FOR_EACH(b_mutex, f1, f2)
            assert(pddlMutexPairsIsMutex(a_mutex, f1, f2));
    }
    if (b_fact != NULL && a_fact != NULL)
        assert(pddlISetIsSubset(b_fact, a_fact));
    if (b_op != NULL && a_op != NULL)
        assert(pddlISetIsSubset(b_op, a_op));
}

/** Asserts that mutexes and facts unreachable in the forward direction are
 *  among all the mutexes and facts found, and that they are facts of
 *  C.strips. */
static void assertFwUnreachable(const pddl_mutex_pairs_t *fw_mutex,
                                const pddl_iset_t *fw_fact,
                                const pddl_mutex_pairs_t *mutex,
                                const pddl_iset_t *fact)
{
    assertStronger(mutex, fact, NULL, fw_mutex, fw_fact, NULL);
    PDDL_ISET_FOR_EACH(fw_fact, f){
        assert(f < C.strips.fact.fact_size);
        assert(pddlMutexPairsIsMutex(fw_mutex, f, f));
    }
}

static void printUnreachableFacts(const char *label, const pddl_iset_t *set)
{
    if (pddlISetSize(set) > 0){
        fprintf(stdout, "%s unreachable facts [%d/%d]:\n",
                label, pddlISetSize(set), C.strips.fact.fact_size);
        PDDL_ISET_FOR_EACH(set, fact)
            fprintf(stdout, "  (%s)\n", C.strips.fact.fact[fact]->name);
    }
}

static void printUnreachableOps(const char *label, const pddl_iset_t *set)
{
    if (pddlISetSize(set) > 0){
        fprintf(stdout, "%s unreachable ops [%d/%d]:\n",
                label, pddlISetSize(set), C.strips.op.op_size);
        PDDL_ISET_FOR_EACH(set, op)
            fprintf(stdout, "  (%s)\n", C.strips.op.op[op]->name);
    }
}

static void printExtraFacts(const char *label,
                            const pddl_iset_t *new_set,
                            const pddl_iset_t *ref_set)
{
    PDDL_ISET(extra);
    pddlISetMinusTo(&extra, new_set, ref_set);
    if (pddlISetSize(&extra) > 0){
        fprintf(stdout, "%s extra unreachable facts [%d]:\n",
                label, pddlISetSize(&extra));
        PDDL_ISET_FOR_EACH(&extra, fact)
            fprintf(stdout, "  (%s)\n", C.strips.fact.fact[fact]->name);
    }
    pddlISetFree(&extra);
}

static void printExtraOps(const char *label,
                          const pddl_iset_t *new_set,
                          const pddl_iset_t *ref_set)
{
    PDDL_ISET(extra);
    pddlISetMinusTo(&extra, new_set, ref_set);
    if (pddlISetSize(&extra) > 0){
        fprintf(stdout, "%s extra unreachable ops [%d]:\n",
                label, pddlISetSize(&extra));
        PDDL_ISET_FOR_EACH(&extra, op)
            fprintf(stdout, "  (%s)\n", C.strips.op.op[op]->name);
    }
    pddlISetFree(&extra);
}

static void printMutexCmp(const char *label,
                          unsigned long new_cnt,
                          unsigned long ref_cnt)
{
    if (new_cnt > ref_cnt){
        fprintf(stdout, "%s mutex pairs: %lu -> %lu\n", label, ref_cnt, new_cnt);
    }else{
        fprintf(stdout, "%s mutex pairs: %lu\n", label, new_cnt);
    }
}

/*
 * Root of the hm test tree.
 * Depends on strips, providing C.strips and C.mg.
 * Runs h^1 forward reachability and stores results for children.
 */
TEST(hm_h1, strips)
{
    pddlMutexPairsInitStrips(&h1_mutex, &C.strips);
    pddlISetInit(&h1_unreachable_fact);
    pddlISetInit(&h1_unreachable_op);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 1;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW;
    cfg.strips = &C.strips;
    cfg.mutex_pairs = &h1_mutex;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &h1_mutex;
    res.unreachable_facts = &h1_unreachable_fact;
    res.unreachable_ops = &h1_unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    printUnreachableFacts("h1", &h1_unreachable_fact);
    printUnreachableOps("h1", &h1_unreachable_op);
}

TEST_TEAR_DOWN(hm_h1)
{
    pddlMutexPairsFree(&h1_mutex);
    pddlISetFree(&h1_unreachable_fact);
    pddlISetFree(&h1_unreachable_op);
}

/*
 * h^2 forward-only reachability.
 * Verifies that h^1 results are a subset of h^2 results.
 * Results stored in file-statics for child tests.
 */
TEST(hm_h2_fw, hm_h1)
{
    pddlMutexPairsInitStrips(&h2fw_mutex, &C.strips);
    pddlISetInit(&h2fw_unreachable_fact);
    pddlISetInit(&h2fw_unreachable_op);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW;
    cfg.strips = &C.strips;
    cfg.mutex_pairs = &h2fw_mutex;
    cfg.unreachable_facts = &h2fw_unreachable_fact;
    cfg.unreachable_ops = &h2fw_unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &h2fw_mutex;
    res.unreachable_facts = &h2fw_unreachable_fact;
    res.unreachable_ops = &h2fw_unreachable_op;

    pddl_mutex_pairs_t fw_mutex;
    pddlMutexPairsInitStrips(&fw_mutex, &C.strips);
    PDDL_ISET(fw_fact);
    res.fw_unreachable_pairs = &fw_mutex;
    res.fw_unreachable_facts = &fw_fact;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    /* Without any input, everything found is unreachable in the forward
     * direction */
    assertFwUnreachable(&fw_mutex, &fw_fact,
                        &h2fw_mutex, &h2fw_unreachable_fact);
    assert(fw_mutex.num_mutex_pairs == h2fw_mutex.num_mutex_pairs);
    assert(pddlISetEq(&fw_fact, &h2fw_unreachable_fact));
    pddlMutexPairsFree(&fw_mutex);
    pddlISetFree(&fw_fact);

    /* h^2 must be at least as strong as h^1 */
    assertStronger(&h2fw_mutex, &h2fw_unreachable_fact, &h2fw_unreachable_op,
                    &h1_mutex, &h1_unreachable_fact, &h1_unreachable_op);

    if (h2fw_mutex.num_mutex_pairs > 0)
        fprintf(stdout, "h2fw mutex pairs: %lu\n",
                (unsigned long)h2fw_mutex.num_mutex_pairs);
    printUnreachableFacts("h2fw", &h2fw_unreachable_fact);
    printUnreachableOps("h2fw", &h2fw_unreachable_op);
}

TEST_TEAR_DOWN(hm_h2_fw)
{
    pddlMutexPairsFree(&h2fw_mutex);
    pddlISetFree(&h2fw_unreachable_fact);
    pddlISetFree(&h2fw_unreachable_op);
}

/*
 * h^2 forward with pre-seeded input mutex pairs and unreachable sets.
 * Verifies that pre-existing knowledge is preserved and only extended.
 * The result must include both the seeded input and the clean h2fw results.
 */
TEST(hm_h2_fw_inout, hm_h2_fw)
{
    pddl_rand_t rnd;
    pddlRandInit(&rnd, 42);

    pddl_mutex_pairs_t mutex;
    PDDL_ISET(unreachable_fact);
    PDDL_ISET(unreachable_op);
    pddlMutexPairsInitStrips(&mutex, &C.strips);

    /* Seed with random fact pairs as known mutexes */
    if (C.strips.fact.fact_size > 1){
        for (int i = 0; i < 5; ++i){
            int f1 = pddlRand(&rnd, 0, C.strips.fact.fact_size);
            int f2 = pddlRand(&rnd, 0, C.strips.fact.fact_size);
            pddlMutexPairsAdd(&mutex, f1, f2);
        }
    }
    /* Seed one random op as unreachable */
    if (C.strips.op.op_size > 0)
        pddlISetAdd(&unreachable_op, pddlRand(&rnd, 0, C.strips.op.op_size));
    pddlRandFree(&rnd);

    /* Snapshot seeded state before running h^2 */
    pddl_mutex_pairs_t seeded_mutex;
    pddlMutexPairsInitCopy(&seeded_mutex, &mutex);
    PDDL_ISET(seeded_op);
    pddlISetUnion(&seeded_op, &unreachable_op);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW;
    cfg.strips = &C.strips;
    cfg.mutex_pairs = &mutex;
    cfg.unreachable_facts = &unreachable_fact;
    cfg.unreachable_ops = &unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    /* All seeded pairs must be preserved in the result */
    assertStronger(&mutex, &unreachable_fact, &unreachable_op,
                    &seeded_mutex, NULL, &seeded_op);

    /* Result must also contain the clean h2fw results */
    assertStronger(&mutex, &unreachable_fact, &unreachable_op,
                    &h2fw_mutex, &h2fw_unreachable_fact, &h2fw_unreachable_op);

    pddlMutexPairsFree(&seeded_mutex);
    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
    pddlISetFree(&seeded_op);
}

/*
 * h^2 forward-backward with strong (full) disambiguation.
 * Must be at least as strong as forward-only h^2.
 * Results stored in file-statics for child tests.
 */
TEST(hm_h2_fwbw, hm_h2_fw)
{
    pddlMutexPairsInitStrips(&h2fwbw_mutex, &C.strips);
    pddlISetInit(&h2fwbw_unreachable_fact);
    pddlISetInit(&h2fwbw_unreachable_op);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.strips = &C.strips;
    cfg.mgroups = &C.mg;
    cfg.mutex_pairs = &h2fwbw_mutex;
    cfg.unreachable_facts = &h2fwbw_unreachable_fact;
    cfg.unreachable_ops = &h2fwbw_unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &h2fwbw_mutex;
    res.unreachable_facts = &h2fwbw_unreachable_fact;
    res.unreachable_ops = &h2fwbw_unreachable_op;

    pddl_mutex_pairs_t fw_mutex;
    pddlMutexPairsInitStrips(&fw_mutex, &C.strips);
    PDDL_ISET(fw_fact);
    res.fw_unreachable_pairs = &fw_mutex;
    res.fw_unreachable_facts = &fw_fact;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    assertFwUnreachable(&fw_mutex, &fw_fact,
                        &h2fwbw_mutex, &h2fwbw_unreachable_fact);
    pddlMutexPairsFree(&fw_mutex);
    pddlISetFree(&fw_fact);

    /* fwbw must be at least as strong as forward-only */
    assertStronger(&h2fwbw_mutex, &h2fwbw_unreachable_fact, &h2fwbw_unreachable_op,
                    &h2fw_mutex, &h2fw_unreachable_fact, &h2fw_unreachable_op);

    /* Self-mutex pairs must correspond to unreachable facts */
    PDDL_MUTEX_PAIRS_FOR_EACH(&h2fwbw_mutex, f1, f2){
        if (f1 == f2)
            assert(pddlISetIn(f1, &h2fwbw_unreachable_fact));
    }

    printMutexCmp("h2fwbw",
                  (unsigned long)h2fwbw_mutex.num_mutex_pairs,
                  (unsigned long)h2fw_mutex.num_mutex_pairs);
    printExtraFacts("h2fwbw", &h2fwbw_unreachable_fact, &h2fw_unreachable_fact);
    printExtraOps("h2fwbw", &h2fwbw_unreachable_op, &h2fw_unreachable_op);
}

TEST_TEAR_DOWN(hm_h2_fwbw)
{
    pddlMutexPairsFree(&h2fwbw_mutex);
    pddlISetFree(&h2fwbw_unreachable_fact);
    pddlISetFree(&h2fwbw_unreachable_op);
}

/*
 * h^2 fwbw with no disambiguation.
 * Must be at least as strong as forward-only h^2 and at most as strong
 * as h^2 fwbw with full (strong) disambiguation.
 */
TEST(hm_h2_fwbw_no_disamb, hm_h2_fwbw)
{
    pddl_mutex_pairs_t mutex;
    PDDL_ISET(unreachable_fact);
    PDDL_ISET(unreachable_op);
    pddlMutexPairsInitStrips(&mutex, &C.strips);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.strips = &C.strips;
    cfg.mgroups = &C.mg;
    cfg.disamb = PDDL_HM_MUTEX_DISAMB_NONE;
    cfg.mutex_pairs = &mutex;
    cfg.unreachable_facts = &unreachable_fact;
    cfg.unreachable_ops = &unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    /* no-disamb must be at least as strong as forward-only h^2 */
    assertStronger(&mutex, &unreachable_fact, &unreachable_op,
                    &h2fw_mutex, &h2fw_unreachable_fact, &h2fw_unreachable_op);

    /* Strong disambiguation must be at least as strong as no-disamb */
    assertStronger(&h2fwbw_mutex, &h2fwbw_unreachable_fact, &h2fwbw_unreachable_op,
                    &mutex, &unreachable_fact, &unreachable_op);

    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
}

/*
 * h^2 fwbw with MG_STRIPS task transformation.
 * Encodes mutex groups into the state space, making h^2 more informative.
 * Results are in terms of the original STRIPS facts and must be at least
 * as strong as plain h^2 fwbw.
 */
TEST(hm_h2_fwbw_mg_strips, hm_h2_fwbw)
{
    pddl_mutex_pairs_t mutex;
    PDDL_ISET(unreachable_fact);
    PDDL_ISET(unreachable_op);
    pddlMutexPairsInitStrips(&mutex, &C.strips);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.strips = &C.strips;
    cfg.mgroups = &C.mg;
    cfg.task = PDDL_HM_MUTEX_TASK_MG_STRIPS;
    cfg.mutex_pairs = &mutex;
    cfg.unreachable_facts = &unreachable_fact;
    cfg.unreachable_ops = &unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    pddl_mutex_pairs_t fw_mutex;
    pddlMutexPairsInitStrips(&fw_mutex, &C.strips);
    PDDL_ISET(fw_fact);
    res.fw_unreachable_pairs = &fw_mutex;
    res.fw_unreachable_facts = &fw_fact;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    assertFwUnreachable(&fw_mutex, &fw_fact, &mutex, &unreachable_fact);
    pddlMutexPairsFree(&fw_mutex);
    pddlISetFree(&fw_fact);

    /* MG_STRIPS encoding must be at least as strong as plain fwbw */
    assertStronger(&mutex, &unreachable_fact, &unreachable_op,
                    &h2fwbw_mutex, &h2fwbw_unreachable_fact, &h2fwbw_unreachable_op);

    printMutexCmp("h2fwbw mg_strips",
                  (unsigned long)mutex.num_mutex_pairs,
                  (unsigned long)h2fwbw_mutex.num_mutex_pairs);
    printExtraFacts("h2fwbw mg_strips", &unreachable_fact, &h2fwbw_unreachable_fact);
    printExtraOps("h2fwbw mg_strips", &unreachable_op, &h2fwbw_unreachable_op);

    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
}

/*
 * h^2 forward-only with mutex output disabled (res.mutex_pairs = NULL).
 * Verifies that unreachable facts/ops are still correctly computed when
 * the caller is not interested in collecting mutex pairs.
 */
TEST(hm_h2_fw_null_mutex, hm_h2_fw)
{
    PDDL_ISET(unreachable_fact);
    PDDL_ISET(unreachable_op);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW;
    cfg.strips = &C.strips;
    cfg.unreachable_facts = &unreachable_fact;
    cfg.unreachable_ops = &unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    /* mutex_pairs intentionally left NULL */
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    /* Must still detect all unreachable facts/ops found by h2fw */
    assertStronger(NULL, &unreachable_fact, &unreachable_op,
                    NULL, &h2fw_unreachable_fact, &h2fw_unreachable_op);

    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
}

/*
 * h^2 forward-only with unreachable output disabled
 * (res.unreachable_facts = NULL, res.unreachable_ops = NULL).
 * Verifies that mutex pairs are still correctly computed when the caller
 * is not interested in tracking unreachable facts/ops.
 */
TEST(hm_h2_fw_null_unreachable, hm_h2_fw)
{
    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &C.strips);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW;
    cfg.strips = &C.strips;
    cfg.mutex_pairs = &mutex;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    /* unreachable_facts and unreachable_ops intentionally left NULL */

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    /* Must still detect all mutex pairs found by h2fw */
    assertStronger(&mutex, NULL, NULL, &h2fw_mutex, NULL, NULL);

    pddlMutexPairsFree(&mutex);
}

/*
 * h^2 fwbw with all *_use_dead flags disabled.
 * Disabling use of dead facts from disambiguation weakens the analysis,
 * placing the result between h2fw (lower bound) and h2fwbw (upper bound).
 */
TEST(hm_h2_fwbw_no_dead, hm_h2_fwbw)
{
    pddl_mutex_pairs_t mutex;
    PDDL_ISET(unreachable_fact);
    PDDL_ISET(unreachable_op);
    pddlMutexPairsInitStrips(&mutex, &C.strips);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.strips = &C.strips;
    cfg.mgroups = &C.mg;
    cfg.disambiguate_op_use_dead = pddl_false;
    cfg.disambiguate_bw_init_use_dead = pddl_false;
    cfg.mutex_pairs = &mutex;
    cfg.unreachable_facts = &unreachable_fact;
    cfg.unreachable_ops = &unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    /* no_dead must be at least as strong as forward-only h^2 */
    assertStronger(&mutex, &unreachable_fact, &unreachable_op,
                    &h2fw_mutex, &h2fw_unreachable_fact, &h2fw_unreachable_op);

    /* full h2fwbw must be at least as strong as no_dead */
    assertStronger(&h2fwbw_mutex, &h2fwbw_unreachable_fact, &h2fwbw_unreachable_op,
                    &mutex, &unreachable_fact, &unreachable_op);

    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
}

/*
 * h^2 fwbw using the FDR task transformation.
 * Builds FDR variables from STRIPS + mutex groups + known mutex pairs,
 * then derives MG-STRIPS from the FDR encoding as input to h^2.
 * Results (mapped back to original fact IDs) must be at least as strong
 * as forward-only h^2.
 */
TEST(hm_h2_fwbw_task_fdr, hm_h2_fwbw)
{
    pddl_mutex_pairs_t mutex;
    PDDL_ISET(unreachable_fact);
    PDDL_ISET(unreachable_op);
    pddlMutexPairsInitStrips(&mutex, &C.strips);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.strips = &C.strips;
    cfg.mgroups = &C.mg;
    cfg.task = PDDL_HM_MUTEX_TASK_FDR;
    cfg.mutex_pairs = &mutex;  /* required for TASK_FDR */
    cfg.unreachable_facts = &unreachable_fact;
    cfg.unreachable_ops = &unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    /* FDR task must produce results at least as strong as forward-only h^2 */
    assertStronger(&mutex, &unreachable_fact, &unreachable_op,
                    &h2fw_mutex, &h2fw_unreachable_fact, &h2fw_unreachable_op);

    printMutexCmp("h2fwbw task_fdr",
                  (unsigned long)mutex.num_mutex_pairs,
                  (unsigned long)h2fw_mutex.num_mutex_pairs);
    printExtraFacts("h2fwbw task_fdr", &unreachable_fact, &h2fw_unreachable_fact);
    printExtraOps("h2fwbw task_fdr", &unreachable_op, &h2fw_unreachable_op);

    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
}

/*
 * h^2 fw/bw that ends only when neither direction finds anything new.
 * Must be at least as strong as plain h^2 fw/bw.
 */
TEST(hm_h2_fwbw_fixpoint, hm_h2_fwbw)
{
    pddl_mutex_pairs_t mutex;
    PDDL_ISET(unreachable_fact);
    PDDL_ISET(unreachable_op);
    pddlMutexPairsInitStrips(&mutex, &C.strips);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.strips = &C.strips;
    cfg.mgroups = &C.mg;
    cfg.fixpoint_both_dirs_unchanged = pddl_true;
    cfg.mutex_pairs = &mutex;
    cfg.unreachable_facts = &unreachable_fact;
    cfg.unreachable_ops = &unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);
    assertStronger(&mutex, &unreachable_fact, &unreachable_op,
                   &h2fwbw_mutex, &h2fwbw_unreachable_fact,
                   &h2fwbw_unreachable_op);

    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
}

/** Sets facts given by their global IDs. The array is terminated by -1. */
static void exPartState(pddl_fdr_part_state_t *ps,
                        const pddl_fdr_vars_t *vars,
                        const int *facts)
{
    for (int i = 0; facts[i] >= 0; ++i){
        const pddl_fdr_val_t *val = vars->global_id_to_val[facts[i]];
        pddlFDRPartStateSet(ps, val->var_id, val->val_id);
    }
}

/** Initializes a task without operators, and with var_size variables having
 *  val_size[] values. */
static void exFDRInitVars(pddl_fdr_t *fdr,
                          int var_size,
                          const int *val_size,
                          const int *init,
                          const int *goal)
{
    memset(fdr, 0, sizeof(*fdr));
    for (int var = 0; var < var_size; ++var)
        pddlFDRVarsAdd(&fdr->var, val_size[var]);
    fdr->init = PDDL_ZALLOC_ARR(int, var_size);
    for (int var = 0; var < var_size; ++var)
        fdr->init[var] = fdr->var.global_id_to_val[init[var]]->val_id;
    pddlFDRPartStateInit(&fdr->goal);
    exPartState(&fdr->goal, &fdr->var, goal);
    pddlFDROpsInit(&fdr->op);
}

/** Same as exFDRInitVars(), but all variables have three values. There can be
 *  at most three variables. */
static void exFDRInit(pddl_fdr_t *fdr,
                      int var_size,
                      const int *init,
                      const int *goal)
{
    static const int val_size[] = { 3, 3, 3 };
    assert(var_size <= 3);
    exFDRInitVars(fdr, var_size, val_size, init, goal);
}

static void exFDRAddOp(pddl_fdr_t *fdr, const int *pre, const int *eff)
{
    pddl_fdr_op_t *op = pddlFDROpNewEmpty();
    op->name = PDDL_STRDUP("op");
    op->cost = 1;
    exPartState(&op->pre, &fdr->var, pre);
    exPartState(&op->eff, &fdr->var, eff);
    pddlFDROpsAddSteal(&fdr->op, op);
}

/*
 * A mutex is found only if h^2 fw/bw ends when neither direction finds anything
 * new.
 *
 * The variables are {0, 1, 2}, {3, 4, 5}, and {6, 7, 8}, the initial state is
 * {2, 4, 6}, and the goal is {0}. The facts 4 and 7 are together only in the
 * state {2, 4, 7}. It is a dead end, because 0 can be achieved only from 3, 3
 * only from 6, and no operator adds 6.
 *
 * Since the state {2, 4, 7} is reachable, 4 and 7 are not reported as
 * unreachable in the forward direction. The facts 1 and 8 are, because no
 * operator adds them.
 */
TEST_ONCE(hm_h2_fwbw_fixpoint_ex)
{
    pddl_fdr_t fdr;
    exFDRInit(&fdr, 3, (int[]){ 2, 4, 6 }, (int[]){ 0, -1 });
    exFDRAddOp(&fdr, (int[]){ 7, -1 }, (int[]){ 5, -1 });
    exFDRAddOp(&fdr, (int[]){ -1 }, (int[]){ 7, -1 });
    exFDRAddOp(&fdr, (int[]){ 6, -1 }, (int[]){ 3, -1 });
    exFDRAddOp(&fdr, (int[]){ 3, -1 }, (int[]){ 0, -1 });

    // Facts have the same IDs as in the FDR task
    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, &fdr);

    static const pddl_bool_t flags[] = { pddl_false, pddl_true };
    for (int i = 0; i < 2; ++i){
        pddl_mutex_pairs_t mutex;
        pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
        pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);

        pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
        cfg.m = 2;
        cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
        cfg.strips = &mg_strips.strips;
        cfg.mgroups = &mg_strips.mg;
        cfg.mutex_pairs = &mutex;
        cfg.fixpoint_both_dirs_unchanged = flags[i];

        pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
        res.mutex_pairs = &mutex;
        pddl_mutex_pairs_t fw_mutex;
        pddlMutexPairsInitStrips(&fw_mutex, &mg_strips.strips);
        PDDL_ISET(fw_fact);
        res.fw_unreachable_pairs = &fw_mutex;
        res.fw_unreachable_facts = &fw_fact;

        int ret = pddlHm(&cfg, &res, &C.err);
        assert(ret == 0);
        assert(pddlMutexPairsIsMutex(&mutex, 4, 7) == flags[i]);
        assert(!pddlMutexPairsIsMutex(&fw_mutex, 4, 7));
        assert(pddlMutexPairsIsMutex(&fw_mutex, 1, 8));
        PDDL_ISET(fw_fact_expected);
        PDDL_ISET_ADD(&fw_fact_expected, 1, 8);
        assert(pddlISetEq(&fw_fact, &fw_fact_expected));
        pddlISetFree(&fw_fact_expected);

        pddlMutexPairsFree(&fw_mutex);
        pddlISetFree(&fw_fact);

        pddlMutexPairsFree(&mutex);
    }

    pddlMGStripsFree(&mg_strips);
    pddlFDRFree(&fdr);
}

/*
 * Mutexes found by h^2 fw/bw are used for e-deletes of forward operators also
 * without disambiguation.
 *
 * The variables are {0, 1, 2}, {3, 4, 5}, and {6, 7, 8}, the initial state is
 * {2, 3, 6}, and the goal is {0, 5, 8}. The backward direction finds that 3 and
 * 8 are mutex: 5 can be achieved only together with 2, but then 0 cannot be
 * achieved without 6. So, the operator {2, 6} -> {0, 8} e-deletes 3. It is the
 * only operator that adds 0, therefore 0 and 3 are mutex.
 */
TEST_ONCE(hm_h2_fwbw_no_disamb_ex)
{
    pddl_fdr_t fdr;
    exFDRInit(&fdr, 3, (int[]){ 2, 3, 6 }, (int[]){ 0, 5, 8, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, 6, -1 }, (int[]){ 0, 8, -1 });
    exFDRAddOp(&fdr, (int[]){ -1 }, (int[]){ 2, 5, -1 });

    // Facts have the same IDs as in the FDR task
    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, &fdr);
    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.disamb = PDDL_HM_MUTEX_DISAMB_NONE;
    cfg.strips = &mg_strips.strips;
    cfg.mutex_pairs = &mutex;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);
    assert(pddlMutexPairsIsMutex(&mutex, 3, 8));
    assert(pddlMutexPairsIsMutex(&mutex, 0, 3));

    pddlMutexPairsFree(&mutex);
    pddlMGStripsFree(&mg_strips);
    pddlFDRFree(&fdr);
}

/*
 * Disambiguation of operators takes into account both preconditions and add
 * effects, unless .disambiguate_op_ignore_add_eff is set.
 *
 * The variables are {0, 1, 2}, {3, 4, 5}, and {6, 7, 8}, the initial state is
 * {2, 3, 6}, and the goal is {1, 5}. The operator {0} -> {1} cannot be applied
 * in a state with 3 (mutex with 0) or 4 (mutex with 1). So, it needs 5, and
 * therefore also 7, because 5 and 6 are mutex, and 8 is unreachable. This is
 * needed for finding that 1 and 6 are mutex.
 */
TEST_ONCE(hm_h2_fwbw_disamb_fw_op_ex)
{
    pddl_fdr_t fdr;
    exFDRInit(&fdr, 3, (int[]){ 2, 3, 6 }, (int[]){ 1, 5, -1 });
    exFDRAddOp(&fdr, (int[]){ 0, -1 }, (int[]){ 1, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, 4, -1 }, (int[]){ 0, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, 5, -1 }, (int[]){ 0, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, -1 }, (int[]){ 4, 6, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, -1 }, (int[]){ 5, 7, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, -1 }, (int[]){ 3, 7, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, 3, 7, -1 }, (int[]){ 1, -1 });
    exFDRAddOp(&fdr, (int[]){ 0, 4, -1 }, (int[]){ 2, -1 });
    exFDRAddOp(&fdr, (int[]){ 1, 3, -1 }, (int[]){ 5, 7, -1 });

    // Facts have the same IDs as in the FDR task
    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, &fdr);

    static const pddl_bool_t flags[2] = { pddl_false, pddl_true };
    for (int i = 0; i < 2; ++i){
        pddl_mutex_pairs_t mutex;
        pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
        pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);
        int ret = pddlMutexPairsAdd(&mutex, 0, 3);
        assert(ret == 0);
        ret = pddlMutexPairsAdd(&mutex, 1, 4);
        assert(ret == 0);
        ret = pddlMutexPairsAdd(&mutex, 5, 6);
        assert(ret == 0);

        pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
        cfg.m = 2;
        cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
        cfg.strips = &mg_strips.strips;
        cfg.mgroups = &mg_strips.mg;
        cfg.mutex_pairs = &mutex;
        cfg.disambiguate_op_ignore_add_eff = flags[i];

        pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
        res.mutex_pairs = &mutex;

        ret = pddlHm(&cfg, &res, &C.err);
        assert(ret == 0);
        assert(pddlMutexPairsIsMutex(&mutex, 1, 6) == !flags[i]);

        pddlMutexPairsFree(&mutex);
    }

    pddlMGStripsFree(&mg_strips);
    pddlFDRFree(&fdr);
}

/** Returns true if h^2 fw/bw finds that facts f1 and f2 are mutex. The array
 *  mutex_in contains pairs of facts that are mutex on the input, and it is
 *  terminated by -1. */
static pddl_bool_t exFindsMutex(const pddl_fdr_t *fdr,
                                const int *mutex_in,
                                pddl_bool_t op_use_dead,
                                int f1,
                                int f2)
{
    // Facts have the same IDs as in the FDR task
    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, fdr);

    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);
    for (int i = 0; mutex_in[i] >= 0; i += 2){
        int ret = pddlMutexPairsAdd(&mutex, mutex_in[i], mutex_in[i + 1]);
        assert(ret == 0);
    }
    assert(!pddlMutexPairsIsMutex(&mutex, f1, f2));

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.strips = &mg_strips.strips;
    cfg.mgroups = &mg_strips.mg;
    cfg.mutex_pairs = &mutex;
    cfg.disambiguate_op_use_dead = op_use_dead;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);
    pddl_bool_t found = pddlMutexPairsIsMutex(&mutex, f1, f2);

    pddlMutexPairsFree(&mutex);
    pddlMGStripsFree(&mg_strips);
    return found;
}

/*
 * Dead facts from the disambiguation of operators are e-deleted by the backward
 * operators.
 *
 * The variables are {0, 1, 2}, {3, 4, 5, 6}, and {7, 8, 9}, the initial state
 * is {2, 3, 7}, and the goal is {1, 5}. The operator {0} -> {1} cannot be
 * applied in a state with 3 (mutex with 0) or 4 (mutex with 1). So, it needs 5
 * or 6, and 7 is dead because it is mutex with both. Since both 5 and 6 remain
 * possible, the operator does not get any new precondition. This is needed for
 * finding that 0 and 7 are mutex.
 */
TEST_ONCE(hm_h2_fwbw_fw_op_dead_bw_del_ex)
{
    pddl_fdr_t fdr;
    exFDRInitVars(&fdr, 3, (int[]){ 3, 4, 3 }, (int[]){ 2, 3, 7 },
                  (int[]){ 1, 5, -1 });
    exFDRAddOp(&fdr, (int[]){ 0, -1 }, (int[]){ 1, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, 4, -1 }, (int[]){ 0, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, 5, -1 }, (int[]){ 0, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, 6, -1 }, (int[]){ 0, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, -1 }, (int[]){ 4, 8, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, -1 }, (int[]){ 5, 8, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, -1 }, (int[]){ 6, 8, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, 3, -1 }, (int[]){ 1, -1 });
    exFDRAddOp(&fdr, (int[]){ 1, 3, -1 }, (int[]){ 5, 8, -1 });
    exFDRAddOp(&fdr, (int[]){ 1, 6, -1 }, (int[]){ 5, -1 });
    exFDRAddOp(&fdr, (int[]){ 0, 4, 8, -1 }, (int[]){ 2, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, -1 }, (int[]){ 4, 7, -1 });
    exFDRAddOp(&fdr, (int[]){ 2, -1 }, (int[]){ 9, -1 });

    const int mutex[] = { 0, 3, 1, 4, 5, 7, 6, 7, -1 };
    assert(exFindsMutex(&fdr, mutex, pddl_true, 0, 7));
    assert(!exFindsMutex(&fdr, mutex, pddl_false, 0, 7));

    pddlFDRFree(&fdr);
}

/*
 * Dead facts from the disambiguation of operators are removed from add effects
 * of the backward operators.
 *
 * The variables are {0, 1, 2}, {3, 4, 5}, and {6, 7}, the initial state is
 * {1, 4, 7}, and the goal is {3}. The operator {} -> {2, 6} cannot be applied
 * in a state with 5 (mutex with 2), so 5 is dead. Therefore, 0 is dead too,
 * because it is only in states with 5. This is needed for finding that 0 and 6
 * are mutex.
 */
TEST_ONCE(hm_h2_fwbw_fw_op_dead_bw_add_ex)
{
    pddl_fdr_t fdr;
    exFDRInitVars(&fdr, 3, (int[]){ 3, 3, 2 }, (int[]){ 1, 4, 7 },
                  (int[]){ 3, -1 });
    exFDRAddOp(&fdr, (int[]){ -1 }, (int[]){ 2, 6, -1 });
    exFDRAddOp(&fdr, (int[]){ 7, -1 }, (int[]){ 1, 6, -1 });
    exFDRAddOp(&fdr, (int[]){ 1, -1 }, (int[]){ 3, -1 });
    exFDRAddOp(&fdr, (int[]){ -1 }, (int[]){ 0, 5, -1 });

    const int mutex[] = { 2, 5, -1 };
    assert(exFindsMutex(&fdr, mutex, pddl_true, 0, 6));
    assert(!exFindsMutex(&fdr, mutex, pddl_false, 0, 6));

    pddlFDRFree(&fdr);
}

/** Checks that the results of h^2 fw/bw do not contradict the known plan.
 *  All states along the plan are alive. Therefore, they cannot contain mutex
 *  pairs or unreachable facts, and operators of the plan cannot be
 *  unreachable. */
static void h2FwBwCheckPlan(pddl_hm_mutex_task_t task,
                            const pddl_hm_mutex_config_t *cfg_in,
                            const pddl_plan_file_strips_t *plan)
{
    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &C.strips);
    PDDL_ISET(unreachable_fact);
    PDDL_ISET(unreachable_op);

    pddl_hm_mutex_config_t cfg = *cfg_in;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.strips = &C.strips;
    cfg.mgroups = &C.mg;
    cfg.task = task;
    cfg.mutex_pairs = &mutex;
    // Results must be correct also when the time limit is reached
    cfg.time_limit = 30.;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    for (int si = 0; si < plan->state_size; ++si){
        const pddl_iset_t *state = plan->state + si;
        assert(pddlISetIsDisjoint(state, &unreachable_fact));
        assert(!pddlMutexPairsIsMutexSet(&mutex, state));
    }
    PDDL_IVEC_FOR_EACH(&plan->op, op_id)
        assert(!pddlISetIn(op_id, &unreachable_op));

    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
}

static void h2FwBwPlan(pddl_hm_mutex_task_t task)
{
    // Not every task has a known plan
    if (C.plan_file_path[0] == 0x0)
        return;

    pddl_plan_file_strips_t plan;
    int ret = pddlPlanFileStripsInit(&plan, &C.strips, C.plan_file_path,
                                     &C.err);
    assert(ret == 0);
    assert(plan.state_size == pddlIVecSize(&plan.op) + 1);
    assert(pddlISetIsSubset(&C.strips.goal, plan.state + plan.state_size - 1));

    // Default configuration
    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    h2FwBwCheckPlan(task, &cfg, &plan);

    // The stronger fixpoint
    cfg.fixpoint_both_dirs_unchanged = pddl_true;
    h2FwBwCheckPlan(task, &cfg, &plan);

    // No disambiguation
    pddl_hm_mutex_config_t cfg_none = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg_none.disamb = PDDL_HM_MUTEX_DISAMB_NONE;
    h2FwBwCheckPlan(task, &cfg_none, &plan);

    // Add effects are not used in the disambiguation of operators
    pddl_hm_mutex_config_t cfg_ign = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg_ign.disambiguate_op_ignore_add_eff = pddl_true;
    h2FwBwCheckPlan(task, &cfg_ign, &plan);

    pddlPlanFileStripsFree(&plan);
}

/*
 * Results of h^2 fw/bw do not contradict the known plan.
 */
TEST(hm_h2_fwbw_plan, strips)
{
    h2FwBwPlan(PDDL_HM_MUTEX_TASK_STRIPS);
}

/*
 * Results of h^2 fw/bw on the task transformed to MG-STRIPS do not contradict
 * the known plan.
 */
TEST(hm_h2_fwbw_plan_mg_strips, strips)
{
    h2FwBwPlan(PDDL_HM_MUTEX_TASK_MG_STRIPS);
}

/*
 * Results of h^2 fw/bw on the task transformed to FDR do not contradict the
 * known plan.
 */
TEST(hm_h2_fwbw_plan_task_fdr, strips)
{
    h2FwBwPlan(PDDL_HM_MUTEX_TASK_FDR);
}

/** Limits on the size of random tasks */
#define RAND_MAX_VARS 4
#define RAND_MAX_FACTS 10
#define RAND_MAX_STATES 64

/** Returns a random number from {from, ..., to} */
static int randInt(pddl_rand_t *rnd, int from, int to)
{
    int val = pddlRand(rnd, from, to + 1);
    return PDDL_MIN(val, to);
}

/** Sets a random non-empty partial state. Each variable is set with the
 *  probability prob. */
static void randPartState(pddl_rand_t *rnd,
                          const pddl_fdr_vars_t *vars,
                          double prob,
                          pddl_fdr_part_state_t *ps)
{
    while (ps->fact_size == 0){
        for (int var = 0; var < vars->var_size; ++var){
            if (pddlRand01(rnd) < prob){
                int val = randInt(rnd, 0, vars->var[var].val_size - 1);
                pddlFDRPartStateSet(ps, var, val);
            }
        }
    }
}

static void randFDRInit(pddl_rand_t *rnd, pddl_fdr_t *fdr)
{
    // Sizes of variables, 0 means no variable
    static const int var_sizes[][RAND_MAX_VARS] = {
        { 3, 3, 0, 0 },
        { 3, 3, 3, 0 },
        { 2, 2, 2, 2 },
        { 2, 2, 3, 3 },
        { 4, 4, 2, 0 },
    };
    const int *sizes = var_sizes[randInt(rnd, 0, 4)];

    memset(fdr, 0, sizeof(*fdr));
    for (int var = 0; var < RAND_MAX_VARS && sizes[var] > 0; ++var)
        pddlFDRVarsAdd(&fdr->var, sizes[var]);
    assert(fdr->var.global_id_size <= RAND_MAX_FACTS);

    fdr->init = PDDL_ZALLOC_ARR(int, fdr->var.var_size);
    for (int var = 0; var < fdr->var.var_size; ++var)
        fdr->init[var] = randInt(rnd, 0, sizes[var] - 1);
    pddlFDRPartStateInit(&fdr->goal);
    randPartState(rnd, &fdr->var, .4, &fdr->goal);

    pddlFDROpsInit(&fdr->op);
    int op_size = randInt(rnd, 3, 9);
    for (int op_id = 0; op_id < op_size; ++op_id){
        pddl_fdr_op_t *op = pddlFDROpNewEmpty();
        op->name = PDDL_STRDUP("op");
        op->cost = 1;
        // Some of the operators have an empty precondition
        if (pddlRand01(rnd) < .9)
            randPartState(rnd, &fdr->var, .5, &op->pre);
        randPartState(rnd, &fdr->var, .5, &op->eff);
        pddlFDROpsAddSteal(&fdr->op, op);
    }
}

/** States are numbered so that they can be used as indexes of arrays */
static int stateToID(const pddl_fdr_vars_t *vars, const int *state)
{
    int id = 0;
    for (int var = vars->var_size - 1; var >= 0; --var)
        id = id * vars->var[var].val_size + state[var];
    return id;
}

static void stateFromID(const pddl_fdr_vars_t *vars, int id, int *state)
{
    for (int var = 0; var < vars->var_size; ++var){
        state[var] = id % vars->var[var].val_size;
        id /= vars->var[var].val_size;
    }
}

/** Returns ID of the state resulting from applying the operator, or -1 if the
 *  operator is not applicable. */
static int stateApplyOp(const pddl_fdr_t *fdr, int op_id, int state_id)
{
    const pddl_fdr_op_t *op = fdr->op.op[op_id];
    int state[RAND_MAX_VARS];
    stateFromID(&fdr->var, state_id, state);
    if (!pddlFDRPartStateIsConsistentWithState(&op->pre, state))
        return -1;
    pddlFDRPartStateApplyToState(&op->eff, state);
    return stateToID(&fdr->var, state);
}

/** Finds all states reachable from the initial state, and all states from
 *  which the goal is reachable. Returns the number of all states. */
static int findReachableStates(const pddl_fdr_t *fdr,
                               pddl_bool_t from_init[RAND_MAX_STATES],
                               pddl_bool_t to_goal[RAND_MAX_STATES])
{
    int state_size = 1;
    for (int var = 0; var < fdr->var.var_size; ++var)
        state_size *= fdr->var.var[var].val_size;
    assert(state_size <= RAND_MAX_STATES);

    for (int s = 0; s < state_size; ++s)
        from_init[s] = pddl_false;
    from_init[stateToID(&fdr->var, fdr->init)] = pddl_true;
    for (int s = 0; s < state_size; ++s){
        int state[RAND_MAX_VARS];
        stateFromID(&fdr->var, s, state);
        to_goal[s] = pddlFDRPartStateIsConsistentWithState(&fdr->goal, state);
    }

    pddl_bool_t changed = pddl_true;
    while (changed){
        changed = pddl_false;
        for (int s = 0; s < state_size; ++s){
            for (int op_id = 0; op_id < fdr->op.op_size; ++op_id){
                int next = stateApplyOp(fdr, op_id, s);
                if (next < 0)
                    continue;
                if (from_init[s] && !from_init[next])
                    changed = from_init[next] = pddl_true;
                if (to_goal[next] && !to_goal[s])
                    changed = to_goal[s] = pddl_true;
            }
        }
    }

    return state_size;
}

/** Finds all alive states, i.e., states that are reachable from the initial
 *  state, and the goal is reachable from them. Returns the number of all
 *  states. */
static int findAliveStates(const pddl_fdr_t *fdr,
                           pddl_bool_t alive[RAND_MAX_STATES])
{
    pddl_bool_t from_init[RAND_MAX_STATES];
    pddl_bool_t to_goal[RAND_MAX_STATES];
    int state_size = findReachableStates(fdr, from_init, to_goal);
    for (int s = 0; s < state_size; ++s)
        alive[s] = (from_init[s] && to_goal[s]);
    return state_size;
}

/** Runs h^2 fw/bw on the task, and checks that the results do not contradict
 *  the alive states. mutex_in and unreachable_fact_in are given to h^2 on the
 *  input. */
static void h2FwBwCheckAlive(const pddl_hm_mutex_config_t *cfg_in,
                             const pddl_fdr_t *fdr,
                             const pddl_mg_strips_t *mg_strips,
                             const pddl_mutex_pairs_t *mutex_in,
                             const pddl_iset_t *unreachable_fact_in,
                             const pddl_bool_t *alive,
                             int state_size)
{
    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitCopy(&mutex, mutex_in);
    PDDL_ISET(unreachable_fact);
    pddlISetUnion(&unreachable_fact, unreachable_fact_in);
    PDDL_ISET(unreachable_op);

    pddl_hm_mutex_config_t cfg = *cfg_in;
    cfg.m = 2;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW_BW;
    cfg.strips = &mg_strips->strips;
    cfg.mgroups = &mg_strips->mg;
    cfg.mutex_pairs = &mutex;
    cfg.unreachable_facts = &unreachable_fact;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    for (int s = 0; s < state_size; ++s){
        if (!alive[s])
            continue;

        int state[RAND_MAX_VARS];
        stateFromID(&fdr->var, s, state);
        PDDL_ISET(facts);
        for (int var = 0; var < fdr->var.var_size; ++var)
            pddlISetAdd(&facts, fdr->var.var[var].val[state[var]].global_id);
        assert(pddlISetIsDisjoint(&facts, &unreachable_fact));
        assert(!pddlMutexPairsIsMutexSet(&mutex, &facts));
        pddlISetFree(&facts);

        PDDL_ISET_FOR_EACH(&unreachable_op, op_id){
            int next = stateApplyOp(fdr, op_id, s);
            assert(next < 0 || !alive[next]);
        }
    }

    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
}

/** Selects a random subset of all true mutex pairs and facts that are not in
 *  any alive state. Each of them is selected with the probability prob. */
static void randMutex(pddl_rand_t *rnd,
                      double prob,
                      const pddl_fdr_t *fdr,
                      const pddl_bool_t *alive,
                      int state_size,
                      pddl_mutex_pairs_t *mutex,
                      pddl_iset_t *unreachable_fact)
{
    // Pairs of facts that are together in some alive state
    pddl_bool_t together[RAND_MAX_FACTS][RAND_MAX_FACTS] = { { pddl_false } };
    for (int s = 0; s < state_size; ++s){
        if (!alive[s])
            continue;
        int state[RAND_MAX_VARS];
        stateFromID(&fdr->var, s, state);
        for (int v1 = 0; v1 < fdr->var.var_size; ++v1){
            int f1 = fdr->var.var[v1].val[state[v1]].global_id;
            for (int v2 = 0; v2 < fdr->var.var_size; ++v2){
                int f2 = fdr->var.var[v2].val[state[v2]].global_id;
                together[f1][f2] = pddl_true;
            }
        }
    }

    int fact_size = fdr->var.global_id_size;
    for (int f1 = 0; f1 < fact_size; ++f1){
        if (!together[f1][f1] && pddlRand01(rnd) < prob)
            pddlISetAdd(unreachable_fact, f1);
        for (int f2 = f1 + 1; f2 < fact_size; ++f2){
            if (!together[f1][f2] && pddlRand01(rnd) < prob){
                int ret = pddlMutexPairsAdd(mutex, f1, f2);
                assert(ret == 0);
            }
        }
    }
}

/** Tests one random task */
static void h2FwBwRandTask(pddl_rand_t *rnd)
{
    pddl_fdr_t fdr;
    randFDRInit(rnd, &fdr);
    pddl_bool_t alive[RAND_MAX_STATES];
    int state_size = findAliveStates(&fdr, alive);
    if (!alive[stateToID(&fdr.var, fdr.init)]){
        // Unsolvable tasks do not have any alive states, so there is nothing
        // to check
        pddlFDRFree(&fdr);
        return;
    }

    // Facts and operators have the same IDs as in the FDR task
    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, &fdr);
    assert(mg_strips.strips.fact.fact_size == fdr.var.global_id_size);
    assert(mg_strips.strips.op.op_size == fdr.op.op_size);

    // Without mutex pairs on the input, disambiguation has almost no effect
    static const double probs[] = { 0., .5, 1. };
    double prob = probs[randInt(rnd, 0, 2)];
    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);
    PDDL_ISET(unreachable_fact);
    randMutex(rnd, prob, &fdr, alive, state_size, &mutex, &unreachable_fact);

    // Default configuration
    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    h2FwBwCheckAlive(&cfg, &fdr, &mg_strips, &mutex, &unreachable_fact,
                     alive, state_size);

    // The stronger fixpoint
    cfg.fixpoint_both_dirs_unchanged = pddl_true;
    h2FwBwCheckAlive(&cfg, &fdr, &mg_strips, &mutex, &unreachable_fact,
                     alive, state_size);

    // No disambiguation
    pddl_hm_mutex_config_t cfg_none = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg_none.disamb = PDDL_HM_MUTEX_DISAMB_NONE;
    h2FwBwCheckAlive(&cfg_none, &fdr, &mg_strips, &mutex, &unreachable_fact,
                     alive, state_size);

    // Add effects are not used in the disambiguation of operators
    pddl_hm_mutex_config_t cfg_ign = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg_ign.disambiguate_op_ignore_add_eff = pddl_true;
    h2FwBwCheckAlive(&cfg_ign, &fdr, &mg_strips, &mutex, &unreachable_fact,
                     alive, state_size);

    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlMGStripsFree(&mg_strips);
    pddlFDRFree(&fdr);
}

/*
 * Results of h^2 fw/bw do not contradict any alive state of small random tasks:
 * Alive states do not contain mutex pairs or unreachable facts, and unreachable
 * operators do not lead from an alive state to an alive state.
 */
TEST_ONCE(hm_h2_fwbw_rand)
{
    pddl_rand_t rnd;
    pddlRandInit(&rnd, 7919);
    for (int i = 0; i < 10000; ++i)
        h2FwBwRandTask(&rnd);
    pddlRandFree(&rnd);
}

/** Runs h^2 with only the mutex groups on the input, and stores what was found
 *  unreachable in the forward direction to fw_mutex and fw_fact. */
static void h2FwUnreachable(const pddl_mg_strips_t *mg_strips,
                            pddl_hm_mutex_dir_t dir,
                            pddl_hm_mutex_disamb_t disamb,
                            pddl_mutex_pairs_t *fw_mutex,
                            pddl_iset_t *fw_fact)
{
    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &mg_strips->strips);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips->mg);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 2;
    cfg.dir = dir;
    cfg.disamb = disamb;
    cfg.strips = &mg_strips->strips;
    cfg.mgroups = &mg_strips->mg;
    cfg.mutex_pairs = &mutex;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.fw_unreachable_pairs = fw_mutex;
    res.fw_unreachable_facts = fw_fact;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);
    pddlMutexPairsFree(&mutex);
}

/** Tests forward unreachability on one random task. Returns the number of
 *  mutex pairs found by the forward h^2. */
static size_t h2FwUnreachableRandTask(pddl_rand_t *rnd)
{
    pddl_fdr_t fdr;
    randFDRInit(rnd, &fdr);
    pddl_bool_t from_init[RAND_MAX_STATES];
    pddl_bool_t to_goal[RAND_MAX_STATES];
    int state_size = findReachableStates(&fdr, from_init, to_goal);

    // Facts have the same IDs as in the FDR task
    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, &fdr);

    static const struct {
        pddl_hm_mutex_dir_t dir;
        pddl_hm_mutex_disamb_t disamb;
    } variants[] = {
        { PDDL_HM_MUTEX_DIR_FW, PDDL_HM_MUTEX_DISAMB_NONE },
        { PDDL_HM_MUTEX_DIR_FW_BW, PDDL_HM_MUTEX_DISAMB_NONE },
        { PDDL_HM_MUTEX_DIR_FW_BW, PDDL_HM_MUTEX_DISAMB_STRONG },
    };
    pddl_mutex_pairs_t mutex[3];
    pddl_iset_t fact[3];
    for (int i = 0; i < 3; ++i){
        pddlMutexPairsInitStrips(&mutex[i], &mg_strips.strips);
        pddlISetInit(&fact[i]);
        h2FwUnreachable(&mg_strips, variants[i].dir, variants[i].disamb,
                        &mutex[i], &fact[i]);

        for (int s = 0; s < state_size; ++s){
            if (!from_init[s])
                continue;
            int state[RAND_MAX_VARS];
            stateFromID(&fdr.var, s, state);
            PDDL_ISET(facts);
            for (int var = 0; var < fdr.var.var_size; ++var){
                const pddl_fdr_var_t *v = fdr.var.var + var;
                pddlISetAdd(&facts, v->val[state[var]].global_id);
            }
            assert(pddlISetIsDisjoint(&facts, &fact[i]));
            assert(!pddlMutexPairsIsMutexSet(&mutex[i], &facts));
            pddlISetFree(&facts);
        }

        // The first run of fw/bw must find at least what the forward h^2 does
        assertStronger(&mutex[i], &fact[i], NULL, &mutex[0], &fact[0], NULL);
    }

    size_t num_mutex_pairs = mutex[0].num_mutex_pairs;
    for (int i = 0; i < 3; ++i){
        pddlMutexPairsFree(&mutex[i]);
        pddlISetFree(&fact[i]);
    }
    pddlMGStripsFree(&mg_strips);
    pddlFDRFree(&fdr);
    return num_mutex_pairs;
}

/*
 * Mutex pairs and facts reported as unreachable in the forward direction are
 * not in any state reachable from the initial state of small random tasks,
 * including dead-end states and unsolvable tasks.
 */
TEST_ONCE(hm_h2_fw_unreachable_rand)
{
    pddl_rand_t rnd;
    pddlRandInit(&rnd, 7927);
    size_t num_mutex_pairs = 0;
    for (int i = 0; i < 10000; ++i)
        num_mutex_pairs += h2FwUnreachableRandTask(&rnd);
    assert(num_mutex_pairs > 0);
    pddlRandFree(&rnd);
}

/*
 * h^3 forward reachability.
 * Must be at least as strong as h^2 forward results.
 */
TEST(hm_h3, hm_h2_fw)
{
    pddl_mutex_pairs_t mutex;
    PDDL_ISET(unreachable_fact);
    PDDL_ISET(unreachable_op);
    pddlMutexPairsInitStrips(&mutex, &C.strips);

    pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
    cfg.m = 3;
    cfg.dir = PDDL_HM_MUTEX_DIR_FW;
    cfg.strips = &C.strips;
    cfg.mutex_pairs = &mutex;
    cfg.unreachable_facts = &unreachable_fact;
    cfg.unreachable_ops = &unreachable_op;

    pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
    res.mutex_pairs = &mutex;
    res.unreachable_facts = &unreachable_fact;
    res.unreachable_ops = &unreachable_op;

    int ret = pddlHm(&cfg, &res, &C.err);
    assert(ret == 0);

    /* h^3 must be at least as strong as h^2 forward */
    assertStronger(&mutex, &unreachable_fact, &unreachable_op,
                    &h2fw_mutex, &h2fw_unreachable_fact, &h2fw_unreachable_op);

    printMutexCmp("h3",
                  (unsigned long)mutex.num_mutex_pairs,
                  (unsigned long)h2fw_mutex.num_mutex_pairs);
    printExtraFacts("h3", &unreachable_fact, &h2fw_unreachable_fact);
    printExtraOps("h3", &unreachable_op, &h2fw_unreachable_op);

    pddlMutexPairsFree(&mutex);
    pddlISetFree(&unreachable_fact);
    pddlISetFree(&unreachable_op);
}

/*
 * When the time limit is reached, h^2 (forward, and forward/backward) and h^3
 * return success with .timed_out set to true, and they do not report anything
 * new.
 */
TEST_ONCE(hm_timeout)
{
    pddl_strips_t strips;
    pddlStripsInit(&strips);
    for (int i = 0; i < 3; ++i){
        pddl_fact_t fact;
        pddlFactInit(&fact);
        fact.name = (char *[]){ "f0", "f1", "f2" }[i];
        int id = pddlFactsAdd(&strips.fact, &fact);
        assert(id == i);
    }
    pddlISetAdd(&strips.init, 0);
    pddlISetAdd(&strips.goal, 1);

    // h^2 checks the time limit on every 1000th operator
    for (int i = 0; i < 1000; ++i){
        pddl_strips_op_t op;
        pddlStripsOpInit(&op);
        op.name = PDDL_STRDUP("op");
        pddlISetAdd(&op.pre, 0);
        pddlISetAdd(&op.add_eff, 1);
        pddlISetAdd(&op.del_eff, 0);
        pddlStripsOpsAdd(&strips.op, &op);
        pddlStripsOpFree(&op);
    }

    static const struct {
        int m;
        pddl_hm_mutex_dir_t dir;
    } variants[] = {
        { 2, PDDL_HM_MUTEX_DIR_FW },
        { 2, PDDL_HM_MUTEX_DIR_FW_BW },
        { 3, PDDL_HM_MUTEX_DIR_FW },
    };
    for (int i = 0; i < 3; ++i){
        pddl_mutex_pairs_t mutex;
        pddlMutexPairsInitStrips(&mutex, &strips);
        PDDL_ISET(unreachable_fact);
        PDDL_ISET(unreachable_op);
        pddl_mutex_pairs_t fw_mutex;
        pddlMutexPairsInitStrips(&fw_mutex, &strips);
        PDDL_ISET(fw_fact);

        pddl_hm_mutex_config_t cfg = PDDL_HM_MUTEX_CONFIG_INIT;
        cfg.m = variants[i].m;
        cfg.dir = variants[i].dir;
        cfg.disamb = PDDL_HM_MUTEX_DISAMB_NONE;
        cfg.strips = &strips;
        cfg.mutex_pairs = &mutex;
        cfg.time_limit = 1E-9;

        pddl_hm_mutex_result_t res = PDDL_HM_MUTEX_RESULT_INIT;
        res.mutex_pairs = &mutex;
        res.unreachable_facts = &unreachable_fact;
        res.unreachable_ops = &unreachable_op;
        res.fw_unreachable_pairs = &fw_mutex;
        res.fw_unreachable_facts = &fw_fact;

        int ret = pddlHm(&cfg, &res, &C.err);
        assert(ret == 0);
        assert(res.timed_out);
        assert(!res.found_new);
        assert(mutex.num_mutex_pairs == 0);
        assert(pddlISetSize(&unreachable_fact) == 0);
        assert(pddlISetSize(&unreachable_op) == 0);
        assert(fw_mutex.num_mutex_pairs == 0);
        assert(pddlISetSize(&fw_fact) == 0);

        // Without the time limit, the fact 2 is found unreachable
        cfg.time_limit = -1.;
        ret = pddlHm(&cfg, &res, &C.err);
        assert(ret == 0);
        assert(!res.timed_out);
        // h^3 does not set .found_new
        assert(res.found_new || cfg.m == 3);
        assert(pddlISetIn(2, &unreachable_fact));
        // h^3 does not set .fw_unreachable_*
        assert(pddlISetIn(2, &fw_fact) || cfg.m == 3);
        assert(pddlMutexPairsIsMutex(&fw_mutex, 2, 2) || cfg.m == 3);

        pddlMutexPairsFree(&fw_mutex);
        pddlISetFree(&fw_fact);
        pddlMutexPairsFree(&mutex);
        pddlISetFree(&unreachable_fact);
        pddlISetFree(&unreachable_op);
    }
    pddlStripsFree(&strips);
}
