#include "test.h"
#include "context.h"
#include <assert.h>
#include <string.h>

/** Sets facts given as a space-separated list of pairs of digits, where the
 *  first one is a variable and the second one its value */
static void exPartState(pddl_fdr_part_state_t *ps, const char *desc)
{
    for (const char *c = desc; *c != 0x0; c += (c[2] == ' ' ? 3 : 2))
        pddlFDRPartStateSet(ps, c[0] - '0', c[1] - '0');
}

static void exCheckPartState(const pddl_fdr_part_state_t *ps, const char *desc)
{
    pddl_fdr_part_state_t expected;
    pddlFDRPartStateInit(&expected);
    exPartState(&expected, desc);
    assert(pddlFDRPartStateCmp(ps, &expected) == 0);
    pddlFDRPartStateFree(&expected);
}

/** Maximum number of conditional effects in hand-made examples */
#define EX_MAX_CE 4

struct ex_op {
    const char *pre;
    const char *eff;
    /** Pairs condition, effect. The list ends with NULL. */
    const char *ce[EX_MAX_CE][2];
};

static pddl_fdr_op_t *exOpNew(const struct ex_op *ex)
{
    pddl_fdr_op_t *op = pddlFDROpNewEmpty();
    exPartState(&op->pre, ex->pre);
    exPartState(&op->eff, ex->eff);
    for (int i = 0; i < EX_MAX_CE && ex->ce[i][0] != NULL; ++i){
        pddl_fdr_op_cond_eff_t *ce = pddlFDROpAddEmptyCondEff(op);
        exPartState(&ce->pre, ex->ce[i][0]);
        exPartState(&ce->eff, ex->ce[i][1]);
    }
    return op;
}

static void exCheckOp(const pddl_fdr_op_t *op, const struct ex_op *expected)
{
    exCheckPartState(&op->pre, expected->pre);
    exCheckPartState(&op->eff, expected->eff);
    int ce_size = 0;
    while (ce_size < EX_MAX_CE && expected->ce[ce_size][0] != NULL)
        ++ce_size;
    assert(op->cond_eff_size == ce_size);
    for (int i = 0; i < ce_size; ++i){
        exCheckPartState(&op->cond_eff[i].pre, expected->ce[i][0]);
        exCheckPartState(&op->cond_eff[i].eff, expected->ce[i][1]);
    }
}

/** Checks the result of the normalization of in */
static void exNormalize(struct ex_op in, struct ex_op expected)
{
    pddl_fdr_op_t *op = exOpNew(&in);
    pddlFDROpNormalize(op);
    exCheckOp(op, &expected);
    pddlFDROpDel(op);
}

/** Checks both orders of the arguments */
static void exContradict(const char *desc1,
                         const char *desc2,
                         pddl_bool_t expected)
{
    pddl_fdr_part_state_t ps1, ps2;
    pddlFDRPartStateInit(&ps1);
    pddlFDRPartStateInit(&ps2);
    exPartState(&ps1, desc1);
    exPartState(&ps2, desc2);
    assert(!!pddlFDRPartStateContradict(&ps1, &ps2) == !!expected);
    assert(!!pddlFDRPartStateContradict(&ps2, &ps1) == !!expected);
    pddlFDRPartStateFree(&ps1);
    pddlFDRPartStateFree(&ps2);
}

/*
 * Two partial states contradict each other only if they set the same variable
 * to different values.
 */
TEST_ONCE(fdr_part_state_contradict_ex)
{
    exContradict("", "", pddl_false);
    exContradict("", "01", pddl_false);
    exContradict("01", "01", pddl_false);
    exContradict("01", "02", pddl_true);
    // Different variables
    exContradict("01", "12", pddl_false);
    exContradict("01 21", "12 32", pddl_false);
    // A subset
    exContradict("01 12 21", "12", pddl_false);
    // The first, a middle, and the last variable
    exContradict("01 12 21", "02 12 21", pddl_true);
    exContradict("01 12 21", "01 11 21", pddl_true);
    exContradict("01 12 21", "01 12 22", pddl_true);
    // Some variables must be skipped before the contradiction
    exContradict("01 11 21 41", "31 42", pddl_true);
    exContradict("01 31 41", "11 21 42", pddl_true);
}

