/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * Tests of the plan module (pddl/plan.h) on small hand-built FDR tasks.
 *
 * All tests are TEST_ONCE (not per task).
 * Run with:  cd tests && make && ./test -T _ -s plan_
 */

#include "pddl/plan.h"
#include "pddl/alloc.h"
#include "test.h"
#include <assert.h>
#include <string.h>

/** Terminator of (var, val) lists passed to taskAddOp() */
#define END -1

/** Hand-built FDR task whose operators the plans refer to */
struct task {
    pddl_fdr_t fdr;
};
typedef struct task task_t;

/** Initializes the task with VAR_SIZE variables each having VAL_SIZE
 *  values; the initial state assigns 0 to all variables. */
static void taskInit(task_t *t, int var_size, int val_size)
{
    memset(t, 0, sizeof(*t));
    for (int var = 0; var < var_size; ++var){
        pddl_fdr_var_t *v = pddlFDRVarsAdd(&t->fdr.var, val_size);
        assert(v->var_id == var);
    }
    t->fdr.init = PDDL_ZALLOC_ARR(int, var_size);
    pddlFDROpsInit(&t->fdr.op);
    pddlFDRPartStateInit(&t->fdr.goal);
}

/** Sets the (var, val) pairs from the END-terminated list VV in PS */
static void setPartState(pddl_fdr_part_state_t *ps, const int *vv)
{
    for (int i = 0; vv[i] != END; i += 2)
        pddlFDRPartStateSet(ps, vv[i], vv[i + 1]);
}

/** Adds a new operator and returns it; PRE and EFF are END-terminated
 *  lists of (var, val) pairs. */
static pddl_fdr_op_t *taskAddOp(task_t *t,
                                const char *name,
                                int cost,
                                const int *pre,
                                const int *eff)
{
    pddl_fdr_op_t *op = pddlFDROpNewEmpty();
    op->name = PDDL_STRDUP(name);
    op->cost = cost;
    setPartState(&op->pre, pre);
    setPartState(&op->eff, eff);
    pddlFDROpsAddSteal(&t->fdr.op, op);
    return op;
}

static void taskFree(task_t *t)
{
    pddlFDRFree(&t->fdr);
}

/** Asserts that PLAN consists of the operators OPS (of size SIZE) */
static void assertPlanOps(const pddl_plan_t *plan, const int *ops, int size)
{
    assert(plan->length == size);
    assert(pddlIVecSize(&plan->op) == size);
    for (int i = 0; i < size; ++i)
        assert(pddlIVecGet(&plan->op, i) == ops[i]);
}

/** Builds the task used by plan_copy, plan_update_aux_ops and plan_print,
 *  and the plan x0-x1, y0-y1, x1-x2 (cost 6) in PLAN (initialized) via the
 *  states 0, 1, 3, 4. Returns the ID of the last (goal) state 4. */
static pddl_state_id_t buildPathPlan(task_t *t, pddl_plan_t *plan)
{
    taskInit(t, 2, 3);
    taskAddOp(t, "x0-x1", 2, (int[]){ 0, 0, END }, (int[]){ 0, 1, END });
    taskAddOp(t, "y0-y1", 3, (int[]){ 1, 0, END }, (int[]){ 1, 1, END });
    taskAddOp(t, "x1-x2", 1, (int[]){ 0, 1, END }, (int[]){ 0, 2, END });
    taskAddOp(t, "y0-y2", 1, (int[]){ 1, 0, END }, (int[]){ 1, 2, END });

    pddlPlanSetEmptyWithInit(plan, 0);
    pddlPlanAppendTrans(plan, 0, 2, 1);
    pddlPlanAppendTrans(plan, 1, 3, 3);
    pddlPlanAppendTrans(plan, 2, 1, 4);
    return 4;
}

/*
 * pddlPlanCopy() creates a deep copy independent of the source.
 */
TEST_ONCE(plan_copy)
{
    task_t t;
    pddl_plan_t plan;
    pddlPlanInit(&plan);
    pddl_state_id_t goal = buildPathPlan(&t, &plan);

    pddl_plan_t copy;
    pddlPlanCopy(&copy, &plan);
    assert(copy.state != plan.state);
    assert(copy.state_size == plan.state_size);
    for (int i = 0; i < plan.state_size; ++i)
        assert(copy.state[i] == plan.state[i]);
    assert(pddlIVecData(&copy.op) != pddlIVecData(&plan.op));
    assert(copy.cost == plan.cost);
    assertPlanOps(&copy, (int[]){ 0, 1, 2 }, 3);

    // The copy is independent of the source
    pddlPlanFree(&plan);
    assert(copy.state[3] == goal);
    assertPlanOps(&copy, (int[]){ 0, 1, 2 }, 3);

    pddlPlanFree(&copy);
    taskFree(&t);
}

