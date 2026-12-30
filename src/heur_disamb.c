#include "test.h"
#include "context.h"
#include "disamb_common.h"

/** All four heuristics for the same task */
struct heurs {
    pddl_hmax_t hmax;
    pddl_hadd_t hadd;
    pddl_hff_t hff;
    pddl_lm_cut_t lmc;
    /** h^ff and LM-cut do not support conditional effects */
    pddl_bool_t has_cond_eff;
};

/** Values of all four heuristics. Those of h^ff and LM-cut are -1 if the task
 *  has conditional effects. */
struct vals {
    int hmax;
    int hadd;
    int hff;
    int lmc;
};

static void heursInitFDR(struct heurs *h,
                         const pddl_fdr_t *fdr,
                         const pddl_disamb_task_t *dt)
{
    int ret = pddlHMaxInitFDR(&h->hmax, fdr, dt, &C.err);
    assert(ret == 0);
    ret = pddlHAddInitFDR(&h->hadd, fdr, dt, &C.err);
    assert(ret == 0);
    h->has_cond_eff = fdr->has_cond_eff;
    if (!h->has_cond_eff){
        ret = pddlHFFInitFDR(&h->hff, fdr, dt, &C.err);
        assert(ret == 0);
        ret = pddlLMCutInitFDR(&h->lmc, fdr, 0, 0, dt, &C.err);
        assert(ret == 0);
    }
}

static void heursInitStrips(struct heurs *h,
                            const pddl_strips_t *strips,
                            const pddl_disamb_task_t *dt)
{
    int ret = pddlHMaxInitStrips(&h->hmax, strips, dt, &C.err);
    assert(ret == 0);
    ret = pddlHAddInitStrips(&h->hadd, strips, dt, &C.err);
    assert(ret == 0);
    h->has_cond_eff = strips->has_cond_eff;
    if (!h->has_cond_eff){
        ret = pddlHFFInitStrips(&h->hff, strips, dt, &C.err);
        assert(ret == 0);
        ret = pddlLMCutInitStrips(&h->lmc, strips, 0, 0, dt, &C.err);
        assert(ret == 0);
    }
}

static void heursFree(struct heurs *h)
{
    pddlHMaxFree(&h->hmax);
    pddlHAddFree(&h->hadd);
    if (!h->has_cond_eff){
        pddlHFFFree(&h->hff);
        pddlLMCutFree(&h->lmc);
    }
}

static struct vals heursEvalFDR(struct heurs *h,
                                const int *state,
                                const pddl_fdr_vars_t *vars)
{
    struct vals v = { -1, -1, -1, -1 };
    v.hmax = pddlHMax(&h->hmax, state, vars);
    v.hadd = pddlHAdd(&h->hadd, state, vars);
    if (!h->has_cond_eff){
        v.hff = pddlHFF(&h->hff, state, vars);
        v.lmc = pddlLMCut(&h->lmc, state, vars, NULL, NULL);
    }
    return v;
}

/** The state is given as an FDR state, facts are global IDs of vars */
static struct vals heursEvalStrips(struct heurs *h,
                                   const int *state,
                                   const pddl_fdr_vars_t *vars)
{
    PDDL_ISET(s);
    for (int var = 0; var < vars->var_size; ++var)
        pddlISetAdd(&s, vars->var[var].val[state[var]].global_id);
    struct vals v = { -1, -1, -1, -1 };
    v.hmax = pddlHMaxStrips(&h->hmax, &s);
    v.hadd = pddlHAddStrips(&h->hadd, &s);
    if (!h->has_cond_eff){
        v.hff = pddlHFFStrips(&h->hff, &s);
        v.lmc = pddlLMCutStrips(&h->lmc, &s, NULL, NULL);
    }
    pddlISetFree(&s);
    return v;
}

static void checkValsEq(struct vals v1, struct vals v2)
{
    assert(v1.hmax == v2.hmax);
    assert(v1.hadd == v2.hadd);
    assert(v1.hff == v2.hff);
    assert(v1.lmc == v2.lmc);
}


