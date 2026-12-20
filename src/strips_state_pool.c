#include "test.h"
#include "context.h"
#include <pddl/strips_state_pool.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>

/** Maximum number of states expanded by the BFS test */
#define BFS_MAX_EXPANSIONS 100

TEST(strips_state_pool, strips)
{
    if (pddlIsNumeric(&C.pddl)){
        TEST_SKIP_CHILDREN;
        return;
    }
}

/*
 * The initial state and the successors of the operators applicable in it
 * get consecutive IDs and IS_NEW == true when they are inserted for the
 * first time, and their IDs with IS_NEW == false when inserted again; Get()
 * returns copies of the inserted states.
 */
TEST(strips_state_pool_insert, strips_state_pool)
{
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, 0, &C.err);
    PDDL_ISET(facts);

    // The first inserted state gets ID 0
    pddl_bool_t is_new;
    pddl_state_id_t init_id
            = pddlStripsStatePoolInsert(&pool, &C.strips.init, NULL,
                                        &is_new);
    assert(init_id == 0 && is_new);
    assert(pddlStripsStatePoolNumStates(&pool) == 1);

    // Insert the successor state of every operator applicable in the
    // initial state, keeping local copies for round-trip checks
    pddl_iset_t *state = calloc(C.strips.op.op_size + 1, sizeof(*state));
    pddl_state_id_t *state_id
            = calloc(C.strips.op.op_size + 1, sizeof(*state_id));
    int num = 0;
    pddlISetInit(&state[num]);
    pddlISetCopy(&state[num], &C.strips.init);
    state_id[num++] = init_id;

    PDDL_ISET(succ);
    for (int opi = 0; opi < C.strips.op.op_size; ++opi){
        const pddl_strips_op_t *op = C.strips.op.op[opi];
        if (!pddlISetIsSubset(&op->pre, &C.strips.init))
            continue;
        pddlStripsOpApplyOnState(op, &C.strips.init, &succ);

        int prev_num_states = pddlStripsStatePoolNumStates(&pool);
        pddl_state_id_t sid
            = pddlStripsStatePoolInsert(&pool, &succ, NULL, &is_new);
        int is_dup = 0;
        for (int i = 0; i < num && !is_dup; ++i){
            if (pddlISetEq(&state[i], &succ)){
                // Duplicates return the stored ID and do not add a state
                assert(sid == state_id[i]);
                assert(!is_new);
                assert(pddlStripsStatePoolNumStates(&pool)
                            == prev_num_states);
                is_dup = 1;
            }
        }
        if (!is_dup){
            // New states get consecutive IDs
            assert(sid == (pddl_state_id_t)prev_num_states);
            assert(is_new);
            assert(pddlStripsStatePoolNumStates(&pool)
                        == prev_num_states + 1);
            pddlISetInit(&state[num]);
            pddlISetCopy(&state[num], &succ);
            state_id[num++] = sid;
        }
    }
    assert(pddlStripsStatePoolNumStates(&pool) == num);

    // Re-inserting every state returns the same ID and adds nothing
    for (int i = 0; i < num; ++i){
        pddl_state_id_t sid
            = pddlStripsStatePoolInsert(&pool, &state[i], NULL, &is_new);
        assert(sid == state_id[i] && !is_new);
    }
    assert(pddlStripsStatePoolNumStates(&pool) == num);

    // Get() returns a copy of the stored state
    for (int i = 0; i < num; ++i){
        pddlStripsStatePoolGet(&pool, state_id[i], &facts, NULL);
        assert(pddlISetEq(&facts, &state[i]));
    }

    printf("states: %d\n", pddlStripsStatePoolNumStates(&pool));

    for (int i = 0; i < num; ++i)
        pddlISetFree(&state[i]);
    free(state);
    free(state_id);
    pddlISetFree(&succ);
    pddlISetFree(&facts);
    pddlStripsStatePoolFree(&pool);
}

/*
 * Get() replaces the content of the output set, and mutating a state
 * obtained by Get() does not change the stored state. It also counts the
 * successors of the initial state (different from it) that are new.
 */
