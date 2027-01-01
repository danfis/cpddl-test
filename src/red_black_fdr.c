#include "test.h"
#include "context.h"
#include <assert.h>

/** Returns the overall number of delete effects that are also mutex with the
 *  precondition, i.e., the delete effects that are useless. */
static int numUselessDelEffs(const pddl_strips_t *strips,
                             const pddl_mutex_pairs_t *mutex)
{
    int num = 0;
    for (int oi = 0; oi < strips->op.op_size; ++oi){
        const pddl_strips_op_t *op = strips->op.op[oi];
        PDDL_ISET_FOR_EACH(&op->del_eff, fact)
            num += pddlMutexPairsIsMutexFactSet(mutex, fact, &op->pre);
    }
    return num;
}

/** Constructs red-black FDR and checks it */
static void redBlack(const pddl_mutex_pairs_t *fw_mutex, pddl_fdr_t *fdr)
{
    pddl_red_black_fdr_config_t cfg = PDDL_RED_BLACK_FDR_CONFIG_INIT;
    int num = pddlRedBlackFDRInitFromStrips(fdr, &C.strips, &C.mg, &C.mutex,
                                            fw_mutex, &cfg, &C.err);
    assert(num == 1);
    assert(pddlRedBlackCheck(fdr, &C.err) == 1);
}

/*
 * Red-black FDR can be constructed without forward mutexes, and with forward
 * mutexes being the same object as the input mutexes, and the input task and
 * mutexes are not changed. If there are no useless delete effects, forward
 * mutexes make no difference.
 */
TEST_COND(red_black_fdr_fw_mutex, strips, LP)
{
    if (C.strips.has_cond_eff || C.strips.goal_is_unreachable)
        return;
    pddlMutexPairsInitStrips(&C.mutex, &C.strips);
    C.mutex_set = 1;
    pddlMutexPairsAddMGroups(&C.mutex, &C.mg);
    // Without these pairs, operators with both a fact and its negation in the
    // precondition are not recognized as unreachable, which is not supported
    pddlStripsNegatedFactPairsToMutexPairs(&C.strips, &C.mutex);
    size_t num_mutex_pairs = C.mutex.num_mutex_pairs;
    int num_useless = numUselessDelEffs(&C.strips, &C.mutex);

    pddl_fdr_t fdr_null, fdr_same;
    redBlack(NULL, &fdr_null);
    redBlack(&C.mutex, &fdr_same);
    assert(C.mutex.num_mutex_pairs == num_mutex_pairs);
    assert(numUselessDelEffs(&C.strips, &C.mutex) == num_useless);
    assert(fdr_null.op.op_size == fdr_same.op.op_size);
    if (num_useless == 0)
        assert(fdr_null.var.var_size == fdr_same.var.var_size);
    pddlFDRFree(&fdr_null);
    pddlFDRFree(&fdr_same);
}