/** Checks the values for the initial state, both for the FDR and for the STRIPS
 *  variants. dt can be NULL. */
static void exCheckVals(const pddl_fdr_t *fdr,
                        const pddl_disamb_task_t *dt,
                        struct vals expected)
{
    struct heurs h;
    heursInitFDR(&h, fdr, dt);
    checkValsEq(heursEvalFDR(&h, fdr->init, &fdr->var), expected);
    heursFree(&h);

    pddl_mg_strips_t mg_strips;
    pddlMGStripsInitFDR(&mg_strips, fdr);
    heursInitStrips(&h, &mg_strips.strips, dt);
    checkValsEq(heursEvalStrips(&h, fdr->init, &fdr->var), expected);
    heursFree(&h);
    pddlMGStripsFree(&mg_strips);
}

/** Checks that the relaxed plan of h^ff contains exactly the operators ops, and
 *  that the landmarks of LM-cut are exactly ldms, a space-separated list */
static void exCheckOps(const pddl_fdr_t *fdr,
                       const pddl_disamb_task_t *dt,
                       const char *ops,
                       int op_cost_plus,
                       const char *ldms)
{
    struct heurs h;
    heursInitFDR(&h, fdr, dt);
    PDDL_IVEC(plan);
    int hval = pddlHFFPlan(&h.hff, fdr->init, &fdr->var, &plan);
    assert(hval != PDDL_COST_DEAD_END);
    assert(pddlIVecSize(&plan) == (int)strlen(ops));
    for (int i = 0; i < pddlIVecSize(&plan); ++i)
        assert(pddlIVecGet(&plan, i) == ops[i] - '0');
    pddlIVecFree(&plan);
    heursFree(&h);

    pddl_lm_cut_t lmc;
    int ret = pddlLMCutInitFDR(&lmc, fdr, 0, op_cost_plus, dt, &C.err);
    assert(ret == 0);
    pddl_set_iset_t found;
    pddlSetISetInit(&found);
    pddlLMCut(&lmc, fdr->init, &fdr->var, NULL, &found);
    char buf[128];
    assert(strlen(ldms) < sizeof(buf));
    strcpy(buf, ldms);
    int num = 0;
    for (char *tok = strtok(buf, " "); tok != NULL; tok = strtok(NULL, " ")){
        PDDL_ISET(ldm);
        exSet(&ldm, tok);
        assert(pddlSetISetFind(&found, &ldm) >= 0);
        pddlISetFree(&ldm);
        ++num;
    }
    assert(pddlSetISetSize(&found) == num);
    pddlSetISetFree(&found);
    pddlLMCutFree(&lmc);
}

/** A truck is at a = 0, and it can drive to b = 1 with the cost 2, or to c = 2
 *  with the cost 3. The package is 3 (outside) or 4 (loaded, the goal). */
static void exTruck(pddl_fdr_t *fdr)
{
    exFDRInit(fdr, "32", "4");
    exFDRAddOp(fdr, "0", "1")->cost = 2;
    exFDRAddOp(fdr, "0", "2")->cost = 3;
}

/*
 * Example from the design overview: loading is possible only in b or c, but it
 * is known only from the disambiguation {1, 2}.
 */