#define UNION_VARS 4

/** Checks the iteration over variables set in at least one of two partial
 *  states given as values of all variables, where -1 means not set */
static void exVarUnion(const int *vals1, const int *vals2)
{
    pddl_fdr_part_state_t ps1, ps2;
    pddlFDRPartStateInit(&ps1);
    pddlFDRPartStateInit(&ps2);
    for (int var = 0; var < UNION_VARS; ++var){
        if (vals1[var] >= 0)
            pddlFDRPartStateSet(&ps1, var, vals1[var]);
        if (vals2[var] >= 0)
            pddlFDRPartStateSet(&ps2, var, vals2[var]);
    }

    int next = 0;
    PDDL_FDR_PART_STATE_FOR_EACH_VAR_UNION(&ps1, &ps2, var, val1, val2){
        for (; next < var; ++next)
            assert(vals1[next] < 0 && vals2[next] < 0);
        assert(var == next);
        assert(var < UNION_VARS);
        assert(val1 >= 0 || val2 >= 0);
        assert(val1 == vals1[var]);
        assert(val2 == vals2[var]);
        ++next;
    }
    for (; next < UNION_VARS; ++next)
        assert(vals1[next] < 0 && vals2[next] < 0);

    pddlFDRPartStateFree(&ps1);
    pddlFDRPartStateFree(&ps2);
}

/*
 * PDDL_FDR_PART_STATE_FOR_EACH_VAR_UNION() visits every variable set in at
 * least one of the partial states exactly once, in the ascending order, and
 * with the right values. All pairs of partial states over four variables with
 * two values are tested, including the empty ones.
 */
TEST_ONCE(fdr_part_state_var_union)
{
    int num = 1;
    for (int i = 0; i < 2 * UNION_VARS; ++i)
        num *= 3;
    for (int id = 0; id < num; ++id){
        int vals[2 * UNION_VARS];
        for (int i = 0, code = id; i < 2 * UNION_VARS; ++i, code /= 3)
            vals[i] = (code % 3) - 1;
        exVarUnion(vals, vals + UNION_VARS);
    }
}

/*
 * break and continue work in PDDL_FDR_PART_STATE_FOR_EACH_VAR_UNION() as in
 * an ordinary loop, and the macro can be nested.
 */
TEST_ONCE(fdr_part_state_var_union_control)
{
    pddl_fdr_part_state_t ps1, ps2;
    pddlFDRPartStateInit(&ps1);
    pddlFDRPartStateInit(&ps2);
    exPartState(&ps1, "00 21");
    exPartState(&ps2, "10 21 31");

    int num = 0;
    PDDL_FDR_PART_STATE_FOR_EACH_VAR_UNION(&ps1, &ps2, var, val1, val2){
        if (val1 < 0 && val2 == 0)
            continue;
        if (var == 3)
            break;
        assert(var == 0 || var == 2);
        ++num;
    }
    assert(num == 2);

    num = 0;
    int num_same = 0;
    PDDL_FDR_PART_STATE_FOR_EACH_VAR_UNION(&ps1, &ps2, var, val1, val2){
        PDDL_FDR_PART_STATE_FOR_EACH_VAR_UNION(&ps2, &ps1, var2, x2, x1){
            ++num;
            if (var == var2){
                assert(x1 == val1 && x2 == val2);
                ++num_same;
            }
        }
    }
    assert(num == 16);
    assert(num_same == 4);

    pddlFDRPartStateFree(&ps1);
    pddlFDRPartStateFree(&ps2);
}

#define EX(...) (struct ex_op){ __VA_ARGS__ }

/*
 * Normalization of hand-made operators: each rule separately, and their
 * interactions.
 */
