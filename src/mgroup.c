#include "test.h"
#include "context.h"
#include <assert.h>

static int mgIsSubset(const pddl_mgroups_t *mgs,
                      const pddl_mgroup_t *m)
{
    for (int i = 0; i < mgs->mgroup_size; ++i){
        if (pddlISetIsSubset(&m->mgroup, &mgs->mgroup[i].mgroup))
            return 1;
    }
    return 0;
}

static int mgsCovered(const pddl_mgroups_t *mgs,
                      const pddl_mgroups_t *c)
{
    for (int i = 0; i < c->mgroup_size; ++i){
        if (!mgIsSubset(mgs, &c->mgroup[i]))
            return 0;
    }
    return 1;
}

static int mgsCovered2(const pddl_mgroups_t *mgs,
                       const pddl_mgroups_t *c)
{
    for (int i = 0; i < c->mgroup_size; ++i){
        if (pddlISetSize(&c->mgroup[i].mgroup) <= 1)
            continue;
        if (!mgIsSubset(mgs, &c->mgroup[i]))
            return 0;
    }
    return 1;
}

static int mgIsIn(const pddl_mgroups_t *mgs, const pddl_mgroup_t *m)
{
    for (int i = 0; i < mgs->mgroup_size; ++i){
        if (pddlISetEq(&m->mgroup, &mgs->mgroup[i].mgroup))
            return 1;
    }
    return 0;
}

static int mgsContained(const pddl_mgroups_t *mgs, const pddl_mgroups_t *c)
{
    for (int i = 0; i < c->mgroup_size; ++i){
        if (!mgIsIn(mgs, &c->mgroup[i]))
            return 0;
    }
    return 1;
}


static pddl_mgroups_t mg_fd;
static pddl_mgroups_t mg_max;
static pddl_mgroups_t mg_exactly_one_max;
static pddl_mgroups_t mg_exactly_one_min;
static pddl_mgroups_t mg_all;
static pddl_mgroups_t mg_h2;

TEST(b_mgroup, strips_pruned)
{
    pddlMutexPairsFree(&C.mutex);
    pddlMutexPairsInitStrips(&C.mutex, &C.strips);
    int ret = pddlH2FwMutex(&C.strips, &C.mutex, &C.err);
    assert(ret == 0);

    pddlMGroupsGround(&mg_fd, &C.pddl, &C.lmg_fd, &C.strips);
}

TEST_TEAR_DOWN(b_mgroup)
{
    pddlMGroupsFree(&mg_fd);
}

TEST_COND(famgroup_maximal, b_mgroup, LP)
{
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = 1;

    pddlMGroupsInitEmpty(&mg_max);
    int ret = pddlFAMGroupsInfer(&mg_max, &C.strips, &cfg, NULL);
    assert(ret == 0);
    pddlMGroupsSetExactlyOne(&mg_max, &C.strips);
    pddlMGroupsSetGoal(&mg_max, &C.strips);
    pddlMGroupsSortUniq(&mg_max);

    PDDL_ISET(facts);
    for (int mi = 0; mi < mg_max.mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg_max.mgroup + mi;
        assert(pddlStripsIsFAMGroup(&C.strips, &m->mgroup));
        pddlISetUnion(&facts, &m->mgroup);
    }

    int cover_num = pddlMGroupsCoverNumber(&mg_max, C.strips.fact.fact_size);
    assert(cover_num >= 0);
    assert(cover_num - (C.strips.fact.fact_size - pddlISetSize(&facts)) >= 0);
    assert(cover_num <= C.strips.fact.fact_size);
    assert(cover_num - (C.strips.fact.fact_size - pddlISetSize(&facts))
                    <= mg_max.mgroup_size);

    fprintf(stdout, "Maximal %d:\n", mg_max.mgroup_size);
    pddlMGroupsPrint(&C.pddl, &C.strips, &mg_max, stdout);
    fprintf(stdout, "\n");
    fprintf(stdout, "Mutex Group Cover Number: %d\n", cover_num);
    fflush(stdout);
    pddlISetFree(&facts);

    assert(mgsCovered(&mg_max, &C.mg));
    assert(mgsCovered(&mg_max, &mg_fd));
}

TEST_TEAR_DOWN(famgroup_maximal)
{
    pddlMGroupsFree(&mg_max);
}

TEST_COND(famgroup_maximal_goal, famgroup_maximal, LP)
{
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = 1;
    cfg.goal = 1;

    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    int ret = pddlFAMGroupsInfer(&mg, &C.strips, &cfg, NULL);
    assert(ret == 0);
    pddlMGroupsSetExactlyOne(&mg, &C.strips);
    pddlMGroupsSetGoal(&mg, &C.strips);
    pddlMGroupsSortUniq(&mg);

    for (int mi = 0; mi < mg.mgroup_size; ++mi){
        assert(mgIsIn(&mg_max, mg.mgroup + mi));
    }
    pddlMGroupsFree(&mg);
}