TEST_ONCE(heur_disamb_ex)
{
    pddl_fdr_t fdr;
    exTruck(&fdr);
    exFDRAddOp(&fdr, "3", "4");
    struct vals without = { 1, 1, 1, 1 };
    exCheckVals(&fdr, NULL, without);
    exCheckOps(&fdr, NULL, "2", 0, "2");

    pddl_disamb_task_t dt;
    // An empty structure does not change anything
    exDisambInit(&dt, &fdr, "", DT_NONE,
                 (struct dt_cond[]){ DT_NONE, DT_NONE, DT_NONE });
    exCheckVals(&fdr, &dt, without);
    pddlDisambTaskFree(&dt);

    // Only the operator
    struct dt_cond d0 = { pddl_false, "", "0" };
    exDisambInit(&dt, &fdr, "12", DT_NONE,
                 (struct dt_cond[]){ DT_NONE, DT_NONE, d0 });
    exCheckVals(&fdr, &dt, (struct vals){ 3, 3, 3, 3 });
    exCheckOps(&fdr, &dt, "02", 0, "2 01");
    pddlDisambTaskFree(&dt);

    // Only the goal
    exDisambInit(&dt, &fdr, "12", d0,
                 (struct dt_cond[]){ DT_NONE, DT_NONE, DT_NONE });
    exCheckVals(&fdr, &dt, (struct vals){ 2, 3, 3, 3 });
    pddlDisambTaskFree(&dt);

    // The operator and the goal
    exDisambInit(&dt, &fdr, "12", d0,
                 (struct dt_cond[]){ DT_NONE, DT_NONE, d0 });
    exCheckVals(&fdr, &dt, (struct vals){ 3, 5, 3, 3 });
    // The auxiliary operators are not in the output even if the costs are
    // increased
    exCheckOps(&fdr, &dt, "02", 7, "2 01");
    pddlDisambTaskFree(&dt);

    // Two disambiguations and implied facts
    exDisambInit(&dt, &fdr, "12 01", (struct dt_cond){ pddl_false, "2", "1" },
                 (struct dt_cond[]){ DT_NONE, DT_NONE,
                                     { pddl_false, "1", "01" } });
    exCheckVals(&fdr, &dt, (struct vals){ 3, 8, 6, 6 });
    pddlDisambTaskFree(&dt);

    // The same structure constructed for the task. Loading is not possible in
    // a, because 0 is mutex with 4.
    pddl_mutex_pairs_t mx;
    pddlMutexPairsInit(&mx, 5);
    int ret = pddlMutexPairsAdd(&mx, 0, 4);
    assert(ret == 0);
    pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;
    ret = pddlDisambTaskInitFDR(&dt, &fdr, &mx, &cfg, &C.err);
    assert(ret == 0);
    exCheckVals(&fdr, &dt, (struct vals){ 3, 5, 3, 3 });

    // pddlHeur() passes the structure to all four heuristics
    static const pddl_heur_type_t type[4] = {
        PDDL_HEUR_HMAX, PDDL_HEUR_HADD, PDDL_HEUR_HFF, PDDL_HEUR_LM_CUT
    };
    static const int expected[4] = { 3, 5, 3, 3 };
    for (int i = 0; i < 4; ++i){
        pddl_heur_config_t hcfg = PDDL_HEUR_CONFIG_INIT;
        hcfg.fdr = &fdr;
        hcfg.heur = type[i];
        pddl_heur_t *heur = pddlHeur(&hcfg, &C.err);
        assert(heur != NULL);
        assert(pddlHeurEstimate(heur, PDDL_NO_STATE_ID, fdr.init) == 1);
        pddlHeurDel(heur);
        hcfg.disamb = &dt;
        heur = pddlHeur(&hcfg, &C.err);
        assert(heur != NULL);
        assert(pddlHeurEstimate(heur, PDDL_NO_STATE_ID, fdr.init)
                    == expected[i]);
        pddlHeurDel(heur);
    }

    pddlDisambTaskFree(&dt);
    pddlMutexPairsFree(&mx);
    pddlFDRFree(&fdr);
}

/*
 * Operator with an empty precondition: whether it is applied right away is
 * decided from the extended precondition.
 */