TEST(strips_state_pool_get, strips_state_pool)
{
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, 0, &C.err);
    PDDL_ISET(facts);

    pddl_bool_t is_new;
    pddl_state_id_t init_id
            = pddlStripsStatePoolInsert(&pool, &C.strips.init, NULL,
                                        &is_new);
    assert(init_id == 0 && is_new);

    int num_succ = 0;
    PDDL_ISET(succ);
    for (int opi = 0; opi < C.strips.op.op_size; ++opi){
        const pddl_strips_op_t *op = C.strips.op.op[opi];
        if (!pddlISetIsSubset(&op->pre, &C.strips.init))
            continue;
        pddlStripsOpApplyOnState(op, &C.strips.init, &succ);
        if (pddlISetEq(&succ, &C.strips.init))
            continue;

        pddl_state_id_t sid
            = pddlStripsStatePoolInsert(&pool, &succ, NULL, &is_new);
        if (!is_new)
            continue;
        ++num_succ;

        // The previous content of the output set is replaced
        pddlStripsStatePoolGet(&pool, init_id, &facts, NULL);
        pddlStripsStatePoolGet(&pool, sid, &facts, NULL);
        assert(pddlISetEq(&facts, &succ));

        // Re-inserting an existing state is not new
        pddl_state_id_t sid2
            = pddlStripsStatePoolInsert(&pool, &succ, NULL, &is_new);
        assert(sid2 == sid && !is_new);
    }

    // The output set is a copy: mutating it does not change the stored
    // state
    pddlStripsStatePoolGet(&pool, init_id, &facts, NULL);
    assert(pddlISetEq(&facts, &C.strips.init));
    pddlISetAdd(&facts, C.strips.fact.fact_size + 100);
    pddlStripsStatePoolGet(&pool, init_id, &facts, NULL);
    assert(pddlISetEq(&facts, &C.strips.init));
    pddl_state_id_t id
        = pddlStripsStatePoolInsert(&pool, &C.strips.init, NULL, &is_new);
    assert(id == init_id && !is_new);

    printf("states: %d successors: %d\n",
           pddlStripsStatePoolNumStates(&pool), num_succ);

    pddlISetFree(&succ);
    pddlISetFree(&facts);
    pddlStripsStatePoolFree(&pool);
}

/*
 * Breadth-first search expanding states in the order of their IDs, with
 * the search data (parents, operators, g-values, closed flags) kept by the
 * test itself under the dense IDs of the pool; the plan found by
 * backtracking is verified step by step.
 */
