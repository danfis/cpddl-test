/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * Tests of the search space (pddl/search_space.h), in particular of the
 * compact storage of search nodes in segments of different types and the
 * promotion of segments.
 *
 * All tests are TEST_ONCE (not per task).
 * Run with:  cd tests && make && ./test -a -T _ -s search_space_
 */

#include "pddl/search_space.h"
#include "test.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** Segment types; these must mirror NODE_*_TYPE in src/search_space.c */
#define SMALL 0
#define INT 1
#define NUM 2

/** Largest parent ID representable in the small segment type */
#define SMALL_MAX_PARENT_ID ((pddl_state_id_t)0x7FFFFEu)
/** Largest valid state ID */
#define STATE_ID_MAX ((pddl_state_id_t)0x7FFFFFFEu)

/** Search space together with a node */
struct space {
    pddl_err_t err;
    pddl_search_space_t space;
    pddl_search_space_node_t node;
};
typedef struct space space_t;

static void spaceInit(space_t *s)
{
    memset(s, 0, sizeof(*s));
    pddlErrInit(&s->err);
    pddlSearchSpaceInit(&s->space, &s->err);
    assert(pddlSearchSpaceSize(&s->space) == 0);
}

static void spaceFree(space_t *s)
{
    pddlSearchSpaceFree(&s->space);
}

/** Adds the I-th node and asserts it gets the ID I */
static void spaceAdd(space_t *s, int i)
{
    pddl_state_id_t id = pddlSearchSpaceAdd(&s->space);
    assert(id == (pddl_state_id_t)i);
    assert(pddlSearchSpaceSize(&s->space) == (size_t)i + 1);
}

/** Adds the nodes 0, ..., NUM - 1 */
static void spaceAddN(space_t *s, int num)
{
    for (int i = 0; i < num; ++i)
        spaceAdd(s, i);
}

/** Returns the type of the segment storing the node ID */
static int segmType(const space_t *s, pddl_state_id_t id)
{
    size_t per_segm = pddlSearchSpaceNodesPerSegment();
    return s->space.segm_type[id / per_segm];
}

/** Stores the search data of the node ID */
static void nodeSet(space_t *s,
                    pddl_state_id_t id,
                    pddl_bool_t is_closed,
                    pddl_state_id_t parent_id,
                    const pddl_num_t *g)
{
    s->node.id = id;
    s->node.is_closed = is_closed;
    s->node.parent_id = parent_id;
    s->node.g_value = *g;
    pddlSearchSpaceSet(&s->space, &s->node);
}

/** Stores the search data of the node ID with an integer g-value G */
static void nodeSetInt(space_t *s,
                       pddl_state_id_t id,
                       pddl_bool_t is_closed,
                       pddl_state_id_t parent_id,
                       int g)
{
    pddl_num_t num;
    pddlNumSetInt(&num, g);
    nodeSet(s, id, is_closed, parent_id, &num);
}

/** Asserts the stored search data of the node ID */
static void assertNode(space_t *s,
                       pddl_state_id_t id,
                       pddl_bool_t is_closed,
                       pddl_state_id_t parent_id,
                       const pddl_num_t *g)
{
    memset(&s->node, 0xff, sizeof(s->node));
    pddlSearchSpaceGet(&s->space, id, &s->node);
    assert(s->node.id == id);
    assert(s->node.is_closed == is_closed);
    assert(s->node.parent_id == parent_id);
    assert(pddlNumExactEq(&s->node.g_value, g));
}

/** Asserts the stored search data of the node ID with an integer g-value */
static void assertNodeInt(space_t *s,
                          pddl_state_id_t id,
                          pddl_bool_t is_closed,
                          pddl_state_id_t parent_id,
                          int g)
{
    pddl_num_t num;
    pddlNumSetInt(&num, g);
    assertNode(s, id, is_closed, parent_id, &num);
}

/*
 * Sets up the nodes 0, 1, 2 of a fresh small segment with distinct search
 * data that are checked by assertKeptNodes() after a promotion.
 */