TEST_COND(famgroup_all, famgroup_maximal, LP)
{
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = 0;

    pddlMGroupsInitEmpty(&mg_all);
    int ret = pddlFAMGroupsInfer(&mg_all, &C.strips, &cfg, NULL);
    assert(ret == 0);
    pddlMGroupsSetExactlyOne(&mg_all, &C.strips);
    pddlMGroupsSetGoal(&mg_all, &C.strips);
    pddlMGroupsSortUniq(&mg_all);

    PDDL_ISET(facts);
    for (int mi = 0; mi < mg_all.mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg_all.mgroup + mi;
        assert(pddlStripsIsFAMGroup(&C.strips, &m->mgroup));
        pddlISetUnion(&facts, &m->mgroup);
    }

    int cover_num = pddlMGroupsCoverNumber(&mg_all, C.strips.fact.fact_size);
    assert(cover_num >= 0);
    assert(cover_num - (C.strips.fact.fact_size - pddlISetSize(&facts)) >= 0);
    assert(cover_num <= C.strips.fact.fact_size);
    assert(cover_num - (C.strips.fact.fact_size - pddlISetSize(&facts))
                    <= mg_all.mgroup_size);

    fprintf(stdout, "Non-Maximal %d:\n", mg_all.mgroup_size);
    pddlMGroupsPrint(&C.pddl, &C.strips, &mg_all, stdout);
    fprintf(stdout, "\n");
    fprintf(stdout, "Mutex Group Cover Number: %d\n", cover_num);
    fflush(stdout);
    pddlISetFree(&facts);

    assert(mgsContained(&mg_all, &mg_max));
    assert(mgsCovered(&mg_max, &mg_all));
    assert(mgsContained(&mg_all, &C.mg));
    assert(mgsContained(&mg_all, &mg_fd));
}

TEST_TEAR_DOWN(famgroup_all)
{
    pddlMGroupsFree(&mg_all);
}

TEST_COND(famgroup_maximal_sym, famgroup_maximal, LP BLISS)
{
    pddl_strips_sym_t sym;
    int ret = pddlStripsSymInitPDG(&sym, &C.strips, &C.err);
    assert(ret == 0);

    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = 1;
    cfg.sym = &sym;

    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    ret = pddlFAMGroupsInfer(&mg, &C.strips, &cfg, &C.err);
    assert(ret == 0);
    pddlMGroupsSetExactlyOne(&mg, &C.strips);
    pddlMGroupsSetGoal(&mg, &C.strips);
    pddlMGroupsSortUniq(&mg);
    pddlMGroupsPrint(&C.pddl, &C.strips, &mg, stdout);
    fflush(stdout);
    assert(mgsContained(&mg, &mg_max));
    assert(mgsContained(&mg_max, &mg));
    pddlMGroupsFree(&mg);
    pddlStripsSymFree(&sym);
}


TEST_COND(famgroup_all_sym, famgroup_all, LP BLISS)
{
    pddl_strips_sym_t sym;
    int ret = pddlStripsSymInitPDG(&sym, &C.strips, &C.err);
    assert(ret == 0);

    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = 0;
    cfg.sym = &sym;

    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    ret = pddlFAMGroupsInfer(&mg, &C.strips, &cfg, &C.err);
    assert(ret == 0);
    pddlMGroupsSetExactlyOne(&mg, &C.strips);
    pddlMGroupsSetGoal(&mg, &C.strips);
    pddlMGroupsSortUniq(&mg);
    pddlMGroupsPrint(&C.pddl, &C.strips, &mg, stdout);
    fflush(stdout);
    assert(mgsContained(&mg, &mg_all));
    assert(mgsContained(&mg_all, &mg));
    pddlMGroupsFree(&mg);
    pddlStripsSymFree(&sym);
}


/**
 * Infers exactly-one fam-groups of STRIPS, adds them to MG, and asserts that
 * all added fam-groups are correct, and that the mutex groups that were in
 * MG before are not changed.
 */
static void inferExactlyOne(pddl_mgroups_t *mg,
                            const pddl_strips_t *strips,
                            pddl_famgroup_config_t cfg)
{
    pddl_mgroups_t orig;
    pddlMGroupsInitCopy(&orig, mg);

    cfg.exactly_one = pddl_true;
    int ret = pddlFAMGroupsInfer(mg, strips, &cfg, &C.err);
    assert(ret == 0);

    assert(mg->mgroup_size >= orig.mgroup_size);
    for (int mi = 0; mi < orig.mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg->mgroup + mi;
        assert(pddlISetEq(&m->mgroup, &orig.mgroup[mi].mgroup));
        assert(m->is_fw_exactly_one == orig.mgroup[mi].is_fw_exactly_one);
        assert(m->is_alive_exactly_one
                == orig.mgroup[mi].is_alive_exactly_one);
        assert(m->is_fam_group == orig.mgroup[mi].is_fam_group);
    }
    for (int mi = orig.mgroup_size; mi < mg->mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg->mgroup + mi;
        assert(m->is_fam_group);
        assert(m->is_fw_exactly_one);
        assert(m->is_alive_exactly_one);
        assert(pddlISetIntersectionSize(&m->mgroup, &strips->init) == 1);
        assert(pddlStripsIsFAMGroup(strips, &m->mgroup));
        assert(pddlStripsIsExactlyOneMGroup(strips, &m->mgroup));
    }
    pddlMGroupsFree(&orig);
}