TEST(strips_state_pool_bfs, strips_state_pool)
{
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, 0, &C.err);
    PDDL_ISET(cur);
    PDDL_ISET(prev);

    // Search data indexed by state IDs
    int alloc = 1024;
    pddl_state_id_t *parent = malloc(sizeof(*parent) * alloc);
    int *op_id = malloc(sizeof(*op_id) * alloc);
    int *g = malloc(sizeof(*g) * alloc);
    int *closed = malloc(sizeof(*closed) * alloc);

    pddl_bool_t is_new;
    pddl_state_id_t init_id
            = pddlStripsStatePoolInsert(&pool, &C.strips.init, NULL,
                                        &is_new);
    assert(init_id == 0 && is_new);
    parent[0] = PDDL_NO_STATE_ID;
    op_id[0] = -1;
    g[0] = 0;
    closed[0] = 0;

    int expanded = 0;
    pddl_state_id_t goal_id = PDDL_NO_STATE_ID;
    PDDL_ISET(succ);
    for (pddl_state_id_t sid = 0;
            sid < (pddl_state_id_t)pddlStripsStatePoolNumStates(&pool)
                && expanded < BFS_MAX_EXPANSIONS;
            ++sid){
        pddlStripsStatePoolGet(&pool, sid, &cur, NULL);
        assert(!closed[sid]);
        if (pddlISetIsSubset(&C.strips.goal, &cur)){
            goal_id = sid;
            break;
        }
        closed[sid] = 1;
        ++expanded;

        for (int opi = 0; opi < C.strips.op.op_size; ++opi){
            const pddl_strips_op_t *op = C.strips.op.op[opi];
            if (!pddlISetIsSubset(&op->pre, &cur))
                continue;
            pddlStripsOpApplyOnState(op, &cur, &succ);
            // Find() finds exactly the stored states, under the IDs that
            // Insert() returns, and it does not store anything
            int num_states = pddlStripsStatePoolNumStates(&pool);
            pddl_state_id_t found_id
                    = pddlStripsStatePoolFind(&pool, &succ, NULL);
            assert(pddlStripsStatePoolNumStates(&pool) == num_states);
            pddl_state_id_t next_id
                    = pddlStripsStatePoolInsert(&pool, &succ, NULL, &is_new);
            if (is_new){
                assert(found_id == PDDL_NO_STATE_ID);
            }else{
                assert(found_id == next_id);
            }
            if (!is_new)
                continue;
            if ((int)next_id >= alloc){
                alloc *= 2;
                parent = realloc(parent, sizeof(*parent) * alloc);
                op_id = realloc(op_id, sizeof(*op_id) * alloc);
                g = realloc(g, sizeof(*g) * alloc);
                closed = realloc(closed, sizeof(*closed) * alloc);
            }
            parent[next_id] = sid;
            op_id[next_id] = opi;
            g[next_id] = g[sid] + op->cost;
            closed[next_id] = 0;
        }
    }

    // Every expanded state is closed, and every state except the initial
    // one was first reached from a state with a smaller ID
    int num_states = pddlStripsStatePoolNumStates(&pool);
    int num_closed = 0;
    for (pddl_state_id_t sid = 0; sid < (pddl_state_id_t)num_states; ++sid){
        if (closed[sid])
            ++num_closed;
        if (sid == 0){
            assert(parent[sid] == PDDL_NO_STATE_ID);
        }else{
            assert(parent[sid] < sid);
        }
    }
    assert(num_closed == expanded);

    printf("states: %d expanded: %d goal: %s\n",
           num_states, expanded,
           goal_id != PDDL_NO_STATE_ID ? "reached" : "not reached");

    if (goal_id != PDDL_NO_STATE_ID){
        // Backtrack the plan and verify every step of the path
        int *plan_op = calloc(num_states, sizeof(*plan_op));
        int plan_len = 0;
        int plan_cost = 0;
        pddl_state_id_t sid = goal_id;
        while (sid != 0){
            assert(op_id[sid] >= 0 && op_id[sid] < C.strips.op.op_size);
            const pddl_strips_op_t *op = C.strips.op.op[op_id[sid]];
            pddlStripsStatePoolGet(&pool, sid, &cur, NULL);
            pddlStripsStatePoolGet(&pool, parent[sid], &prev, NULL);
            assert(pddlISetIsSubset(&op->pre, &prev));
            pddlStripsOpApplyOnState(op, &prev, &succ);
            assert(pddlISetEq(&succ, &cur));
            assert(g[sid] == g[parent[sid]] + op->cost);
            plan_op[plan_len++] = op_id[sid];
            plan_cost += op->cost;
            sid = parent[sid];
        }
        assert(plan_cost == g[goal_id]);

        printf("plan length: %d cost: %d\n", plan_len, g[goal_id]);
        for (int i = plan_len - 1; i >= 0; --i)
            printf("%s\n", C.strips.op.op[plan_op[i]]->name);
        free(plan_op);
    }

    free(parent);
    free(op_id);
    free(g);
    free(closed);
    pddlISetFree(&succ);
    pddlISetFree(&cur);
    pddlISetFree(&prev);
    pddlStripsStatePoolFree(&pool);
}

TEST_ONCE(strips_state_pool_once)
{
}

/*
 * Small sets of facts (the empty set included) are stored with
 * consecutive IDs; Get() returns copies of them.
 */
