/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * Tests of the plan module (pddl/plan.h): plans as sequences of operator
 * IDs and of operator names, on a small hand-built FDR task.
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

/** Pointer to a temporary integer pddl_num_t of the value V */
#define NUM(V) (&(pddl_num_t)PDDL_NUM_INT_INIT(V))

/** Initializes FDR with VAR_SIZE variables each having VAL_SIZE values;
 *  the initial state assigns 0 to all variables. */
static void taskInit(pddl_fdr_t *fdr, int var_size, int val_size)
{
    memset(fdr, 0, sizeof(*fdr));
    for (int var = 0; var < var_size; ++var){
        pddl_fdr_var_t *v = pddlFDRVarsAdd(&fdr->var, val_size);
        assert(v->var_id == var);
    }
    fdr->init = PDDL_ZALLOC_ARR(int, var_size);
    pddlFDROpsInit(&fdr->op);
    pddlFDRPartStateInit(&fdr->goal);
}

/** Sets the (var, val) pairs from the END-terminated list VV in PS */
static void setPartState(pddl_fdr_part_state_t *ps, const int *vv)
{
    for (int i = 0; vv[i] != END; i += 2)
        pddlFDRPartStateSet(ps, vv[i], vv[i + 1]);
}

/** Adds a new operator; PRE and EFF are END-terminated lists of
 *  (var, val) pairs. */
static void taskAddOp(pddl_fdr_t *fdr,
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
    pddlFDROpsAddSteal(&fdr->op, op);
}

/** Builds the task with the operators x0-x1 (cost 2), y0-y1 (3), x1-x2 (1)
 *  and y0-y2 (1), and the plan x0-x1, y0-y1, x1-x2 (cost 6) in PLAN
 *  (initialized). */
static void buildPlan(pddl_fdr_t *fdr, pddl_plan_op_ids_t *plan)
{
    taskInit(fdr, 2, 3);
    taskAddOp(fdr, "x0-x1", 2, (int[]){ 0, 0, END }, (int[]){ 0, 1, END });
    taskAddOp(fdr, "y0-y1", 3, (int[]){ 1, 0, END }, (int[]){ 1, 1, END });
    taskAddOp(fdr, "x1-x2", 1, (int[]){ 0, 1, END }, (int[]){ 0, 2, END });
    taskAddOp(fdr, "y0-y2", 1, (int[]){ 1, 0, END }, (int[]){ 1, 2, END });

    pddlPlanOpIDsAppend(plan, 0, NUM(2));
    pddlPlanOpIDsAppend(plan, 1, NUM(3));
    pddlPlanOpIDsAppend(plan, 2, NUM(1));
}

/** Asserts that NUM is the integer V */
static void assertCost(const pddl_num_t *num, int v)
{
    pddl_num_t exp;
    pddlNumSetInt(&exp, v);
    assert(pddlNumExactEq(num, &exp));
}

/** Asserts that PLAN consists of the operators OPS (of size SIZE) */
static void assertOpIDs(const pddl_plan_op_ids_t *plan, const int *ops,
                        int size)
{
    assert(pddlIVecSize(&plan->op) == size);
    for (int i = 0; i < size; ++i)
        assert(pddlIVecGet(&plan->op, i) == ops[i]);
}

/** Asserts that PLAN consists of the operator names OPS (of size SIZE) */
static void assertOpNames(const pddl_plan_op_names_t *plan,
                          const char **ops,
                          int size)
{
    assert(plan->op_size == size);
    for (int i = 0; i < size; ++i)
        assert(strcmp(plan->op[i], ops[i]) == 0);
}

/** Asserts that the text written to FOUT is EXP, and closes FOUT */
static void assertWritten(FILE *fout, const char *exp)
{
    rewind(fout);
    char buf[256];
    size_t size = fread(buf, 1, sizeof(buf) - 1, fout);
    buf[size] = '\0';
    fclose(fout);
    assert(strcmp(buf, exp) == 0);
}