static void setKeptNodes(space_t *s)
{
    spaceAddN(s, 4);
    nodeSetInt(s, 0, pddl_true, PDDL_NO_STATE_ID, 0);
    nodeSetInt(s, 1, pddl_false, 0, 255);
    nodeSetInt(s, 2, pddl_true, SMALL_MAX_PARENT_ID, 7);
    assert(segmType(s, 0) == SMALL);
}

/** Asserts the nodes set by setKeptNodes() */
static void assertKeptNodes(space_t *s)
{
    assertNodeInt(s, 0, pddl_true, PDDL_NO_STATE_ID, 0);
    assertNodeInt(s, 1, pddl_false, 0, 255);
    assertNodeInt(s, 2, pddl_true, SMALL_MAX_PARENT_ID, 7);
}

/*
 * Newly added nodes get consecutive IDs, are not closed, have no parent
 * and zero g-value, and are stored in a small segment; setting one node
 * does not change the others.
 */
TEST_ONCE(search_space_node_default)
{
    space_t s;
    spaceInit(&s);
    spaceAddN(&s, 3);
    for (int i = 0; i < 3; ++i)
        assertNodeInt(&s, i, pddl_false, PDDL_NO_STATE_ID, 0);
    assert(segmType(&s, 0) == SMALL);

    nodeSetInt(&s, 1, pddl_true, 0, 3);
    assertNodeInt(&s, 0, pddl_false, PDDL_NO_STATE_ID, 0);
    assertNodeInt(&s, 1, pddl_true, 0, 3);
    assertNodeInt(&s, 2, pddl_false, PDDL_NO_STATE_ID, 0);
    spaceAdd(&s, 3);
    assertNodeInt(&s, 3, pddl_false, PDDL_NO_STATE_ID, 0);
    assertNodeInt(&s, 1, pddl_true, 0, 3);
    spaceFree(&s);
}

/*
 * Values representable in the small segment type (g-values 0..255, parent
 * IDs up to 0x7FFFFE, and no parent) round-trip without promotion.
 */
TEST_ONCE(search_space_node_small)
{
    space_t s;
    spaceInit(&s);
    spaceAddN(&s, 4);
    nodeSetInt(&s, 0, pddl_true, PDDL_NO_STATE_ID, 0);
    nodeSetInt(&s, 1, pddl_false, 0, 255);
    nodeSetInt(&s, 2, pddl_true, SMALL_MAX_PARENT_ID, 128);
    nodeSetInt(&s, 3, pddl_false, 2, 1);
    assert(segmType(&s, 0) == SMALL);
    assertNodeInt(&s, 0, pddl_true, PDDL_NO_STATE_ID, 0);
    assertNodeInt(&s, 1, pddl_false, 0, 255);
    assertNodeInt(&s, 2, pddl_true, SMALL_MAX_PARENT_ID, 128);
    assertNodeInt(&s, 3, pddl_false, 2, 1);
    spaceFree(&s);
}

/*
 * A g-value above 255, a negative g-value, or a parent ID not fitting into
 * the small type promotes the segment to the int type while all other
 * nodes of the segment keep their values, and the int segment is not
 * demoted by writing small values.
 */
TEST_ONCE(search_space_node_promote_int)
{
    for (int c = 0; c < 4; ++c){
        space_t s;
        spaceInit(&s);
        setKeptNodes(&s);
        if (c == 0){
            nodeSetInt(&s, 3, pddl_false, 1, 256);
            assert(segmType(&s, 0) == INT);
            assertNodeInt(&s, 3, pddl_false, 1, 256);

        }else if (c == 1){
            nodeSetInt(&s, 3, pddl_true, 1, -1);
            assert(segmType(&s, 0) == INT);
            assertNodeInt(&s, 3, pddl_true, 1, -1);

        }else if (c == 2){
            nodeSetInt(&s, 3, pddl_false, SMALL_MAX_PARENT_ID + 1, 1);
            assert(segmType(&s, 0) == INT);
            assertNodeInt(&s, 3, pddl_false, SMALL_MAX_PARENT_ID + 1, 1);

        }else{
            nodeSetInt(&s, 3, pddl_true, STATE_ID_MAX, INT_MAX);
            assert(segmType(&s, 0) == INT);
            assertNodeInt(&s, 3, pddl_true, STATE_ID_MAX, INT_MAX);
        }
        assertKeptNodes(&s);

        nodeSetInt(&s, 3, pddl_false, PDDL_NO_STATE_ID, 2);
        assert(segmType(&s, 0) == INT);
        assertNodeInt(&s, 3, pddl_false, PDDL_NO_STATE_ID, 2);
        assertKeptNodes(&s);
        spaceFree(&s);
    }
}

