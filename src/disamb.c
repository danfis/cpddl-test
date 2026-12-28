#include "test.h"
#include "context.h"
#include <assert.h>
#include <string.h>

static pddl_mg_strips_t mg_strips;
static pddl_mutex_pairs_t mutex;


TEST(disamb_root, strips_pruned)
{
    int ret = pddlMGStripsInit(&mg_strips, &C.strips, &C.mg, &C.err);
    assert(ret == 0);

    pddlMutexPairsInitStrips(&mutex, &mg_strips.strips);
    pddlMutexPairsAddMGroups(&mutex, &mg_strips.mg);

    pddl_hm_mutex_config_t hmcfg = PDDL_HM_MUTEX_CONFIG_INIT;
    hmcfg.strips = &mg_strips.strips;
    hmcfg.mgroups = &mg_strips.mg;
    hmcfg.mutex_pairs = &mutex;

    pddl_hm_mutex_result_t hm_res = PDDL_HM_MUTEX_RESULT_INIT;
    hm_res.mutex_pairs = &mutex;
    ret = pddlHm(&hmcfg, &hm_res, &C.err);
    assert(ret == 0);
}

TEST_TEAR_DOWN(disamb_root)
{
    pddlMutexPairsFree(&mutex);
    pddlMGStripsFree(&mg_strips);
}

static int disamb(pddl_disamb_t *dis,
                  const pddl_strips_t *strips,
                  const pddl_iset_t *s1,
                  pddl_iset_t *s2,
                  const char *header)
{
    int st = pddlDisambPartState(dis, s2);
    if (st > 0){
        fprintf(stdout, "%s\n", header);
        fprintf(stdout, "  ");
        pddlFactsPrintSet(s1, &strips->fact, " ", "", stdout);
        fprintf(stdout, "\n");
        fprintf(stdout, "   +");
        PDDL_ISET(add);
        pddlISetMinusTo(&add, s2, s1);
        pddlFactsPrintSet(&add, &strips->fact, " ", "", stdout);
        fprintf(stdout, "\n");
        pddlISetFree(&add);
    }

    return st;
}

TEST(disambiguation, disamb_root)
{
    pddl_strips_t strips2;

    pddlStripsInitCopy(&strips2, &mg_strips.strips);

    pddl_disamb_t dis;
    pddlDisambInit(&dis, mg_strips.strips.fact.fact_size, &mutex,
                   &mg_strips.mg);
    if (disamb(&dis, &mg_strips.strips, &mg_strips.strips.goal,
               &strips2.goal, "Goal:") < 0){
        fprintf(stdout, "Unsolvable\n");
    }else{
        for (int op_id = 0; op_id < mg_strips.strips.op.op_size && op_id < 500; ++op_id){
            const pddl_strips_op_t *op = mg_strips.strips.op.op[op_id];
            pddl_strips_op_t *op2 = strips2.op.op[op_id];
            char header[128];
            snprintf(header, 128, "(%s)", op->name);
            header[127] = 0;
            if (disamb(&dis, &mg_strips.strips, &op->pre, &op2->pre, header) < 0)
                fprintf(stdout, "Unreachable: (%s)\n", op->name);
        }
    }
    pddlDisambFree(&dis);

    pddlStripsFree(&strips2);
}