TEST_ONCE(fdr_op_normalize_ex)
{
    // Nothing to do
    exNormalize(EX("01", "02", {{"11", "21"}}), EX("01", "02", {{"11", "21"}}));

    // Unconditional effect that is already in the precondition
    exNormalize(EX("01 11", "01 12"), EX("01 11", "12"));
    exNormalize(EX("01", "01"), EX("01", ""));

    // The condition contradicts the precondition
    exNormalize(EX("01", "11", {{"02", "21"}, {"21", "22"}}),
                EX("01", "11", {{"21", "22"}}));

    // The condition contains a fact from the precondition
    exNormalize(EX("01", "11", {{"01 21", "22"}}),
                EX("01", "11", {{"21", "22"}}));

    // Conditional effect with facts from the precondition and the condition
    exNormalize(EX("01", "", {{"11", "01 11 21"}}),
                EX("01", "", {{"11", "21"}}));
    exNormalize(EX("01", "", {{"11", "01 11"}}), EX("01", ""));

    // The other conditional effect sets the same variable to a different value,
    // but it is never applied in the same state, so their order does not matter
    exNormalize(EX("01", "", {{"11", "02"}, {"12", "01"}}),
                EX("01", "", {{"11", "02"}}));
    exNormalize(EX("01", "", {{"12", "01"}, {"11", "02"}}),
                EX("01", "", {{"11", "02"}}));

    // Conditional effects that are always applied
    exNormalize(EX("", "11", {{"", "02"}}), EX("", "02 11"));
    exNormalize(EX("31", "", {{"31", "01"}}), EX("31", "01"));
    // The order of the other ones does not change
    exNormalize(EX("", "01", {{"12", "21"}, {"", "31"}, {"11", "22"}}),
                EX("", "01 31", {{"12", "21"}, {"11", "22"}}));
    // The moved fact is in the precondition
    exNormalize(EX("01", "12", {{"", "01"}}), EX("01", "12"));
    exNormalize(EX("01", "", {{"01", "01 31"}, {"11", "01 21"}}),
                EX("01", "31", {{"11", "21"}}));
}

#define RND_VARS 3
#define RND_VALS 3

static int rnd(pddl_rand_t *rand, int size)
{
    int val = pddlRand(rand, 0, size);
    return (val < size ? val : size - 1);
}

static void rndPartState(pddl_rand_t *rand, pddl_fdr_part_state_t *ps)
{
    for (int var = 0; var < RND_VARS; ++var){
        if (rnd(rand, 5) < 2)
            pddlFDRPartStateSet(ps, var, rnd(rand, RND_VALS));
    }
}

/** Creates a random operator with at most four conditional effects */
static pddl_fdr_op_t *rndOpNew(pddl_rand_t *rand)
{
    pddl_fdr_op_t *op = pddlFDROpNewEmpty();
    rndPartState(rand, &op->pre);
    rndPartState(rand, &op->eff);
    int ce_size = rnd(rand, 5);
    for (int cei = 0; cei < ce_size; ++cei){
        pddl_fdr_op_cond_eff_t *ce = pddlFDROpAddEmptyCondEff(op);
        rndPartState(rand, &ce->pre);
        rndPartState(rand, &ce->eff);
    }
    return op;
}

/** Returns the number of states over all variables */
static int rndNumStates(void)
{
    int num_states = 1;
    for (int var = 0; var < RND_VARS; ++var)
        num_states *= RND_VALS;
    return num_states;
}

static void rndState(int state_id, int *state)
{
    for (int var = 0; var < RND_VARS; ++var, state_id /= RND_VALS)
        state[var] = state_id % RND_VALS;
}

static pddl_bool_t opIsEq(const pddl_fdr_op_t *op1, const pddl_fdr_op_t *op2)
{
    if (pddlFDRPartStateCmp(&op1->pre, &op2->pre) != 0
            || pddlFDRPartStateCmp(&op1->eff, &op2->eff) != 0
            || op1->cond_eff_size != op2->cond_eff_size){
        return pddl_false;
    }
    for (int i = 0; i < op1->cond_eff_size; ++i){
        const pddl_fdr_op_cond_eff_t *ce1 = op1->cond_eff + i;
        const pddl_fdr_op_cond_eff_t *ce2 = op2->cond_eff + i;
        if (pddlFDRPartStateCmp(&ce1->pre, &ce2->pre) != 0
                || pddlFDRPartStateCmp(&ce1->eff, &ce2->eff) != 0){
            return pddl_false;
        }
    }
    return pddl_true;
}

