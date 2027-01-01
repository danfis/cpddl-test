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

/** Disambiguates the goal and prints all implied facts, i.e., also those that
 *  are already in the goal, and the disambiguations of all mutex groups. */
static void disambGoal(pddl_disamb_alg_t alg)
{
    const pddl_strips_t *strips = &mg_strips.strips;
    pddl_disamb_t dis;
    pddlDisambInit(&dis, strips->fact.fact_size, &mutex, &mg_strips.mg);

    PDDL_ISET(implied);
    pddl_set_iset_t disamb;
    pddlSetISetInit(&disamb);
    pddl_disamb_args_t args = {
        .ps = &strips->goal,
        .alg = alg,
    };
    pddl_disamb_result_t res = {
        .implied_facts = &implied,
        .disamb = &disamb,
    };
    pddlDisamb(&dis, &args, &res);

    printf("Goal:");
    pddlFactsPrintSet(&strips->goal, &strips->fact, " ", "", stdout);
    printf("\n");
    if (res.is_dead){
        printf("Dead\n");
    }else{
        printf("Implied facts:");
        pddlFactsPrintSet(&implied, &strips->fact, " ", "", stdout);
        printf("\n");
        printf("Disambiguations:\n");
        PDDL_SET_ISET_FOR_EACH(&disamb, set){
            printf(" ");
            pddlFactsPrintSet(set, &strips->fact, " ", "", stdout);
            printf("\n");
        }
    }

    pddlSetISetFree(&disamb);
    pddlISetFree(&implied);
    pddlDisambFree(&dis);
}

/*
 * Implied facts and disambiguations of all mutex groups obtained from the
 * goal with the arc consistency algorithm.
 */