/**
 * Asserts that prioritization of uncovered facts does not change the set of
 * inferred fam-groups EXPECTED.
 */
static void checkExactlyOnePrioritizeUncovered(const pddl_mgroups_t *expected,
                                               pddl_bool_t maximal)
{
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = maximal;
    cfg.prioritize_uncovered = pddl_true;

    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    inferExactlyOne(&mg, &C.strips, cfg);
    assert(mg.mgroup_size == expected->mgroup_size);
    assert(mgsContained(&mg, expected));
    pddlMGroupsFree(&mg);
}

/**
 * Asserts that if the inference starts with the lifted mutex groups, then a
 * fam-group from ALL (inferred from scratch) is missing only if it is a
 * subset (superset if MAXIMAL is false) of an input exactly-one mutex group.
 */
static void checkExactlyOneLifted(const pddl_mgroups_t *all,
                                  pddl_bool_t maximal)
{
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = maximal;

    pddl_mgroups_t mg;
    pddlMGroupsInitCopy(&mg, &mg_fd);
    pddlMGroupsSetExactlyOne(&mg, &C.strips);
    int init_size = mg.mgroup_size;
    inferExactlyOne(&mg, &C.strips, cfg);

    for (int mi = init_size; mi < mg.mgroup_size; ++mi)
        assert(mgIsIn(all, mg.mgroup + mi));

    for (int ai = 0; ai < all->mgroup_size; ++ai){
        const pddl_iset_t *a = &all->mgroup[ai].mgroup;
        pddl_bool_t skipped = pddl_false;
        for (int mi = 0; mi < init_size; ++mi){
            const pddl_mgroup_t *m = mg.mgroup + mi;
            if (!m->is_fw_exactly_one)
                continue;
            if ((maximal && pddlISetIsSubset(a, &m->mgroup))
                    || (!maximal && pddlISetIsSubset(&m->mgroup, a))){
                skipped = pddl_true;
            }
        }

        pddl_bool_t inferred = pddl_false;
        for (int mi = init_size; mi < mg.mgroup_size; ++mi){
            if (pddlISetEq(a, &mg.mgroup[mi].mgroup))
                inferred = pddl_true;
        }
        assert(inferred == !skipped);
    }
    pddlMGroupsFree(&mg);
}

/**
 * Asserts that symmetries do not change the set of inferred fam-groups
 * EXPECTED.
 */
static void checkExactlyOneSym(const pddl_mgroups_t *expected,
                               pddl_bool_t maximal)
{
    pddl_strips_sym_t sym;
    int ret = pddlStripsSymInitPDG(&sym, &C.strips, &C.err);
    assert(ret == 0);

    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = maximal;
    cfg.sym = &sym;

    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    inferExactlyOne(&mg, &C.strips, cfg);
    assert(mgsContained(&mg, expected));
    assert(mgsContained(expected, &mg));
    pddlMGroupsFree(&mg);
    pddlStripsSymFree(&sym);
}

/*
 * Maximal exactly-one fam-groups cover all maximal fam-groups that are
 * exactly-one, and each of them is a subset of some maximal fam-group.
 */
TEST_COND(famgroup_exactly_one_max, famgroup_maximal, LP)
{
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    pddlMGroupsInitEmpty(&mg_exactly_one_max);
    inferExactlyOne(&mg_exactly_one_max, &C.strips, cfg);

    for (int mi = 0; mi < mg_max.mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg_max.mgroup + mi;
        if (pddlStripsIsExactlyOneMGroup(&C.strips, &m->mgroup))
            assert(mgIsSubset(&mg_exactly_one_max, m));
    }
    assert(mgsCovered(&mg_max, &mg_exactly_one_max));

    checkExactlyOnePrioritizeUncovered(&mg_exactly_one_max, pddl_true);
    checkExactlyOneLifted(&mg_exactly_one_max, pddl_true);
}

TEST_TEAR_DOWN(famgroup_exactly_one_max)
{
    pddlMGroupsFree(&mg_exactly_one_max);
}

/*
 * Symmetries do not change the set of maximal exactly-one fam-groups.
 */
TEST_COND(famgroup_exactly_one_max_sym, famgroup_exactly_one_max, LP BLISS)
{
    checkExactlyOneSym(&mg_exactly_one_max, pddl_true);
}

/*
 * Minimal exactly-one fam-groups are exactly those exactly-one fam-groups
 * that do not have any other exactly-one fam-group as a subset.
 */
TEST_COND(famgroup_exactly_one_min, famgroup_all, LP)
{
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = pddl_false;
    pddlMGroupsInitEmpty(&mg_exactly_one_min);
    inferExactlyOne(&mg_exactly_one_min, &C.strips, cfg);

    pddl_mgroups_t exactly_one;
    pddlMGroupsInitEmpty(&exactly_one);
    for (int mi = 0; mi < mg_all.mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg_all.mgroup + mi;
        if (pddlStripsIsExactlyOneMGroup(&C.strips, &m->mgroup))
            pddlMGroupsAdd(&exactly_one, &m->mgroup);
    }

    int num_minimal = 0;
    for (int i = 0; i < exactly_one.mgroup_size; ++i){
        const pddl_iset_t *m = &exactly_one.mgroup[i].mgroup;
        pddl_bool_t minimal = pddl_true;
        for (int j = 0; j < exactly_one.mgroup_size; ++j){
            const pddl_iset_t *o = &exactly_one.mgroup[j].mgroup;
            if (pddlISetSize(o) < pddlISetSize(m) && pddlISetIsSubset(o, m))
                minimal = pddl_false;
        }
        assert(mgIsIn(&mg_exactly_one_min, exactly_one.mgroup + i) == minimal);
        num_minimal += minimal;
    }
    assert(mg_exactly_one_min.mgroup_size == num_minimal);
    pddlMGroupsFree(&exactly_one);

    checkExactlyOnePrioritizeUncovered(&mg_exactly_one_min, pddl_false);
    checkExactlyOneLifted(&mg_exactly_one_min, pddl_false);
}