TEST_ONCE(heur_disamb_ex_empty_pre)
{
    struct dt_cond ext[] = { { pddl_false, "", "0" }, { pddl_false, "1", "" } };
    for (int i = 0; i < 2; ++i){
        pddl_fdr_t fdr;
        exTruck(&fdr);
        exFDRAddOp(&fdr, "", "4");
        exCheckVals(&fdr, NULL, (struct vals){ 1, 1, 1, 1 });
        pddl_disamb_task_t dt;
        exDisambInit(&dt, &fdr, "12", DT_NONE,
                     (struct dt_cond[]){ DT_NONE, DT_NONE, ext[i] });
        exCheckVals(&fdr, &dt, (struct vals){ 3, 3, 3, 3 });
        exCheckOps(&fdr, &dt, "02", 0, (i == 0 ? "2 01" : "2 0"));
        pddlDisambTaskFree(&dt);
        pddlFDRFree(&fdr);
    }
}

/*
 * A dead operator is never applied, and every state is a dead end if the goal
 * is dead.
 */
TEST_ONCE(heur_disamb_ex_dead)
{
    // The operator 2 is dead. Without the structure, it reaches the goal with
    // the cost 1.
    const char *pre[] = { "3", "" };
    for (int i = 0; i < 2; ++i){
        pddl_fdr_t fdr;
        exTruck(&fdr);
        exFDRAddOp(&fdr, pre[i], "4");
        exFDRAddOp(&fdr, "1", "4");
        exCheckVals(&fdr, NULL, (struct vals){ 1, 1, 1, 1 });
        exCheckOps(&fdr, NULL, "2", 0, "23");

        pddl_disamb_task_t dt;
        exDisambInit(&dt, &fdr, "", DT_NONE,
                     (struct dt_cond[]){ DT_NONE, DT_NONE, DT_DEAD, DT_NONE });
        exCheckVals(&fdr, &dt, (struct vals){ 3, 3, 3, 3 });
        exCheckOps(&fdr, &dt, "03", 0, "3 0");
        pddlDisambTaskFree(&dt);

        int dead_end = PDDL_COST_DEAD_END;
        struct vals dead = { dead_end, dead_end, dead_end, dead_end };
        exDisambInit(&dt, &fdr, "", DT_DEAD,
                     (struct dt_cond[]){ DT_NONE, DT_NONE, DT_NONE, DT_NONE });
        exCheckVals(&fdr, &dt, dead);
        pddlDisambTaskFree(&dt);

        // All operators reaching the goal are dead
        exDisambInit(&dt, &fdr, "", DT_NONE,
                     (struct dt_cond[]){ DT_NONE, DT_NONE, DT_DEAD, DT_DEAD });
        exCheckVals(&fdr, &dt, dead);
        pddlDisambTaskFree(&dt);
        pddlFDRFree(&fdr);
    }
}

/*
 * Conditional effects in h^max and h^add: they get the extension of their
 * operator, and they are never applied if the operator is dead.
 */
TEST_ONCE(heur_disamb_ex_cond_eff)
{
    pddl_fdr_t fdr;
    exTruck(&fdr);
    exAddCondEff(&fdr, exFDRAddOp(&fdr, "", ""), "3", "4");
    exAddCondEff(&fdr, exFDRAddOp(&fdr, "1", ""), "3", "4");
    exCheckVals(&fdr, NULL, (struct vals){ 1, 1, -1, -1 });

    pddl_disamb_task_t dt;
    // The disambiguation of the operator, and an implied fact that is also in
    // the condition
    exDisambInit(&dt, &fdr, "12", DT_NONE,
                 (struct dt_cond[]){ DT_NONE, DT_NONE,
                                     { pddl_false, "3", "0" }, DT_DEAD });
    exCheckVals(&fdr, &dt, (struct vals){ 3, 3, -1, -1 });
    pddlDisambTaskFree(&dt);

    // The first operator with a conditional effect is dead, the other one must
    // still be reached
    exDisambInit(&dt, &fdr, "12", DT_NONE,
                 (struct dt_cond[]){ DT_NONE, DT_NONE, DT_DEAD,
                                     { pddl_false, "", "0" } });
    exCheckVals(&fdr, &dt, (struct vals){ 3, 5, -1, -1 });
    pddlDisambTaskFree(&dt);

    int dead_end = PDDL_COST_DEAD_END;
    exDisambInit(&dt, &fdr, "12", DT_NONE,
                 (struct dt_cond[]){ DT_NONE, DT_NONE, DT_DEAD, DT_DEAD });
    exCheckVals(&fdr, &dt, (struct vals){ dead_end, dead_end, -1, -1 });
    pddlDisambTaskFree(&dt);
    pddlFDRFree(&fdr);
}