/*
 * pddlPlanUpdateAuxiliaryOps() removes auxiliary operators, recomputes
 * the cost and length, and drops the states.
 */
TEST_ONCE(plan_update_aux_ops)
{
    task_t t;
    pddl_plan_t plan;
    pddlPlanInit(&plan);
    buildPathPlan(&t, &plan);
    t.fdr.op.op[1]->is_aux_remove_from_plan = pddl_true;
    assertPlanOps(&plan, (int[]){ 0, 1, 2 }, 3);
    assert(plan.cost == 6);

    pddlPlanUpdateAuxiliaryOps(&plan, &t.fdr);
    assert(plan.state == NULL);
    assert(plan.state_size == 0);
    assert(plan.state_alloc == 0);
    assertPlanOps(&plan, (int[]){ 0, 2 }, 2);
    assert(plan.cost == 3);

    pddlPlanFree(&plan);
    taskFree(&t);
}

/*
 * pddlPlanPrint() writes the expected text.
 */
TEST_ONCE(plan_print)
{
    task_t t;
    pddl_plan_t plan;
    pddlPlanInit(&plan);
    buildPathPlan(&t, &plan);

    // Print into a temporary file and compare with the expected output
    FILE *fout = tmpfile();
    assert(fout != NULL);
    pddlPlanPrint(&plan, &t.fdr.op, fout);
    rewind(fout);
    char buf[256];
    size_t size = fread(buf, 1, sizeof(buf) - 1, fout);
    buf[size] = '\0';
    fclose(fout);
    assert(strcmp(buf, ";; Cost: 6\n"
                       ";; Length: 3\n"
                       "(x0-x1) ;; cost: 2\n"
                       "(y0-y1) ;; cost: 3\n"
                       "(x1-x2) ;; cost: 1\n") == 0);

    pddlPlanFree(&plan);
    taskFree(&t);
}

/*
 * pddlPlanSetEmptyWithInit() and pddlPlanAppendTrans() build a consistent
 * plan step by step (one more state than operators, the length and the sum
 * of the costs), and pddlPlanSetEmptyWithInit() resets a non-empty plan.
 */
TEST_ONCE(plan_build)
{
    pddl_plan_t plan;
    pddlPlanInit(&plan);

    pddlPlanSetEmptyWithInit(&plan, 7);
    assert(plan.state_size == 1);
    assert(plan.state[0] == 7);
    assert(plan.length == 0);
    assert(plan.cost == 0);
    assert(pddlIVecSize(&plan.op) == 0);

    pddlPlanAppendTrans(&plan, 3, 2, 5);
    pddlPlanAppendTrans(&plan, 1, 0, 9);
    pddlPlanAppendTrans(&plan, 3, 4, 2);
    assert(plan.state_size == 4);
    assert(plan.state[0] == 7);
    assert(plan.state[1] == 5);
    assert(plan.state[2] == 9);
    assert(plan.state[3] == 2);
    assertPlanOps(&plan, (int[]){ 3, 1, 3 }, 3);
    assert(plan.cost == 6);

    // Re-use of the non-empty plan
    pddlPlanSetEmptyWithInit(&plan, 0);
    assert(plan.state_size == 1);
    assert(plan.state[0] == 0);
    assert(plan.length == 0);
    assert(plan.cost == 0);
    assert(pddlIVecSize(&plan.op) == 0);
    pddlPlanAppendTrans(&plan, 4, 1, 1);
    assert(plan.state_size == 2);
    assert(plan.state[1] == 1);
    assertPlanOps(&plan, (int[]){ 4 }, 1);
    assert(plan.cost == 1);
    pddlPlanFree(&plan);
}

/*
 * pddlPlanAppendTrans() panics on a plan without the initial state.
 */
TEST_PANIC_ONCE(plan_append_trans_without_init)
{
    pddl_plan_t plan;
    pddlPlanInit(&plan);
    pddlPlanAppendTrans(&plan, 0, 1, 1);
}