/** Returns true if some effects applied in the given state set the same
 *  variable to different values */
static pddl_bool_t effsContradict(const pddl_fdr_op_t *op, const int *state)
{
    for (int i = 0; i < op->cond_eff_size; ++i){
        const pddl_fdr_op_cond_eff_t *ce1 = op->cond_eff + i;
        if (!pddlFDRPartStateIsConsistentWithState(&ce1->pre, state))
            continue;
        if (pddlFDRPartStateContradict(&op->eff, &ce1->eff))
            return pddl_true;
        for (int j = 0; j < i; ++j){
            const pddl_fdr_op_cond_eff_t *ce2 = op->cond_eff + j;
            if (pddlFDRPartStateIsConsistentWithState(&ce2->pre, state)
                    && pddlFDRPartStateContradict(&ce1->eff, &ce2->eff)){
                return pddl_true;
            }
        }
    }
    return pddl_false;
}

/** Checks that both operators are applicable in the same states and lead to
 *  the same states. The resulting states are not compared if effects of op1
 *  contradict each other. Returns the number of compared states. */
static int checkOpsEquivalent(const pddl_fdr_op_t *op1,
                              const pddl_fdr_op_t *op2)
{
    int num_compared = 0;
    for (int state_id = 0; state_id < rndNumStates(); ++state_id){
        int state[RND_VARS];
        rndState(state_id, state);
        int app = pddlFDROpIsApplicable(op1, state);
        assert(!!app == !!pddlFDROpIsApplicable(op2, state));
        if (!app || effsContradict(op1, state))
            continue;
        int res1[RND_VARS], res2[RND_VARS];
        pddlFDROpApplyOnState(op1, RND_VARS, state, res1);
        pddlFDROpApplyOnState(op2, RND_VARS, state, res2);
        assert(memcmp(res1, res2, sizeof(res1)) == 0);
        ++num_compared;
    }
    return num_compared;
}

/*
 * Two random partial states contradict each other if and only if there is no
 * state consistent with both of them.
 */
TEST_ONCE(fdr_part_state_contradict_random)
{
    pddl_rand_t rand;
    pddlRandInit(&rand, 3391);
    int num[2] = { 0, 0 };
    for (int i = 0; i < 10000; ++i){
        pddl_fdr_part_state_t ps1, ps2;
        pddlFDRPartStateInit(&ps1);
        pddlFDRPartStateInit(&ps2);
        rndPartState(&rand, &ps1);
        rndPartState(&rand, &ps2);

        pddl_bool_t found = pddl_false;
        for (int id = 0; id < rndNumStates() && !found; ++id){
            int state[RND_VARS];
            rndState(id, state);
            found = pddlFDRPartStateIsConsistentWithState(&ps1, state)
                        && pddlFDRPartStateIsConsistentWithState(&ps2, state);
        }
        assert(!!pddlFDRPartStateContradict(&ps1, &ps2) == !found);
        ++num[found ? 1 : 0];

        pddlFDRPartStateFree(&ps1);
        pddlFDRPartStateFree(&ps2);
    }
    assert(num[0] > 1000 && num[1] > 1000);
    pddlRandFree(&rand);
}

/*
 * Random operators are equivalent to the normalized ones in all states where
 * their effects do not contradict each other. Normalizing them again does not
 * change anything.
 */
TEST_ONCE(fdr_op_normalize_random)
{
    pddl_rand_t rand;
    pddlRandInit(&rand, 7234);
    int num_changed = 0;
    for (int i = 0; i < 50000; ++i){
        pddl_fdr_op_t *op = rndOpNew(&rand);

        pddl_fdr_op_t *norm = pddlFDROpClone(op);
        pddlFDROpNormalize(norm);
        int num_compared = checkOpsEquivalent(op, norm);
        if (num_compared > 0 && op->cond_eff_size > 0 && !opIsEq(op, norm))
            ++num_changed;

        pddl_fdr_op_t *norm2 = pddlFDROpClone(norm);
        pddlFDROpNormalize(norm2);
        assert(opIsEq(norm, norm2));

        pddlFDROpDel(norm2);
        pddlFDROpDel(norm);
        pddlFDROpDel(op);
    }
    assert(num_changed > 10000);
    pddlRandFree(&rand);
}

