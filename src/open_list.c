/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * Tests of the open list (pddl/open_list.h).
 *
 * All tests are TEST_ONCE (not per task).
 * Run with:  cd tests && make && ./test -T _ -s open_list
 */

#include "pddl/open_list.h"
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
 * Pushes ID with the int key VALS.
 */
static void pushInt(pddl_open_list_t *list, int key_size,
                    const int *vals, pddl_state_id_t id)
{
    pddl_num_t key[MAX_KEY];
    setKeyInt(key, key_size, vals);
    pddlOpenListPush(list, key, id);
}

/*
 * Asserts that KEY equals EXP_KEY by numeric value.
 */
static void checkKey(const pddl_num_t *key, int key_size,
                     const pddl_num_t *exp_key)
{
    for (int i = 0; i < key_size; ++i)
        assert(pddlNumCmp(key + i, exp_key + i) == 0);
}

/*
 * Pops one element and checks that both the key and the state ID match the
 * expected values.
 */
static void checkPopNum(pddl_open_list_t *list, int key_size,
                        const pddl_num_t *exp_key, pddl_state_id_t exp_id)
{
    pddl_num_t got_key[MAX_KEY];
    pddl_state_id_t got_id;
    int ret = pddlOpenListPop(list, &got_id, got_key);
    assert(ret == 0);
    checkKey(got_key, key_size, exp_key);
    assert(got_id == exp_id);
}

/*
 * Peeks at the top element (without removing it) and checks its key and
 * state ID.
 */
static void checkTopNum(pddl_open_list_t *list, int key_size,
                        const pddl_num_t *exp_key, pddl_state_id_t exp_id)
{
    pddl_num_t got_key[MAX_KEY];
    pddl_state_id_t got_id;
    int ret = pddlOpenListTop(list, &got_id, got_key);
    assert(ret == 0);
    checkKey(got_key, key_size, exp_key);
    assert(got_id == exp_id);
}

/*
 * checkPopNum() with the int key VALS.
 */
static void checkPop(pddl_open_list_t *list, int key_size,
                     const int *vals, pddl_state_id_t exp_id)
{
    pddl_num_t exp_key[MAX_KEY];
    setKeyInt(exp_key, key_size, vals);
    checkPopNum(list, key_size, exp_key, exp_id);
}

/*
 * checkTopNum() with the int key VALS.
 */
static void checkTop(pddl_open_list_t *list, int key_size,
                     const int *vals, pddl_state_id_t exp_id)
{
    pddl_num_t exp_key[MAX_KEY];
    setKeyInt(exp_key, key_size, vals);
    checkTopNum(list, key_size, exp_key, exp_id);
}

/*
 * Asserts the number of elements, and that the list is reported as empty
 * exactly if it has no elements.
 */
static void checkSize(const pddl_open_list_t *list, size_t size)
{
    size_t got_size = pddlOpenListSize(list);
    assert(got_size == size);
    pddl_bool_t empty = pddlOpenListIsEmpty(list);
    assert(empty == (size == 0));
}

/*
 * Assert that both Top and Pop return -1 (list is empty).
 */
static void checkEmpty(pddl_open_list_t *list)
{
    pddl_num_t key[MAX_KEY];
    pddl_state_id_t id;
    int ret = pddlOpenListTop(list, &id, key);
    assert(ret == -1);
    ret = pddlOpenListPop(list, &id, key);
    assert(ret == -1);
    int num_buckets = pddlOpenListNumBuckets(list);
    assert(num_buckets == 0);
    checkSize(list, 0);
}

/*
 * Assert that the list holds exactly exp buckets, i.e., exp distinct keys.
 * Elements with equal keys must share a bucket, so this catches duplicate
 * buckets created for the same key.
 */
static void checkNumBuckets(pddl_open_list_t *list, int exp)
{
    int num_buckets = pddlOpenListNumBuckets(list);
    assert(num_buckets == exp);
}

/*
 * Pop every element from the list and assert that consecutive keys are
 * non-decreasing in lexicographic order.  Returns the total count popped.
 */