/*
 * A fact that is both in the precondition and in the condition of a conditional
 * effect is counted only once.
 */
TEST_ONCE(heur_disamb_ex_cond_eff_overlap)
{
    pddl_fdr_t fdr;
    exTruck(&fdr);
    exAddCondEff(&fdr, exFDRAddOp(&fdr, "1", ""), "13", "4");
    exCheckVals(&fdr, NULL, (struct vals){ 3, 3, -1, -1 });
    pddlFDRFree(&fdr);
}

/*
 * It is an error if the structure does not match the task.
 */
TEST_ONCE(heur_disamb_ex_invalid_input)
{
    pddl_fdr_t fdr;
    exTruck(&fdr);
    struct dt_cond op[] = { DT_NONE, DT_NONE, DT_NONE };
    for (int i = 0; i < 2; ++i){
        pddl_disamb_task_t dt;
        exDisambInit(&dt, &fdr, "", DT_NONE, op);
        pddl_fdr_t fdr2;
        exFDRInit(&fdr2, (i == 0 ? "33" : "32"), "4");
        for (int j = 0; j < 2 + i; ++j)
            exFDRAddOp(&fdr2, "0", "1");
        pddl_mg_strips_t mgs;
        pddlMGStripsInitFDR(&mgs, &fdr2);
        const pddl_strips_t *strips = &mgs.strips;

        struct heurs h;
        for (int j = 0; j < 8; ++j){
            pddl_err_t err = PDDL_ERR_INIT;
            int ret = 0;
            switch (j){
            case 0: ret = pddlHMaxInitFDR(&h.hmax, &fdr2, &dt, &err); break;
            case 1: ret = pddlHMaxInitStrips(&h.hmax, strips, &dt, &err); break;
            case 2: ret = pddlHAddInitFDR(&h.hadd, &fdr2, &dt, &err); break;
            case 3: ret = pddlHAddInitStrips(&h.hadd, strips, &dt, &err); break;
            case 4: ret = pddlHFFInitFDR(&h.hff, &fdr2, &dt, &err); break;
            case 5: ret = pddlHFFInitStrips(&h.hff, strips, &dt, &err); break;
            case 6:
                ret = pddlLMCutInitFDR(&h.lmc, &fdr2, 0, 0, &dt, &err);
                break;
            case 7:
                ret = pddlLMCutInitStrips(&h.lmc, strips, 0, 0, &dt, &err);
                break;
            }
            assert(ret == -1);
            assert(pddlErrIsSet(&err));
        }

        pddl_heur_type_t type[] = { PDDL_HEUR_HMAX, PDDL_HEUR_HADD,
                                    PDDL_HEUR_HFF, PDDL_HEUR_LM_CUT };
        for (int j = 0; j < 4; ++j){
            pddl_err_t err = PDDL_ERR_INIT;
            pddl_heur_config_t cfg = PDDL_HEUR_CONFIG_INIT;
            cfg.fdr = &fdr2;
            cfg.heur = type[j];
            cfg.disamb = &dt;
            pddl_heur_t *heur = pddlHeur(&cfg, &err);
            assert(heur == NULL);
            assert(pddlErrIsSet(&err));
        }
        pddlMGStripsFree(&mgs);
        pddlFDRFree(&fdr2);
        pddlDisambTaskFree(&dt);
    }
    pddlFDRFree(&fdr);
}