/** Checks the result of remapping in after removing del_facts from a task with
 *  four variables with three values each. del_facts are given in the format of
 *  exPartState(). */
static void exRemap(const char *del_facts,
                    struct ex_op in,
                    struct ex_op expected)
{
    pddl_fdr_vars_t vars;
    memset(&vars, 0, sizeof(vars));
    for (int var = 0; var < 4; ++var)
        pddlFDRVarsAdd(&vars, 3);
    PDDL_ISET(del);
    for (const char *c = del_facts; *c != 0x0; c += (c[2] == ' ' ? 3 : 2))
        pddlISetAdd(&del, vars.var[c[0] - '0'].val[c[1] - '0'].global_id);

    pddl_fdr_op_t *op = exOpNew(&in);
    pddl_fdr_vars_remap_t remap;
    pddlFDRVarsDelFacts(&vars, &del, &remap);
    op->id = 3;
    PDDL_ISET(useless_ops);
    pddlISetAdd(&useless_ops, 1);
    pddlFDROpRemapFacts(op, &remap, &useless_ops);
    exCheckOp(op, &expected);
    // The ID is added only if there are no effects left
    pddl_bool_t is_useless = expected.eff[0] == 0x0
                                && expected.ce[0][0] == NULL;
    assert(!!pddlISetIn(3, &useless_ops) == !!is_useless);
    assert(pddlISetIn(1, &useless_ops));
    assert(pddlISetSize(&useless_ops) == (is_useless ? 2 : 1));
    pddlISetFree(&useless_ops);
    pddlFDROpDel(op);
    pddlFDRVarsRemapFree(&remap);
    pddlFDRVarsFree(&vars);
    pddlISetFree(&del);
}

/*
 * Remapping of hand-made operators after removing facts. The removed facts are
 * dropped from everywhere, and the operator is normalized.
 */
TEST_ONCE(fdr_op_remap_facts_ex)
{
    // Only values are renumbered
    exRemap("00", EX("01", "02", {{"22", "11"}}),
            EX("00", "01", {{"22", "11"}}));

    // Variable 0 has a single value left, so it is removed. Variables 1, 2, 3
    // become 0, 1, 2.
    exRemap("01 02", EX("00", "11", {{"00", "21"}}), EX("", "01 11"));
    exRemap("01 02", EX("", "11", {{"00 12", "21"}}),
            EX("", "01", {{"02", "11"}}));
    exRemap("01 02", EX("", "11", {{"21", "31"}, {"00", "20"}, {"22", "32"}}),
            EX("", "01 10", {{"11", "21"}, {"12", "22"}}));

    // The removed fact is dropped, and its variable stays in the task
    exRemap("02", EX("02 21", "11"), EX("21", "11"));
    exRemap("02", EX("", "11", {{"02", "21"}}), EX("", "11 21"));
    exRemap("02", EX("", "11", {{"02 12", "21"}}),
            EX("", "11", {{"12", "21"}}));

    // The whole variable is removed
    exRemap("00 01 02", EX("01", "11", {{"02 12", "21"}, {"02", "31"}}),
            EX("", "01 21", {{"02", "11"}}));

    // The conditional effect has no effect left
    exRemap("01 02", EX("", "11", {{"12", "00"}}), EX("", "01"));

    // The operator is normalized even without conditional effects
    exRemap("01 02", EX("12", "12 21"), EX("02", "11"));
    exRemap("01 02", EX("12", "00"), EX("02", ""));
    exRemap("01 02", EX("12", "12", {{"11", "21"}}), EX("02", ""));
    // Only the conditional effect is left
    exRemap("01 02", EX("", "", {{"12", "21"}}), EX("", "", {{"02", "11"}}));
}