static int popAllCheckOrder(pddl_open_list_t *list, int key_size)
{
    pddl_num_t prev[MAX_KEY];
    pddl_num_t cur[MAX_KEY];
    pddl_state_id_t id;
    int count = 0;

    while (pddlOpenListPop(list, &id, cur) == 0){
        if (count > 0){
            int cmp = 0;
            for (int i = 0; i < key_size && cmp == 0; ++i)
                cmp = pddlNumCmp(cur + i, prev + i);
            assert(cmp >= 0);
        }
        for (int i = 0; i < key_size; ++i)
            prev[i] = cur[i];
        ++count;
    }
    return count;
}

/*
 * 1-D int keys: Top/Pop on an empty list, Top does not remove, ascending
 * order, FIFO on equal keys, Clear, INT_MIN/INT_MAX, and many distinct keys
 * so that buckets are created, emptied and re-created.
 */
TEST_ONCE(open_list_1d)
{
    pddl_open_list_t *list = pddlOpenListNew(1);

    /* empty list: both Top and Pop must return -1 */
    checkEmpty(list);

    /* single push then pop */
    int c5[] = {5};
    pushInt(list, 1, c5, 42);
    checkNumBuckets(list, 1);
    checkTop(list, 1, c5, 42);  /* top does not remove */
    checkTop(list, 1, c5, 42);  /* still there */
    checkPop(list, 1, c5, 42);
    checkEmpty(list);

    /* push in non-ascending order, verify ascending pop */
    int keys[] = {7, 2, 9, 1, 4};
    for (int i = 0; i < 5; ++i){
        int c[] = {keys[i]};
        pushInt(list, 1, c, (pddl_state_id_t)i);
    }
    checkNumBuckets(list, 5);
    int n = popAllCheckOrder(list, 1);
    assert(n == 5);
    checkEmpty(list);

    /* FIFO within same key: IDs pushed first must come out first */
    int csame[] = {3};
    pushInt(list, 1, csame, 10);
    pushInt(list, 1, csame, 20);
    pushInt(list, 1, csame, 30);
    checkNumBuckets(list, 1);
    checkPop(list, 1, csame, 10);
    checkNumBuckets(list, 1);
    checkPop(list, 1, csame, 20);
    checkNumBuckets(list, 1);
    checkPop(list, 1, csame, 30);
    checkEmpty(list);

    /* clear: push a few elements, clear, list must be empty */
    pushInt(list, 1, c5, 1);
    pushInt(list, 1, c5, 2);
    checkNumBuckets(list, 1);
    pddlOpenListClear(list);
    checkEmpty(list);

    /* push after clear works correctly */
    int c1[] = {1};
    pushInt(list, 1, c1, 99);
    checkPop(list, 1, c1, 99);
    checkEmpty(list);

    /* extreme values must be ordered without overflow */
    int cmin[] = {INT_MIN};
    int cmax[] = {INT_MAX};
    int czero[] = {0};
    pushInt(list, 1, cmax, 1);
    pushInt(list, 1, czero, 2);
    pushInt(list, 1, cmin, 3);
    checkNumBuckets(list, 3);
    checkPop(list, 1, cmin, 3);
    checkPop(list, 1, czero, 2);
    checkPop(list, 1, cmax, 1);
    checkEmpty(list);

    /* many distinct keys (more than any internal bucket pool), interleaved
     * pops, so that buckets are created, emptied and re-created */
    for (int round = 0; round < 3; ++round){
        for (int i = 0; i < 100; ++i){
            int c[] = {(i * 37) % 101};
            pushInt(list, 1, c, (pddl_state_id_t)i);
        }
        /* 37 and 101 are coprime, so all 100 keys are distinct */
        checkNumBuckets(list, 100);
        n = popAllCheckOrder(list, 1);
        assert(n == 100);
        checkEmpty(list);
    }
    for (int i = 0; i < 100; ++i){
        int c[] = {i % 10};
        pushInt(list, 1, c, (pddl_state_id_t)i);
    }
    checkNumBuckets(list, 10);
    pddlOpenListClear(list);
    checkEmpty(list);

    pddlOpenListDel(list);
}