TEST(strips_state_pool_once_basic, strips_state_pool_once)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;

    // Init/Free round-trip of an empty pool
    pddlStripsStatePoolInit(&pool, 0, &err);
    assert(pddlStripsStatePoolNumStates(&pool) == 0);
    assert(pddlStripsStatePoolFluentSize(&pool) == 0);
    pddlStripsStatePoolFree(&pool);

    pddlStripsStatePoolInit(&pool, 0, &err);
    PDDL_ISET(facts);

    // {}, {0}, {1}, {0,1}, {0,1,2} -- the empty set is a valid state
    pddl_iset_t set[5];
    for (int i = 0; i < 5; ++i)
        pddlISetInit(&set[i]);
    pddlISetAdd(&set[1], 0);
    pddlISetAdd(&set[2], 1);
    pddlISetAdd(&set[3], 0);
    pddlISetAdd(&set[3], 1);
    pddlISetAdd(&set[4], 0);
    pddlISetAdd(&set[4], 1);
    pddlISetAdd(&set[4], 2);

    pddl_bool_t is_new;
    for (int i = 0; i < 5; ++i){
        pddl_state_id_t sid
                = pddlStripsStatePoolInsert(&pool, &set[i], NULL, &is_new);
        assert(sid == (pddl_state_id_t)i && is_new);
        assert(pddlStripsStatePoolNumStates(&pool) == i + 1);
    }
    for (int i = 0; i < 5; ++i){
        pddl_state_id_t sid
                = pddlStripsStatePoolInsert(&pool, &set[i], NULL, &is_new);
        assert(sid == (pddl_state_id_t)i && !is_new);
        // IS_NEW is optional
        sid = pddlStripsStatePoolInsert(&pool, &set[i], NULL, NULL);
        assert(sid == (pddl_state_id_t)i);
    }
    assert(pddlStripsStatePoolNumStates(&pool) == 5);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 0);

    for (int i = 0; i < 5; ++i){
        pddlStripsStatePoolGet(&pool, i, &facts, NULL);
        assert(pddlISetEq(&facts, &set[i]));
    }

    // The output set is a copy: mutating it does not change the stored
    // state
    pddlStripsStatePoolGet(&pool, 1, &facts, NULL);
    pddlISetAdd(&facts, 100);
    pddlStripsStatePoolGet(&pool, 1, &facts, NULL);
    assert(pddlISetEq(&facts, &set[1]));
    pddl_state_id_t sid = pddlStripsStatePoolInsert(&pool, &set[1], NULL,
                                                    NULL);
    assert(sid == 1);

    printf("states: %d\n", pddlStripsStatePoolNumStates(&pool));

    for (int i = 0; i < 5; ++i)
        pddlISetFree(&set[i]);
    pddlISetFree(&facts);
    pddlStripsStatePoolFree(&pool);
}

/* Many pairwise distinct states keep their IDs and contents */
TEST(strips_state_pool_once_many, strips_state_pool_once)
{
    const int num_states = 1000;
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, 0, &err);
    PDDL_ISET(facts);

    // The sets are pairwise distinct because i is the minimal element
    // of the i-th set
    PDDL_ISET(state);
    for (int i = 0; i < num_states; ++i){
        pddlISetClear(&state);
        pddlISetAdd(&state, i);
        pddlISetAdd(&state, i + 1);
        pddlISetAdd(&state, 2 * i);
        pddl_state_id_t sid
            = pddlStripsStatePoolInsert(&pool, &state, NULL, NULL);
        assert(sid == (pddl_state_id_t)i);
    }
    assert(pddlStripsStatePoolNumStates(&pool) == num_states);

    for (int i = 0; i < num_states; ++i){
        pddlISetClear(&state);
        pddlISetAdd(&state, i);
        pddlISetAdd(&state, i + 1);
        pddlISetAdd(&state, 2 * i);
        pddl_state_id_t sid
            = pddlStripsStatePoolInsert(&pool, &state, NULL, NULL);
        assert(sid == (pddl_state_id_t)i);
        if (i % 100 == 0){
            pddlStripsStatePoolGet(&pool, i, &facts, NULL);
            assert(pddlISetEq(&facts, &state));
        }
    }
    assert(pddlStripsStatePoolNumStates(&pool) == num_states);

    printf("states: %d\n", pddlStripsStatePoolNumStates(&pool));

    pddlISetFree(&state);
    pddlISetFree(&facts);
    pddlStripsStatePoolFree(&pool);
}

/** Fills VAL with SIZE consecutive integer values starting at BASE. */
static void setNumStateInt(pddl_num_t *val, int size, int base)
{
    for (int i = 0; i < size; ++i)
        pddlNumSetInt(&val[i], base + i);
}

/*
 * States with numeric parts: the same facts with a different numeric
 * state form a different state, and numeric states are deduplicated
 * across states.
 */