static void disambInit(pddl_disamb_task_t *dt)
{
    pddl_mutex_pairs_t mutex;
    pddlFDRMutexPairsInitCopy(&mutex, &C.mutex, &C.fdr);
    pddlMutexPairsAddFDRVars(&mutex, &C.fdr.var);
    pddl_disamb_task_config_t cfg = PDDL_DISAMB_TASK_CONFIG_INIT;
    if (C.fdr.has_cond_eff)
        cfg.ops = PDDL_DISAMB_TASK_OPS_PRE;
    int ret = pddlDisambTaskInitFDR(dt, &C.fdr, &mutex, &cfg, &C.err);
    assert(ret == 0);
    pddlMutexPairsFree(&mutex);
}

/** States on which the heuristics are tested */
struct states {
    pddl_plan_file_fdr_t plan;
    pddl_bool_t has_plan;
    int **state;
    int state_size;
};

/** The states along the known plan, or only the initial state if no plan is
 *  known */
static void statesInit(struct states *s)
{
    memset(s, 0, sizeof(*s));
    s->state = &C.fdr.init;
    s->state_size = 1;
    if (C.plan_file_path[0] == 0x0)
        return;
    int ret = pddlPlanFileFDRInit(&s->plan, &C.fdr, C.plan_file_path, &C.err);
    assert(ret == 0);
    s->has_plan = pddl_true;
    s->state = s->plan.state;
    s->state_size = s->plan.state_size;
}

static void statesFree(struct states *s)
{
    if (s->has_plan)
        pddlPlanFileFDRFree(&s->plan);
}

static int addFact(pddl_strips_t *strips, const char *prefix, int id)
{
    char name[128];
    snprintf(name, sizeof(name), "%s-%d", prefix, id);
    pddl_fact_t fact;
    pddlFactInit(&fact);
    fact.name = name;
    int fact_id = pddlFactsAdd(&strips->fact, &fact);
    fact.name = NULL;
    pddlFactFree(&fact);
    return fact_id;
}

/** Extends the condition using only the facts and operators of the task */
static void compileCond(const pddl_disamb_task_cond_t *cond,
                        int fact_offset,
                        int never_fact,
                        pddl_iset_t *facts)
{
    if (cond->is_dead)
        pddlISetAdd(facts, never_fact);
    PDDL_ISET_FOR_EACH(&cond->implied_facts, fact_id)
        pddlISetAdd(facts, fact_id);
    PDDL_ISET_FOR_EACH(&cond->disamb_ids, id)
        pddlISetAdd(facts, fact_offset + id);
}

/** Constructs the task whose delete relaxation is the relaxed task used by the
 *  heuristics. */
static void compile(pddl_mg_strips_t *mgs, const pddl_disamb_task_t *dt)
{
    pddlMGStripsInitFDR(mgs, &C.fdr);
    pddl_strips_t *strips = &mgs->strips;
    int fact_offset = strips->fact.fact_size;
    for (int id = 0; id < pddlSetISetSize(&dt->disamb); ++id){
        int fact_id = addFact(strips, "disamb", id);
        assert(fact_id == fact_offset + id);
    }
    // Fact that is never true
    int never_fact = addFact(strips, "never", 0);
    assert(never_fact == strips->fact.fact_size - 1);

    int op_size = strips->op.op_size;
    for (int op_id = 0; op_id < op_size; ++op_id){
        compileCond(dt->op + op_id, fact_offset, never_fact,
                    &strips->op.op[op_id]->pre);
    }
    compileCond(&dt->goal, fact_offset, never_fact, &strips->goal);
    for (int id = 0; id < pddlSetISetSize(&dt->disamb); ++id){
        PDDL_ISET_FOR_EACH(pddlSetISetGet(&dt->disamb, id), fact_id){
            pddl_strips_op_t op;
            pddlStripsOpInit(&op);
            op.name = PDDL_STRDUP("aux");
            op.cost = 0;
            pddlISetAdd(&op.pre, fact_id);
            pddlISetAdd(&op.add_eff, fact_offset + id);
            pddlStripsOpsAdd(&strips->op, &op);
            pddlStripsOpFree(&op);
        }
    }
}