/*
 * pddlOpenListSize() counts the elements, including those with equal keys
 * and equal state IDs: it grows with every push, shrinks with every pop,
 * is not changed by top, and is 0 after clear. pddlOpenListIsEmpty() is
 * true exactly when the size is 0.
 */
TEST_ONCE(open_list_size)
{
    pddl_open_list_t *list = pddlOpenListNew(1);
    checkSize(list, 0);

    int c3[] = {3};
    int c5[] = {5};
    pushInt(list, 1, c5, 1);
    pushInt(list, 1, c3, 2);
    pushInt(list, 1, c5, 1);
    pushInt(list, 1, c5, 3);
    checkSize(list, 4);
    checkNumBuckets(list, 2);
    checkTop(list, 1, c3, 2);
    checkSize(list, 4);

    checkPop(list, 1, c3, 2);
    checkSize(list, 3);
    checkPop(list, 1, c5, 1);
    checkSize(list, 2);

    pddlOpenListClear(list);
    checkEmpty(list);
    pushInt(list, 1, c3, 7);
    checkSize(list, 1);
    checkPop(list, 1, c3, 7);
    checkEmpty(list);

    for (int i = 0; i < 1000; ++i){
        int c[] = {i % 17};
        pushInt(list, 1, c, (pddl_state_id_t)i);
        checkSize(list, (size_t)i + 1);
    }
    int n = popAllCheckOrder(list, 1);
    assert(n == 1000);
    checkEmpty(list);

    pddlOpenListDel(list);
}

/*
 * 2-D int keys: the primary key dominates, the secondary key breaks ties,
 * FIFO on equal keys, Top, a mix with repeated keys, and Clear.
 */
TEST_ONCE(open_list_2d)
{
    pddl_open_list_t *list = pddlOpenListNew(2);

    checkEmpty(list);

    /* primary key takes precedence: (3,9) must come before (5,0) */
    int ca[] = {5, 0};
    int cb[] = {3, 9};
    pushInt(list, 2, ca, 1);
    pushInt(list, 2, cb, 2);
    checkNumBuckets(list, 2);
    checkPop(list, 2, cb, 2);  /* (3,...) < (5,...) */
    checkPop(list, 2, ca, 1);
    checkEmpty(list);

    /* secondary key breaks ties on equal primary */
    int c1[] = {4, 1};
    int c2[] = {4, 5};
    int c3[] = {4, 2};
    pushInt(list, 2, c2, 20);
    pushInt(list, 2, c3, 30);
    pushInt(list, 2, c1, 10);
    checkNumBuckets(list, 3);
    checkPop(list, 2, c1, 10);  /* (4,1) */
    checkPop(list, 2, c3, 30);  /* (4,2) */
    checkPop(list, 2, c2, 20);  /* (4,5) */
    checkEmpty(list);

    /* FIFO within identical (key0, key1) */
    int csame[] = {6, 6};
    pushInt(list, 2, csame, 100);
    pushInt(list, 2, csame, 101);
    pushInt(list, 2, csame, 102);
    checkNumBuckets(list, 1);
    checkPop(list, 2, csame, 100);
    checkPop(list, 2, csame, 101);
    checkPop(list, 2, csame, 102);
    checkEmpty(list);

    /* top does not remove the element */
    int ct[] = {8, 1};
    pushInt(list, 2, ct, 55);
    checkTop(list, 2, ct, 55);
    checkTop(list, 2, ct, 55);
    checkPop(list, 2, ct, 55);
    checkEmpty(list);

    /* larger mix: push many elements with repeated keys, verify global order */
    int entries[][2] = {{2,5},{1,3},{1,1},{3,0},{2,2},{1,3},{2,2}};
    int n_entries = 7;
    for (int i = 0; i < n_entries; ++i)
        pushInt(list, 2, entries[i], (pddl_state_id_t)i);
    checkNumBuckets(list, 5);  /* (1,3) and (2,2) are repeated */
    int n = popAllCheckOrder(list, 2);
    assert(n == n_entries);
    checkEmpty(list);

    /* clear */
    pushInt(list, 2, ca, 1);
    pushInt(list, 2, cb, 2);
    pddlOpenListClear(list);
    checkEmpty(list);

    pddlOpenListDel(list);
}

