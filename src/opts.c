/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

#include "pddl/opts.h"
#include "test.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* -----------------------------------------------------------------------
 * Lifecycle
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_init_free)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    assert(!opts.err);
    assert(opts.parse_seq_size == 0);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Bool options
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_bool_long)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t flag = pddl_false;
    pddlOptsBool(&opts, "flag", 0, &flag, "A flag");

    char arg0[] = "prog";
    char arg1[] = "--flag";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(flag == pddl_true);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_bool_no_prefix)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t flag = pddl_true;
    pddlOptsBool(&opts, "flag", 0, &flag, "A flag");

    char arg0[] = "prog";
    char arg1[] = "--no-flag";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(flag == pddl_false);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_bool_short)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t flag = pddl_false;
    pddlOptsBool(&opts, "flag", 'f', &flag, "A flag");

    char arg0[] = "prog";
    char arg1[] = "-f";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(flag == pddl_true);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_bool_not_set_keeps_default)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t flag = pddl_false;
    pddlOptsBool(&opts, "flag", 0, &flag, "A flag");

    char arg0[] = "prog";
    char *argv[] = {arg0, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 1, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    /* default value must remain unchanged */
    assert(flag == pddl_false);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Numeric options
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_int)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsInt(&opts, "val", 0, &val, "An int");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "42";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == 42);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_int_negative)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsInt(&opts, "val", 0, &val, "An int");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "-7";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == -7);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_int_short)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsInt(&opts, "val", 'n', &val, "An int");

    char arg0[] = "prog";
    char arg1[] = "-n";
    char arg2[] = "99";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == 99);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_uint32)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    uint32_t val = 0;
    pddlOptsUInt32(&opts, "val", 0, &val, "A uint32");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "100";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == 100u);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_sizet)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    size_t val = 0;
    pddlOptsSizeT(&opts, "val", 0, &val, "A size_t");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "1024";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == (size_t)1024);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_flt)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    float val = 0.0f;
    pddlOptsFlt(&opts, "val", 0, &val, "A float");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "3.5";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val > 3.4f && val < 3.6f);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_dbl)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    double val = 0.0;
    pddlOptsDbl(&opts, "val", 0, &val, "A double");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "2.5";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val > 2.4 && val < 2.6);
    pddlOptsFree(&opts);
}

/* Parses the pddl_num_t option --val with the value VAL into DST; returns
 * the return value of pddlOptsParse() and sets *IS_ERR to opts.err. */
static int parseNumOpt(const char *val, pddl_num_t *dst, pddl_bool_t *is_err)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddlOptsNum(&opts, "val", 0, dst, "A number");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[64];
    strcpy(arg2, val);
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    *is_err = opts.err;
    pddlOptsFree(&opts);
    return ret;
}

/*
 * pddlOptsNum() parses integers, floats, and infinities into pddl_num_t.
 */
TEST_ONCE(opts_num)
{
    pddl_num_t val = pddl_num_zero;
    pddl_bool_t is_err;

    int ret = parseNumOpt("5", &val, &is_err);
    assert(ret == 0 && !is_err);
    assert(pddlNumIsPlainInt(&val) && val.val.i == 5 && val.delta == 0);

    ret = parseNumOpt("-3", &val, &is_err);
    assert(ret == 0 && !is_err);
    assert(pddlNumIsPlainInt(&val) && val.val.i == -3);

    ret = parseNumOpt("2.5", &val, &is_err);
    assert(ret == 0 && !is_err);
    assert(pddlNumIsFlt(&val) && val.val.f == 2.5f && val.delta == 0);

    ret = parseNumOpt("inf", &val, &is_err);
    assert(ret == 0 && !is_err);
    assert(pddlNumIsPosInf(&val));

    ret = parseNumOpt("+inf", &val, &is_err);
    assert(ret == 0 && !is_err);
    assert(pddlNumIsPosInf(&val));

    ret = parseNumOpt("-inf", &val, &is_err);
    assert(ret == 0 && !is_err);
    assert(pddlNumIsNegInf(&val));

    ret = parseNumOpt("10-1e", &val, &is_err);
    assert(ret == 0 && !is_err);
    assert(pddlNumIsPlainInt(&val) && val.val.i == 10 && val.delta == -1);

    ret = parseNumOpt("2.5+3e", &val, &is_err);
    assert(ret == 0 && !is_err);
    assert(pddlNumIsFlt(&val) && val.val.f == 2.5f && val.delta == 3);

    pddl_num_t inf = PDDL_NUM_INF_INIT;
    assert(pddlNumExactEq(&inf, &pddl_num_inf));
}

/*
 * pddlOptsNum() rejects values that are not numbers (see pddlNumParse()).
 */
TEST_ONCE(opts_num_invalid)
{
    pddl_num_t val = pddl_num_one;
    pddl_bool_t is_err;

    int ret = parseNumOpt("abc", &val, &is_err);
    assert(ret != 0 && is_err);
    assert(pddlNumIsOne(&val));

    ret = parseNumOpt("2.5x", &val, &is_err);
    assert(ret != 0 && is_err);
    assert(pddlNumIsOne(&val));

    ret = parseNumOpt("5e", &val, &is_err);
    assert(ret != 0 && is_err);
    assert(pddlNumIsOne(&val));

    ret = parseNumOpt("5-2", &val, &is_err);
    assert(ret != 0 && is_err);
    assert(pddlNumIsOne(&val));
}