TEST_TEAR_DOWN(famgroup_exactly_one_min)
{
    pddlMGroupsFree(&mg_exactly_one_min);
}

/*
 * Symmetries do not change the set of minimal exactly-one fam-groups.
 */
TEST_COND(famgroup_exactly_one_min_sym, famgroup_exactly_one_min, LP BLISS)
{
    checkExactlyOneSym(&mg_exactly_one_min, pddl_false);
}

/** Adds facts to SET given as a string of digits, e.g., "013" */
static void smallSet(pddl_iset_t *set, const char *facts)
{
    for (const char *c = facts; *c != '\0'; ++c)
        pddlISetAdd(set, *c - '0');
}

static void smallInit(pddl_strips_t *strips, int fact_size, const char *init)
{
    pddlStripsInit(strips);
    for (int i = 0; i < fact_size; ++i){
        char name[16];
        sprintf(name, "f%d", i);
        pddl_fact_t fact;
        pddlFactInit(&fact);
        fact.name = name;
        int id = pddlFactsAdd(&strips->fact, &fact);
        assert(id == i);
    }
    smallSet(&strips->init, init);
}

static void smallAddOp(pddl_strips_t *strips,
                       const char *pre,
                       const char *add_eff,
                       const char *del_eff)
{
    pddl_strips_op_t op;
    pddlStripsOpInit(&op);
    op.name = PDDL_STRDUP("op");
    op.cost = 1;
    smallSet(&op.pre, pre);
    smallSet(&op.add_eff, add_eff);
    smallSet(&op.del_eff, del_eff);
    pddlStripsOpsAdd(&strips->op, &op);
    pddlStripsOpFree(&op);
}

/**
 * Infers exactly-one fam-groups starting with the mutex group INPUT (if not
 * NULL) that is marked as exactly-one according to INPUT_EXACTLY_ONE.
 * It is asserted that the inferred fam-groups are EXPECTED, in this order.
 * EXPECTED is terminated by NULL.
 */
static void smallCheck(const pddl_strips_t *strips,
                       pddl_famgroup_config_t cfg,
                       const char *input,
                       pddl_bool_t input_exactly_one,
                       const char * const *expected)
{
    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    if (input != NULL){
        PDDL_ISET(set);
        smallSet(&set, input);
        pddlMGroupsAdd(&mg, &set)->is_fw_exactly_one = input_exactly_one;
        pddlISetFree(&set);
    }
    int mi = mg.mgroup_size;
    inferExactlyOne(&mg, strips, cfg);
    for (int i = 0; expected[i] != NULL; ++i, ++mi){
        PDDL_ISET(set);
        smallSet(&set, expected[i]);
        assert(mi < mg.mgroup_size);
        assert(pddlISetEq(&mg.mgroup[mi].mgroup, &set));
        pddlISetFree(&set);
    }
    assert(mi == mg.mgroup_size);
    pddlMGroupsFree(&mg);
}

#define EXPECT(...) ((const char *[]){ __VA_ARGS__, NULL })
#define EXPECT_NONE ((const char *[]){ NULL })

/*
 * Exactly-one fam-groups of a small task with the initial state {0, 4}:
 * - facts 0, 1, 2 form a cycle, where the operator 0 -> 1 also deletes 2
 *   without having it in its precondition, i.e., it deletes two facts from
 *   the group, but adds only one;
 * - fact 3 is never true, so {3} is a fam-group that is not exactly-one;
 * - fact 4 can be deleted without any replacement.
 * Only the input mutex groups marked as exactly-one are skipped.
 */