static void disambTestMin(pddl_disamb_t *dis,
                          const pddl_strips_t *strips,
                          const pddl_iset_t *F,
                          const char *header)
{
    PDDL_ISET(sarc);
    PDDL_ISET(smin);
    pddlISetUnion(&sarc, F);
    pddlISetUnion(&smin, F);

    int st1 = pddlDisambAlgPartState(dis, PDDL_DISAMB_ARC_CONSISTENCY, &sarc);
    int st2 = pddlDisambAlgPartState(dis, PDDL_DISAMB_MINIMAL, &smin);
    // st1 == dead implies st2 == dead
    assert(st1 >= 0 || st2 < 0);
    // st1 == change implies st2 == change or st2 == dead
    assert(st1 <= 0 || (st2 > 0 || st2 < 0));
    // st2 == nochange implies st1 == nochange
    assert(st2 != 0 || st1 == 0);

    if (st2 >= 0){
        assert(st1 >= 0);
        assert(pddlISetIsSubset(&sarc, &smin));
    }

    if (F == &strips->goal && C.optimal_cost >= 0){
        assert(st1 >= 0 && st2 >= 0);
    }

    if (st1 >= 0 && st2 < 0){
        fprintf(stdout, "%s ::", header);
        pddlFactsPrintSet(F, &strips->fact, " ", "", stdout);
        fprintf(stdout, "\n");
        fprintf(stdout, "   Dead by minimum disambiguation, but not arc consistency\n");

    }else if (!pddlISetEq(&sarc, &smin) && st2 > 0){
        fprintf(stdout, "%s ::", header);
        pddlFactsPrintSet(F, &strips->fact, " ", "", stdout);
        fprintf(stdout, "\n");
        fprintf(stdout, "   +");
        PDDL_ISET(add);
        pddlISetMinusTo(&add, &sarc, F);
        pddlFactsPrintSet(&add, &strips->fact, " ", "", stdout);
        fprintf(stdout, "\n");

        fprintf(stdout, "      +");
        pddlISetMinusTo(&add, &smin, &sarc);
        pddlFactsPrintSet(&add, &strips->fact, " ", "", stdout);
        fprintf(stdout, "\n");
        pddlISetFree(&add);
    }

    pddlISetFree(&sarc);
    pddlISetFree(&smin);
}