/*
 * The heuristics with the structure have the same values as the heuristics
 * without the structure on the task to which the auxiliary facts and operators
 * are added explicitly.
 */
TEST(heur_disamb_compiled, fdr)
{
    pddl_disamb_task_t dt;
    disambInit(&dt);
    // Few operators are detected as dead, because the task is already pruned
    for (int op_id = 5; op_id < dt.op_size; op_id += 17){
        pddlISetClear(&dt.op[op_id].implied_facts);
        pddlISetClear(&dt.op[op_id].disamb_ids);
        dt.op[op_id].is_dead = pddl_true;
    }

    struct heurs h_fdr, h_strips, h_compiled;
    heursInitFDR(&h_fdr, &C.fdr, &dt);
    pddl_mg_strips_t mgs;
    pddlMGStripsInitFDR(&mgs, &C.fdr);
    heursInitStrips(&h_strips, &mgs.strips, &dt);
    pddlMGStripsFree(&mgs);
    compile(&mgs, &dt);
    heursInitStrips(&h_compiled, &mgs.strips, NULL);
    pddlMGStripsFree(&mgs);
    // The heuristics must not refer to the structure
    pddlDisambTaskFree(&dt);

    struct states s;
    statesInit(&s);
    for (int i = 0; i < s.state_size; ++i){
        struct vals v = heursEvalStrips(&h_compiled, s.state[i], &C.fdr.var);
        checkValsEq(heursEvalFDR(&h_fdr, s.state[i], &C.fdr.var), v);
        checkValsEq(heursEvalStrips(&h_strips, s.state[i], &C.fdr.var), v);
    }
    statesFree(&s);
    heursFree(&h_fdr);
    heursFree(&h_strips);
    heursFree(&h_compiled);
}

/** Checks the relaxed plan of h^ff in the given state */
static void checkRelaxedPlan(pddl_hff_t *hff,
                             const pddl_disamb_task_t *dt,
                             const int *state)
{
    PDDL_IVEC(plan);
    int hval = pddlHFFPlan(hff, state, &C.fdr.var, &plan);
    if (hval != PDDL_COST_DEAD_END){
        int cost = 0;
        PDDL_IVEC_FOR_EACH(&plan, op_id){
            assert(op_id < C.fdr.op.op_size);
            assert(!dt->op[op_id].is_dead);
            cost += C.fdr.op.op[op_id]->cost;
        }
        assert(cost == hval);
        assert(pddlFDRIsRelaxedPlan(&C.fdr, state, &plan, &C.err));
    }
    pddlIVecFree(&plan);
}

/** Checks the landmarks of LM-cut in the given state, and returns its value */
static int checkLandmarks(pddl_lm_cut_t *lmc,
                          const pddl_disamb_task_t *dt,
                          const int *state)
{
    pddl_set_iset_t ldms;
    pddlSetISetInit(&ldms);
    int hval = pddlLMCut(lmc, state, &C.fdr.var, NULL, &ldms);
    PDDL_SET_ISET_FOR_EACH(&ldms, ldm){
        assert(pddlISetSize(ldm) > 0);
        PDDL_ISET_FOR_EACH(ldm, op_id){
            assert(op_id < C.fdr.op.op_size);
            assert(!dt->op[op_id].is_dead);
        }
    }
    pddlSetISetFree(&ldms);
    return hval;
}

/*
 * Properties of the heuristics along the known plan: h^max and h^add are not
 * lower than without the structure, h^max and LM-cut are admissible, and
 * relaxed plans and landmarks contain only operators of the task that are not
 * dead. Moreover, h^max and h^add do not change if the implied facts are moved
 * to the task and dead operators are removed.
 */
