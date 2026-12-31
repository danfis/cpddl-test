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
static pddl_mgroups_t mg_max_exactly_one;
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
 * Infers exactly-one fam-groups of STRIPS into the (empty) set MG, and
 * asserts that all of them are correct. MG is sorted at the end.
 */
static void inferExactlyOne(pddl_mgroups_t *mg,
                            const pddl_strips_t *strips,
                            pddl_bool_t maximal,
                            const pddl_strips_sym_t *sym)
{
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    assert(!cfg.exactly_one);
    cfg.maximal = maximal;
    cfg.exactly_one = pddl_true;
    cfg.sym = sym;

    int ret = pddlFAMGroupsInfer(mg, strips, &cfg, &C.err);
    assert(ret == 0);
    for (int mi = 0; mi < mg->mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg->mgroup + mi;
        assert(m->is_fam_group);
        assert(m->is_exactly_one);
        assert(pddlISetIntersectionSize(&m->mgroup, &strips->init) == 1);
        assert(pddlStripsIsFAMGroup(strips, &m->mgroup));
        assert(pddlStripsIsExactlyOneMGroup(strips, &m->mgroup));
    }
    pddlMGroupsSortUniq(mg);
}

/*
 * Maximal exactly-one fam-groups cover all maximal fam-groups that are
 * exactly-one, and each of them is a subset of some maximal fam-group.
 */
TEST_COND(famgroup_exactly_one_max, famgroup_maximal, LP)
{
    pddlMGroupsInitEmpty(&mg_max_exactly_one);
    inferExactlyOne(&mg_max_exactly_one, &C.strips, pddl_true, NULL);

    for (int mi = 0; mi < mg_max.mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg_max.mgroup + mi;
        if (pddlStripsIsExactlyOneMGroup(&C.strips, &m->mgroup))
            assert(mgIsSubset(&mg_max_exactly_one, m));
    }
    assert(mgsCovered(&mg_max, &mg_max_exactly_one));
}

TEST_TEAR_DOWN(famgroup_exactly_one_max)
{
    pddlMGroupsFree(&mg_max_exactly_one);
}

/*
 * Symmetries do not change the set of maximal exactly-one fam-groups.
 */
TEST_COND(famgroup_exactly_one_max_sym, famgroup_exactly_one_max, LP BLISS)
{
    pddl_strips_sym_t sym;
    int ret = pddlStripsSymInitPDG(&sym, &C.strips, &C.err);
    assert(ret == 0);

    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    inferExactlyOne(&mg, &C.strips, pddl_true, &sym);
    assert(mgsContained(&mg, &mg_max_exactly_one));
    assert(mgsContained(&mg_max_exactly_one, &mg));
    pddlMGroupsFree(&mg);
    pddlStripsSymFree(&sym);
}

/*
 * Without the restriction to maximal fam-groups, the inferred exactly-one
 * fam-groups are exactly those fam-groups that are exactly-one.
 */
TEST_COND(famgroup_exactly_one_all, famgroup_all, LP)
{
    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    inferExactlyOne(&mg, &C.strips, pddl_false, NULL);

    assert(mgsContained(&mg_all, &mg));
    for (int mi = 0; mi < mg_all.mgroup_size; ++mi){
        const pddl_mgroup_t *m = mg_all.mgroup + mi;
        if (pddlStripsIsExactlyOneMGroup(&C.strips, &m->mgroup))
            assert(mgIsIn(&mg, m));
    }
    pddlMGroupsFree(&mg);
}

static void addOp(pddl_strips_t *strips,
                  const pddl_iset_t *pre,
                  const pddl_iset_t *add_eff,
                  const pddl_iset_t *del_eff)
{
    pddl_strips_op_t op;
    pddlStripsOpInit(&op);
    op.name = PDDL_STRDUP("op");
    op.cost = 1;
    pddlISetUnion(&op.pre, pre);
    pddlISetUnion(&op.add_eff, add_eff);
    pddlISetUnion(&op.del_eff, del_eff);
    pddlStripsOpsAdd(&strips->op, &op);
    pddlStripsOpFree(&op);
}