static void disambTestMinFull(pddl_disamb_t *dis,
                              const pddl_strips_t *strips,
                              const pddl_iset_t *F,
                              const char *header)
{
    pddl_bitset_t Fbs;
    pddlBitsetInit(&Fbs, strips->fact.fact_size);
    pddlBitsetOrISet(&Fbs, F);

    PDDL_ISET(sarc);
    PDDL_ISET(smin);
    pddlISetUnion(&sarc, F);
    pddlISetUnion(&smin, F);

    pddl_disamb_args_t args_ac = {
        .ps = F,
        .alg = PDDL_DISAMB_ARC_CONSISTENCY,
    };
    pddl_disamb_args_t bs_args_ac = {
        .bps = &Fbs,
        .alg = PDDL_DISAMB_ARC_CONSISTENCY,
    };
    PDDL_ISET(imp_ac);
    PDDL_BITSET(imp_ac_bs, strips->fact.fact_size);
    PDDL_ISET(dead_ac);
    PDDL_BITSET(dead_ac_bs, strips->fact.fact_size);
    pddl_set_iset_t dset_ac;
    pddlSetISetInit(&dset_ac);
    pddl_disamb_result_t res_ac = {
        .implied_facts = &imp_ac,
        .implied_facts_bs = &imp_ac_bs,
        .dead_facts = &dead_ac,
        .dead_facts_bs = &dead_ac_bs,
        .disamb = &dset_ac,
    };
    PDDL_ISET(bs_imp_ac);
    PDDL_BITSET(bs_imp_ac_bs, strips->fact.fact_size);
    PDDL_ISET(bs_dead_ac);
    PDDL_BITSET(bs_dead_ac_bs, strips->fact.fact_size);
    pddl_set_iset_t bs_dset_ac;
    pddlSetISetInit(&bs_dset_ac);
    pddl_disamb_result_t bs_res_ac = {
        .implied_facts = &bs_imp_ac,
        .implied_facts_bs = &bs_imp_ac_bs,
        .dead_facts = &bs_dead_ac,
        .dead_facts_bs = &bs_dead_ac_bs,
        .disamb = &bs_dset_ac,
    };


    pddl_disamb_args_t args_min = {
        .ps = F,
        .alg = PDDL_DISAMB_MINIMAL,
    };
    pddl_disamb_args_t bs_args_min = {
        .bps = &Fbs,
        .alg = PDDL_DISAMB_MINIMAL,
    };
    PDDL_ISET(imp_min);
    PDDL_BITSET(imp_min_bs, strips->fact.fact_size);
    PDDL_ISET(dead_min);
    PDDL_BITSET(dead_min_bs, strips->fact.fact_size);
    pddl_set_iset_t dset_min;
    pddlSetISetInit(&dset_min);
    pddl_disamb_result_t res_min = {
        .implied_facts = &imp_min,
        .implied_facts_bs = &imp_min_bs,
        .dead_facts = &dead_min,
        .dead_facts_bs = &dead_min_bs,
        .disamb = &dset_min,
    };
    PDDL_ISET(bs_imp_min);
    PDDL_BITSET(bs_imp_min_bs, strips->fact.fact_size);
    PDDL_ISET(bs_dead_min);
    PDDL_BITSET(bs_dead_min_bs, strips->fact.fact_size);
    pddl_set_iset_t bs_dset_min;
    pddlSetISetInit(&bs_dset_min);
    pddl_disamb_result_t bs_res_min = {
        .implied_facts = &bs_imp_min,
        .implied_facts_bs = &bs_imp_min_bs,
        .dead_facts = &bs_dead_min,
        .dead_facts_bs = &bs_dead_min_bs,
        .disamb = &bs_dset_min,
    };


    pddlDisamb(dis, &args_ac, &res_ac);
    pddlDisamb(dis, &bs_args_ac, &bs_res_ac);
    assert(res_ac.is_dead == bs_res_ac.is_dead);
    assert(res_ac.disambiguated == bs_res_ac.disambiguated);
    assert(pddlISetEq(&imp_ac, &bs_imp_ac));
    assert(pddlBitsetEq(&imp_ac_bs, &bs_imp_ac_bs));
    assert(pddlISetEq(&dead_ac, &bs_dead_ac));
    assert(pddlBitsetEq(&dead_ac_bs, &bs_dead_ac_bs));
    assert(pddlSetISetSize(&dset_ac) == pddlSetISetSize(&bs_dset_ac));
    PDDL_SET_ISET_FOR_EACH(&dset_ac, s1){
        pddl_bool_t found = pddl_false;
        PDDL_SET_ISET_FOR_EACH(&bs_dset_ac, s2){
            if (pddlISetEq(s1, s2)){
                found = pddl_true;
                break;
            }
        }
        assert(found);
    }


    pddlDisamb(dis, &args_min, &res_min);
    pddlDisamb(dis, &bs_args_min, &bs_res_min);
    assert(res_min.is_dead == bs_res_min.is_dead);
    assert(res_min.disambiguated == bs_res_min.disambiguated);
    assert(pddlISetEq(&imp_min, &bs_imp_min));
    assert(pddlBitsetEq(&imp_min_bs, &bs_imp_min_bs));
    assert(pddlISetEq(&dead_min, &bs_dead_min));
    assert(pddlBitsetEq(&dead_min_bs, &bs_dead_min_bs));
    assert(pddlSetISetSize(&dset_min) == pddlSetISetSize(&bs_dset_min));
    PDDL_SET_ISET_FOR_EACH(&dset_min, s1){
        pddl_bool_t found = pddl_false;
        PDDL_SET_ISET_FOR_EACH(&bs_dset_min, s2){
            if (pddlISetEq(s1, s2)){
                found = pddl_true;
                break;
            }
        }
        assert(found);
    }

    // res_ac.dead implies res_min.dead
    assert(!res_ac.is_dead || res_min.is_dead);
    // res_ac.disambiguated implies res_min.disambiguated or res_min.dead
    assert(!res_ac.disambiguated || res_min.disambiguated || res_min.is_dead);
    if (!res_min.is_dead){
        /*
        pddlFactsPrintSet(&imp_min, &strips->fact, " ", "", stdout);
        fprintf(stdout, "\n");
        pddlFactsPrintSet(&imp_ac, &strips->fact, " ", "", stdout);
        fprintf(stdout, "\n");
        fflush(stdout);
        */
        assert(pddlISetIsSubset(&imp_ac, &imp_min));
        assert(pddlBitsetIsSubset(&imp_ac_bs, &imp_min_bs));
        assert(pddlISetIsSubset(&dead_ac, &dead_min));
        assert(pddlBitsetIsSubset(&dead_ac_bs, &dead_min_bs));
        PDDL_SET_ISET_FOR_EACH(&dset_min, smin){
            pddl_bool_t found = pddl_false;
            PDDL_SET_ISET_FOR_EACH(&dset_ac, sac){
                if (pddlISetIsSubset(smin, sac)){
                    found = pddl_true;
                    break;
                }
            }
            assert(found);
        }

        PDDL_SET_ISET_FOR_EACH(&dset_ac, sac){
            pddl_bool_t found = pddl_false;
            PDDL_SET_ISET_FOR_EACH(&dset_min, smin){
                if (pddlISetIsSubset(smin, sac)){
                    found = pddl_true;
                    break;
                }
            }
            assert(found);
        }
    }



    pddlISetFree(&imp_min);
    pddlBitsetFree(&imp_min_bs);
    pddlISetFree(&dead_min);
    pddlBitsetFree(&dead_min_bs);
    pddlSetISetFree(&dset_min);
    pddlISetFree(&bs_imp_min);
    pddlBitsetFree(&bs_imp_min_bs);
    pddlISetFree(&bs_dead_min);
    pddlBitsetFree(&bs_dead_min_bs);
    pddlSetISetFree(&bs_dset_min);

    pddlISetFree(&imp_ac);
    pddlBitsetFree(&imp_ac_bs);
    pddlISetFree(&dead_ac);
    pddlBitsetFree(&dead_ac_bs);
    pddlSetISetFree(&dset_ac);
    pddlISetFree(&bs_imp_ac);
    pddlBitsetFree(&bs_imp_ac_bs);
    pddlISetFree(&bs_dead_ac);
    pddlBitsetFree(&bs_dead_ac_bs);
    pddlSetISetFree(&bs_dset_ac);

    pddlBitsetFree(&Fbs);
    pddlISetFree(&sarc);
    pddlISetFree(&smin);
}