TEST(heur_disamb_plan, fdr)
{
    pddl_disamb_task_t dt;
    disambInit(&dt);
    pddl_bool_t has_cond_eff = C.fdr.has_cond_eff;
    struct heurs h, h_without;
    heursInitFDR(&h, &C.fdr, &dt);
    heursInitFDR(&h_without, &C.fdr, NULL);
    pddl_lm_cut_t lmc_plus;
    int ret = pddlLMCutInitFDR(&lmc_plus, &C.fdr, 0, 1, &dt, &C.err);
    assert(ret == 0);

    // The task extended by the implied facts with the updated structure
    pddl_fdr_t fdr_ext;
    pddlFDRInitCopy(&fdr_ext, &C.fdr);
    pddl_disamb_task_t dt_ext;
    disambInit(&dt_ext);
    ret = pddlDisambTaskApplyToFDR(&dt_ext, &fdr_ext, pddl_true, pddl_true,
                                   &C.err);
    assert(ret == 0);
    struct heurs h_ext;
    heursInitFDR(&h_ext, &fdr_ext, &dt_ext);

    struct states s;
    statesInit(&s);
    int cost = s.plan.cost;
    int num_ops = pddlIVecSize(&s.plan.op);
    for (int i = 0; i < s.state_size; ++i){
        const int *state = s.state[i];
        struct vals v = heursEvalFDR(&h, state, &C.fdr.var);
        struct vals v_without = heursEvalFDR(&h_without, state, &C.fdr.var);
        struct vals v_ext = heursEvalFDR(&h_ext, state, &fdr_ext.var);
        assert(v.hmax >= v_without.hmax);
        assert(v.hadd >= v_without.hadd);
        if (has_cond_eff){
            assert(v_ext.hmax >= v.hmax);
            assert(v_ext.hadd >= v.hadd);
        }else{
            assert(v_ext.hmax == v.hmax);
            assert(v_ext.hadd == v.hadd);
            checkRelaxedPlan(&h.hff, &dt, state);
            int lmc = checkLandmarks(&h.lmc, &dt, state);
            assert(lmc == v.lmc);
            int plus = checkLandmarks(&lmc_plus, &dt, state);
            if (s.has_plan){
                assert(lmc <= cost);
                assert(plus <= cost + num_ops - i);
            }
        }
        if (s.has_plan){
            assert(v.hmax <= cost);
            if (i < num_ops)
                cost -= C.fdr.op.op[pddlIVecGet(&s.plan.op, i)]->cost;
        }
    }
    statesFree(&s);

    heursFree(&h_ext);
    pddlDisambTaskFree(&dt_ext);
    pddlFDRFree(&fdr_ext);
    pddlLMCutFree(&lmc_plus);
    heursFree(&h_without);
    heursFree(&h);
    pddlDisambTaskFree(&dt);
}

/** A* with the structure finds a plan with the optimal cost */
static void testSearch(pddl_heur_type_t type)
{
    if (C.fdr.has_cond_eff)
        return;
    pddl_disamb_task_t dt;
    disambInit(&dt);
    pddl_heur_config_t cfg = PDDL_HEUR_CONFIG_INIT;
    cfg.fdr = &C.fdr;
    cfg.heur = type;
    cfg.disamb = &dt;
    pddl_heur_t *heur = pddlHeur(&cfg, &C.err);
    pddlDisambTaskFree(&dt);

    // The optimal cost is not known for all tasks
    int cost = C.optimal_cost;
    if (cost < 0)
        cost = optimalPlanCost(&C.fdr, pddlHeurLMCut(&C.fdr, NULL, &C.err));
    assert(optimalPlanCost(&C.fdr, heur) == cost);
}

/*
 * The optimal cost does not change if LM-cut uses disambiguations.
 */
TEST(heur_disamb_search_lmc, search_astar_lmc)
{
    testSearch(PDDL_HEUR_LM_CUT);
}

/*
 * The optimal cost does not change if h^max uses disambiguations.
 */
TEST(heur_disamb_search_hmax, search_astar_hmax)
{
    testSearch(PDDL_HEUR_HMAX);
}