/*
 * 3-D int keys: lexicographic ordering on each of the three positions,
 * FIFO on equal keys, Top, a mix with repeated keys, and Clear.
 */
TEST_ONCE(open_list_3d)
{
    pddl_open_list_t *list = pddlOpenListNew(3);

    checkEmpty(list);

    /* primary key dominates: (1,...) < (2,...) */
    int ca[] = {2, 9, 9};
    int cb[] = {1, 0, 0};
    pushInt(list, 3, ca, 1);
    pushInt(list, 3, cb, 2);
    checkNumBuckets(list, 2);
    checkPop(list, 3, cb, 2);
    checkPop(list, 3, ca, 1);
    checkEmpty(list);

    /* secondary tiebreaker: equal primary, (5,2,...) < (5,7,...) */
    int c1[] = {5, 2, 9};
    int c2[] = {5, 7, 0};
    pushInt(list, 3, c2, 20);
    pushInt(list, 3, c1, 10);
    checkPop(list, 3, c1, 10);
    checkPop(list, 3, c2, 20);
    checkEmpty(list);

    /* tertiary tiebreaker: equal primary+secondary, (5,3,1) < (5,3,8) */
    int c3[] = {5, 3, 1};
    int c4[] = {5, 3, 8};
    pushInt(list, 3, c4, 40);
    pushInt(list, 3, c3, 30);
    checkPop(list, 3, c3, 30);
    checkPop(list, 3, c4, 40);
    checkEmpty(list);

    /* FIFO within identical 3-D key */
    int csame[] = {3, 3, 3};
    pushInt(list, 3, csame, 100);
    pushInt(list, 3, csame, 101);
    pushInt(list, 3, csame, 102);
    checkNumBuckets(list, 1);
    checkPop(list, 3, csame, 100);
    checkPop(list, 3, csame, 101);
    checkPop(list, 3, csame, 102);
    checkEmpty(list);

    /* top does not remove */
    int ct[] = {1, 1, 1};
    pushInt(list, 3, ct, 77);
    checkTop(list, 3, ct, 77);
    checkTop(list, 3, ct, 77);
    checkPop(list, 3, ct, 77);
    checkEmpty(list);

    /* larger mix: 12 entries with various 3-D keys, verify global order */
    int entries[][3] = {
        {3,1,2}, {1,5,0}, {3,1,1}, {2,2,2},
        {1,5,0}, {3,1,2}, {2,1,9}, {1,4,7},
        {2,2,1}, {3,0,5}, {1,5,1}, {2,1,8}
    };
    int n_entries = 12;
    for (int i = 0; i < n_entries; ++i)
        pushInt(list, 3, entries[i], (pddl_state_id_t)i);
    checkNumBuckets(list, 10);  /* (3,1,2) and (1,5,0) are repeated */
    int n = popAllCheckOrder(list, 3);
    assert(n == n_entries);
    checkEmpty(list);

    /* clear */
    pushInt(list, 3, ca, 5);
    pushInt(list, 3, cb, 6);
    pddlOpenListClear(list);
    checkEmpty(list);

    pddlOpenListDel(list);
}

/*
 * 1-D keys mixing int and float values: ordered by numeric value, int 2
 * and float 2.0 share a bucket (FIFO), many distinct values, and Clear.
 */