TEST(disamb_goal, disamb_root)
{
    disambGoal(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_goal but with the minimal algorithm.
 */
TEST_COND(disamb_goal_min, disambiguation_min, CADICAL)
{
    disambGoal(PDDL_DISAMB_MINIMAL);
}

/** Adds the set of facts given as a string of (single-digit) hexadecimal
 *  numbers. */
static void exSet(pddl_iset_t *set, const char *facts)
{
    for (const char *c = facts; *c != 0x0; ++c)
        pddlISetAdd(set, (*c >= 'a' ? *c - 'a' + 10 : *c - '0'));
}

/** Initializes the disambiguation of a hand-made example.
 *  exactly_one, alive_exactly_one, and other are space-separated lists of mutex
 *  groups that are exactly-one in all reachable states, only in alive states,
 *  and that are not exactly-one, respectively. mutex is a space-separated list
 *  of mutex pairs. Sets of facts are in the format of exSet(). */
static void exInitAlive(pddl_disamb_t *dis,
                        int fact_size,
                        const char *exactly_one,
                        const char *alive_exactly_one,
                        const char *other,
                        const char *mutex)
{
    char buf[128];
    pddl_mgroups_t mgs;
    pddlMGroupsInitEmpty(&mgs);
    const char *groups[3] = { exactly_one, alive_exactly_one, other };
    for (int i = 0; i < 3; ++i){
        assert(strlen(groups[i]) < sizeof(buf));
        strcpy(buf, groups[i]);
        for (char *t = strtok(buf, " "); t != NULL; t = strtok(NULL, " ")){
            PDDL_ISET(set);
            exSet(&set, t);
            pddl_mgroup_t *mg = pddlMGroupsAdd(&mgs, &set);
            mg->is_fw_exactly_one = (i == 0);
            mg->is_alive_exactly_one = (i <= 1);
            pddlISetFree(&set);
        }
    }

    pddl_mutex_pairs_t mx;
    pddlMutexPairsInit(&mx, fact_size);
    assert(strlen(mutex) < sizeof(buf));
    strcpy(buf, mutex);
    for (char *t = strtok(buf, " "); t != NULL; t = strtok(NULL, " ")){
        PDDL_ISET(set);
        exSet(&set, t);
        // The set has only one element for a pair of the same facts
        int size = pddlISetSize(&set);
        assert(size == 1 || size == 2);
        int ret = pddlMutexPairsAdd(&mx, pddlISetGet(&set, 0),
                                    pddlISetGet(&set, size - 1));
        assert(ret == 0);
        pddlISetFree(&set);
    }

    int ret = pddlDisambInit(dis, fact_size, &mx, &mgs);
    assert(ret == 0);
    pddlMutexPairsFree(&mx);
    pddlMGroupsFree(&mgs);
}

/** Same as exInitAlive() but without mutex groups that are exactly-one only in
 *  alive states. */
static void exInit(pddl_disamb_t *dis,
                   int fact_size,
                   const char *exactly_one,
                   const char *other,
                   const char *mutex)
{
    exInitAlive(dis, fact_size, exactly_one, "", other, mutex);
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

/** Input of a hand-made example. Sets are in the format of exSet(). */
struct ex_input {
    const char *ps;
    /** Not used if NULL */
    const char *ps_false;
    /** .ps_false_if_mutex_with, not used if NULL */
    const char *ps_false_if_mutex_with;
    pddl_bool_t only_disjoint_mgroups;
    pddl_bool_t only_fw_mgroups;
    /** If true, no mutex group is selected */
    pddl_bool_t select_no_mgroup;
};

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

/** Runs one variant of the example, see exCheck(). */
static void exCheckVariant(pddl_disamb_t *dis,
                           pddl_disamb_alg_t alg,
                           struct ex_input input,
                           struct ex_expected expected,
                           pddl_bool_t only_nontrivial,
                           pddl_bool_t use_bitsets,
                           pddl_bool_t null_as_empty)
{
    // Input sets: .ps, .ps_false, .ps_false_if_mutex_with
    const char *desc[3] = {
        input.ps, input.ps_false, input.ps_false_if_mutex_with
    };
    pddl_iset_t set[3];
    pddl_bitset_t bitset[3];
    const pddl_iset_t *set_arg[3] = { NULL, NULL, NULL };
    const pddl_bitset_t *bitset_arg[3] = { NULL, NULL, NULL };
    for (int i = 0; i < 3; ++i){
        pddlISetInit(&set[i]);
        pddlBitsetInit(&bitset[i], dis->fact_size);
        if (desc[i] != NULL)
            exSet(&set[i], desc[i]);
        pddlBitsetOrISet(&bitset[i], &set[i]);
        if (desc[i] == NULL && !null_as_empty)
            continue;
        if (use_bitsets){
            bitset_arg[i] = &bitset[i];
        }else{
            set_arg[i] = &set[i];
        }
    }

    PDDL_ISET(empty);
    pddl_disamb_args_t args = {
        .ps = set_arg[0],
        .bps = bitset_arg[0],
        .ps_false = set_arg[1],
        .bps_false = bitset_arg[1],
        .ps_false_if_mutex_with = set_arg[2],
        .bps_false_if_mutex_with = bitset_arg[2],
        .alg = alg,
        .mgroup_select_using_facts = (input.select_no_mgroup ? &empty : NULL),
        .only_disjoint_mgroups = input.only_disjoint_mgroups,
        .only_fw_mgroups = input.only_fw_mgroups,
        .only_nontrivial = only_nontrivial,
    };
    PDDL_ISET(implied);
    PDDL_ISET(dead);
    pddl_set_iset_t dset;
    pddlSetISetInit(&dset);
    pddl_disamb_result_t res = {
        .implied_facts = &implied,
        .dead_facts = &dead,
        .disamb = &dset,
    };
    pddlDisamb(dis, &args, &res);

    PDDL_ISET(exp_implied);
    PDDL_ISET(exp_dead);
    exSet(&exp_implied, expected.implied);
    exSet(&exp_dead, expected.dead);
    assert(res.is_dead == expected.is_dead);
    assert(res.disambiguated == expected.disambiguated);
    assert(pddlISetEq(&implied, &exp_implied));
    assert(pddlISetEq(&dead, &exp_dead));
    if (only_nontrivial){
        exCheckSets(&dset, expected.disamb_nontrivial);
    }else{
        exCheckSets(&dset, expected.disamb);
    }

    pddlISetFree(&exp_implied);
    pddlISetFree(&exp_dead);
    pddlSetISetFree(&dset);
    pddlISetFree(&implied);
    pddlISetFree(&dead);
    for (int i = 0; i < 3; ++i){
        pddlISetFree(&set[i]);
        pddlBitsetFree(&bitset[i]);
    }
}

/** Compares the results of the disambiguation with the expected ones in all
 *  combinations of these variants, which must not differ:
 *  - with and without .only_nontrivial (except for .disamb);
 *  - with the input given as sets and as bitsets;
 *  - with the unused inputs set to NULL and to an empty set. */
static void exCheck(pddl_disamb_t *dis,
                    pddl_disamb_alg_t alg,
                    struct ex_input input,
                    struct ex_expected expected)
{
    for (int v = 0; v < 8; ++v){
        exCheckVariant(dis, alg, input, expected,
                       (v & 1) != 0, (v & 2) != 0, (v & 4) != 0);
    }
}

/** Checks that the input is detected as dead and dead_facts are exactly all
 *  facts of the selected mutex groups. */
static void exCheckDead(pddl_disamb_t *dis,
                        pddl_disamb_alg_t alg,
                        struct ex_input input,
                        const char *dead_facts)
{
    exCheck(dis, alg, input, (struct ex_expected){
                .is_dead = pddl_true,
                .disambiguated = pddl_true,
                .implied = "",
                .dead = dead_facts,
                .disamb = "",
                .disamb_nontrivial = "" });
}

/** Five exactly-one mutex groups, and the pair {5, 8} that comes from a mutex
 *  group that is not exactly-one. */
static void exInitFiveMGroups(pddl_disamb_t *dis)
{
    exInit(dis, 12, "012 345 67 89 ab", "58", "0a 3a 4a");
}

static void disambNontrivialEx(pddl_disamb_alg_t alg)
{
    pddl_disamb_t dis;
    exInitFiveMGroups(&dis);

    // {8, 9} is reduced only by propagation from {3, 4, 5}
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "a" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "59a",
                .dead = "0348b",
                .disamb = "12 5 67 9 a",
                .disamb_nontrivial = "12 5 9 a" });
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "a", .only_disjoint_mgroups = pddl_true },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "59",
                .dead = "0348",
                .disamb = "12 5 67 9",
                .disamb_nontrivial = "12 5 9" });
    // Nothing is reduced
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "" },
            (struct ex_expected){
                .implied = "",
                .dead = "",
                .disamb = "012 345 67 89 ab",
                .disamb_nontrivial = "" });
    // Dead input
    exCheckDead(&dis, alg, (struct ex_input){ .ps = "0a" }, "0123456789ab");
    pddlDisambFree(&dis);

    // {0, 1, 2} is reduced to {1, 2}, which is also a mutex group that is not
    // reduced. The set is still a non-trivial disambiguation of {0, 1, 2}.
    exInit(&dis, 5, "012 12 34", "", "03");
    assert(!pddlDisambHasAliveOnlyMGroup(&dis));
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "3" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "3",
                .dead = "04",
                .disamb = "12 3",
                .disamb_nontrivial = "12 3" });
    pddlDisambFree(&dis);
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