/* -----------------------------------------------------------------------
 * String option
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_str)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    char *val = NULL;
    pddlOptsStr(&opts, "val", 0, &val, "A string");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "hello";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val != NULL);
    assert(strcmp(val, "hello") == 0);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Enum option
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_enum)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsEnum(&opts, "mode", 0, &val, "Mode",
                 "fast", 1, "Fast mode",
                 "slow", 2, "Slow mode",
                 NULL);

    /* Select the second value */
    char arg0[] = "prog";
    char arg1[] = "--mode";
    char arg2[] = "slow";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == 2);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_enum_first_value)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsEnum(&opts, "mode", 0, &val, "Mode",
                 "fast", 10, "Fast mode",
                 "slow", 20, "Slow mode",
                 NULL);

    /* Select the first value */
    char arg0[] = "prog";
    char arg1[] = "--mode";
    char arg2[] = "fast";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == 10);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Multiple options in one parse call
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_multiple_opts)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t verbose = pddl_false;
    int count = 0;
    char *name = NULL;
    pddlOptsBool(&opts, "verbose", 'v', &verbose, "Verbose");
    pddlOptsInt(&opts, "count", 'c', &count, "Count");
    pddlOptsStr(&opts, "name", 'n', &name, "Name");

    char arg0[] = "prog";
    char arg1[] = "--verbose";
    char arg2[] = "--count";
    char arg3[] = "5";
    char arg4[] = "--name";
    char arg5[] = "world";
    char *argv[] = {arg0, arg1, arg2, arg3, arg4, arg5, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 6, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(verbose == pddl_true);
    assert(count == 5);
    assert(name != NULL && strcmp(name, "world") == 0);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Required positional arguments
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_req_bool)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t val = pddl_false;
    pddlOptsReqBool(&opts, "mybool", &val, "A required bool");

    char arg0[] = "prog";
    char arg1[] = "true";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == pddl_true);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_req_bool_false)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t val = pddl_true;
    pddlOptsReqBool(&opts, "mybool", &val, "A required bool");

    char arg0[] = "prog";
    char arg1[] = "false";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == pddl_false);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_req_int)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsReqInt(&opts, "myint", &val, "A required int");

    char arg0[] = "prog";
    char arg1[] = "77";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == 77);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_req_flt)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    float val = 0.0f;
    pddlOptsReqFlt(&opts, "myflt", &val, "A required float");

    char arg0[] = "prog";
    char arg1[] = "1.5";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val > 1.4f && val < 1.6f);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_req_str)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    char *val = NULL;
    pddlOptsReqStr(&opts, "mystr", &val, "A required string");

    char arg0[] = "prog";
    char arg1[] = "hello";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val != NULL);
    assert(strcmp(val, "hello") == 0);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_req_enum)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsReqEnum(&opts, "myenum", &val, "A required enum",
                    "a", 1, "value a",
                    "b", 2, "value b",
                    NULL);

    char arg0[] = "prog";
    char arg1[] = "b";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == 2);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_req_str_arr)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    char **arr = NULL;
    int arr_size = 0;
    pddlOptsReqStrArr(&opts, "files", 1, 4, &arr, &arr_size, "Files");

    char arg0[] = "prog";
    char arg1[] = "a.txt";
    char arg2[] = "b.txt";
    char arg3[] = "c.txt";
    char *argv[] = {arg0, arg1, arg2, arg3, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 4, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(arr_size == 3);
    assert(arr != NULL);
    assert(strcmp(arr[0], "a.txt") == 0);
    assert(strcmp(arr[1], "b.txt") == 0);
    assert(strcmp(arr[2], "c.txt") == 0);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_req_str_arr_single)
{
    /* Minimum constraint satisfied with a single arg. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    char **arr = NULL;
    int arr_size = 0;
    pddlOptsReqStrArr(&opts, "files", 1, 3, &arr, &arr_size, "Files");

    char arg0[] = "prog";
    char arg1[] = "only.txt";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(arr_size == 1);
    assert(arr != NULL);
    assert(strcmp(arr[0], "only.txt") == 0);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_req_str_remainder)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    char **arr = NULL;
    int arr_size = 0;
    pddlOptsReqStrRemainder(&opts, "args", &arr, &arr_size, "All args");

    char arg0[] = "prog";
    char arg1[] = "x";
    char arg2[] = "y";
    char arg3[] = "z";
    char *argv[] = {arg0, arg1, arg2, arg3, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 4, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(arr_size == 3);
    assert(strcmp(arr[0], "x") == 0);
    assert(strcmp(arr[1], "y") == 0);
    assert(strcmp(arr[2], "z") == 0);
    pddlOptsFree(&opts);
}

/* Mixed: optional flags before required positional args */
TEST_ONCE(opts_mixed_opt_and_req)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t verbose = pddl_false;
    pddlOptsBool(&opts, "verbose", 0, &verbose, "Verbose");
    char *target = NULL;
    pddlOptsReqStr(&opts, "target", &target, "Target");

    char arg0[] = "prog";
    char arg1[] = "--verbose";
    char arg2[] = "myfile";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(verbose == pddl_true);
    assert(target != NULL && strcmp(target, "myfile") == 0);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Multi-val options
 * ----------------------------------------------------------------------- */

static int g_multi_int_vals[16];
static int g_multi_int_count;

static void multiIntCb(pddl_opts_t *o, int val, void *data)
{
    (void)o;
    int *arr = (int *)data;
    arr[g_multi_int_count++] = val;
}

TEST_ONCE(opts_multi_int)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    g_multi_int_count = 0;
    pddlOptsMultiInt(&opts, "val", 0, multiIntCb, g_multi_int_vals, "Multi int");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "1";
    char arg3[] = "--val";
    char arg4[] = "2";
    char arg5[] = "--val";
    char arg6[] = "3";
    char *argv[] = {arg0, arg1, arg2, arg3, arg4, arg5, arg6, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 7, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(g_multi_int_count == 3);
    assert(g_multi_int_vals[0] == 1);
    assert(g_multi_int_vals[1] == 2);
    assert(g_multi_int_vals[2] == 3);
    pddlOptsFree(&opts);
}

static pddl_bool_t g_multi_bool_vals[16];
static int g_multi_bool_count;

static void multiBoolCb(pddl_opts_t *o, pddl_bool_t val, void *data)
{
    (void)o;
    pddl_bool_t *arr = (pddl_bool_t *)data;
    arr[g_multi_bool_count++] = val;
}

TEST_ONCE(opts_multi_bool)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    g_multi_bool_count = 0;
    pddlOptsMultiBool(&opts, "flag", 0, multiBoolCb, g_multi_bool_vals,
                      "Multi bool");

    /* --flag --no-flag --flag: true, false, true */
    char arg0[] = "prog";
    char arg1[] = "--flag";
    char arg2[] = "--no-flag";
    char arg3[] = "--flag";
    char *argv[] = {arg0, arg1, arg2, arg3, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 4, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(g_multi_bool_count == 3);
    assert(g_multi_bool_vals[0] == pddl_true);
    assert(g_multi_bool_vals[1] == pddl_false);
    assert(g_multi_bool_vals[2] == pddl_true);
    pddlOptsFree(&opts);
}

static int g_multi_enum_vals[16];
static int g_multi_enum_count;

static void multiEnumCb(pddl_opts_t *o, int val, void *data)
{
    (void)o;
    int *arr = (int *)data;
    arr[g_multi_enum_count++] = val;
}

TEST_ONCE(opts_multi_enum)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    g_multi_enum_count = 0;
    pddlOptsMultiEnum(&opts, "mode", 0, multiEnumCb, g_multi_enum_vals,
                      "Multi enum",
                      "a", 1, "value a",
                      "b", 2, "value b",
                      NULL);

    char arg0[] = "prog";
    char arg1[] = "--mode";
    char arg2[] = "b";
    char arg3[] = "--mode";
    char arg4[] = "a";
    char arg5[] = "--mode";
    char arg6[] = "b";
    char *argv[] = {arg0, arg1, arg2, arg3, arg4, arg5, arg6, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 7, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(g_multi_enum_count == 3);
    assert(g_multi_enum_vals[0] == 2);
    assert(g_multi_enum_vals[1] == 1);
    assert(g_multi_enum_vals[2] == 2);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Alias option
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_alias)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t flag = pddl_false;
    int val = 0;
    pddlOptsBool(&opts, "flag", 0, &flag, "A flag");
    pddlOptsInt(&opts, "val", 0, &val, "An int");
    /* "both" expands to "--flag --val 99" */
    pddlOptsAlias(&opts, "both", 0, "--flag", "--val", "99", NULL);

    char arg0[] = "prog";
    char arg1[] = "--both";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(flag == pddl_true);
    assert(val == 99);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Commands
 * ----------------------------------------------------------------------- */

#define CMD_RUN  1
#define CMD_STOP 2

TEST_ONCE(opts_cmd_basic)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    /* Global option visible regardless of which command is selected */
    pddl_bool_t verbose = pddl_false;
    pddlOptsBool(&opts, "verbose", 'v', &verbose, "Verbose mode");

    pddlOptsCmd(&opts, CMD_RUN, "run", "Run something");
    int count = 0;
    pddlOptsInt(&opts, "count", 'c', &count, "Count");

    pddlOptsCmd(&opts, CMD_STOP, "stop", "Stop something");
    char *reason = NULL;
    pddlOptsStr(&opts, "reason", 'r', &reason, "Reason");

    char arg0[] = "prog";
    char arg1[] = "--verbose";
    char arg2[] = "run";
    char arg3[] = "--count";
    char arg4[] = "3";
    char *argv[] = {arg0, arg1, arg2, arg3, arg4, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 5, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(cmd == CMD_RUN);
    assert(verbose == pddl_true);
    assert(count == 3);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_cmd_second)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    pddlOptsCmd(&opts, CMD_RUN, "run", "Run something");
    int count = 0;
    pddlOptsInt(&opts, "count", 0, &count, "Count");

    pddlOptsCmd(&opts, CMD_STOP, "stop", "Stop something");
    char *reason = NULL;
    pddlOptsStr(&opts, "reason", 0, &reason, "Reason");

    char arg0[] = "prog";
    char arg1[] = "stop";
    char arg2[] = "--reason";
    char arg3[] = "done";
    char *argv[] = {arg0, arg1, arg2, arg3, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 4, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(cmd == CMD_STOP);
    assert(reason != NULL && strcmp(reason, "done") == 0);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_cmd_req)
{
    /* Command with a required positional argument */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    pddlOptsCmd(&opts, CMD_RUN, "run", "Run something");
    char *target = NULL;
    pddlOptsReqStr(&opts, "target", &target, "Target to run");

    char arg0[] = "prog";
    char arg1[] = "run";
    char arg2[] = "myapp";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(cmd == CMD_RUN);
    assert(target != NULL && strcmp(target, "myapp") == 0);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_cmd_alias_name)
{
    /* Command with an alternative name (alias) */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddlOptsCmd(&opts, CMD_RUN, "run", "Run something");
    pddlOptsCmdAddAlias(&opts, CMD_RUN, "start");

    char arg0[] = "prog";
    char arg1[] = "start";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(cmd == CMD_RUN);
    pddlOptsFree(&opts);
}

static int g_cmd_callback_called;

static void cmdRunCallback(pddl_opts_t *o, void *data)
{
    (void)o;
    int *called = (int *)data;
    *called = 1;
}

TEST_ONCE(opts_cmd_callback)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    g_cmd_callback_called = 0;
    pddlOptsCmd(&opts, CMD_RUN, "run", "Run something");
    pddlOptsCmdSetCallback(&opts, CMD_RUN, cmdRunCallback, &g_cmd_callback_called);

    char arg0[] = "prog";
    char arg1[] = "run";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(cmd == CMD_RUN);
    assert(g_cmd_callback_called == 1);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_cmd_disable_opt)
{
    /* A global bool is disabled for CMD_RUN; using it must produce an error. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t verbose = pddl_false;
    int verbid = pddlOptsBool(&opts, "verbose", 0, &verbose, "Verbose");

    pddlOptsCmd(&opts, CMD_RUN, "run", "Run");
    pddlOptsCmdDisableOpt(&opts, CMD_RUN, verbid);

    char arg0[] = "prog";
    char arg1[] = "run";
    char arg2[] = "--verbose";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret != 0);
    assert(opts.err);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_cmd_disable_opt_by_dest)
{
    /* pddlOptsCmdDisableOptByDest: disable a global opt by its dst pointer.
     * Parsing without the disabled opt must still succeed. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t verbose = pddl_false;
    pddlOptsBool(&opts, "verbose", 0, &verbose, "Verbose");

    pddlOptsCmd(&opts, CMD_RUN, "run", "Run");
    pddlOptsCmdDisableOptByDest(&opts, CMD_RUN, &verbose);

    /* CMD_RUN without --verbose: must succeed */
    char arg0[] = "prog";
    char arg1[] = "run";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(cmd == CMD_RUN);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Shared option groups
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_group_shared_run)
{
    /* Named group created before commands is added to both;
     * verify it works when CMD_RUN is selected. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int grp = pddlOptsGroup(&opts, "shared", "Shared options");
    int timeout = 0;
    pddlOptsInt(&opts, "timeout", 0, &timeout, "Timeout");
    pddlOptsGroupEnd(&opts);

    pddlOptsCmd(&opts, CMD_RUN, "run", "Run");
    pddlOptsAddGroup(&opts, grp);
    pddlOptsCmd(&opts, CMD_STOP, "stop", "Stop");
    pddlOptsAddGroup(&opts, grp);

    char arg0[] = "prog";
    char arg1[] = "run";
    char arg2[] = "--timeout";
    char arg3[] = "30";
    char *argv[] = {arg0, arg1, arg2, arg3, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 4, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(cmd == CMD_RUN);
    assert(timeout == 30);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_group_shared_stop)
{
    /* Same shared group, this time CMD_STOP is selected. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int grp = pddlOptsGroup(&opts, "shared", "Shared options");
    int timeout = 0;
    pddlOptsInt(&opts, "timeout", 0, &timeout, "Timeout");
    pddlOptsGroupEnd(&opts);

    pddlOptsCmd(&opts, CMD_RUN, "run", "Run");
    pddlOptsAddGroup(&opts, grp);
    pddlOptsCmd(&opts, CMD_STOP, "stop", "Stop");
    pddlOptsAddGroup(&opts, grp);

    char arg0[] = "prog";
    char arg1[] = "stop";
    char arg2[] = "--timeout";
    char arg3[] = "60";
    char *argv[] = {arg0, arg1, arg2, arg3, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 4, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(cmd == CMD_STOP);
    assert(timeout == 60);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * String specification (strspec) groups
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_strspec_req)
{
    /* strspec as a required positional argument.
     * Format: "flag,count=5" -> ss_flag=true, ss_val=5 */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsStrSpec(&opts);
    pddl_bool_t ss_flag = pddl_false;
    int ss_val = 0;
    pddlOptsBool(&opts, "flag", 0, &ss_flag, "flag sub-opt");
    pddlOptsInt(&opts, "count", 0, &ss_val, "count sub-opt");
    pddlOptsStrSpecEnd(&opts);

    pddlOptsReqStrSpec(&opts, ss_id, "spec", "Spec positional arg");

    char arg0[] = "prog";
    char arg1[] = "flag,count=5";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(ss_flag == pddl_true);
    assert(ss_val == 5);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_strspec_req_partial)
{
    /* Only some sub-opts specified; unspecified ones keep their defaults. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsStrSpec(&opts);
    pddl_bool_t ss_flag = pddl_false;
    int ss_val = 99;
    pddlOptsBool(&opts, "flag", 0, &ss_flag, "flag sub-opt");
    pddlOptsInt(&opts, "count", 0, &ss_val, "count sub-opt");
    pddlOptsStrSpecEnd(&opts);

    pddlOptsReqStrSpec(&opts, ss_id, "spec", "Spec positional arg");

    char arg0[] = "prog";
    char arg1[] = "flag";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(ss_flag == pddl_true);
    /* count was not specified; default must remain */
    assert(ss_val == 99);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_strspec_bool_false)
{
    /* Explicit "flag=false" in strspec must set the bool sub-opt to false. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsStrSpec(&opts);
    pddl_bool_t ss_flag = pddl_true;
    pddlOptsBool(&opts, "flag", 0, &ss_flag, "flag sub-opt");
    pddlOptsStrSpecEnd(&opts);

    pddlOptsReqStrSpec(&opts, ss_id, "spec", "Spec positional arg");

    char arg0[] = "prog";
    char arg1[] = "flag=false";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(ss_flag == pddl_false);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_strspec_opt)
{
    /* strspec as a regular --option VALUE style option. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsStrSpec(&opts);
    pddl_bool_t ss_flag = pddl_false;
    int ss_val = 0;
    pddlOptsBool(&opts, "flag", 0, &ss_flag, "flag sub-opt");
    pddlOptsInt(&opts, "count", 0, &ss_val, "count sub-opt");
    pddlOptsStrSpecEnd(&opts);

    pddlOptsOptStrSpec(&opts, ss_id, "spec", 's', "Spec option");

    char arg0[] = "prog";
    char arg1[] = "--spec";
    char arg2[] = "flag,count=7";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(ss_flag == pddl_true);
    assert(ss_val == 7);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_strspec_opt_short)
{
    /* strspec option addressed by its short name. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsStrSpec(&opts);
    int ss_val = 0;
    pddlOptsInt(&opts, "n", 0, &ss_val, "n sub-opt");
    pddlOptsStrSpecEnd(&opts);

    pddlOptsOptStrSpec(&opts, ss_id, "spec", 's', "Spec option");

    char arg0[] = "prog";
    char arg1[] = "-s";
    char arg2[] = "n=12";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(ss_val == 12);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Parse-order sequence (parse_seq)
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_parse_seq_single_val)
{
    /* Single-value options must have val_idx == -1 in parse_seq.
     * parse_seq_size must equal the number of options that were set. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t flag = pddl_false;
    int val = 0;
    char *str = NULL;
    pddlOptsBool(&opts, "flag", 0, &flag, "flag");
    pddlOptsInt(&opts, "val", 0, &val, "val");
    pddlOptsStr(&opts, "str", 0, &str, "str");

    char arg0[] = "prog";
    char arg1[] = "--flag";
    char arg2[] = "--val";
    char arg3[] = "10";
    char arg4[] = "--str";
    char arg5[] = "hi";
    char *argv[] = {arg0, arg1, arg2, arg3, arg4, arg5, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 6, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);

    /* Three options parsed -> three parse_seq entries */
    assert(opts.parse_seq_size == 3);
    for (int i = 0; i < opts.parse_seq_size; ++i)
        assert(opts.parse_seq[i].val_idx == -1);

    /* All entries must point to distinct option descriptors */
    assert(opts.parse_seq[0].opt != opts.parse_seq[1].opt);
    assert(opts.parse_seq[1].opt != opts.parse_seq[2].opt);
    assert(opts.parse_seq[0].opt != opts.parse_seq[2].opt);

    assert(flag == pddl_true);
    assert(val == 10);
    assert(str != NULL && strcmp(str, "hi") == 0);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_parse_seq_multi_val_idx)
{
    /* Multi-val entries must have distinct non-negative val_idx values. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    g_multi_int_count = 0;
    pddlOptsMultiInt(&opts, "n", 0, multiIntCb, g_multi_int_vals, "n");

    char arg0[] = "prog";
    char arg1[] = "--n";
    char arg2[] = "1";
    char arg3[] = "--n";
    char arg4[] = "2";
    char *argv[] = {arg0, arg1, arg2, arg3, arg4, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 5, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(opts.parse_seq_size == 2);
    assert(opts.parse_seq[0].val_idx >= 0);
    assert(opts.parse_seq[1].val_idx >= 0);
    assert(opts.parse_seq[0].val_idx != opts.parse_seq[1].val_idx);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Two-dash separator (--)
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_two_dashes)
{
    /* After "--", tokens that look like options are treated as positionals. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    char *val = NULL;
    pddlOptsReqStr(&opts, "file", &val, "File");

    char arg0[] = "prog";
    char arg1[] = "--";
    char arg2[] = "--not-an-option";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val != NULL);
    assert(strcmp(val, "--not-an-option") == 0);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Error handling
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_err_unknown_opt)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t flag = pddl_false;
    pddlOptsBool(&opts, "flag", 0, &flag, "A flag");

    char arg0[] = "prog";
    char arg1[] = "--unknown";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret != 0);
    assert(opts.err);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_err_missing_req)
{
    /* Required positional arg omitted while other args are present -> error.
     * (argc=1 is a special "show help" case that returns 0 with no checks.) */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t verbose = pddl_false;
    int val = 0;
    pddlOptsBool(&opts, "verbose", 0, &verbose, "Verbose");
    pddlOptsReqInt(&opts, "num", &val, "Required int");

    /* Provide the optional flag but omit the required positional arg */
    char arg0[] = "prog";
    char arg1[] = "--verbose";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret != 0);
    assert(opts.err);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_err_bad_int_val)
{
    /* Non-numeric string for an int option -> error. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsInt(&opts, "val", 0, &val, "An int");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "notanint";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret != 0);
    assert(opts.err);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_err_bad_enum_val)
{
    /* Unrecognised enum name -> error. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsEnum(&opts, "mode", 0, &val, "Mode",
                 "fast", 1, "Fast mode",
                 "slow", 2, "Slow mode",
                 NULL);

    char arg0[] = "prog";
    char arg1[] = "--mode";
    char arg2[] = "bogus";
    char *argv[] = {arg0, arg1, arg2, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 3, argv, &cmd);
    assert(ret != 0);
    assert(opts.err);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_err_missing_cmd)
{
    /* Commands are defined but none is provided; a global flag IS given.
     * (argc=1 is a special "show help" case that returns 0 with no checks.) */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    pddl_bool_t verbose = pddl_false;
    pddlOptsBool(&opts, "verbose", 0, &verbose, "Verbose");
    pddlOptsCmd(&opts, CMD_RUN, "run", "Run");
    pddlOptsCmd(&opts, CMD_STOP, "stop", "Stop");

    /* Global flag is present but no command follows */
    char arg0[] = "prog";
    char arg1[] = "--verbose";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret != 0);
    assert(opts.err);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_err_missing_opt_value)
{
    /* Option that requires a value is the last argument -> error. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsInt(&opts, "val", 0, &val, "An int");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char *argv[] = {arg0, arg1, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 2, argv, &cmd);
    assert(ret != 0);
    assert(opts.err);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_err_opt_set_twice)
{
    /* Single-val option set more than once -> error. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsInt(&opts, "val", 0, &val, "An int");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "1";
    char arg3[] = "--val";
    char arg4[] = "2";
    char *argv[] = {arg0, arg1, arg2, arg3, arg4, NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 5, argv, &cmd);
    assert(ret != 0);
    assert(opts.err);
    pddlOptsFree(&opts);
}

TEST_ONCE(opts_err_direct)
{
    /* pddlOptsErr() can be called directly (e.g., from a user callback)
     * and must set the error flag. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    assert(!opts.err);
    pddlOptsErr(&opts, "test error %d", 42);
    assert(opts.err);
    assert(opts.err_msg != NULL);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * Multi-spec and multi-flag options
 * ----------------------------------------------------------------------- */

enum ms_mode {
    MS_X = 0,
    MS_Y,
    MS_Z,
};

/* Template of the multi-spec option --a */
struct ms_a {
    int type;
    int num;
    float tm;
    pddl_bool_t bb;
    int mode;
    char *file;
    size_t mem;
};

/* Template of the multi-spec options --b and --c */
struct ms_b {
    int type;
    double d;
    pddl_bool_t flag;
};

/* One recorded callback call */
struct ms_event {
    /* 'A' (--a), 'B' (--b), 'C' (--c), 'M' (--mb), 'I' (--mi), 'F' (--clr) */
    char kind;
    /* The val pointer passed to a multi-spec callback */
    const void *ptr;
    struct ms_a a;
    struct ms_b b;
    int ival;
    pddl_bool_t bval;
};

#define MS_MAX_EVENTS 32
static struct ms_event g_ms_ev[MS_MAX_EVENTS];
static int g_ms_ev_size;

static struct ms_event *msEventAdd(char kind)
{
    assert(g_ms_ev_size < MS_MAX_EVENTS);
    struct ms_event *e = g_ms_ev + g_ms_ev_size++;
    memset(e, 0, sizeof(*e));
    e->kind = kind;
    return e;
}

static void msACb(pddl_opts_t *o, const void *val, void *data)
{
    (void)o;
    (void)data;
    struct ms_event *e = msEventAdd('A');
    e->ptr = val;
    memcpy(&e->a, val, sizeof(e->a));
}

static void msBCb(pddl_opts_t *o, const void *val, void *data)
{
    (void)o;
    (void)data;
    const struct ms_b *b = val;
    struct ms_event *e = msEventAdd(b->type == 2 ? 'B' : 'C');
    e->ptr = val;
    memcpy(&e->b, val, sizeof(e->b));
}

static void msBoolCb(pddl_opts_t *o, pddl_bool_t val, void *data)
{
    (void)o;
    (void)data;
    msEventAdd('M')->bval = val;
}

static void msIntCb(pddl_opts_t *o, int val, void *data)
{
    (void)o;
    (void)data;
    msEventAdd('I')->ival = val;
}

static void msFlagCb(pddl_opts_t *o, void *data)
{
    (void)o;
    (void)data;
    msEventAdd('F');
}

/*
 * Registers:
 *   --a PARAMS: num (alias n), time-limit (alias tm), bb, mode, file, mem
 *   --b PARAMS: d, flag
 *   --c (template of --b with type 3, no parameters)
 *   --mb (multi bool), --mi (multi int), --clr (multi flag)
 *   required string argument req stored in REQ
 * The templates are local variables, so the test also checks that opts
 * copies them.
 */
static void msSetup(pddl_opts_t *opts, char **req)
{
    pddlOptsInit(opts);
    g_ms_ev_size = 0;

    struct ms_a a = { 1, 7, -1.f, pddl_false, MS_X, NULL, 0 };
    pddlOptsMultiSpec(opts, "a", 0x0, &a, msACb, NULL, "Option a.");
    int id = pddlOptsInt(opts, "num", 0x0, &a.num, "Number.");
    pddlOptsAddName(opts, id, "n");
    id = pddlOptsFlt(opts, "time-limit", 0x0, &a.tm, "Time limit.");
    pddlOptsAddName(opts, id, "tm");
    pddlOptsBool(opts, "bb", 0x0, &a.bb, "Bool.");
    pddlOptsEnum(opts, "mode", 0x0, &a.mode, "Mode.",
                 "x", MS_X, "Mode x.",
                 "y", MS_Y, "Mode y.",
                 "z", MS_Z, "Mode z.",
                 NULL);
    pddlOptsStr(opts, "file", 0x0, &a.file, "File.");
    pddlOptsSizeT(opts, "mem", 0x0, &a.mem, "Memory.");
    pddlOptsMultiSpecEnd(opts);

    struct ms_b b = { 2, 2.5, pddl_true };
    pddlOptsMultiSpec(opts, "b", 0x0, &b, msBCb, NULL, "Option b.");
    pddlOptsDbl(opts, "d", 0x0, &b.d, "Double.");
    pddlOptsBool(opts, "flag", 0x0, &b.flag, "Flag.");
    pddlOptsMultiSpecEnd(opts);

    b.type = 3;
    pddlOptsMultiSpec(opts, "c", 0x0, &b, msBCb, NULL, "Option c.");
    pddlOptsMultiSpecEnd(opts);

    pddlOptsMultiBool(opts, "mb", 0x0, msBoolCb, NULL, "Multi bool.");
    pddlOptsMultiInt(opts, "mi", 0x0, msIntCb, NULL, "Multi int.");
    pddlOptsMultiFlag(opts, "clr", 0x0, msFlagCb, NULL, "Clear.");

    *req = NULL;
    pddlOptsReqStr(opts, "req", req, "Required.");
}

/* Parses the NULL-terminated ARGV */
static int msParse(pddl_opts_t *opts, const char **argv)
{
    int argc = 0;
    while (argv[argc] != NULL)
        ++argc;
    int cmd = 0;
    return pddlOptsParse(opts, argc, (char **)argv, &cmd);
}

/* Returns the value of the parameter bb after parsing "--a SPEC" */
static pddl_bool_t msParseBB(const char *spec)
{
    pddl_opts_t opts;
    char *req;
    msSetup(&opts, &req);
    const char *argv[] = { "prog", "--a", spec, "R", NULL };
    int ret = msParse(&opts, argv);
    assert(ret == 0);
    assert(g_ms_ev_size == 1);
    pddl_bool_t val = g_ms_ev[0].a.bb;
    pddlOptsFree(&opts);
    return val;
}

/*
 * Repeated and interleaved occurrences of multi-spec options (with and
 * without parameters) and a multi-bool option reach their callbacks in
 * command-line order with the right values: "-" and "default" give the
 * defaults, int/float/size_t/enum/str values (also quoted with ',' and
 * '='), aliases, and all true/false spellings of bool parameters. An
 * option without parameters does not consume the next word. The val
 * pointers stay valid and unchanged after pddlOptsParse() returns.
 */
TEST_ONCE(opts_multi_spec)
{
    pddl_opts_t opts;
    char *req;
    msSetup(&opts, &req);

    const char *argv[] = {
        "prog",
        "--a", "num=3,tm=1.5,mem=1000",
        "--b", "-",
        "--mb",
        "--a", "default",
        "--c", "R",
        "--a", "bb,mode=z,file=\"x,y=1\"",
        "--b", "d=4,flag=off",
        "--no-mb",
        "--a", "n=-2,bb=0,file='q'",
        NULL
    };
    int ret = msParse(&opts, argv);
    assert(ret == 0);
    assert(!opts.err);
    assert(req != NULL && strcmp(req, "R") == 0);

    assert(g_ms_ev_size == 9);
    const char *kinds = "ABMACABMA";
    for (int i = 0; i < 9; ++i)
        assert(g_ms_ev[i].kind == kinds[i]);

    const struct ms_a *a = &g_ms_ev[0].a;
    assert(a->type == 1);
    assert(a->num == 3);
    assert(a->tm == 1.5f);
    assert(a->mem == 1000);
    assert(!a->bb);
    assert(a->mode == MS_X);
    assert(a->file == NULL);

    const struct ms_b *b = &g_ms_ev[1].b;
    assert(b->type == 2);
    assert(b->d == 2.5);
    assert(b->flag);

    assert(g_ms_ev[2].bval);

    a = &g_ms_ev[3].a;
    assert(a->type == 1);
    assert(a->num == 7);
    assert(a->tm == -1.f);
    assert(a->mem == 0);
    assert(!a->bb);
    assert(a->mode == MS_X);
    assert(a->file == NULL);

    b = &g_ms_ev[4].b;
    assert(b->type == 3);
    assert(b->d == 2.5);
    assert(b->flag);

    a = &g_ms_ev[5].a;
    assert(a->num == 7);
    assert(a->bb);
    assert(a->mode == MS_Z);
    assert(a->file != NULL && strcmp(a->file, "x,y=1") == 0);

    b = &g_ms_ev[6].b;
    assert(b->type == 2);
    assert(b->d == 4.);
    assert(!b->flag);

    assert(!g_ms_ev[7].bval);

    a = &g_ms_ev[8].a;
    assert(a->num == -2);
    assert(!a->bb);
    assert(a->mode == MS_X);
    assert(a->file != NULL && strcmp(a->file, "q") == 0);

    // The buffers are distinct and unchanged after parsing.
    for (int i = 0; i < g_ms_ev_size; ++i){
        const struct ms_event *e = g_ms_ev + i;
        if (e->kind == 'A'){
            assert(memcmp(e->ptr, &e->a, sizeof(e->a)) == 0);
        }else if (e->kind == 'B' || e->kind == 'C'){
            assert(memcmp(e->ptr, &e->b, sizeof(e->b)) == 0);
        }
        for (int j = i + 1; j < g_ms_ev_size; ++j)
            assert(e->ptr == NULL || e->ptr != g_ms_ev[j].ptr);
    }
    assert(strcmp(g_ms_ev[5].a.file, "x,y=1") == 0);
    pddlOptsFree(&opts);

    assert(msParseBB("bb"));
    assert(msParseBB("bb=1"));
    assert(msParseBB("bb=on"));
    assert(msParseBB("bb=yes"));
    assert(msParseBB("bb=true"));
    assert(!msParseBB("bb=0"));
    assert(!msParseBB("bb=off"));
    assert(!msParseBB("bb=no"));
    assert(!msParseBB("bb=false"));
}

/*
 * Parses ARGV with the options of msSetup() and checks that parsing fails
 * with an error message containing MSG and that no callback was called.
 */
static void msExpectErr(const char **argv, const char *msg)
{
    pddl_opts_t opts;
    char *req;
    msSetup(&opts, &req);
    int ret = msParse(&opts, argv);
    assert(ret != 0);
    assert(opts.err);
    assert(opts.err_msg != NULL);
    // Parsing may continue after the first error, so search all messages
    pddl_bool_t found = strstr(opts.err_msg, msg) != NULL;
    PDDL_SVEC_FOR_EACH(&opts.err_msgs, m){
        if (strstr(m, msg) != NULL)
            found = pddl_true;
    }
    assert(found);
    assert(g_ms_ev_size == 0);
    pddlOptsFree(&opts);
}

/*
 * Invalid parameter arguments of multi-spec options make pddlOptsParse()
 * fail with a corresponding error message: unknown parameter (with
 * suggestions), a parameter given twice (also via an alias), a missing
 * argument (at the end, followed by an option, or empty), a missing value
 * of a non-bool parameter, invalid int/enum/bool values, and an
 * unterminated quote.
 */
TEST_ONCE(opts_multi_spec_err)
{
    const char *unknown[] = { "prog", "--a", "foo=1", "R", NULL };
    msExpectErr(unknown, "Unknown parameter 'foo' of the option --a.");
    const char *suggest[] = { "prog", "--a", "nm=1", "R", NULL };
    msExpectErr(suggest, "Did you mean 'num' or 'n'?");
    const char *twice[] = { "prog", "--a", "num=1,num=2", "R", NULL };
    msExpectErr(twice, "given more than once");
    const char *twice_alias[] = { "prog", "--a", "num=1,n=2", "R", NULL };
    msExpectErr(twice_alias, "given more than once");
    const char *missing_end[] = { "prog", "R", "--a", NULL };
    msExpectErr(missing_end, "Missing value for the option --a");
    const char *missing_opt[] = { "prog", "--a", "--b", "-", "R", NULL };
    msExpectErr(missing_opt, "Missing value for the option --a");
    const char *missing_empty[] = { "prog", "--a", "", "R", NULL };
    msExpectErr(missing_empty, "Missing value for the option --a");
    const char *no_val[] = { "prog", "--a", "num", "R", NULL };
    msExpectErr(no_val, "requires a value");
    const char *bad_int[] = { "prog", "--a", "num=x", "R", NULL };
    msExpectErr(bad_int, "Invalid value 'x'");
    const char *bad_enum[] = { "prog", "--a", "mode=w", "R", NULL };
    msExpectErr(bad_enum, "(valid values: x, y, z)");
    const char *bad_bool[] = { "prog", "--a", "bb=maybe", "R", NULL };
    msExpectErr(bad_bool, "Invalid value 'maybe'");
    const char *quote[] = { "prog", "--a", "file=\"abc", "R", NULL };
    msExpectErr(quote, "Unterminated quoted string");
}

/*
 * A multi-flag option calls its callback once per occurrence, in
 * command-line order interleaved with multi-spec and multi-int options,
 * does not consume the next word, and has no --no- form.
 */
TEST_ONCE(opts_multi_flag)
{
    pddl_opts_t opts;
    char *req;
    msSetup(&opts, &req);
    const char *argv[] = { "prog", "--clr", "--mi", "1", "--clr",
                           "--a", "num=2", "--clr", "R", NULL };
    int ret = msParse(&opts, argv);
    assert(ret == 0);
    assert(!opts.err);
    assert(req != NULL && strcmp(req, "R") == 0);
    assert(g_ms_ev_size == 5);
    assert(g_ms_ev[0].kind == 'F');
    assert(g_ms_ev[1].kind == 'I');
    assert(g_ms_ev[1].ival == 1);
    assert(g_ms_ev[2].kind == 'F');
    assert(g_ms_ev[3].kind == 'A');
    assert(g_ms_ev[3].a.num == 2);
    assert(g_ms_ev[4].kind == 'F');
    pddlOptsFree(&opts);

    const char *argv_no[] = { "prog", "--no-clr", "R", NULL };
    msExpectErr(argv_no, "Unrecognized option '--no-clr'.");
}

/*
 * Alternative names added by pddlOptsAddName() work for a regular option,
 * the --no- form of a bool option, and a strspec sub-option.
 */
TEST_ONCE(opts_add_name)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int alpha = 0;
    int id = pddlOptsInt(&opts, "alpha", 0x0, &alpha, "Alpha.");
    pddlOptsAddName(&opts, id, "al");
    pddl_bool_t verbose = pddl_true;
    id = pddlOptsBool(&opts, "verbose", 0x0, &verbose, "Verbose.");
    pddlOptsAddName(&opts, id, "vv");

    int ss_id = pddlOptsStrSpec(&opts);
    int count = 0;
    id = pddlOptsInt(&opts, "count", 0x0, &count, "Count.");
    pddlOptsAddName(&opts, id, "cnt");
    pddlOptsStrSpecEnd(&opts);
    pddlOptsOptStrSpec(&opts, ss_id, "spec", 0x0, "Spec.");

    const char *argv[] = { "prog", "--al", "5", "--no-vv",
                           "--spec", "cnt=4", NULL };
    int ret = msParse(&opts, argv);
    assert(ret == 0);
    assert(!opts.err);
    assert(alpha == 5);
    assert(!verbose);
    assert(count == 4);
    pddlOptsFree(&opts);
}