/*
 * pddlPlanOpIDsAppend() appends operators and sums their costs,
 * pddlPlanOpIDsSetCost() replaces the cost and further operators add to
 * it, pddlPlanOpIDsClear() makes the plan empty with zero cost, and the
 * plan can be built again after that.
 */
TEST_ONCE(plan_op_ids_build)
{
    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    assertOpIDs(&plan, NULL, 0);
    assertCost(&plan.cost, 0);

    pddlPlanOpIDsAppend(&plan, 3, NUM(2));
    pddlPlanOpIDsAppend(&plan, 1, NUM(0));
    pddlPlanOpIDsAppend(&plan, 3, NUM(4));
    assertOpIDs(&plan, (int[]){ 3, 1, 3 }, 3);
    assertCost(&plan.cost, 6);

    pddlPlanOpIDsSetCost(&plan, NUM(10));
    assertCost(&plan.cost, 10);
    pddlPlanOpIDsAppend(&plan, 2, NUM(1));
    assertOpIDs(&plan, (int[]){ 3, 1, 3, 2 }, 4);
    assertCost(&plan.cost, 11);

    pddlPlanOpIDsClear(&plan);
    assertOpIDs(&plan, NULL, 0);
    assertCost(&plan.cost, 0);

    pddlPlanOpIDsAppend(&plan, 4, NUM(1));
    assertOpIDs(&plan, (int[]){ 4 }, 1);
    assertCost(&plan.cost, 1);
    pddlPlanOpIDsFree(&plan);
}

/*
 * pddlPlanOpIDsInitCopy() creates a deep copy independent of the source.
 */
TEST_ONCE(plan_op_ids_copy)
{
    pddl_fdr_t fdr;
    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    buildPlan(&fdr, &plan);

    pddl_plan_op_ids_t copy;
    pddlPlanOpIDsInitCopy(&copy, &plan);
    assert(pddlIVecData(&copy.op) != pddlIVecData(&plan.op));
    assertOpIDs(&copy, (int[]){ 0, 1, 2 }, 3);
    assertCost(&copy.cost, 6);

    // The copy is independent of the source
    pddlPlanOpIDsFree(&plan);
    assertOpIDs(&copy, (int[]){ 0, 1, 2 }, 3);
    assertCost(&copy.cost, 6);

    pddlPlanOpIDsFree(&copy);
    pddlFDRFree(&fdr);
}

/*
 * pddlPlanOpIDsUpdateAuxiliaryOps() removes auxiliary operators and
 * recomputes the cost.
 */
TEST_ONCE(plan_op_ids_update_aux_ops)
{
    pddl_fdr_t fdr;
    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    buildPlan(&fdr, &plan);
    fdr.op.op[1]->is_aux_remove_from_plan = pddl_true;

    pddlPlanOpIDsUpdateAuxiliaryOps(&plan, &fdr);
    assertOpIDs(&plan, (int[]){ 0, 2 }, 2);
    assertCost(&plan.cost, 3);

    pddlPlanOpIDsFree(&plan);
    pddlFDRFree(&fdr);
}

/*
 * pddlPlanOpIDsPrint() writes the expected text.
 */
TEST_ONCE(plan_op_ids_print)
{
    pddl_fdr_t fdr;
    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    buildPlan(&fdr, &plan);

    FILE *fout = tmpfile();
    assert(fout != NULL);
    pddlPlanOpIDsPrint(&plan, &fdr.op, fout);
    assertWritten(fout, ";; Cost: 6\n"
                        ";; Length: 3\n"
                        "(x0-x1) ;; cost: 2\n"
                        "(y0-y1) ;; cost: 3\n"
                        "(x1-x2) ;; cost: 1\n");

    pddlPlanOpIDsFree(&plan);
    pddlFDRFree(&fdr);
}

/*
 * pddlPlanOpNamesAppend() appends copies of the names and sums their
 * costs, pddlPlanOpNamesSetCost() replaces the cost and further operators
 * add to it, pddlPlanOpNamesInitCopy() creates a deep copy independent of
 * the source, and pddlPlanOpNamesClear() makes the plan empty with zero
 * cost.
 */