/** Checks the task where the fact 3 is unreachable. */
static void unreachableExCheck(pddl_disamb_t *dis, pddl_disamb_alg_t alg)
{
    struct ex_expected exp = {
        .disambiguated = pddl_true,
        .implied = "256",
        .dead = "01347",
        .disamb = "2 5 6",
        .disamb_nontrivial = "2 5 6",
    };
    exCheck(dis, alg, (struct ex_input){ .ps = "6" }, exp);
    // Assuming that the fact 1 is false must not make the result weaker
    exCheck(dis, alg, (struct ex_input){ .ps = "6", .ps_false = "1" }, exp);

    // The unreachable fact is removed even if the input is empty
    exCheck(dis, alg,
            (struct ex_input){ .ps = "" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "",
                .dead = "3",
                .disamb = "012 45 67",
                .disamb_nontrivial = "012" });
    exCheck(dis, alg,
            (struct ex_input){ .ps = "", .ps_false = "14" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "5",
                .dead = "134",
                .disamb = "02 5 67",
                .disamb_nontrivial = "02 5" });

    // Input with the unreachable fact is dead
    exCheckDead(dis, alg, (struct ex_input){ .ps = "3" }, "01234567");
    exCheckDead(dis, alg,
                (struct ex_input){ .ps = "3",
                                   .only_disjoint_mgroups = pddl_true },
                "4567");
    // Without mutex groups, only the facts assumed to be false are checked,
    // and an empty .ps_false_if_mutex_with does not give any
    exCheck(dis, alg,
            (struct ex_input){ .ps = "3", .select_no_mgroup = pddl_true },
            (struct ex_expected){
                .implied = "",
                .dead = "",
                .disamb = "",
                .disamb_nontrivial = "" });
}

static void disambUnreachableEx(pddl_disamb_alg_t alg)
{
    pddl_disamb_t dis;
    exInit(&dis, 8, "0123 45 67", "", "33 06 46 15");
    unreachableExCheck(&dis, alg);
    pddlDisambFree(&dis);

    exInit(&dis, 8, "0123 45 67", "", "06 46 15");
    pddlDisambAddMutex(&dis, 3, 3);
    unreachableExCheck(&dis, alg);
    pddlDisambFree(&dis);
}

/*
 * Hand-made example with a fact that is mutex with itself, i.e., unreachable.
 */
TEST_ONCE(disamb_unreachable_ex)
{
    disambUnreachableEx(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_unreachable_ex but with the minimal algorithm.
 */
TEST_COND(disamb_unreachable_ex_min, disamb_unreachable_ex, CADICAL)
{
    disambUnreachableEx(PDDL_DISAMB_MINIMAL);
}

static void disambFalseEx(pddl_disamb_alg_t alg)
{
    pddl_disamb_t dis;
    exInitFiveMGroups(&dis);

    // {8, 9} is reduced only by propagation from {3, 4, 5}
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "", .ps_false = "34" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "59",
                .dead = "348",
                .disamb = "012 5 67 9 ab",
                .disamb_nontrivial = "5 9" });
    // The input set and the false facts are combined
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "a", .ps_false = "1" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "259a",
                .dead = "01348b",
                .disamb = "2 5 67 9 a",
                .disamb_nontrivial = "2 5 9 a" });
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "6", .ps_false = "7" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "6",
                .dead = "7",
                .disamb = "012 345 6 89 ab",
                .disamb_nontrivial = "6" });

    // All facts of a mutex group are false
    exCheckDead(&dis, alg,
                (struct ex_input){ .ps = "", .ps_false = "345" },
                "0123456789ab");
    // The same fact is assumed to be both true and false
    exCheckDead(&dis, alg,
                (struct ex_input){ .ps = "6", .ps_false = "6" },
                "0123456789ab");
    exCheckDead(&dis, alg,
                (struct ex_input){ .ps = "6",
                                   .ps_false = "6",
                                   .only_disjoint_mgroups = pddl_true },
                "01234589ab");
    exCheckDead(&dis, alg,
                (struct ex_input){ .ps = "6",
                                   .ps_false = "6",
                                   .select_no_mgroup = pddl_true },
                "");
    pddlDisambFree(&dis);
}