/*
 * The bool spellings on/yes/off/no are accepted by strspec bool
 * sub-options and by bool required arguments.
 */
TEST_ONCE(opts_bool_spellings)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int ss_id = pddlOptsStrSpec(&opts);
    pddl_bool_t flag = pddl_false;
    pddl_bool_t other = pddl_true;
    pddlOptsBool(&opts, "flag", 0x0, &flag, "Flag.");
    pddlOptsBool(&opts, "other", 0x0, &other, "Other.");
    pddlOptsStrSpecEnd(&opts);
    pddlOptsOptStrSpec(&opts, ss_id, "spec", 0x0, "Spec.");
    pddl_bool_t rb = pddl_false;
    pddlOptsReqBool(&opts, "rb", &rb, "Required bool.");

    const char *argv[] = { "prog", "--spec", "flag=on,other=no", "yes",
                           NULL };
    int ret = msParse(&opts, argv);
    assert(ret == 0);
    assert(!opts.err);
    assert(flag);
    assert(!other);
    assert(rb);
    pddlOptsFree(&opts);
}

/*
 * The help lists the parameters of multi-spec options without "--", with
 * their aliases, types and defaults, and marks multi-spec and multi-flag
 * options as repeatable. Parameters are not listed as regular options.
 */
TEST_ONCE(opts_multi_spec_help)
{
    pddl_opts_t opts;
    char *req;
    msSetup(&opts, &req);

    FILE *fout = tmpfile();
    assert(fout != NULL);
    pddlOptsPrint(&opts, "prog", pddl_true, fout);
    long size = ftell(fout);
    assert(size > 0);
    rewind(fout);
    char *buf = malloc(size + 1);
    assert(buf != NULL);
    size_t read = fread(buf, 1, size, fout);
    assert(read == (size_t)size);
    buf[size] = 0x0;
    fclose(fout);

    assert(strstr(buf, "--a PARAMS [repeatable]\n") != NULL);
    assert(strstr(buf, "PARAMS is '-' or 'default'") != NULL);
    assert(strstr(buf, " num, n=INT [value: 7]\n") != NULL);
    assert(strstr(buf, " time-limit, tm=FLOAT [value: -1]\n") != NULL);
    assert(strstr(buf, " bb [value: off]\n") != NULL);
    assert(strstr(buf, " mode={x|y|z} [value: x]\n") != NULL);
    assert(strstr(buf, " file=STR\n") != NULL);
    assert(strstr(buf, " mem=INT [value: 0]\n") != NULL);
    assert(strstr(buf, "--b PARAMS [repeatable]\n") != NULL);
    assert(strstr(buf, " d=FLOAT [value: 2.5]\n") != NULL);
    assert(strstr(buf, " flag [value: on]\n") != NULL);
    assert(strstr(buf, "--c [repeatable]\n") != NULL);
    assert(strstr(buf, "--clr [repeatable]\n") != NULL);
    assert(strstr(buf, "--[no-]mb [repeatable]\n") != NULL);
    assert(strstr(buf, "--num") == NULL);
    assert(strstr(buf, "--[no-]clr") == NULL);

    free(buf);
    pddlOptsFree(&opts);
}

/* A multi-spec parameter whose destination is outside the template panics. */
TEST_PANIC_ONCE(opts_multi_spec_dst_outside_tmpl)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    struct ms_b b = { 2, 2.5, pddl_true };
    double outside = 0.;
    pddlOptsMultiSpec(&opts, "b", 0x0, &b, msBCb, NULL, "Option b.");
    pddlOptsDbl(&opts, "d", 0x0, &outside, "Double.");
}

/* An alias registered inside a multi-spec option panics. */
TEST_PANIC_ONCE(opts_multi_spec_bad_param_type)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    struct ms_b b = { 2, 2.5, pddl_true };
    pddlOptsMultiSpec(&opts, "b", 0x0, &b, msBCb, NULL, "Option b.");
    pddlOptsAlias(&opts, "x", 0x0, "--b", "-", NULL);
}