TEST_ONCE(plan_op_names_build)
{
    pddl_plan_op_names_t plan;
    pddlPlanOpNamesInit(&plan);
    assertOpNames(&plan, NULL, 0);
    assertCost(&plan.cost, 0);

    char name[16];
    strcpy(name, "move a b");
    pddlPlanOpNamesAppend(&plan, name, NUM(2));
    assert(plan.op[0] != name);
    strcpy(name, "pick a");
    pddlPlanOpNamesAppend(&plan, name, NUM(3));
    assertOpNames(&plan, (const char *[]){ "move a b", "pick a" }, 2);
    assertCost(&plan.cost, 5);

    pddlPlanOpNamesSetCost(&plan, NUM(4));
    assertCost(&plan.cost, 4);
    pddlPlanOpNamesAppend(&plan, "put a", NUM(3));
    assertOpNames(&plan, (const char *[]){ "move a b", "pick a", "put a" },
                  3);
    assertCost(&plan.cost, 7);

    pddl_plan_op_names_t copy;
    pddlPlanOpNamesInitCopy(&copy, &plan);
    assert(copy.op[0] != plan.op[0]);
    assertOpNames(&copy, (const char *[]){ "move a b", "pick a", "put a" },
                  3);
    assertCost(&copy.cost, 7);

    pddlPlanOpNamesClear(&plan);
    assertOpNames(&plan, NULL, 0);
    assertCost(&plan.cost, 0);
    pddlPlanOpNamesAppend(&plan, "drop a", NUM(1));
    assertOpNames(&plan, (const char *[]){ "drop a" }, 1);
    assertCost(&plan.cost, 1);

    // The copy is independent of the source
    pddlPlanOpNamesFree(&plan);
    assertOpNames(&copy, (const char *[]){ "move a b", "pick a", "put a" },
                  3);
    assertCost(&copy.cost, 7);
    pddlPlanOpNamesFree(&copy);
}

/*
 * pddlPlanOpNamesSetFromOpIDs() replaces an older plan with the names of
 * the operators and the cost of the plan of operator IDs, including
 * auxiliary operators.
 */
TEST_ONCE(plan_op_names_from_op_ids)
{
    pddl_fdr_t fdr;
    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    buildPlan(&fdr, &plan);
    fdr.op.op[1]->is_aux_remove_from_plan = pddl_true;

    pddl_plan_op_names_t names;
    pddlPlanOpNamesInit(&names);
    pddlPlanOpNamesAppend(&names, "old", NUM(9));
    pddlPlanOpNamesSetFromOpIDs(&names, &plan, &fdr.op);
    assertOpNames(&names, (const char *[]){ "x0-x1", "y0-y1", "x1-x2" }, 3);
    assertCost(&names.cost, 6);

    pddlPlanOpNamesFree(&names);
    pddlPlanOpIDsFree(&plan);
    pddlFDRFree(&fdr);
}

/*
 * pddlPlanOpNamesPrint() writes the expected text, also for an empty plan.
 */
TEST_ONCE(plan_op_names_print)
{
    pddl_plan_op_names_t plan;
    pddlPlanOpNamesInit(&plan);

    FILE *fout = tmpfile();
    assert(fout != NULL);
    pddlPlanOpNamesPrint(&plan, fout);
    assertWritten(fout, ";; Cost: 0\n"
                        ";; Length: 0\n");

    pddlPlanOpNamesAppend(&plan, "move a b", NUM(2));
    pddlPlanOpNamesAppend(&plan, "pick a", NUM(3));
    fout = tmpfile();
    assert(fout != NULL);
    pddlPlanOpNamesPrint(&plan, fout);
    assertWritten(fout, ";; Cost: 5\n"
                        ";; Length: 2\n"
                        "(move a b)\n"
                        "(pick a)\n");
    pddlPlanOpNamesFree(&plan);
}