TEST_ONCE(famgroup_exactly_one_small)
{
    if (!pddlLPSolverAvailable(PDDL_LP_DEFAULT))
        return;

    pddl_strips_t strips;
    smallInit(&strips, 5, "04");
    smallAddOp(&strips, "0", "1", "02");
    smallAddOp(&strips, "1", "2", "1");
    smallAddOp(&strips, "2", "0", "2");
    smallAddOp(&strips, "4", "", "4");

    // All fam-groups: {0,1,2,3}, {0,1,2}, {3,4}, {3}, {4}
    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    int ret = pddlFAMGroupsInferAll(&mg, &strips, &C.err);
    assert(ret == 0);
    assert(mg.mgroup_size == 5);
    pddlMGroupsFree(&mg);

    pddl_famgroup_config_t max = PDDL_FAMGROUP_CONFIG_INIT;
    assert(max.maximal);
    assert(!max.exactly_one);
    pddl_famgroup_config_t min = max;
    min.maximal = pddl_false;

    smallCheck(&strips, max, NULL, pddl_false, EXPECT("0123"));
    smallCheck(&strips, min, NULL, pddl_false, EXPECT("012"));

    // Input mutex groups that are not marked do not block anything
    smallCheck(&strips, max, "01234", pddl_false, EXPECT("0123"));
    smallCheck(&strips, min, "0", pddl_false, EXPECT("012"));

    // Marked mutex groups block subsets in the case of maximization ...
    smallCheck(&strips, max, "0123", pddl_true, EXPECT_NONE);
    smallCheck(&strips, max, "012", pddl_true, EXPECT("0123"));
    // ... and supersets in the case of minimization
    smallCheck(&strips, min, "012", pddl_true, EXPECT_NONE);
    smallCheck(&strips, min, "0123", pddl_true, EXPECT("012"));

    pddlStripsFree(&strips);
}

/*
 * The task has exactly three exactly-one fam-groups: {0,1,2}, {0,1,3,4}, and
 * {5,6,7,8,9}. The smallest one is always inferred first. If uncovered facts
 * are prioritized, {5,6,7,8,9} is preferred over the smaller {0,1,3,4},
 * because it does not contain any fact from {0,1,2}.
 */
TEST_ONCE(famgroup_exactly_one_min_prioritize_uncovered)
{
    if (!pddlLPSolverAvailable(PDDL_LP_DEFAULT))
        return;

    pddl_strips_t strips;
    smallInit(&strips, 10, "05");
    smallAddOp(&strips, "0", "1", "0");
    smallAddOp(&strips, "1", "23", "1");
    smallAddOp(&strips, "3", "4", "3");
    smallAddOp(&strips, "24", "0", "24");
    smallAddOp(&strips, "5", "6", "5");
    smallAddOp(&strips, "6", "7", "6");
    smallAddOp(&strips, "7", "8", "7");
    smallAddOp(&strips, "8", "9", "8");
    smallAddOp(&strips, "9", "5", "9");

    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = pddl_false;
    smallCheck(&strips, cfg, NULL, pddl_false,
               EXPECT("012", "0134", "56789"));
    cfg.prioritize_uncovered = pddl_true;
    smallCheck(&strips, cfg, NULL, pddl_false,
               EXPECT("012", "56789", "0134"));
    cfg.limit = 2;
    smallCheck(&strips, cfg, NULL, pddl_false, EXPECT("012", "56789"));

    pddlStripsFree(&strips);
}

/** Asserts that every mutex group from MG has at most one (exactly one if it
 *  is marked as such) fact in the given state of FDR */
static void checkMGroupsInFDRState(const pddl_mgroups_t *mg,
                                   const pddl_fdr_t *fdr,
                                   const int *state)
{
    PDDL_ISET(facts);
    for (int var = 0; var < fdr->var.var_size; ++var)
        pddlISetAdd(&facts, fdr->var.var[var].val[state[var]].global_id);
    for (int mi = 0; mi < mg->mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg->mgroup + mi;
        int size = pddlISetIntersectionSize(&m->mgroup, &facts);
        assert(size <= 1);
        assert(!m->is_fw_exactly_one || size == 1);
    }
    pddlISetFree(&facts);
}

/** Checks the mutex groups MG in the states of FDR visited by random walks */
static void checkMGroupsFDR(const pddl_mgroups_t *mg, const pddl_fdr_t *fdr)
{
    pddl_rand_t rnd;
    pddlRandInit(&rnd, 1234);
    int *state = PDDL_ALLOC_ARR(int, fdr->var.var_size);
    for (int walk = 0; walk < 10; ++walk){
        memcpy(state, fdr->init, sizeof(int) * fdr->var.var_size);
        checkMGroupsInFDRState(mg, fdr, state);
        for (int step = 0; step < 30; ++step){
            PDDL_ISET(app);
            for (int op_id = 0; op_id < fdr->op.op_size; ++op_id){
                if (pddlFDROpIsApplicable(fdr->op.op[op_id], state))
                    pddlISetAdd(&app, op_id);
            }
            int size = pddlISetSize(&app);
            if (size > 0){
                int i = PDDL_MIN((int)pddlRand(&rnd, 0, size), size - 1);
                const pddl_fdr_op_t *op = fdr->op.op[pddlISetGet(&app, i)];
                pddlFDROpApplyOnStateInPlace(op, fdr->var.var_size, state);
                checkMGroupsInFDRState(mg, fdr, state);
            }
            pddlISetFree(&app);
            if (size == 0)
                break;
        }
    }
    PDDL_FREE(state);
}

/** Returns true if FACTS is a subset (superset if MAXIMAL is false) of some
 *  variable of FDR */
static pddl_bool_t isSkippedByFDRVar(const pddl_fdr_t *fdr,
                                     const pddl_iset_t *facts,
                                     pddl_bool_t maximal)
{
    pddl_bool_t skipped = pddl_false;
    for (int vi = 0; vi < fdr->var.var_size; ++vi){
        const pddl_fdr_var_t *var = fdr->var.var + vi;
        PDDL_ISET(var_facts);
        for (int val = 0; val < var->val_size; ++val)
            pddlISetAdd(&var_facts, var->val[val].global_id);
        if ((maximal && pddlISetIsSubset(facts, &var_facts))
                || (!maximal && pddlISetIsSubset(&var_facts, facts))){
            skipped = pddl_true;
        }
        pddlISetFree(&var_facts);
    }
    return skipped;
}

