/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * Tests of the open list of transitions (pddl/open_list_trans.h).
 *
 * All tests are TEST_ONCE (not per task).
 * Run with:  cd tests && make && ./test -T _ -s open_list_trans
 */

#include "pddl/open_list_trans.h"
#include "pddl/num.h"
#include "test.h"
#include <assert.h>
#include <limits.h>

#define MAX_KEY 3

/*
 * Sets KEY to the int values VALS (KEY_SIZE of them).
 */
static void setKeyInt(pddl_num_t *key, int key_size, const int *vals)
{
    for (int i = 0; i < key_size; ++i)
        pddlNumSetInt(key + i, vals[i]);
}

/*
 * Pushes [PARENT_ID, OP_ID] with the int key VALS.
 */
static void pushInt(pddl_open_list_trans_t *list, int key_size,
                    const int *vals, pddl_state_id_t parent_id, int op_id)
{
    pddl_num_t key[MAX_KEY];
    setKeyInt(key, key_size, vals);
    pddlOpenListTransPush(list, key, parent_id, op_id);
}

/*
 * Asserts that KEY equals the int values VALS by numeric value.
 */
static void checkKeyInt(const pddl_num_t *key, int key_size, const int *vals)
{
    pddl_num_t exp[MAX_KEY];
    setKeyInt(exp, key_size, vals);
    for (int i = 0; i < key_size; ++i)
        assert(pddlNumCmp(key + i, exp + i) == 0);
}

/*
 * Pops one element and checks its int key and the transition.
 */
static void checkPop(pddl_open_list_trans_t *list, int key_size,
                     const int *vals, pddl_state_id_t parent_id, int op_id)
{
    pddl_num_t key[MAX_KEY];
    pddl_state_id_t got_parent;
    int got_op;
    int ret = pddlOpenListTransPop(list, &got_parent, &got_op, key);
    assert(ret == 0);
    checkKeyInt(key, key_size, vals);
    assert(got_parent == parent_id);
    assert(got_op == op_id);
}

/*
 * Peeks at the top element and checks its int key and the transition.
 */
static void checkTop(pddl_open_list_trans_t *list, int key_size,
                     const int *vals, pddl_state_id_t parent_id, int op_id)
{
    pddl_num_t key[MAX_KEY];
    pddl_state_id_t got_parent;
    int got_op;
    int ret = pddlOpenListTransTop(list, &got_parent, &got_op, key);
    assert(ret == 0);
    checkKeyInt(key, key_size, vals);
    assert(got_parent == parent_id);
    assert(got_op == op_id);
}

/*
 * Asserts the number of elements and the number of buckets, and that the
 * list is reported as empty exactly if it has no elements.
 */
static void checkSize(const pddl_open_list_trans_t *list,
                      size_t size, int num_buckets)
{
    size_t got_size = pddlOpenListTransSize(list);
    assert(got_size == size);
    pddl_bool_t empty = pddlOpenListTransIsEmpty(list);
    assert(empty == (size == 0));
    int got_buckets = pddlOpenListTransNumBuckets(list);
    assert(got_buckets == num_buckets);
}

/*
 * Asserts that Top and Pop both return -1 and that the list is empty.
 */
static void checkEmpty(pddl_open_list_trans_t *list)
{
    pddl_num_t key[MAX_KEY];
    pddl_state_id_t parent_id;
    int op_id;
    int ret = pddlOpenListTransTop(list, &parent_id, &op_id, key);
    assert(ret == -1);
    ret = pddlOpenListTransPop(list, &parent_id, &op_id, key);
    assert(ret == -1);
    checkSize(list, 0, 0);
}

/*
 * Elements come out in the ascending order of their keys, and elements with
 * equal keys come out in the order they were pushed (FIFO).
 */