TEST(strips_state_pool_once_numeric_basic, strips_state_pool_once)
{
    const int fluent_size = 3;
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, fluent_size, &err);
    assert(pddlStripsStatePoolFluentSize(&pool) == fluent_size);
    assert(pddlStripsStatePoolNumStates(&pool) == 0);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 0);

    PDDL_ISET(facts);
    pddl_num_t out[3];
    PDDL_ISET(set);
    pddlISetAdd(&set, 0);
    pddl_num_t num[3];
    setNumStateInt(num, fluent_size, 1);

    // The first inserted state gets ID 0
    pddl_bool_t is_new;
    pddl_state_id_t sid = pddlStripsStatePoolInsert(&pool, &set, num,
                                                    &is_new);
    assert(sid == 0 && is_new);
    assert(pddlStripsStatePoolNumStates(&pool) == 1);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 1);

    // Re-inserting the identical state adds neither a state nor a
    // numeric state
    sid = pddlStripsStatePoolInsert(&pool, &set, num, &is_new);
    assert(sid == 0 && !is_new);
    assert(pddlStripsStatePoolNumStates(&pool) == 1);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 1);

    // The same fact set with a different numeric state is a new state
    pddl_num_t num2[3];
    setNumStateInt(num2, fluent_size, 1);
    pddlNumSetInt(&num2[2], 100);
    pddl_state_id_t sid2 = pddlStripsStatePoolInsert(&pool, &set, num2,
                                                     &is_new);
    assert(sid2 == 1 && is_new);
    assert(pddlStripsStatePoolNumStates(&pool) == 2);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 2);

    // A different fact set with the first numeric state is a new state,
    // but the numeric state is deduplicated across states
    PDDL_ISET(set2);
    pddlISetAdd(&set2, 1);
    pddl_state_id_t sid3 = pddlStripsStatePoolInsert(&pool, &set2, num,
                                                     &is_new);
    assert(sid3 == 2 && is_new);
    assert(pddlStripsStatePoolNumStates(&pool) == 3);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 2);

    // The empty fact set with a numeric state is a valid state
    PDDL_ISET(empty);
    pddl_state_id_t sid4 = pddlStripsStatePoolInsert(&pool, &empty, num2,
                                                     &is_new);
    assert(sid4 == 3 && is_new);
    assert(pddlStripsStatePoolNumStates(&pool) == 4);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 2);

    // Get() returns copies of the facts and the numeric states
    pddlStripsStatePoolGet(&pool, sid, &facts, out);
    assert(pddlISetEq(&facts, &set));
    assert(pddlNumArrExactEq(out, num, fluent_size));
    pddlStripsStatePoolGet(&pool, sid2, &facts, out);
    assert(pddlISetEq(&facts, &set));
    assert(pddlNumArrExactEq(out, num2, fluent_size));
    pddlStripsStatePoolGet(&pool, sid3, &facts, out);
    assert(pddlISetEq(&facts, &set2));
    assert(pddlNumArrExactEq(out, num, fluent_size));
    pddlStripsStatePoolGet(&pool, sid4, &facts, out);
    assert(pddlISetEq(&facts, &empty));
    assert(pddlNumArrExactEq(out, num2, fluent_size));

    printf("states: %d numeric states: %d\n",
           pddlStripsStatePoolNumStates(&pool),
           pddlStripsStatePoolNumNumericStates(&pool));

    pddlISetFree(&set);
    pddlISetFree(&set2);
    pddlISetFree(&empty);
    pddlISetFree(&facts);
    pddlStripsStatePoolFree(&pool);
}

/*
 * pddlStripsStatePoolFind() finds a state iff it is stored, with and
 * without numeric parts: a state is not found if its numeric state is not
 * stored, or if the numeric state is stored but only with other facts.
 * It stores neither states nor numeric states.
 */
TEST(strips_state_pool_once_find, strips_state_pool_once)
{
    const int fluent_size = 3;
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, fluent_size, &err);
    PDDL_ISET(set);
    pddlISetAdd(&set, 0);
    PDDL_ISET(set2);
    pddlISetAdd(&set2, 1);
    pddl_num_t num[3];
    setNumStateInt(num, fluent_size, 1);
    pddl_num_t num2[3];
    setNumStateInt(num2, fluent_size, 7);

    pddl_state_id_t id = pddlStripsStatePoolFind(&pool, &set, num);
    assert(id == PDDL_NO_STATE_ID);
    pddl_state_id_t sid = pddlStripsStatePoolInsert(&pool, &set, num, NULL);
    assert(sid == 0);
    id = pddlStripsStatePoolFind(&pool, &set, num);
    assert(id == 0);
    // The numeric state num2 is not stored
    id = pddlStripsStatePoolFind(&pool, &set, num2);
    assert(id == PDDL_NO_STATE_ID);
    // The numeric state num is stored, but not with set2
    id = pddlStripsStatePoolFind(&pool, &set2, num);
    assert(id == PDDL_NO_STATE_ID);
    assert(pddlStripsStatePoolNumStates(&pool) == 1);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 1);

    sid = pddlStripsStatePoolInsert(&pool, &set2, num2, NULL);
    assert(sid == 1);
    id = pddlStripsStatePoolFind(&pool, &set2, num2);
    assert(id == 1);
    id = pddlStripsStatePoolFind(&pool, &set, num);
    assert(id == 0);
    id = pddlStripsStatePoolFind(&pool, &set, num2);
    assert(id == PDDL_NO_STATE_ID);
    assert(pddlStripsStatePoolNumStates(&pool) == 2);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 2);
    pddlStripsStatePoolFree(&pool);

    // Without numeric parts, NUMERIC_STATE is ignored
    pddlStripsStatePoolInit(&pool, 0, &err);
    id = pddlStripsStatePoolFind(&pool, &set, NULL);
    assert(id == PDDL_NO_STATE_ID);
    sid = pddlStripsStatePoolInsert(&pool, &set, NULL, NULL);
    assert(sid == 0);
    id = pddlStripsStatePoolFind(&pool, &set, NULL);
    assert(id == 0);
    id = pddlStripsStatePoolFind(&pool, &set2, NULL);
    assert(id == PDDL_NO_STATE_ID);
    assert(pddlStripsStatePoolNumStates(&pool) == 1);
    pddlStripsStatePoolFree(&pool);

    pddlISetFree(&set);
    pddlISetFree(&set2);
}