/**
 * Infers fam-groups of FDR with several configurations, and checks that they
 * are the same as those inferred from the corresponding STRIPS task except
 * for those skipped because of the variables, and that they are mutex groups
 * in FDR.
 */
static void checkInferFDR(const pddl_fdr_t *fdr)
{
    static const struct {
        pddl_bool_t maximal;
        pddl_bool_t exactly_one;
        pddl_bool_t goal;
    } variants[] = {
        { pddl_true, pddl_false, pddl_false },
        { pddl_true, pddl_false, pddl_true },
        { pddl_true, pddl_true, pddl_false },
        { pddl_false, pddl_true, pddl_false },
    };

    // This preserves IDs of facts
    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, fdr);
    // pddlFAMGroupsInfer() requires normalized operators, but operators of FDR
    // can have the same fact in their preconditions and effects
    PDDL_STRIPS_OPS_FOR_EACH(&mg_strips.strips.op, op)
        pddlStripsOpNormalize(op);
    for (int vi = 0; vi < 4; ++vi){
        pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
        cfg.maximal = variants[vi].maximal;
        cfg.exactly_one = variants[vi].exactly_one;
        cfg.goal = variants[vi].goal;

        pddl_mgroups_t mg;
        pddlMGroupsInitEmpty(&mg);
        int ret = pddlFAMGroupsInferFDR(&mg, fdr, &cfg, &C.err);
        assert(ret == 0);
        for (int mi = 0; mi < mg.mgroup_size; ++mi){
            assert(mg.mgroup[mi].is_fam_group);
            assert(mg.mgroup[mi].is_fw_exactly_one == cfg.exactly_one);
        }

        pddl_mgroups_t expected;
        pddlMGroupsInitEmpty(&expected);
        ret = pddlFAMGroupsInfer(&expected, &mg_strips.strips, &cfg, &C.err);
        assert(ret == 0);
        int num_expected = 0;
        for (int mi = 0; mi < expected.mgroup_size; ++mi){
            const pddl_mgroup_t *m = expected.mgroup + mi;
            if (isSkippedByFDRVar(fdr, &m->mgroup, cfg.maximal)){
                assert(!mgIsIn(&mg, m));
            }else{
                assert(mgIsIn(&mg, m));
                ++num_expected;
            }
        }
        assert(mg.mgroup_size == num_expected);
        pddlMGroupsFree(&expected);

        checkMGroupsFDR(&mg, fdr);
        pddlMGroupsFree(&mg);
    }
    pddlMGStripsFree(&mg_strips);
}

/*
 * Fam-groups inferred from FDR, and from its transition normal forms, are the
 * same as those inferred from the corresponding STRIPS task, but without
 * those already covered by the variables. In the second transition normal
 * form, operators have prevail conditions copied to their effects.
 */
TEST_COND(famgroup_fdr, fdr, LP)
{
    checkInferFDR(&C.fdr);

    const unsigned flags[2] = { 0, PDDL_FDR_TNF_PREVAIL_TO_EFF };
    for (int i = 0; i < 2; ++i){
        pddl_fdr_t tnf;
        int ret = pddlFDRInitTransitionNormalForm(&tnf, &C.fdr, NULL, flags[i],
                                                  &C.err);
        assert(ret == 0);
        checkInferFDR(&tnf);
        pddlFDRFree(&tnf);
    }
}

/** Asserts that pddlFAMGroupsInferFDR() fails without changing its output */
static void checkInferFDRError(const pddl_fdr_t *fdr,
                               const pddl_famgroup_config_t *cfg,
                               const char *msg)
{
    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    int ret = pddlFAMGroupsInferFDR(&mg, fdr, cfg, &C.err);
    assert(ret == -1);
    assert(pddlErrIsSet(&C.err));
    assert(strstr(pddlErrMsg(&C.err), msg) != NULL);
    pddlErrClear(&C.err);
    assert(mg.mgroup_size == 0);
    pddlMGroupsFree(&mg);
}

/** Asserts that FDR has exactly the fam-groups EXPECTED, given as STRIPS
 *  facts mapped to global IDs by ID. EXPECTED is terminated by NULL. */
static void smallCheckFDR(const pddl_fdr_t *fdr,
                          pddl_bool_t maximal,
                          pddl_bool_t exactly_one,
                          const int *id,
                          const char * const *expected)
{
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.maximal = maximal;
    cfg.exactly_one = exactly_one;

    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    int ret = pddlFAMGroupsInferFDR(&mg, fdr, &cfg, &C.err);
    assert(ret == 0);

    pddl_mgroups_t exp;
    pddlMGroupsInitEmpty(&exp);
    for (int i = 0; expected[i] != NULL; ++i){
        PDDL_ISET(set);
        for (const char *c = expected[i]; *c != '\0'; ++c)
            pddlISetAdd(&set, id[*c - '0']);
        pddlMGroupsAdd(&exp, &set);
        pddlISetFree(&set);
    }
    assert(mg.mgroup_size == exp.mgroup_size);
    assert(mgsContained(&mg, &exp));
    pddlMGroupsFree(&exp);
    pddlMGroupsFree(&mg);
}