TEST_COND(disambiguation_min, disambiguation, CADICAL)
{
    pddl_disamb_t dis;
    pddlDisambInit(&dis, mg_strips.strips.fact.fact_size,
                   &mutex, &mg_strips.mg);

    disambTestMin(&dis, &mg_strips.strips, &mg_strips.strips.goal, "Goal:");

    for (int op_id = 0; op_id < mg_strips.strips.op.op_size && op_id < 300; ++op_id){
        const pddl_strips_op_t *op = mg_strips.strips.op.op[op_id];
        char header[1024];
        snprintf(header, 1024, "(%s)", op->name);
        header[1023] = 0;
        disambTestMin(&dis, &mg_strips.strips, &op->pre, header);
    }


    pddlDisambFree(&dis);
}

TEST_COND(disambiguation_min_full, disambiguation, CADICAL)
{

    pddl_disamb_t dis;
    pddlDisambInit(&dis, mg_strips.strips.fact.fact_size,
                   &mutex, &mg_strips.mg);

    disambTestMinFull(&dis, &mg_strips.strips, &mg_strips.strips.goal, "Goal:");

    for (int op_id = 0; op_id < mg_strips.strips.op.op_size && op_id < 300; op_id += 3){
        const pddl_strips_op_t *op = mg_strips.strips.op.op[op_id];
        char header[1024];
        snprintf(header, 1024, "(%s)", op->name);
        header[1023] = 0;
        disambTestMinFull(&dis, &mg_strips.strips, &op->pre, header);
    }


    pddlDisambFree(&dis);
}

/** Adds a mutex group consisting of the facts from, ..., to */
static void exAddMGroup(pddl_mgroups_t *mgs,
                        int from,
                        int to,
                        pddl_bool_t is_exactly_one)
{
    PDDL_ISET(set);
    for (int fact = from; fact <= to; ++fact)
        pddlISetAdd(&set, fact);
    pddl_mgroup_t *mg = pddlMGroupsAdd(mgs, &set);
    mg->is_exactly_one = is_exactly_one;
    pddlISetFree(&set);
}

static void exAddMutex(pddl_mutex_pairs_t *mutex, int f1, int f2)
{
    int ret = pddlMutexPairsAdd(mutex, f1, f2);
    assert(ret == 0);
}

/** Adds the set of facts given as a string of (single-digit) hexadecimal
 *  numbers. */