/*
 * The integer 2 and the float 2.0 are different numeric states, both
 * read back with their types; the float -0.0 is the same as 0.0.
 */
TEST(strips_state_pool_once_numeric_int_flt, strips_state_pool_once)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, 1, &err);
    PDDL_ISET(facts);

    PDDL_ISET(set);
    pddlISetAdd(&set, 0);

    // The integer 2 and the float 2.0 compare as the same number, but
    // they are different numeric states
    pddl_num_t vint, vflt;
    pddlNumSetInt(&vint, 2);
    pddlNumSetFlt(&vflt, 2.);
    assert(pddlNumCmp(&vint, &vflt) == 0);

    pddl_state_id_t sid_int
        = pddlStripsStatePoolInsert(&pool, &set, &vint, NULL);
    pddl_state_id_t sid_flt
        = pddlStripsStatePoolInsert(&pool, &set, &vflt, NULL);
    assert(sid_int == 0);
    assert(sid_flt == 1);
    assert(pddlStripsStatePoolNumStates(&pool) == 2);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 2);

    // Both variants round-trip with their type preserved
    pddl_num_t out;
    pddlStripsStatePoolGet(&pool, sid_int, &facts, &out);
    assert(pddlNumIsInt(&out));
    assert(pddlNumExactEq(&out, &vint));
    pddlStripsStatePoolGet(&pool, sid_flt, &facts, &out);
    assert(pddlNumIsFlt(&out));
    assert(pddlNumExactEq(&out, &vflt));

    // The float -0.0 is normalized to 0.0, so both denote the same state
    pddl_num_t vzero, vnegzero;
    pddlNumSetFlt(&vzero, 0.);
    pddlNumSetFlt(&vnegzero, -0.);
    pddl_state_id_t sid_zero
        = pddlStripsStatePoolInsert(&pool, &set, &vzero, NULL);
    assert(sid_zero == 2);
    pddl_bool_t is_new;
    pddl_state_id_t sid
        = pddlStripsStatePoolInsert(&pool, &set, &vnegzero, &is_new);
    assert(sid == sid_zero && !is_new);
    assert(pddlStripsStatePoolNumStates(&pool) == 3);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == 3);

    printf("states: %d numeric states: %d\n",
           pddlStripsStatePoolNumStates(&pool),
           pddlStripsStatePoolNumNumericStates(&pool));

    pddlISetFree(&set);
    pddlISetFree(&facts);
    pddlStripsStatePoolFree(&pool);
}