/*
 * Fam-groups of a small FDR task with the variables {0, 1} and {2, 3, 4}, and
 * two operators: (0, 2) -> (1, 3), and 3 -> 4. The variables are also
 * fam-groups, but they are not inferred.
 *
 * If the second operator sets 4 without any precondition, 4 does not belong
 * to any fam-group anymore, and {2, 3} is skipped as a subset of a variable
 * if only maximal fam-groups are inferred.
 * Moreover, no fam-group with 2 or 3 is exactly-one, because the operator can
 * delete any of them.
 *
 * Conditional effects and symmetries are not supported.
 */
TEST_ONCE(famgroup_fdr_small)
{
    if (!pddlLPSolverAvailable(PDDL_LP_DEFAULT))
        return;

    pddl_strips_t strips;
    smallInit(&strips, 5, "02");
    smallSet(&strips.goal, "4");
    smallAddOp(&strips, "02", "13", "02");
    smallAddOp(&strips, "3", "4", "3");

    pddl_mgroups_t vars;
    pddlMGroupsInitEmpty(&vars);
    PDDL_ISET(var01);
    smallSet(&var01, "01");
    pddlMGroupsAdd(&vars, &var01);
    PDDL_ISET(var234);
    smallSet(&var234, "234");
    pddlMGroupsAdd(&vars, &var234);
    pddlMGroupsSetExactlyOne(&vars, &strips);

    pddl_mutex_pairs_t mutex;
    pddlMutexPairsInitStrips(&mutex, &strips);
    pddlMutexPairsAddMGroups(&mutex, &vars);
    pddl_fdr_config_t fdr_cfg = PDDL_FDR_CONFIG_INIT;
    pddl_fdr_t fdr;
    int ret = pddlFDRInitFromStrips(&fdr, &strips, &vars, &mutex, &fdr_cfg,
                                    &C.err);
    assert(ret == 0);
    assert(fdr.var.var_size == 2);
    assert(fdr.var.global_id_size == 5);
    assert(fdr.op.op_size == 2);

    // Global IDs of the STRIPS facts
    int id[5];
    for (int i = 0; i < 5; ++i){
        assert(pddlISetSize(fdr.var.strips_id_to_val + i) == 1);
        id[i] = pddlISetGet(fdr.var.strips_id_to_val + i, 0);
    }

    smallCheckFDR(&fdr, pddl_false, pddl_false, id,
                  EXPECT("034", "12", "23", "03", "0", "2"));
    smallCheckFDR(&fdr, pddl_true, pddl_false, id, EXPECT("034", "12"));
    smallCheckFDR(&fdr, pddl_true, pddl_true, id, EXPECT("034", "12"));
    smallCheckFDR(&fdr, pddl_false, pddl_true, id, EXPECT("034", "12"));
    checkInferFDR(&fdr);

    // An effect that is already in the precondition does not change anything
    pddl_fdr_op_t *op = fdr.op.op[1];
    const pddl_fdr_val_t *val0 = fdr.var.global_id_to_val[id[0]];
    pddlFDRPartStateSet(&op->pre, val0->var_id, val0->val_id);
    pddlFDRPartStateSet(&op->eff, val0->var_id, val0->val_id);
    smallCheckFDR(&fdr, pddl_false, pddl_false, id,
                  EXPECT("034", "12", "23", "03", "0", "2"));
    checkInferFDR(&fdr);
    pddlFDRPartStateUnset(&op->pre, val0->var_id);
    pddlFDRPartStateUnset(&op->eff, val0->var_id);

    // Remove the precondition of the operator 3 -> 4
    assert(op->pre.fact_size == 1);
    assert(op->eff.fact_size == 1);
    op->pre.fact_size = 0;
    smallCheckFDR(&fdr, pddl_false, pddl_false, id,
                  EXPECT("03", "12", "23", "0", "2"));
    smallCheckFDR(&fdr, pddl_true, pddl_false, id, EXPECT("03", "12"));
    smallCheckFDR(&fdr, pddl_true, pddl_true, id, EXPECT_NONE);
    smallCheckFDR(&fdr, pddl_false, pddl_true, id, EXPECT_NONE);
    checkInferFDR(&fdr);

    // Unsupported features
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    pddl_strips_sym_t sym;
    PDDL_ZEROIZE(&sym);
    cfg.sym = &sym;
    checkInferFDRError(&fdr, &cfg, "Symmetries are not supported");
    cfg.sym = NULL;
    fdr.has_cond_eff = pddl_true;
    checkInferFDRError(&fdr, &cfg, "conditional effects");

    pddlISetFree(&var01);
    pddlISetFree(&var234);
    pddlFDRFree(&fdr);
    pddlMutexPairsFree(&mutex);
    pddlMGroupsFree(&vars);
    pddlStripsFree(&strips);
}