static void exSet(pddl_iset_t *set, const char *facts)
{
    for (const char *c = facts; *c != 0x0; ++c)
        pddlISetAdd(set, (*c >= 'a' ? *c - 'a' + 10 : *c - '0'));
}

/** Checks that ss contains exactly the sets described by the
 *  space-separated list of sets, each in the format of exSet(). */
static void exCheckSets(pddl_set_iset_t *ss, const char *desc)
{
    // Indexes of the sets from ss that were found in the list
    PDDL_ISET(found);
    char buf[128];
    assert(strlen(desc) < sizeof(buf));
    strcpy(buf, desc);
    for (char *tok = strtok(buf, " "); tok != NULL; tok = strtok(NULL, " ")){
        PDDL_ISET(set);
        exSet(&set, tok);
        int idx = pddlSetISetFind(ss, &set);
        assert(idx >= 0 && idx < pddlSetISetSize(ss));
        // Each set must be listed only once
        assert(!pddlISetIn(idx, &found));
        pddlISetAdd(&found, idx);
        pddlISetFree(&set);
    }
    // Every set from ss must be listed
    assert(pddlISetSize(&found) == pddlSetISetSize(ss));
    pddlISetFree(&found);
}

struct ex_expected {
    pddl_bool_t is_dead;
    pddl_bool_t disambiguated;
    const char *implied;
    const char *dead;
    /** Expected .disamb without .only_nontrivial */
    const char *disamb;
    /** Expected .disamb with .only_nontrivial */
    const char *disamb_nontrivial;
};

/** Disambiguates ps_desc with and without .only_nontrivial and compares the
 *  results with the expected ones. */
static void exCheck(pddl_disamb_t *dis,
                    pddl_disamb_alg_t alg,
                    const char *ps_desc,
                    pddl_bool_t only_disjoint_mgroups,
                    struct ex_expected expected)
{
    PDDL_ISET(ps);
    PDDL_ISET(exp_implied);
    PDDL_ISET(exp_dead);
    exSet(&ps, ps_desc);
    exSet(&exp_implied, expected.implied);
    exSet(&exp_dead, expected.dead);

    for (int only_nontrivial = 0; only_nontrivial < 2; ++only_nontrivial){
        PDDL_ISET(implied);
        PDDL_ISET(dead);
        pddl_set_iset_t dset;
        pddlSetISetInit(&dset);
        pddl_disamb_args_t args = {
            .ps = &ps,
            .alg = alg,
            .only_disjoint_mgroups = only_disjoint_mgroups,
            .only_nontrivial = only_nontrivial,
        };
        pddl_disamb_result_t res = {
            .implied_facts = &implied,
            .dead_facts = &dead,
            .disamb = &dset,
        };
        pddlDisamb(dis, &args, &res);
        assert(res.is_dead == expected.is_dead);
        assert(res.disambiguated == expected.disambiguated);
        assert(pddlISetEq(&implied, &exp_implied));
        assert(pddlISetEq(&dead, &exp_dead));
        if (only_nontrivial){
            exCheckSets(&dset, expected.disamb_nontrivial);
        }else{
            exCheckSets(&dset, expected.disamb);
        }
        pddlSetISetFree(&dset);
        pddlISetFree(&implied);
        pddlISetFree(&dead);
    }

    pddlISetFree(&ps);
    pddlISetFree(&exp_implied);
    pddlISetFree(&exp_dead);
}