/*
 * Hand-made example: exact results with facts assumed to be false.
 */
TEST_ONCE(disamb_false_ex)
{
    disambFalseEx(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_false_ex but with the minimal algorithm.
 */
TEST_COND(disamb_false_ex_min, disamb_false_ex, CADICAL)
{
    disambFalseEx(PDDL_DISAMB_MINIMAL);
}

static void disambFalseIfMutexEx(pddl_disamb_alg_t alg)
{
    // The operator changes the variable {5, 6} from 5 to 6, i.e.,
    // pre(o) = {5}, and add(o) = res(o) = {6}.
    // It does not change X = {0, 1, 2} and Y = {3, 4}.
    pddl_disamb_t dis;
    exInit(&dis, 7, "012 34 56", "", "05 16 23");

    // Disambiguation from pre(o)
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "5", .only_disjoint_mgroups = pddl_true },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "",
                .dead = "0",
                .disamb = "12 34",
                .disamb_nontrivial = "12" });
    // Disambiguation from res(o)
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "6", .only_disjoint_mgroups = pddl_true },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "",
                .dead = "1",
                .disamb = "02 34",
                .disamb_nontrivial = "02" });
    // Combination of pre(o) and add(o)
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "5",
                               .ps_false_if_mutex_with = "6",
                               .only_disjoint_mgroups = pddl_true },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "24",
                .dead = "013",
                .disamb = "2 4",
                .disamb_nontrivial = "2 4" });
    // The fact 5 is mutex with 6, but it must not be assumed to be false,
    // because it is only in a mutex group that intersects add(o)
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "5", .ps_false_if_mutex_with = "6" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "245",
                .dead = "0136",
                .disamb = "2 4 5",
                .disamb_nontrivial = "2 4 5" });
    // Union of both kinds of false facts
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "",
                               .ps_false = "0",
                               .ps_false_if_mutex_with = "6" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "24",
                .dead = "013",
                .disamb = "2 4 56",
                .disamb_nontrivial = "2 4" });

    // The input contains the fact 1, which is assumed to be false
    exCheckDead(&dis, alg,
                (struct ex_input){ .ps = "1", .ps_false_if_mutex_with = "6" },
                "0123456");
    exCheckDead(&dis, alg,
                (struct ex_input){ .ps = "1",
                                   .ps_false_if_mutex_with = "6",
                                   .only_disjoint_mgroups = pddl_true },
                "3456");
    exCheckDead(&dis, alg,
                (struct ex_input){ .ps = "1",
                                   .ps_false_if_mutex_with = "6",
                                   .select_no_mgroup = pddl_true },
                "");
    pddlDisambFree(&dis);
}

/*
 * Hand-made example: exact results of the disambiguation of an operator from
 * its precondition, from its residual set, and from the precondition combined
 * with the add effect (.ps_false_if_mutex_with).
 */