TEST_ONCE(open_list_trans_order_fifo)
{
    pddl_open_list_trans_t *list = pddlOpenListTransNew(1);
    checkEmpty(list);

    pushInt(list, 1, (int[]){5}, 1, 10);
    pushInt(list, 1, (int[]){3}, 2, 20);
    pushInt(list, 1, (int[]){5}, 3, 30);
    pushInt(list, 1, (int[]){-1}, 4, 40);
    pushInt(list, 1, (int[]){3}, 5, 50);
    pushInt(list, 1, (int[]){5}, 6, 60);
    checkSize(list, 6, 3);

    checkPop(list, 1, (int[]){-1}, 4, 40);
    checkPop(list, 1, (int[]){3}, 2, 20);
    checkPop(list, 1, (int[]){3}, 5, 50);
    checkSize(list, 3, 1);
    checkPop(list, 1, (int[]){5}, 1, 10);

    // A push in the middle of popping a bucket goes to its end
    pushInt(list, 1, (int[]){5}, 7, 70);
    pushInt(list, 1, (int[]){4}, 8, 80);
    checkPop(list, 1, (int[]){4}, 8, 80);
    checkPop(list, 1, (int[]){5}, 3, 30);
    checkPop(list, 1, (int[]){5}, 6, 60);
    checkPop(list, 1, (int[]){5}, 7, 70);
    checkEmpty(list);

    pddlOpenListTransDel(list);
}

/*
 * Keys with several elements are ordered lexicographically.
 */
TEST_ONCE(open_list_trans_lexicographic)
{
    pddl_open_list_trans_t *list = pddlOpenListTransNew(3);

    pushInt(list, 3, (int[]){2, 1, 9}, 0, 0);
    pushInt(list, 3, (int[]){1, 5, 0}, 1, 1);
    pushInt(list, 3, (int[]){2, 1, 3}, 2, 2);
    pushInt(list, 3, (int[]){1, 5, -2}, 3, 3);
    pushInt(list, 3, (int[]){2, 0, 100}, 4, 4);
    pushInt(list, 3, (int[]){1, 5, 0}, 5, 5);
    checkSize(list, 6, 5);

    checkPop(list, 3, (int[]){1, 5, -2}, 3, 3);
    checkPop(list, 3, (int[]){1, 5, 0}, 1, 1);
    checkPop(list, 3, (int[]){1, 5, 0}, 5, 5);
    checkPop(list, 3, (int[]){2, 0, 100}, 4, 4);
    checkPop(list, 3, (int[]){2, 1, 3}, 2, 2);
    checkPop(list, 3, (int[]){2, 1, 9}, 0, 0);
    checkEmpty(list);

    pddlOpenListTransDel(list);
}

/*
 * The int key 2 and the float key 2.0 share a bucket, and it is ordered
 * correctly against the float keys 1.5 and 2.5.
 */
TEST_ONCE(open_list_trans_num_int_float)
{
    pddl_open_list_trans_t *list = pddlOpenListTransNew(1);
    pddl_num_t v2i, v2f, v15, v25;
    pddlNumSetInt(&v2i, 2);
    pddlNumSetFlt(&v2f, 2.0);
    pddlNumSetFlt(&v15, 1.5);
    pddlNumSetFlt(&v25, 2.5);

    pddlOpenListTransPush(list, &v2i, 1, 1);
    pddlOpenListTransPush(list, &v25, 2, 2);
    pddlOpenListTransPush(list, &v2f, 3, 3);
    pddlOpenListTransPush(list, &v15, 4, 4);
    checkSize(list, 4, 3);

    pddl_num_t key;
    pddl_state_id_t parent_id;
    int op_id;
    int ret = pddlOpenListTransPop(list, &parent_id, &op_id, &key);
    assert(ret == 0);
    assert(pddlNumCmp(&key, &v15) == 0);
    assert(parent_id == 4 && op_id == 4);

    ret = pddlOpenListTransPop(list, &parent_id, &op_id, &key);
    assert(ret == 0);
    assert(pddlNumCmp(&key, &v2f) == 0);
    assert(parent_id == 1 && op_id == 1);

    ret = pddlOpenListTransPop(list, &parent_id, &op_id, &key);
    assert(ret == 0);
    assert(pddlNumCmp(&key, &v2i) == 0);
    assert(parent_id == 3 && op_id == 3);

    ret = pddlOpenListTransPop(list, &parent_id, &op_id, &key);
    assert(ret == 0);
    assert(pddlNumCmp(&key, &v25) == 0);
    assert(parent_id == 2 && op_id == 2);
    checkEmpty(list);

    pddlOpenListTransDel(list);
}