/** Drops the facts for which del[var][val] is true */
static void dropFacts(pddl_fdr_part_state_t *ps,
                      pddl_bool_t del[RND_VARS][RND_VALS])
{
    for (int var = 0; var < RND_VARS; ++var){
        if (pddlFDRPartStateIsSet(ps, var)
                && del[var][pddlFDRPartStateGet(ps, var)]){
            pddlFDRPartStateUnset(ps, var);
        }
    }
}

/** Translates the state using the mapping. Returns false if the state has a
 *  removed value in a variable that has some other values left. */
static pddl_bool_t remapState(const pddl_fdr_vars_remap_t *remap,
                              pddl_bool_t del[RND_VARS][RND_VALS],
                              const int *state,
                              int *out)
{
    for (int var = 0; var < RND_VARS; ++var){
        int num_del = 0;
        for (int val = 0; val < RND_VALS; ++val)
            num_del += (del[var][val] ? 1 : 0);
        if (del[var][state[var]] && num_del < RND_VALS)
            return pddl_false;
        const pddl_fdr_val_t *val = remap->remap[var][state[var]];
        if (val != NULL)
            out[val->var_id] = val->val_id;
    }
    return pddl_true;
}

/*
 * Random operators remapped after removing random facts are equivalent to the
 * original operators from which the same facts were dropped. This is checked in
 * all states where the effects do not contradict each other.
 */
TEST_ONCE(fdr_op_remap_facts_random)
{
    pddl_rand_t rand;
    pddlRandInit(&rand, 5521);
    int num_checked = 0;
    for (int i = 0; i < 50000; ++i){
        pddl_fdr_vars_t vars;
        memset(&vars, 0, sizeof(vars));
        pddl_bool_t del[RND_VARS][RND_VALS];
        PDDL_ISET(del_facts);
        for (int var = 0; var < RND_VARS; ++var){
            pddlFDRVarsAdd(&vars, RND_VALS);
            for (int val = 0; val < RND_VALS; ++val){
                del[var][val] = rnd(&rand, 5) < 2;
                if (del[var][val])
                    pddlISetAdd(&del_facts, vars.var[var].val[val].global_id);
            }
        }

        pddl_fdr_op_t *op = rndOpNew(&rand);
        pddl_fdr_op_t *op2 = pddlFDROpClone(op);
        dropFacts(&op->pre, del);
        dropFacts(&op->eff, del);
        for (int cei = 0; cei < op->cond_eff_size; ++cei){
            dropFacts(&op->cond_eff[cei].pre, del);
            dropFacts(&op->cond_eff[cei].eff, del);
        }

        pddl_fdr_vars_remap_t remap;
        pddlFDRVarsDelFacts(&vars, &del_facts, &remap);
        pddlFDROpRemapFacts(op2, &remap, NULL);
        for (int state_id = 0; state_id < rndNumStates(); ++state_id){
            int state[RND_VARS], res[RND_VARS];
            int state2[RND_VARS], res2[RND_VARS], expected[RND_VARS];
            rndState(state_id, state);
            if (!remapState(&remap, del, state, state2))
                continue;
            int app = pddlFDROpIsApplicable(op, state);
            assert(!!app == !!pddlFDROpIsApplicable(op2, state2));
            if (!app || effsContradict(op, state))
                continue;
            pddlFDROpApplyOnState(op, RND_VARS, state, res);
            pddl_bool_t st = remapState(&remap, del, res, expected);
            assert(st);
            pddlFDROpApplyOnState(op2, vars.var_size, state2, res2);
            assert(memcmp(res2, expected, sizeof(int) * vars.var_size) == 0);
            ++num_checked;
        }

        pddlFDROpDel(op);
        pddlFDROpDel(op2);
        pddlFDRVarsRemapFree(&remap);
        pddlFDRVarsFree(&vars);
        pddlISetFree(&del_facts);
    }
    assert(num_checked > 10000);
    pddlRandFree(&rand);
}