TEST_ONCE(disamb_false_if_mutex_ex)
{
    disambFalseIfMutexEx(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_false_if_mutex_ex but with the minimal algorithm.
 */
TEST_COND(disamb_false_if_mutex_ex_min, disamb_false_if_mutex_ex, CADICAL)
{
    disambFalseIfMutexEx(PDDL_DISAMB_MINIMAL);
}

static void disambOnlyFwEx(pddl_disamb_alg_t alg)
{
    // Same as disambFalseIfMutexEx(), but {0, 1, 2} is exactly-one only in
    // alive states
    pddl_disamb_t dis;
    exInitAlive(&dis, 7, "34 56", "012", "", "05 16 23");
    assert(pddlDisambHasAliveOnlyMGroup(&dis));

    // By default, {0, 1, 2} is used as any other exactly-one mutex group
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "5",
                               .ps_false_if_mutex_with = "6",
                               .only_disjoint_mgroups = pddl_true },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "24",
                .dead = "013",
                .disamb = "2 4",
                .disamb_nontrivial = "2 4" });
    // Nothing can be found without it
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "5",
                               .ps_false_if_mutex_with = "6",
                               .only_disjoint_mgroups = pddl_true,
                               .only_fw_mgroups = pddl_true },
            (struct ex_expected){
                .implied = "",
                .dead = "",
                .disamb = "34",
                .disamb_nontrivial = "" });

    // The fact 1 is mutex with 6, so it is assumed to be false, but only if
    // {0, 1, 2} is allowed to be used
    exCheckDead(&dis, alg,
                (struct ex_input){ .ps = "1", .ps_false_if_mutex_with = "6" },
                "0123456");
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "1",
                               .ps_false_if_mutex_with = "6",
                               .only_fw_mgroups = pddl_true },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "5",
                .dead = "6",
                .disamb = "34 5",
                .disamb_nontrivial = "5" });
    pddlDisambFree(&dis);

    // All mutex groups are exactly-one only in alive states
    exInitAlive(&dis, 5, "", "012 34", "", "03 13");
    assert(pddlDisambHasAliveOnlyMGroup(&dis));
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "3" },
            (struct ex_expected){
                .disambiguated = pddl_true,
                .implied = "23",
                .dead = "014",
                .disamb = "2 3",
                .disamb_nontrivial = "2 3" });
    exCheck(&dis, alg,
            (struct ex_input){ .ps = "3", .only_fw_mgroups = pddl_true },
            (struct ex_expected){
                .implied = "",
                .dead = "",
                .disamb = "",
                .disamb_nontrivial = "" });
    pddlDisambFree(&dis);

    // There is no mutex group that can be disambiguated
    pddl_mgroups_t mgs;
    pddlMGroupsInitEmpty(&mgs);
    pddl_mutex_pairs_t mx;
    pddlMutexPairsInit(&mx, 5);
    int ret = pddlDisambInit(&dis, 5, &mx, &mgs);
    assert(ret == -1);
    assert(!pddlDisambHasAliveOnlyMGroup(&dis));
    pddlDisambFree(&dis);
    pddlMutexPairsFree(&mx);
    pddlMGroupsFree(&mgs);
}

/*
 * Hand-made examples: mutex groups that are exactly-one only in alive states
 * are used by default, and they are completely disregarded with
 * .only_fw_mgroups, including .ps_false_if_mutex_with.
 */