TEST_ONCE(open_list_num_1d)
{
    pddl_open_list_t *list = pddlOpenListNew(1);

    checkEmpty(list);

    /* mixed integers and floats are ordered by value: -1 < 1.5 < 2 < 2.5 */
    pddl_num_t vneg, v15, v2i, v2f, v25;
    pddlNumSetInt(&vneg, -1);
    pddlNumSetFlt(&v15, 1.5);
    pddlNumSetInt(&v2i, 2);
    pddlNumSetFlt(&v2f, 2.0);
    pddlNumSetFlt(&v25, 2.5);
    pddlOpenListPush(list, &v25, 1);
    pddlOpenListPush(list, &v2i, 2);
    pddlOpenListPush(list, &v2f, 3);  /* same bucket as v2i: FIFO after 2 */
    pddlOpenListPush(list, &v15, 4);
    pddlOpenListPush(list, &vneg, 5);
    checkNumBuckets(list, 4);  /* int 2 and float 2.0 share a bucket */
    checkTopNum(list, 1, &vneg, 5);
    checkTopNum(list, 1, &vneg, 5);
    checkPopNum(list, 1, &vneg, 5);
    checkPopNum(list, 1, &v15, 4);
    checkPopNum(list, 1, &v2i, 2);
    checkPopNum(list, 1, &v2f, 3);  /* 2 == 2.0 under pddlNumCmp() */
    checkPopNum(list, 1, &v25, 1);
    checkEmpty(list);

    /* FIFO within the same value */
    pddlOpenListPush(list, &v15, 10);
    pddlOpenListPush(list, &v15, 11);
    pddlOpenListPush(list, &v15, 12);
    checkNumBuckets(list, 1);
    checkPopNum(list, 1, &v15, 10);
    checkPopNum(list, 1, &v15, 11);
    checkPopNum(list, 1, &v15, 12);
    checkEmpty(list);

    /* many distinct values, verify ascending order */
    for (int i = 0; i < 50; ++i){
        pddl_num_t v;
        if (i % 2 == 0){
            pddlNumSetInt(&v, (i * 17) % 53 - 20);
        }else{
            pddlNumSetFlt(&v, ((i * 17) % 53 - 20) + 0.25);
        }
        pddlOpenListPush(list, &v, (pddl_state_id_t)i);
    }
    /* 17 and 53 are coprime, so the 25 integers are distinct, and so are
     * the 25 floats which never coincide with an integer */
    checkNumBuckets(list, 50);
    int count = popAllCheckOrder(list, 1);
    assert(count == 50);
    checkEmpty(list);

    /* clear */
    pddlOpenListPush(list, &v15, 1);
    pddlOpenListPush(list, &v25, 2);
    pddlOpenListClear(list);
    checkEmpty(list);

    pddlOpenListDel(list);
}

/*
 * 2-D keys mixing int and float values: lexicographic ordering by numeric
 * value, int 2 and float 2.0 are equal in the primary key, FIFO on equal
 * keys, and Clear.
 */
TEST_ONCE(open_list_num_2d)
{
    pddl_open_list_t *list = pddlOpenListNew(2);

    checkEmpty(list);

    /* primary key dominates: (1.5, 100) < (2, -100) */
    pddl_num_t ka[2], kb[2];
    pddlNumSetInt(&ka[0], 2);
    pddlNumSetInt(&ka[1], -100);
    pddlNumSetFlt(&kb[0], 1.5);
    pddlNumSetInt(&kb[1], 100);
    pddlOpenListPush(list, ka, 1);
    pddlOpenListPush(list, kb, 2);
    checkNumBuckets(list, 2);
    checkPopNum(list, 2, kb, 2);
    checkPopNum(list, 2, ka, 1);
    checkEmpty(list);

    /* secondary tiebreaker on equal primary (int 2 vs float 2.0) */
    pddl_num_t k1[2], k2[2];
    pddlNumSetInt(&k1[0], 2);
    pddlNumSetFlt(&k1[1], 0.5);
    pddlNumSetFlt(&k2[0], 2.0);
    pddlNumSetInt(&k2[1], 1);
    pddlOpenListPush(list, k2, 20);
    pddlOpenListPush(list, k1, 10);
    checkNumBuckets(list, 2);
    checkTopNum(list, 2, k1, 10);
    checkPopNum(list, 2, k1, 10);
    checkPopNum(list, 2, k2, 20);
    checkEmpty(list);

    /* FIFO within identical keys */
    pddlOpenListPush(list, k1, 100);
    pddlOpenListPush(list, k1, 101);
    pddlOpenListPush(list, k1, 102);
    checkNumBuckets(list, 1);
    checkPopNum(list, 2, k1, 100);
    checkPopNum(list, 2, k1, 101);
    checkPopNum(list, 2, k1, 102);
    checkEmpty(list);

    /* clear */
    pddlOpenListPush(list, ka, 1);
    pddlOpenListPush(list, kb, 2);
    pddlOpenListClear(list);
    checkEmpty(list);

    pddlOpenListDel(list);
}