/* Many states with the same facts and pairwise distinct numeric states */
TEST(strips_state_pool_once_numeric_many, strips_state_pool_once)
{
    const int num_states = 1000;
    const int fluent_size = 2;
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, fluent_size, &err);
    PDDL_ISET(facts);

    PDDL_ISET(set);
    pddlISetAdd(&set, 0);
    pddlISetAdd(&set, 1);

    pddl_num_t num[2];
    for (int i = 0; i < num_states; ++i){
        setNumStateInt(num, fluent_size, i);
        pddl_bool_t is_new;
        pddl_state_id_t sid
            = pddlStripsStatePoolInsert(&pool, &set, num, &is_new);
        assert(sid == (pddl_state_id_t)i && is_new);
    }
    assert(pddlStripsStatePoolNumStates(&pool) == num_states);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == num_states);

    for (int i = 0; i < num_states; ++i){
        setNumStateInt(num, fluent_size, i);
        pddl_state_id_t sid
            = pddlStripsStatePoolInsert(&pool, &set, num, NULL);
        assert(sid == (pddl_state_id_t)i);
        if (i % 100 == 0){
            pddl_num_t out[2];
            pddlStripsStatePoolGet(&pool, i, &facts, out);
            assert(pddlISetEq(&facts, &set));
            assert(pddlNumArrExactEq(out, num, fluent_size));
        }
    }
    assert(pddlStripsStatePoolNumStates(&pool) == num_states);
    assert(pddlStripsStatePoolNumNumericStates(&pool) == num_states);

    printf("states: %d numeric states: %d\n",
           pddlStripsStatePoolNumStates(&pool),
           pddlStripsStatePoolNumNumericStates(&pool));

    pddlISetFree(&set);
    pddlISetFree(&facts);
    pddlStripsStatePoolFree(&pool);
}

/** Calls pddlStripsStatePoolGet() on STATE_ID in SPACE */
static void getState(pddl_strips_state_pool_t *pool,
                     pddl_state_id_t state_id)
{
    PDDL_ISET(facts);
    pddlStripsStatePoolGet(pool, state_id, &facts, NULL);
    pddlISetFree(&facts);
}

/** Initializes SPACE and inserts the states {} and {0} into it, i.e., the
 *  only valid state IDs afterwards are 0 and 1. */
static void initPoolWithTwoStates(pddl_strips_state_pool_t *pool,
                                  pddl_err_t *err)
{
    pddlStripsStatePoolInit(pool, 0, err);

    PDDL_ISET(s0);
    PDDL_ISET(s1);
    pddlISetAdd(&s1, 0);
    pddl_state_id_t id;
    id = pddlStripsStatePoolInsert(pool, &s0, NULL, NULL);
    assert(id == 0);
    id = pddlStripsStatePoolInsert(pool, &s1, NULL, NULL);
    assert(id == 1);
    pddlISetFree(&s0);
    pddlISetFree(&s1);
}

/* Get() does not panic on valid IDs */
TEST(strips_state_pool_once_valid_id, strips_state_pool_once)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    initPoolWithTwoStates(&pool, &err);
    getState(&pool, 0);
    getState(&pool, 1);
    pddlStripsStatePoolFree(&pool);
}

/* Get() panics on any ID in an empty pool */
TEST_PANIC_ONCE(strips_state_pool_get_empty)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, 0, &err);
    getState(&pool, 0);
}

/* Get() panics on the first unassigned ID */
TEST_PANIC_ONCE(strips_state_pool_get_unassigned)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    initPoolWithTwoStates(&pool, &err);
    getState(&pool, pddlStripsStatePoolNumStates(&pool));
}

/* Get() panics on PDDL_NO_STATE_ID */
TEST_PANIC_ONCE(strips_state_pool_get_no_state_id)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    initPoolWithTwoStates(&pool, &err);
    getState(&pool, PDDL_NO_STATE_ID);
}

/* Get() panics on a missing numeric state if fluent_size > 0 */
TEST_PANIC_ONCE(strips_state_pool_get_null_numeric_state)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, 1, &err);
    PDDL_ISET(set);
    pddl_num_t num;
    pddlNumSetInt(&num, 1);
    pddl_state_id_t id = pddlStripsStatePoolInsert(&pool, &set, &num, NULL);
    getState(&pool, id);
}

/* Insert() panics on a missing numeric state if fluent_size > 0 */
TEST_PANIC_ONCE(strips_state_pool_insert_null_numeric_state)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, 1, &err);
    PDDL_ISET(set);
    pddlISetAdd(&set, 0);
    pddl_state_id_t id = pddlStripsStatePoolInsert(&pool, &set, NULL, NULL);
    (void)id;
}

/* Init() panics on a negative fluent size */
TEST_PANIC_ONCE(strips_state_pool_init_neg_fluent_size)
{
    pddl_err_t err = PDDL_ERR_INIT;
    pddl_strips_state_pool_t pool;
    pddlStripsStatePoolInit(&pool, -1, &err);
}