TEST_ONCE(disamb_only_fw_ex)
{
    disambOnlyFwEx(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_only_fw_ex but with the minimal algorithm.
 */
TEST_COND(disamb_only_fw_ex_min, disamb_only_fw_ex, CADICAL)
{
    disambOnlyFwEx(PDDL_DISAMB_MINIMAL);
}

/*
 * .ps_false and .bps_false must not be both non-NULL.
 */
TEST_PANIC_ONCE(disamb_panic_ps_false)
{
    pddl_disamb_t dis;
    exInit(&dis, 4, "01 23", "", "");
    PDDL_ISET(set);
    PDDL_BITSET(bitset, 4);
    pddl_disamb_args_t args = {
        .ps = &set,
        .ps_false = &set,
        .bps_false = &bitset,
    };
    pddl_disamb_result_t res = PDDL_DISAMB_RESULT_INIT;
    pddlDisamb(&dis, &args, &res);
}

/*
 * .ps_false_if_mutex_with and .bps_false_if_mutex_with must not be both
 * non-NULL.
 */
TEST_PANIC_ONCE(disamb_panic_ps_false_if_mutex_with)
{
    pddl_disamb_t dis;
    exInit(&dis, 4, "01 23", "", "");
    PDDL_ISET(set);
    PDDL_BITSET(bitset, 4);
    pddl_disamb_args_t args = {
        .ps = &set,
        .ps_false_if_mutex_with = &set,
        .bps_false_if_mutex_with = &bitset,
    };
    pddl_disamb_result_t res = PDDL_DISAMB_RESULT_INIT;
    pddlDisamb(&dis, &args, &res);
}

/** Calls pddlDisamb() that extends dset, and checks its outputs.
 *  exp_ids is a list of the sets whose IDs must be output, and exp_dset is a
 *  list of all sets in dset after the call, see exCheckSets(). */
static void idsExCheck(pddl_disamb_t *dis,
                       pddl_disamb_alg_t alg,
                       const char *ps_desc,
                       pddl_bool_t only_nontrivial,
                       int min_size,
                       pddl_set_iset_t *dset,
                       const char *exp_ids,
                       const char *exp_dset)
{
    PDDL_ISET(ps);
    exSet(&ps, ps_desc);
    pddl_disamb_args_t args = {
        .ps = &ps,
        .alg = alg,
        .only_nontrivial = only_nontrivial,
        .disamb_min_size = min_size,
    };
    PDDL_ISET(ids);
    PDDL_ISET(implied);
    PDDL_ISET(dead);
    pddl_disamb_result_t res = {
        .implied_facts = &implied,
        .disamb = dset,
        .disamb_ids = &ids,
        .dead_facts = &dead,
    };
    pddlDisamb(dis, &args, &res);
    exCheckSets(dset, exp_dset);

    pddl_set_iset_t output;
    pddlSetISetInit(&output);
    PDDL_ISET_FOR_EACH(&ids, id){
        assert(id >= 0 && id < pddlSetISetSize(dset));
        pddlSetISetAdd(&output, pddlSetISetGet(dset, id));
    }
    exCheckSets(&output, exp_ids);
    pddlSetISetFree(&output);

    // The other outputs do not depend on .only_nontrivial, .disamb_min_size,
    // and on whether the disambiguations are stored
    PDDL_ISET(exp_implied);
    PDDL_ISET(exp_dead);
    pddl_disamb_args_t args2 = { .ps = &ps, .alg = alg };
    pddl_disamb_result_t res2 = {
        .implied_facts = &exp_implied,
        .dead_facts = &exp_dead,
    };
    pddlDisamb(dis, &args2, &res2);
    assert(res.is_dead == res2.is_dead);
    assert(res.disambiguated == res2.disambiguated);
    assert(pddlISetEq(&implied, &exp_implied));
    assert(pddlISetEq(&dead, &exp_dead));

    pddlISetFree(&exp_implied);
    pddlISetFree(&exp_dead);
    pddlISetFree(&implied);
    pddlISetFree(&dead);
    pddlISetFree(&ids);
    pddlISetFree(&ps);
}

static void disambIdsEx(pddl_disamb_alg_t alg)
{
    // Disambiguations for {a} are {1,2}, {5}, {6,7}, {9}, and {a}, where only
    // {6,7} is trivial. For the empty set, all of them are trivial.
    pddl_disamb_t dis;
    exInitFiveMGroups(&dis);
    pddl_set_iset_t dset;
    pddlSetISetInit(&dset);

    idsExCheck(&dis, alg, "a", pddl_true, 3, &dset, "", "");
    idsExCheck(&dis, alg, "a", pddl_true, 2, &dset, "12", "12");
    idsExCheck(&dis, alg, "a", pddl_false, 2, &dset, "12 67", "12 67");
    // Nothing new is stored, but the ID is output again
    idsExCheck(&dis, alg, "a", pddl_true, 2, &dset, "12", "12 67");
    idsExCheck(&dis, alg, "", pddl_false, 3, &dset, "012 345",
               "12 67 012 345");
    idsExCheck(&dis, alg, "a", pddl_true, 1, &dset, "12 5 9 a",
               "12 67 012 345 5 9 a");
    idsExCheck(&dis, alg, "a", pddl_true, 0, &dset, "12 5 9 a",
               "12 67 012 345 5 9 a");
    // Dead input
    idsExCheck(&dis, alg, "0a", pddl_false, 0, &dset, "",
               "12 67 012 345 5 9 a");

    pddlSetISetFree(&dset);
    pddlDisambFree(&dis);
}

/*
 * Hand-made example: IDs of the stored disambiguations and the limit on their
 * size.
 */
TEST_ONCE(disamb_ids_ex)
{
    disambIdsEx(PDDL_DISAMB_ARC_CONSISTENCY);
}

/*
 * Same as disamb_ids_ex but with the minimal algorithm.
 */
TEST_COND(disamb_ids_ex_min, disamb_ids_ex, CADICAL)
{
    disambIdsEx(PDDL_DISAMB_MINIMAL);
}

/*
 * .disamb_ids cannot be used without .disamb.
 */
TEST_PANIC_ONCE(disamb_panic_disamb_ids)
{
    pddl_disamb_t dis;
    exInit(&dis, 4, "01 23", "", "");
    PDDL_ISET(set);
    PDDL_ISET(ids);
    pddl_disamb_args_t args = { .ps = &set };
    pddl_disamb_result_t res = { .disamb_ids = &ids };
    pddlDisamb(&dis, &args, &res);
}

/** All outputs of pddlDisamb() */
struct output {
    pddl_iset_t implied;
    pddl_bitset_t implied_bs;
    pddl_iset_t dead;
    pddl_bitset_t dead_bs;
    pddl_set_iset_t dset;
    pddl_disamb_result_t res;
};

static void outputCompute(struct output *out,
                          pddl_disamb_t *dis,
                          const pddl_disamb_args_t *args)
{
    pddlISetInit(&out->implied);
    pddlBitsetInit(&out->implied_bs, dis->fact_size);
    pddlISetInit(&out->dead);
    pddlBitsetInit(&out->dead_bs, dis->fact_size);
    pddlSetISetInit(&out->dset);
    out->res = (pddl_disamb_result_t){
        .implied_facts = &out->implied,
        .implied_facts_bs = &out->implied_bs,
        .dead_facts = &out->dead,
        .dead_facts_bs = &out->dead_bs,
        .disamb = &out->dset,
    };
    pddlDisamb(dis, args, &out->res);
}

static void outputFree(struct output *out)
{
    pddlISetFree(&out->implied);
    pddlBitsetFree(&out->implied_bs);
    pddlISetFree(&out->dead);
    pddlBitsetFree(&out->dead_bs);
    pddlSetISetFree(&out->dset);
}

static void outputAssertEq(const struct output *o1, const struct output *o2)
{
    assert(o1->res.is_dead == o2->res.is_dead);
    assert(o1->res.disambiguated == o2->res.disambiguated);
    assert(pddlISetEq(&o1->implied, &o2->implied));
    assert(pddlBitsetEq(&o1->implied_bs, &o2->implied_bs));
    assert(pddlISetEq(&o1->dead, &o2->dead));
    assert(pddlBitsetEq(&o1->dead_bs, &o2->dead_bs));
    // Both contain only unique sets, so this means they are equal
    assert(pddlSetISetSize(&o1->dset) == pddlSetISetSize(&o2->dset));
    PDDL_SET_ISET_FOR_EACH(&o1->dset, set)
        assert(pddlSetISetContains(&o2->dset, set));
}

/** Returns true if the fact is mutex with some fact from the set. Facts that
 *  are mutex with themselves are mutex with everything. */
static pddl_bool_t isMutexWithSet(const pddl_mutex_pairs_t *mx,
                                  int fact,
                                  const pddl_iset_t *set)
{
    PDDL_ISET_FOR_EACH(set, fact2){
        if (pddlMutexPairsIsMutex(mx, fact, fact2)
                || pddlMutexPairsIsMutex(mx, fact, fact)
                || pddlMutexPairsIsMutex(mx, fact2, fact2)){
            return pddl_true;
        }
    }
    return pddl_false;
}

/** Checks that using X as .ps_false_if_mutex_with is the same as
 *  using the corresponding set of false facts directly. */
static void disambTestFalseIfMutex(pddl_disamb_t *dis,
                                 const pddl_mutex_pairs_t *mx,
                                 pddl_disamb_alg_t alg,
                                 const pddl_iset_t *ps,
                                 const pddl_iset_t *X,
                                 pddl_bool_t only_disjoint_mgroups)
{
    PDDL_ISET(ps_false);
    for (int mgi = 0; mgi < dis->mgroup_size; ++mgi){
        PDDL_ISET(mg);
        pddlBitsetToISet(&dis->mgroup[mgi].fact, &mg);
        if (pddlISetIsDisjoint(&mg, X)){
            PDDL_ISET_FOR_EACH(&mg, fact){
                if (isMutexWithSet(mx, fact, X))
                    pddlISetAdd(&ps_false, fact);
            }
        }
        pddlISetFree(&mg);
    }
    PDDL_BITSET(ps_false_bs, dis->fact_size);
    pddlBitsetOrISet(&ps_false_bs, &ps_false);
    PDDL_BITSET(X_bs, dis->fact_size);
    pddlBitsetOrISet(&X_bs, X);

    struct output out[4];
    for (int i = 0; i < 4; ++i){
        pddl_disamb_args_t args = {
            .ps = ps,
            .alg = alg,
            .only_disjoint_mgroups = only_disjoint_mgroups,
        };
        if (i == 0){
            args.ps_false_if_mutex_with = X;
        }else if (i == 1){
            args.bps_false_if_mutex_with = &X_bs;
        }else if (i == 2){
            args.ps_false = &ps_false;
        }else{
            args.bps_false = &ps_false_bs;
        }
        outputCompute(&out[i], dis, &args);
    }
    for (int i = 1; i < 4; ++i)
        outputAssertEq(&out[0], &out[i]);

    for (int i = 0; i < 4; ++i)
        outputFree(&out[i]);
    pddlISetFree(&ps_false);
    pddlBitsetFree(&ps_false_bs);
    pddlBitsetFree(&X_bs);
}

static void disambTestFalseIfMutexTask(pddl_disamb_alg_t alg,
                                     int max_ops,
                                     int op_step)
{
    const pddl_strips_t *strips = &mg_strips.strips;
    pddl_disamb_t dis;
    pddlDisambInit(&dis, strips->fact.fact_size, &mutex, &mg_strips.mg);
    for (int op_id = 0; op_id < strips->op.op_size && op_id < max_ops;
            op_id += op_step){
        const pddl_strips_op_t *op = strips->op.op[op_id];
        disambTestFalseIfMutex(&dis, &mutex, alg, &op->pre, &op->add_eff,
                             pddl_false);
        disambTestFalseIfMutex(&dis, &mutex, alg, &op->pre, &op->add_eff,
                             pddl_true);
    }
    pddlDisambFree(&dis);
}

/*
 * .ps_false_if_mutex_with gives the same result as .ps_false with
 * the corresponding facts computed in the test. Uses operator preconditions
 * and add effects, and the arc consistency algorithm.
 */
TEST(disamb_false_if_mutex, disamb_root)
{
    disambTestFalseIfMutexTask(PDDL_DISAMB_ARC_CONSISTENCY, 500, 1);
}

/*
 * Same as disamb_false_if_mutex but with the minimal algorithm.
 */
TEST_COND(disamb_false_if_mutex_min, disambiguation_min, CADICAL)
{
    disambTestFalseIfMutexTask(PDDL_DISAMB_MINIMAL, 300, 3);
}

/** Checks that the combination of pre(o) and add(o) is at least as strong as
 *  the disambiguation from pre(o) and from res(o). */
static void disambTestCombineOp(pddl_disamb_t *dis,
                                const pddl_mutex_pairs_t *mx,
                                pddl_disamb_alg_t alg,
                                const pddl_fdr_vars_t *vars,
                                const pddl_fdr_op_t *op)
{
    PDDL_ISET(pre);
    PDDL_ISET(add);
    PDDL_ISET(res);
    pddlFDRPartStateToGlobalIDs(&op->pre, vars, &pre);
    pddlFDRPartStateToGlobalIDs(&op->eff, vars, &add);
    // res(o) = (pre(o) \ del(o)) + add(o)
    pddlISetUnion(&res, &add);
    for (int i = 0; i < op->pre.fact_size; ++i){
        const pddl_fdr_fact_t *f = op->pre.fact + i;
        if (!pddlFDRPartStateIsSet(&op->eff, f->var))
            pddlISetAdd(&res, vars->var[f->var].val[f->val].global_id);
    }

    if (!pddlMutexPairsIsMutexSet(mx, &add)){
        pddl_disamb_args_t args_pre = {
            .ps = &pre,
            .alg = alg,
            .only_disjoint_mgroups = pddl_true,
        };
        pddl_disamb_args_t args_res = args_pre;
        args_res.ps = &res;
        pddl_disamb_args_t args_both = args_pre;
        args_both.ps_false_if_mutex_with = &add;

        struct output out_pre, out_res, out_both;
        outputCompute(&out_pre, dis, &args_pre);
        outputCompute(&out_res, dis, &args_res);
        outputCompute(&out_both, dis, &args_both);
        if (out_pre.res.is_dead || out_res.res.is_dead)
            assert(out_both.res.is_dead);
        if (!out_both.res.is_dead){
            assert(pddlISetIsSubset(&out_pre.dead, &out_both.dead));
            assert(pddlISetIsSubset(&out_res.dead, &out_both.dead));
        }
        outputFree(&out_pre);
        outputFree(&out_res);
        outputFree(&out_both);
    }

    pddlISetFree(&pre);
    pddlISetFree(&add);
    pddlISetFree(&res);
}

static void disambTestCombineTask(pddl_disamb_alg_t alg,
                                  int max_ops,
                                  int op_step)
{
    pddl_fdr_config_t cfg = PDDL_FDR_CONFIG_INIT;
    cfg.var.alg = PDDL_FDR_VARS_ALG_LARGEST_FIRST;
    pddl_fdr_t fdr;
    int ret = pddlFDRInitFromStrips(&fdr, &C.strips, &C.mg, &C.mutex, &cfg,
                                    &C.err);
    assert(ret == 0);
    if (fdr.has_cond_eff){
        pddlFDRFree(&fdr);
        return;
    }

    pddl_mgroups_t mgs;
    pddlMGroupsInitEmpty(&mgs);
    pddlMGroupsAddFDRVars(&mgs, &fdr.var);
    pddl_mutex_pairs_t mx;
    pddlFDRMutexPairsInitCopy(&mx, &C.mutex, &fdr);
    pddlMutexPairsAddMGroups(&mx, &mgs);

    pddl_disamb_t dis;
    pddlDisambInit(&dis, fdr.var.global_id_size, &mx, &mgs);
    for (int op_id = 0; op_id < fdr.op.op_size && op_id < max_ops;
            op_id += op_step){
        disambTestCombineOp(&dis, &mx, alg, &fdr.var, fdr.op.op[op_id]);
    }

    pddlDisambFree(&dis);
    pddlMutexPairsFree(&mx);
    pddlMGroupsFree(&mgs);
    pddlFDRFree(&fdr);
}

/*
 * The disambiguation from the precondition combined with the add effect is at
 * least as strong as the disambiguation from the precondition, and from the
 * residual set. Uses the arc consistency algorithm on FDR operators.
 */
TEST(disamb_combine, disamb_root)
{
    disambTestCombineTask(PDDL_DISAMB_ARC_CONSISTENCY, 500, 1);
}

/*
 * Same as disamb_combine but with the minimal algorithm.
 */
TEST_COND(disamb_combine_min, disambiguation_min, CADICAL)
{
    disambTestCombineTask(PDDL_DISAMB_MINIMAL, 300, 3);
}
