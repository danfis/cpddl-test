#include "test.h"
#include "context.h"
#include <assert.h>

/*
 * LM-cut is admissible along the known optimal plan: its value is at most the
 * cost of the rest of the plan.
 */
TEST(lmc, fdr)
{
    // Not every task has a known plan
    if (C.plan_file_path[0] == 0x0)
        return;

    pddl_plan_file_fdr_t plan;
    int ret = pddlPlanFileFDRInit(&plan, &C.fdr, C.plan_file_path, &C.err);
    assert(ret == 0);

    pddl_lm_cut_t lmc;
    ret = pddlLMCutInitFDR(&lmc, &C.fdr, 0, 0, NULL, &C.err);
    assert(ret == 0);
    int cost = plan.cost;
    for (int i = 0; i < plan.state_size; ++i){
        int c = pddlLMCut(&lmc, plan.state[i], &C.fdr.var, NULL, NULL);
        assert(c <= cost);
        if (i < pddlIVecSize(&plan.op))
            cost -= C.fdr.op.op[pddlIVecGet(&plan.op, i)]->cost;
    }
    pddlLMCutFree(&lmc);
    pddlPlanFileFDRFree(&plan);
}