static void disambNontrivialEx(pddl_disamb_alg_t alg)
{
    pddl_mgroups_t mgs;
    pddl_mutex_pairs_t mx;
    pddl_disamb_t dis;

    // Five exactly-one mutex groups, and the pair {5, 8} that comes from
    // a mutex group that is not exactly-one
    pddlMGroupsInitEmpty(&mgs);
    exAddMGroup(&mgs, 0, 2, pddl_true);
    exAddMGroup(&mgs, 3, 5, pddl_true);
    exAddMGroup(&mgs, 6, 7, pddl_true);
    exAddMGroup(&mgs, 8, 9, pddl_true);
    exAddMGroup(&mgs, 10, 11, pddl_true);
    PDDL_ISET(pair);
    PDDL_ISET_ADD(&pair, 5, 8);
    pddlMGroupsAdd(&mgs, &pair);
    pddlISetFree(&pair);
    pddlMutexPairsInit(&mx, 12);
    exAddMutex(&mx, 0, 10);
    exAddMutex(&mx, 3, 10);
    exAddMutex(&mx, 4, 10);
    int ret = pddlDisambInit(&dis, 12, &mx, &mgs);
    assert(ret == 0);

    // {8, 9} is reduced only by propagation from {3, 4, 5}
    exCheck(&dis, alg, "a", pddl_false, (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "59a",
                .dead = "0348b",
                .disamb = "12 5 67 9 a",
                .disamb_nontrivial = "12 5 9 a" });
    exCheck(&dis, alg, "a", pddl_true, (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "59",
                .dead = "0348",
                .disamb = "12 5 67 9",
                .disamb_nontrivial = "12 5 9" });
    // Nothing is reduced
    exCheck(&dis, alg, "", pddl_false, (struct ex_expected){
                .implied = "",
                .dead = "",
                .disamb = "012 345 67 89 ab",
                .disamb_nontrivial = "" });
    // Dead input
    exCheck(&dis, alg, "0a", pddl_false, (struct ex_expected){
                .is_dead = pddl_true,
                .disambiguated = pddl_true,
                .implied = "",
                .dead = "0123456789ab",
                .disamb = "",
                .disamb_nontrivial = "" });
    pddlDisambFree(&dis);
    pddlMutexPairsFree(&mx);
    pddlMGroupsFree(&mgs);

    // {0, 1, 2} is reduced to {1, 2}, which is also a mutex group that is not
    // reduced. The set is still a non-trivial disambiguation of {0, 1, 2}.
    pddlMGroupsInitEmpty(&mgs);
    exAddMGroup(&mgs, 0, 2, pddl_true);
    exAddMGroup(&mgs, 1, 2, pddl_true);
    exAddMGroup(&mgs, 3, 4, pddl_true);
    pddlMutexPairsInit(&mx, 5);
    exAddMutex(&mx, 0, 3);
    ret = pddlDisambInit(&dis, 5, &mx, &mgs);
    assert(ret == 0);
    exCheck(&dis, alg, "3", pddl_false, (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "3",
                .dead = "04",
                .disamb = "12 3",
                .disamb_nontrivial = "12 3" });
    pddlDisambFree(&dis);
    pddlMutexPairsFree(&mx);
    pddlMGroupsFree(&mgs);
}

/*
 * Hand-made examples: exact results of the arc consistency algorithm with and
 * without .only_nontrivial.
 */