TEST(h2mgroup, famgroup_all)
{
    pddl_mutex_pairs_t h2;
    pddlMutexPairsInitStrips(&h2, &C.strips);

    //pddlErrInfoEnable(&err, stdout);
    int ret = pddlH2FwMutex(&C.strips, &h2, &C.err);
    assert(ret == 0);

    pddlMGroupsInitEmpty(&mg_h2);
    pddlMutexPairsInferMutexGroups(&h2, &mg_h2, &C.err);
    pddlMGroupsSetExactlyOne(&mg_h2, &C.strips);
    pddlMGroupsSetGoal(&mg_h2, &C.strips);
    pddlMGroupsSortUniq(&mg_h2);
    pddlMGroupsPrint(&C.pddl, &C.strips, &mg_h2, stdout);
    fflush(stdout);
    assert(mgsCovered2(&mg_h2, &mg_all));
    assert(mgsCovered2(&mg_h2, &mg_max));

    pddlMutexPairsFree(&h2);
}

TEST_TEAR_DOWN(h2mgroup)
{
    pddlMGroupsFree(&mg_h2);
}

TEST(h3mgroup, h2mgroup)
{
    pddl_mutex_pairs_t h3;
    pddlMutexPairsInitStrips(&h3, &C.strips);

    //pddlErrInfoEnable(&err, stdout);
    int ret = pddlH3FwMutex(&C.strips, &h3, &C.err);
    assert(ret == 0);

    pddl_mgroups_t mgs;
    pddlMGroupsInitEmpty(&mgs);
    pddlMutexPairsInferMutexGroups(&h3, &mgs, &C.err);
    pddlMGroupsSortUniq(&mgs);
    fprintf(stdout, "Mutex groups: %d\n", mgs.mgroup_size);
    pddlMGroupsPrint(&C.pddl, &C.strips, &mgs, stdout);
    assert(mgsCovered2(&mgs, &mg_all));
    assert(mgsCovered2(&mgs, &mg_max));
    assert(mgsCovered2(&mgs, &mg_h2));
    pddlMGroupsFree(&mgs);

    pddlMutexPairsFree(&h3);
}

static pddl_mgroup_t *smallAddMGroup(pddl_mgroups_t *mgs, const char *facts)
{
    PDDL_ISET(set);
    smallSet(&set, facts);
    pddl_mgroup_t *mg = pddlMGroupsAdd(mgs, &set);
    pddlISetFree(&set);
    return mg;
}

/*
 * pddlMGroupsSetExactlyOne() sets both flags of hand-made mutex groups no
 * matter whether pddlMGroupsSetGoal() was called before, it resets them if they
 * are not true anymore, and pddlMGroupsInitCopy() copies all flags.
 */
TEST_ONCE(mgroup_exactly_one_flags)
{
    // f0 -> f1, and the facts 2, 4, and 6 can be deleted
    pddl_strips_t strips;
    smallInit(&strips, 8, "0246");
    smallSet(&strips.goal, "37");
    smallAddOp(&strips, "0", "1", "0");
    smallAddOp(&strips, "246", "", "246");

    for (int goal_first = 0; goal_first < 2; ++goal_first){
        pddl_mgroups_t mgs;
        pddlMGroupsInitEmpty(&mgs);
        // exactly-one in the forward direction
        smallAddMGroup(&mgs, "01")->is_fam_group = pddl_true;
        // fam-group with a goal fact
        smallAddMGroup(&mgs, "23")->is_fam_group = pddl_true;
        // fam-group without a goal fact
        smallAddMGroup(&mgs, "45")->is_fam_group = pddl_true;
        // has a goal fact, but it is not known to be a fam-group
        smallAddMGroup(&mgs, "67");
        // These must be reset
        mgs.mgroup[3].is_fw_exactly_one = pddl_true;
        mgs.mgroup[3].is_alive_exactly_one = pddl_true;

        if (goal_first)
            pddlMGroupsSetGoal(&mgs, &strips);
        int num = pddlMGroupsSetExactlyOne(&mgs, &strips);
        assert(num == 1);
        assert(pddlMGroupsNumFwExactlyOne(&mgs) == 1);
        if (!goal_first)
            pddlMGroupsSetGoal(&mgs, &strips);

        static const pddl_bool_t fw[4] = { 1, 0, 0, 0 };
        static const pddl_bool_t alive[4] = { 1, 1, 0, 0 };
        static const pddl_bool_t fam[4] = { 1, 1, 1, 0 };
        static const pddl_bool_t goal[4] = { 0, 1, 0, 1 };
        pddl_mgroups_t copy;
        pddlMGroupsInitCopy(&copy, &mgs);
        const pddl_mgroups_t *check[2] = { &mgs, &copy };
        for (int i = 0; i < 2; ++i){
            assert(check[i]->mgroup_size == 4);
            for (int mi = 0; mi < 4; ++mi){
                const pddl_mgroup_t *mg = check[i]->mgroup + mi;
                assert(mg->is_fw_exactly_one == fw[mi]);
                assert(mg->is_alive_exactly_one == alive[mi]);
                assert(mg->is_fam_group == fam[mi]);
                assert(mg->is_goal == goal[mi]);
            }
        }
        pddlMGroupsFree(&copy);
        pddlMGroupsFree(&mgs);
    }
    pddlStripsFree(&strips);
}