/*
 * Parent IDs above 2^31 and large operator IDs come out unchanged.
 */
TEST_ONCE(open_list_trans_large_ids)
{
    pddl_open_list_trans_t *list = pddlOpenListTransNew(1);

    pddl_state_id_t p1 = (pddl_state_id_t)1u << 31;
    pddl_state_id_t p2 = PDDL_NO_STATE_ID - 1u;
    pddl_state_id_t p3 = ((pddl_state_id_t)1u << 31) + 12345u;
    pushInt(list, 1, (int[]){0}, p1, INT_MAX);
    pushInt(list, 1, (int[]){0}, p2, INT_MAX - 1);
    pushInt(list, 1, (int[]){0}, p3, 0);

    checkPop(list, 1, (int[]){0}, p1, INT_MAX);
    checkPop(list, 1, (int[]){0}, p2, INT_MAX - 1);
    checkPop(list, 1, (int[]){0}, p3, 0);
    checkEmpty(list);

    pddlOpenListTransDel(list);
}

/*
 * Top does not remove the element; Pop and Top on an empty list return -1.
 */
TEST_ONCE(open_list_trans_top)
{
    pddl_open_list_trans_t *list = pddlOpenListTransNew(2);
    checkEmpty(list);

    pushInt(list, 2, (int[]){3, 1}, 7, 2);
    pushInt(list, 2, (int[]){3, 0}, 7, 5);
    checkTop(list, 2, (int[]){3, 0}, 7, 5);
    checkTop(list, 2, (int[]){3, 0}, 7, 5);
    checkSize(list, 2, 2);

    checkPop(list, 2, (int[]){3, 0}, 7, 5);
    checkTop(list, 2, (int[]){3, 1}, 7, 2);
    checkSize(list, 1, 1);
    checkPop(list, 2, (int[]){3, 1}, 7, 2);
    checkEmpty(list);

    pddlOpenListTransDel(list);
}

/*
 * Size and NumBuckets follow pushes, pops and Clear, also over many
 * buckets (more than the pool of emptied buckets), and the list is usable
 * after Clear.
 */
TEST_ONCE(open_list_trans_size_clear)
{
    pddl_open_list_trans_t *list = pddlOpenListTransNew(1);

    // 100 keys, each pushed 3 times
    for (int r = 0; r < 3; ++r){
        for (int i = 0; i < 100; ++i){
            int k = (i * 37) % 100;
            pushInt(list, 1, &k, r * 100 + k, k);
        }
    }
    checkSize(list, 300, 100);

    // Pops the first 50 keys completely
    for (int k = 0; k < 50; ++k){
        for (int r = 0; r < 3; ++r)
            checkPop(list, 1, &k, r * 100 + k, k);
    }
    checkSize(list, 150, 50);

    // One more pop from the bucket 50
    checkPop(list, 1, (int[]){50}, 50, 50);
    checkSize(list, 149, 50);

    pddlOpenListTransClear(list);
    checkEmpty(list);

    // Usable after Clear
    pushInt(list, 1, (int[]){7}, 1, 2);
    pushInt(list, 1, (int[]){6}, 3, 4);
    pushInt(list, 1, (int[]){7}, 5, 6);
    checkSize(list, 3, 2);
    checkPop(list, 1, (int[]){6}, 3, 4);
    checkPop(list, 1, (int[]){7}, 1, 2);
    checkSize(list, 1, 1);

    // Deleted while non-empty
    pddlOpenListTransDel(list);
}