/*
 * Exactly-one fam-groups of a small task with the initial state {0, 4}:
 * - facts 0, 1, 2 form a cycle, where the operator 0 -> 1 also deletes 2
 *   without having it in its precondition, i.e., it deletes two facts from
 *   the group, but adds only one;
 * - fact 3 is never true, so {3} is a fam-group that is not exactly-one;
 * - fact 4 can be deleted without any replacement.
 * Mutex groups that are already in the input set are not changed.
 */
TEST_ONCE(famgroup_exactly_one_small)
{
    if (!pddlLPSolverAvailable(PDDL_LP_DEFAULT))
        return;

    pddl_strips_t strips;
    pddlStripsInit(&strips);
    for (int i = 0; i < 5; ++i){
        pddl_fact_t fact;
        pddlFactInit(&fact);
        fact.name = (char *[]){ "f0", "f1", "f2", "f3", "f4" }[i];
        int id = pddlFactsAdd(&strips.fact, &fact);
        assert(id == i);
    }
    PDDL_ISET(empty);
    PDDL_ISET(f0);
    PDDL_ISET(f1);
    PDDL_ISET(f2);
    PDDL_ISET(f4);
    PDDL_ISET(f02);
    PDDL_ISET(f012);
    PDDL_ISET(f0123);
    pddlISetAdd(&f0, 0);
    pddlISetAdd(&f1, 1);
    pddlISetAdd(&f2, 2);
    pddlISetAdd(&f4, 4);
    pddlISetUnion(&f02, &f0);
    pddlISetUnion(&f02, &f2);
    pddlISetUnion(&f012, &f02);
    pddlISetUnion(&f012, &f1);
    pddlISetUnion(&f0123, &f012);
    pddlISetAdd(&f0123, 3);

    pddlISetUnion(&strips.init, &f0);
    pddlISetUnion(&strips.init, &f4);
    pddlISetAdd(&strips.goal, 1);
    addOp(&strips, &f0, &f1, &f02);
    addOp(&strips, &f1, &f2, &f1);
    addOp(&strips, &f2, &f0, &f2);
    addOp(&strips, &f4, &empty, &f4);

    // All fam-groups: {0,1,2,3}, {0,1,2}, {3,4}, {3}, {4}
    pddl_mgroups_t mg;
    pddlMGroupsInitEmpty(&mg);
    int ret = pddlFAMGroupsInferAll(&mg, &strips, &C.err);
    assert(ret == 0);
    assert(mg.mgroup_size == 5);
    pddlMGroupsFree(&mg);

    pddlMGroupsInitEmpty(&mg);
    inferExactlyOne(&mg, &strips, pddl_false, NULL);
    assert(mg.mgroup_size == 2);
    assert(pddlISetEq(&mg.mgroup[0].mgroup, &f0123)
            || pddlISetEq(&mg.mgroup[1].mgroup, &f0123));
    assert(pddlISetEq(&mg.mgroup[0].mgroup, &f012)
            || pddlISetEq(&mg.mgroup[1].mgroup, &f012));
    pddlMGroupsFree(&mg);

    pddlMGroupsInitEmpty(&mg);
    inferExactlyOne(&mg, &strips, pddl_true, NULL);
    assert(mg.mgroup_size == 1);
    assert(pddlISetEq(&mg.mgroup[0].mgroup, &f0123));
    pddlMGroupsFree(&mg);

    pddlMGroupsInitEmpty(&mg);
    pddlMGroupsAdd(&mg, &f4);
    pddl_famgroup_config_t cfg = PDDL_FAMGROUP_CONFIG_INIT;
    cfg.exactly_one = pddl_true;
    ret = pddlFAMGroupsInfer(&mg, &strips, &cfg, &C.err);
    assert(ret == 0);
    assert(mg.mgroup_size == 2);
    assert(pddlISetEq(&mg.mgroup[0].mgroup, &f4));
    assert(!mg.mgroup[0].is_exactly_one);
    assert(pddlISetEq(&mg.mgroup[1].mgroup, &f0123));
    assert(mg.mgroup[1].is_exactly_one);
    pddlMGroupsFree(&mg);

    pddlISetFree(&empty);
    pddlISetFree(&f0);
    pddlISetFree(&f1);
    pddlISetFree(&f2);
    pddlISetFree(&f4);
    pddlISetFree(&f02);
    pddlISetFree(&f012);
    pddlISetFree(&f0123);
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