/*
 * A float g-value, a g-value with a non-zero delta, or an infinite g-value
 * promotes the segment to the num type, both from the small and from the
 * int type, while all other nodes of the segment keep their values.
 */
TEST_ONCE(search_space_node_promote_num)
{
    for (int from_int = 0; from_int < 2; ++from_int){
        for (int c = 0; c < 3; ++c){
            space_t s;
            spaceInit(&s);
            setKeptNodes(&s);
            if (from_int){
                nodeSetInt(&s, 3, pddl_true, PDDL_NO_STATE_ID, -5);
                assert(segmType(&s, 0) == INT);
            }

            pddl_num_t g;
            if (c == 0){
                pddlNumSetFlt(&g, 1.5f);
            }else if (c == 1){
                pddlNumSetIntDelta(&g, 3, 1);
            }else{
                pddlNumSetInf(&g);
            }
            nodeSet(&s, 2, pddl_false, 1, &g);
            assert(segmType(&s, 0) == NUM);
            assertNode(&s, 2, pddl_false, 1, &g);
            assertNodeInt(&s, 0, pddl_true, PDDL_NO_STATE_ID, 0);
            assertNodeInt(&s, 1, pddl_false, 0, 255);
            if (from_int){
                assertNodeInt(&s, 3, pddl_true, PDDL_NO_STATE_ID, -5);
            }else{
                assertNodeInt(&s, 3, pddl_false, PDDL_NO_STATE_ID, 0);
            }

            nodeSetInt(&s, 2, pddl_true, STATE_ID_MAX, 4);
            assert(segmType(&s, 0) == NUM);
            assertNodeInt(&s, 2, pddl_true, STATE_ID_MAX, 4);
            spaceFree(&s);
        }
    }
}

/*
 * A newly allocated segment inherits the type of the previous segment and
 * nodes on both sides of the segment boundary keep their search data;
 * promoting the new segment does not change the previous one.
 */
TEST_ONCE(search_space_node_segm_inherit)
{
    space_t s;
    spaceInit(&s);
    int per_segm = pddlSearchSpaceNodesPerSegment();
    assert(per_segm > 0);
    assert((per_segm & (per_segm - 1)) == 0);

    spaceAddN(&s, per_segm);
    nodeSetInt(&s, per_segm - 1, pddl_true, 0, 1000);
    assert(segmType(&s, 0) == INT);
    assert(s.space.segm_size == 1);

    spaceAdd(&s, per_segm);
    assert(s.space.segm_size == 2);
    assert(segmType(&s, per_segm) == INT);
    assertNodeInt(&s, per_segm, pddl_false, PDDL_NO_STATE_ID, 0);
    nodeSetInt(&s, per_segm, pddl_false, per_segm - 1, 1);
    assert(segmType(&s, per_segm) == INT);

    pddl_num_t g;
    pddlNumSetFlt(&g, 0.25f);
    nodeSet(&s, per_segm, pddl_true, per_segm - 1, &g);
    assert(segmType(&s, 0) == INT);
    assert(segmType(&s, per_segm) == NUM);
    assertNode(&s, per_segm, pddl_true, per_segm - 1, &g);
    assertNodeInt(&s, per_segm - 1, pddl_true, 0, 1000);
    assertNodeInt(&s, 0, pddl_false, PDDL_NO_STATE_ID, 0);
    spaceFree(&s);
}

/*
 * Getting a node that was not added panics.
 */
TEST_PANIC_ONCE(search_space_get_invalid_id)
{
    pddl_search_space_t sp;
    pddlSearchSpaceInit(&sp, NULL);
    pddl_state_id_t id = pddlSearchSpaceAdd(&sp);
    assert(id == 0);
    pddl_search_space_node_t node;
    pddlSearchSpaceGet(&sp, 1, &node);
}