TEST_ONCE(disamb_nontrivial_ex)
{
    disambNontrivialEx(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_nontrivial_ex but with the minimal algorithm.
 */
TEST_COND(disamb_nontrivial_ex_min, disamb_nontrivial_ex, CADICAL)
{
    disambNontrivialEx(PDDL_DISAMB_MINIMAL);
}

/** Returns true if set is equal to some mutex group from mgs. */
static pddl_bool_t isMGroup(const pddl_set_iset_t *mgs, const pddl_iset_t *set)
{
    return pddlSetISetContains(mgs, set);
}

/** Returns true if set is a proper subset of some mutex group from mgs. */
static pddl_bool_t isProperSubsetOfMGroup(const pddl_set_iset_t *mgs,
                                          const pddl_iset_t *set)
{
    PDDL_SET_ISET_FOR_EACH(mgs, mg){
        if (pddlISetSize(set) < pddlISetSize(mg) && pddlISetIsSubset(set, mg))
            return pddl_true;
    }
    return pddl_false;
}

/** Compares the outputs with and without .only_nontrivial for the set F. */
static void disambTestNontrivial(pddl_disamb_t *dis,
                                 pddl_disamb_alg_t alg,
                                 const pddl_iset_t *F,
                                 pddl_bool_t only_disjoint_mgroups)
{
    // Collect mutex groups that are selected for the disambiguation
    pddl_set_iset_t selected;
    pddlSetISetInit(&selected);
    for (int mgi = 0; mgi < dis->mgroup_size; ++mgi){
        PDDL_ISET(mg);
        pddlBitsetToISet(&dis->mgroup[mgi].fact, &mg);
        if (!only_disjoint_mgroups || pddlISetIsDisjoint(&mg, F))
            pddlSetISetAdd(&selected, &mg);
        pddlISetFree(&mg);
    }

    // Index 0: without .only_nontrivial, 1: with .only_nontrivial
    pddl_iset_t implied[2];
    pddl_bitset_t implied_bs[2];
    pddl_iset_t dead[2];
    pddl_bitset_t dead_bs[2];
    pddl_set_iset_t dset[2];
    pddl_disamb_result_t res[2];
    for (int i = 0; i < 2; ++i){
        pddlISetInit(&implied[i]);
        pddlBitsetInit(&implied_bs[i], dis->fact_size);
        pddlISetInit(&dead[i]);
        pddlBitsetInit(&dead_bs[i], dis->fact_size);
        pddlSetISetInit(&dset[i]);

        pddl_disamb_args_t args = {
            .ps = F,
            .alg = alg,
            .only_disjoint_mgroups = only_disjoint_mgroups,
            .only_nontrivial = i,
        };
        res[i] = (pddl_disamb_result_t){
            .implied_facts = &implied[i],
            .implied_facts_bs = &implied_bs[i],
            .dead_facts = &dead[i],
            .dead_facts_bs = &dead_bs[i],
            .disamb = &dset[i],
        };
        pddlDisamb(dis, &args, &res[i]);
    }

    assert(res[0].is_dead == res[1].is_dead);
    assert(res[0].disambiguated == res[1].disambiguated);
    assert(pddlISetEq(&implied[0], &implied[1]));
    assert(pddlBitsetEq(&implied_bs[0], &implied_bs[1]));
    assert(pddlISetEq(&dead[0], &dead[1]));
    assert(pddlBitsetEq(&dead_bs[0], &dead_bs[1]));

    PDDL_SET_ISET_FOR_EACH(&dset[1], set){
        assert(pddlSetISetContains(&dset[0], set));
        assert(isProperSubsetOfMGroup(&selected, set));
    }
    // Only trivial disambiguations can be left out
    PDDL_SET_ISET_FOR_EACH(&dset[0], set2){
        assert(pddlSetISetContains(&dset[1], set2)
                || isMGroup(&selected, set2));
    }

    for (int i = 0; i < 2; ++i){
        pddlISetFree(&implied[i]);
        pddlBitsetFree(&implied_bs[i]);
        pddlISetFree(&dead[i]);
        pddlBitsetFree(&dead_bs[i]);
        pddlSetISetFree(&dset[i]);
    }
    pddlSetISetFree(&selected);
}

static void disambTestNontrivialTask(pddl_disamb_alg_t alg,
                                     int max_ops,
                                     int op_step)
{
    const pddl_strips_t *strips = &mg_strips.strips;
    pddl_disamb_t dis;
    pddlDisambInit(&dis, strips->fact.fact_size, &mutex, &mg_strips.mg);

    disambTestNontrivial(&dis, alg, &strips->goal, pddl_false);
    disambTestNontrivial(&dis, alg, &strips->goal, pddl_true);
    for (int op_id = 0; op_id < strips->op.op_size && op_id < max_ops;
            op_id += op_step){
        const pddl_iset_t *pre = &strips->op.op[op_id]->pre;
        disambTestNontrivial(&dis, alg, pre, pddl_false);
        disambTestNontrivial(&dis, alg, pre, pddl_true);
    }

    pddlDisambFree(&dis);
}

/*
 * With .only_nontrivial, exactly the trivial disambiguations are left out, and
 * the other outputs do not change. Uses the arc consistency algorithm.
 */
TEST(disamb_nontrivial, disamb_root)
{
    disambTestNontrivialTask(PDDL_DISAMB_ARC_CONSISTENCY, 500, 1);
}

/*
 * Same as disamb_nontrivial but with the minimal algorithm.
 */
TEST_COND(disamb_nontrivial_min, disambiguation_min, CADICAL)
{
    disambTestNontrivialTask(PDDL_DISAMB_MINIMAL, 300, 3);
}
