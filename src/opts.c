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
 * Specification (spec) groups
 * ----------------------------------------------------------------------- */

TEST_ONCE(opts_spec_req)
{
    /* spec as a required positional argument.
     * Format: "flag,count=5" -> ss_flag=true, ss_val=5 */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsSpec(&opts);
    pddl_bool_t ss_flag = pddl_false;
    int ss_val = 0;
    pddlOptsBool(&opts, "flag", 0, &ss_flag, "flag sub-opt");
    pddlOptsInt(&opts, "count", 0, &ss_val, "count sub-opt");
    pddlOptsSpecEnd(&opts);

    pddlOptsReqSpec(&opts, ss_id, "spec", "Spec positional arg");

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

TEST_ONCE(opts_spec_req_partial)
{
    /* Only some sub-opts specified; unspecified ones keep their defaults. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsSpec(&opts);
    pddl_bool_t ss_flag = pddl_false;
    int ss_val = 99;
    pddlOptsBool(&opts, "flag", 0, &ss_flag, "flag sub-opt");
    pddlOptsInt(&opts, "count", 0, &ss_val, "count sub-opt");
    pddlOptsSpecEnd(&opts);

    pddlOptsReqSpec(&opts, ss_id, "spec", "Spec positional arg");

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

TEST_ONCE(opts_spec_bool_false)
{
    /* Explicit "flag=false" in spec must set the bool sub-opt to false. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsSpec(&opts);
    pddl_bool_t ss_flag = pddl_true;
    pddlOptsBool(&opts, "flag", 0, &ss_flag, "flag sub-opt");
    pddlOptsSpecEnd(&opts);

    pddlOptsReqSpec(&opts, ss_id, "spec", "Spec positional arg");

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

TEST_ONCE(opts_spec_opt)
{
    /* spec as a regular --option VALUE style option. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsSpec(&opts);
    pddl_bool_t ss_flag = pddl_false;
    int ss_val = 0;
    pddlOptsBool(&opts, "flag", 0, &ss_flag, "flag sub-opt");
    pddlOptsInt(&opts, "count", 0, &ss_val, "count sub-opt");
    pddlOptsSpecEnd(&opts);

    pddlOptsOptSpec(&opts, ss_id, "spec", 's', "Spec option");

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

TEST_ONCE(opts_spec_opt_short)
{
    /* spec option addressed by its short name. */
    pddl_opts_t opts;
    pddlOptsInit(&opts);

    int ss_id = pddlOptsSpec(&opts);
    int ss_val = 0;
    pddlOptsInt(&opts, "n", 0, &ss_val, "n sub-opt");
    pddlOptsSpecEnd(&opts);

    pddlOptsOptSpec(&opts, ss_id, "spec", 's', "Spec option");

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

/*
 * A single-val option given more than once is not an error: the last
 * occurrence wins (also for a string option, whose first value is freed).
 */
TEST_ONCE(opts_opt_set_twice)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int val = 0;
    pddlOptsInt(&opts, "val", 0, &val, "An int");
    char *str = NULL;
    pddlOptsStr(&opts, "s", 0, &str, "A string");

    char arg0[] = "prog";
    char arg1[] = "--val";
    char arg2[] = "1";
    char arg3[] = "--val";
    char arg4[] = "2";
    char arg5[] = "--s";
    char arg6[] = "a";
    char arg7[] = "--s";
    char arg8[] = "b";
    char *argv[] = {arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8,
                    NULL};
    int cmd = 0;
    int ret = pddlOptsParse(&opts, 9, argv, &cmd);
    assert(ret == 0);
    assert(!opts.err);
    assert(val == 2);
    assert(str != NULL && strcmp(str, "b") == 0);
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
    /* 'A' (--a), 'B' (--b), 'C' (--c), 'M' (--mb), 'I' (--mi), 'F' (--clr),
     * 'Z' (--a2 in opts_multi_spec_reuse) */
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
 * Defines the multi-spec of the option --a (template struct ms_a, type 1):
 * num (alias n), time-limit (alias tm), bb, mode, file, mem.
 * Returns its ID.
 */
static int msDefineA(pddl_opts_t *opts)
{
    struct ms_a a = { 1, 7, -1.f, pddl_false, MS_X, NULL, 0 };
    int ms = pddlOptsMultiSpec(opts, &a);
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
    return ms;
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

    int ms = msDefineA(opts);
    pddlOptsOptMultiSpec(opts, ms, "a", 0x0, msACb, NULL, "Option a.");

    struct ms_b b = { 2, 2.5, pddl_true };
    ms = pddlOptsMultiSpec(opts, &b);
    pddlOptsDbl(opts, "d", 0x0, &b.d, "Double.");
    pddlOptsBool(opts, "flag", 0x0, &b.flag, "Flag.");
    pddlOptsMultiSpecEnd(opts);
    pddlOptsOptMultiSpec(opts, ms, "b", 0x0, msBCb, NULL, "Option b.");

    b.type = 3;
    ms = pddlOptsMultiSpec(opts, &b);
    pddlOptsMultiSpecEnd(opts);
    pddlOptsOptMultiSpec(opts, ms, "c", 0x0, msBCb, NULL, "Option c.");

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
    msExpectErr(unknown, "Unknown option 'foo' in the option --a.");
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

/* Callback of the --a-like options; DATA points to the event kind */
static void msKindACb(pddl_opts_t *o, const void *val, void *data)
{
    (void)o;
    struct ms_event *e = msEventAdd(*(const char *)data);
    e->ptr = val;
    memcpy(&e->a, val, sizeof(e->a));
}

/*
 * One multi-spec definition bound as two options --a and --a2 with
 * different callback data: each occurrence reaches the callback of the
 * option it was given with, in command-line order, with its own values
 * on top of the shared defaults.
 */
TEST_ONCE(opts_multi_spec_reuse)
{
    static const char kind_a = 'A';
    static const char kind_a2 = 'Z';

    pddl_opts_t opts;
    pddlOptsInit(&opts);
    g_ms_ev_size = 0;
    int ms = msDefineA(&opts);
    pddlOptsOptMultiSpec(&opts, ms, "a", 0x0, msKindACb, (void *)&kind_a,
                         "Option a.");
    pddlOptsOptMultiSpec(&opts, ms, "a2", 0x0, msKindACb, (void *)&kind_a2,
                         "Option a2.");

    const char *argv[] = { "prog", "--a", "num=1", "--a2", "-",
                           "--a2", "n=3,file=x", "--a", "bb", NULL };
    int ret = msParse(&opts, argv);
    assert(ret == 0);
    assert(!opts.err);
    assert(g_ms_ev_size == 4);

    assert(g_ms_ev[0].kind == 'A');
    assert(g_ms_ev[0].a.num == 1);
    assert(!g_ms_ev[0].a.bb);
    assert(g_ms_ev[1].kind == 'Z');
    assert(g_ms_ev[1].a.num == 7);
    assert(g_ms_ev[1].a.file == NULL);
    assert(g_ms_ev[2].kind == 'Z');
    assert(g_ms_ev[2].a.num == 3);
    assert(g_ms_ev[2].a.file != NULL && strcmp(g_ms_ev[2].a.file, "x") == 0);
    assert(g_ms_ev[3].kind == 'A');
    assert(g_ms_ev[3].a.num == 7);
    assert(g_ms_ev[3].a.bb);
    assert(g_ms_ev[3].a.file == NULL);
    for (int i = 0; i < g_ms_ev_size; ++i)
        assert(g_ms_ev[i].a.type == 1);
    pddlOptsFree(&opts);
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
 * the --no- form of a bool option, and a spec sub-option.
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

    int ss_id = pddlOptsSpec(&opts);
    int count = 0;
    id = pddlOptsInt(&opts, "count", 0x0, &count, "Count.");
    pddlOptsAddName(&opts, id, "cnt");
    pddlOptsSpecEnd(&opts);
    pddlOptsOptSpec(&opts, ss_id, "spec", 0x0, "Spec.");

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
 * The bool spellings on/yes/off/no are accepted by spec bool
 * sub-options and by bool required arguments.
 */
TEST_ONCE(opts_bool_spellings)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int ss_id = pddlOptsSpec(&opts);
    pddl_bool_t flag = pddl_false;
    pddl_bool_t other = pddl_true;
    pddlOptsBool(&opts, "flag", 0x0, &flag, "Flag.");
    pddlOptsBool(&opts, "other", 0x0, &other, "Other.");
    pddlOptsSpecEnd(&opts);
    pddlOptsOptSpec(&opts, ss_id, "spec", 0x0, "Spec.");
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
    int ms = pddlOptsMultiSpec(&opts, &b);
    (void)ms;
    pddlOptsDbl(&opts, "d", 0x0, &outside, "Double.");
}

/* An alias registered inside a multi-spec definition panics. */
TEST_PANIC_ONCE(opts_multi_spec_bad_param_type)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    struct ms_b b = { 2, 2.5, pddl_true };
    int ms = pddlOptsMultiSpec(&opts, &b);
    (void)ms;
    pddlOptsAlias(&opts, "x", 0x0, "--b", "-", NULL);
}

/* Binding a multi-spec before the end of its definition panics. */
TEST_PANIC_ONCE(opts_multi_spec_not_ended)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    struct ms_b b = { 2, 2.5, pddl_true };
    int ms = pddlOptsMultiSpec(&opts, &b);
    pddlOptsDbl(&opts, "d", 0x0, &b.d, "Double.");
    pddlOptsOptMultiSpec(&opts, ms, "b", 0x0, msBCb, NULL, "Option b.");
}

/* -----------------------------------------------------------------------
 * Nested specifications and multi-spec options
 * ----------------------------------------------------------------------- */

/* Template of the nested multi-spec options lp and e */
struct ns_lp {
    float tm;
    pddl_bool_t disamb;
};

/* One recorded callback call */
struct ns_event {
    /* 'L' (lp), 'E' (e), 'I' (cnt) */
    char kind;
    struct ns_lp lp;
    int ival;
};

#define NS_MAX_EVENTS 16
static struct ns_event g_ns_ev[NS_MAX_EVENTS];
static int g_ns_ev_size;
static pddl_bool_t g_ns_blind;
static int g_ns_x;
static char *g_ns_y;
static char *g_ns_name;

static struct ns_event *nsEventAdd(char kind)
{
    assert(g_ns_ev_size < NS_MAX_EVENTS);
    struct ns_event *e = g_ns_ev + g_ns_ev_size++;
    memset(e, 0, sizeof(*e));
    e->kind = kind;
    return e;
}

/* Callback of lp and e; DATA points to the event kind */
static void nsLpCb(pddl_opts_t *o, const void *val, void *data)
{
    (void)o;
    struct ns_event *e = nsEventAdd(*(const char *)data);
    memcpy(&e->lp, val, sizeof(e->lp));
}

static void nsIntCb(pddl_opts_t *o, int val, void *data)
{
    (void)o;
    (void)data;
    nsEventAdd('I')->ival = val;
}

/*
 * Registers the specification pot with the sub-options
 *   blind: bool
 *   lp: nested multi-spec with the parameters tm (float, -1) and disamb
 *       (bool, on)
 *   in: nested spec with the sub-options deep (nested spec with the int
 *       sub-option x) and y (str)
 *   s: nested spec with the str sub-option name
 *   e: nested multi-spec without parameters
 *   cnt: multi int
 * pot is bound as the option --pot if AS_OPT is true, and as the required
 * argument pot otherwise.
 */
static void nsSetup(pddl_opts_t *opts, pddl_bool_t as_opt)
{
    static const char kind_l = 'L';
    static const char kind_e = 'E';

    pddlOptsInit(opts);
    g_ns_ev_size = 0;
    g_ns_blind = pddl_false;
    g_ns_x = 0;
    g_ns_y = NULL;
    g_ns_name = NULL;

    struct ns_lp lp = { -1.f, pddl_true };
    int lp_ms = pddlOptsMultiSpec(opts, &lp);
    pddlOptsFlt(opts, "tm", 0x0, &lp.tm, "Time limit.");
    pddlOptsBool(opts, "disamb", 0x0, &lp.disamb, "Disambiguation.");
    pddlOptsMultiSpecEnd(opts);

    int e_ms = pddlOptsMultiSpec(opts, &lp);
    pddlOptsMultiSpecEnd(opts);

    int deep = pddlOptsSpec(opts);
    pddlOptsInt(opts, "x", 0x0, &g_ns_x, "X.");
    pddlOptsSpecEnd(opts);

    int in = pddlOptsSpec(opts);
    pddlOptsOptSpec(opts, deep, "deep", 0x0, "Deep.");
    pddlOptsStr(opts, "y", 0x0, &g_ns_y, "Y.");
    pddlOptsSpecEnd(opts);

    int s = pddlOptsSpec(opts);
    pddlOptsStr(opts, "name", 0x0, &g_ns_name, "Name.");
    pddlOptsSpecEnd(opts);

    int pot = pddlOptsSpec(opts);
    pddlOptsBool(opts, "blind", 0x0, &g_ns_blind, "Blind.");
    pddlOptsOptMultiSpec(opts, lp_ms, "lp", 0x0, nsLpCb, (void *)&kind_l,
                         "LP.");
    pddlOptsOptSpec(opts, in, "in", 0x0, "Inner.");
    pddlOptsOptSpec(opts, s, "s", 0x0, "String.");
    pddlOptsOptMultiSpec(opts, e_ms, "e", 0x0, nsLpCb, (void *)&kind_e,
                         "Empty.");
    pddlOptsMultiInt(opts, "cnt", 0x0, nsIntCb, NULL, "Counter.");
    pddlOptsSpecEnd(opts);

    if (as_opt){
        pddlOptsOptSpec(opts, pot, "pot", 0x0, "Potentials.");
    }else{
        pddlOptsReqSpec(opts, pot, "pot", "Potentials.");
    }
}

/*
 * Sets up the options with nsSetup() and parses the value VAL of pot.
 * Returns the return value of pddlOptsParse().
 */
static int nsParse(pddl_opts_t *opts, pddl_bool_t as_opt, const char *val)
{
    nsSetup(opts, as_opt);
    const char *argv_opt[] = { "prog", "--pot", val, NULL };
    const char *argv_req[] = { "prog", val, NULL };
    return msParse(opts, (as_opt ? argv_opt : argv_req));
}

/* Checks that the event I is an occurrence of KIND with TM and DISAMB */
static void nsCheckLp(int i, char kind, float tm, pddl_bool_t disamb)
{
    assert(i < g_ns_ev_size);
    assert(g_ns_ev[i].kind == kind);
    assert(g_ns_ev[i].lp.tm == tm);
    assert(g_ns_ev[i].lp.disamb == disamb);
}

/*
 * Parses VAL of pot (positional, or --pot if AS_OPT) and checks that the
 * parsing succeeds, no callback is called, and the inner options x, y and
 * name end up with X, Y and NAME.
 */
static void nsExpectSpec(pddl_bool_t as_opt,
                         const char *val,
                         int x,
                         const char *y,
                         const char *name)
{
    pddl_opts_t opts;
    int ret = nsParse(&opts, as_opt, val);
    assert(ret == 0);
    assert(!opts.err);
    assert(g_ns_ev_size == 0);
    assert(g_ns_x == x);
    if (y == NULL){
        assert(g_ns_y == NULL);
    }else{
        assert(g_ns_y != NULL && strcmp(g_ns_y, y) == 0);
    }
    if (name == NULL){
        assert(g_ns_name == NULL);
    }else{
        assert(g_ns_name != NULL && strcmp(g_ns_name, name) == 0);
    }
    pddlOptsFree(&opts);
}

/*
 * A nested spec is given as name, name=-, name=default, name=[] (all
 * without effect), name=[SPEC], or name=VAL setting the first inner option,
 * which may itself be nested. Quoted values inside brackets keep ',' and
 * ']', and a quoted shorthand value is not split again.
 */
TEST_ONCE(opts_spec_nested_spec)
{
    nsExpectSpec(pddl_false, "in", 0, NULL, NULL);
    nsExpectSpec(pddl_false, "in=-", 0, NULL, NULL);
    nsExpectSpec(pddl_false, "in=default", 0, NULL, NULL);
    nsExpectSpec(pddl_false, "in=[]", 0, NULL, NULL);
    nsExpectSpec(pddl_false, "in=[y=q]", 0, "q", NULL);
    nsExpectSpec(pddl_false, "in=5", 5, NULL, NULL);
    nsExpectSpec(pddl_false, "in=[deep=7]", 7, NULL, NULL);
    nsExpectSpec(pddl_false, "in=[deep=[x=3],y='a,]b']", 3, "a,]b", NULL);
    nsExpectSpec(pddl_false, "in=[y=\"[x]\"],s=n", 0, "[x]", "n");
    nsExpectSpec(pddl_false, "s='a,b'", 0, NULL, "a,b");
    nsExpectSpec(pddl_false, "s=[name='a,b']", 0, NULL, "a,b");
    nsExpectSpec(pddl_false, "s=a[b]", 0, NULL, "a[b]");
    nsExpectSpec(pddl_true, "in=[deep=[x=4]]", 4, NULL, NULL);
    nsExpectSpec(pddl_true, "in=-1,s=x", -1, NULL, "x");
}

/*
 * A nested multi-spec is given as name, name=-, name=default, name=[]
 * (one occurrence with the defaults), name=[PARAMS], or name=VAL setting
 * the first parameter. The occurrences reach the callback in token order,
 * interleaved with the other repeatable sub-options.
 */
TEST_ONCE(opts_spec_nested_multi_spec)
{
    pddl_opts_t opts;
    int ret = nsParse(&opts, pddl_false, "blind,lp");
    assert(ret == 0 && !opts.err);
    assert(g_ns_blind);
    assert(g_ns_ev_size == 1);
    nsCheckLp(0, 'L', -1.f, pddl_true);
    pddlOptsFree(&opts);

    ret = nsParse(&opts, pddl_false, "lp=[tm=10,disamb=off]");
    assert(ret == 0 && !opts.err);
    assert(!g_ns_blind);
    assert(g_ns_ev_size == 1);
    nsCheckLp(0, 'L', 10.f, pddl_false);
    pddlOptsFree(&opts);

    ret = nsParse(&opts, pddl_false, "lp=10");
    assert(ret == 0 && !opts.err);
    assert(g_ns_ev_size == 1);
    nsCheckLp(0, 'L', 10.f, pddl_true);
    pddlOptsFree(&opts);

    ret = nsParse(&opts, pddl_false,
                  "lp=[tm=5],cnt=3,lp=[disamb=off],blind,cnt=4,e");
    assert(ret == 0 && !opts.err);
    assert(g_ns_blind);
    assert(g_ns_ev_size == 5);
    nsCheckLp(0, 'L', 5.f, pddl_true);
    assert(g_ns_ev[1].kind == 'I' && g_ns_ev[1].ival == 3);
    nsCheckLp(2, 'L', -1.f, pddl_false);
    assert(g_ns_ev[3].kind == 'I' && g_ns_ev[3].ival == 4);
    nsCheckLp(4, 'E', -1.f, pddl_true);
    pddlOptsFree(&opts);

    const char *defaults[] = { "lp=-", "lp=default", "lp=[]", "lp=[-]",
                               NULL };
    for (int i = 0; defaults[i] != NULL; ++i){
        ret = nsParse(&opts, pddl_false, defaults[i]);
        assert(ret == 0 && !opts.err);
        assert(g_ns_ev_size == 1);
        nsCheckLp(0, 'L', -1.f, pddl_true);
        pddlOptsFree(&opts);
    }

    ret = nsParse(&opts, pddl_false, "e,e=[]");
    assert(ret == 0 && !opts.err);
    assert(g_ns_ev_size == 2);
    nsCheckLp(0, 'E', -1.f, pddl_true);
    nsCheckLp(1, 'E', -1.f, pddl_true);
    pddlOptsFree(&opts);

    ret = nsParse(&opts, pddl_true, "lp=2,in=[y=z]");
    assert(ret == 0 && !opts.err);
    assert(g_ns_ev_size == 1);
    nsCheckLp(0, 'L', 2.f, pddl_true);
    assert(g_ns_y != NULL && strcmp(g_ns_y, "z") == 0);
    pddlOptsFree(&opts);
}

/*
 * Parses VAL of pot (positional, or --pot if AS_OPT) and checks that
 * parsing fails with exactly the error message MSG.
 */
static void nsExpectErr(pddl_bool_t as_opt, const char *val, const char *msg)
{
    pddl_opts_t opts;
    int ret = nsParse(&opts, as_opt, val);
    assert(ret != 0);
    assert(opts.err);
    assert(opts.err_msg != NULL);
    assert(strcmp(opts.err_msg, msg) == 0);
    pddlOptsFree(&opts);
}

/*
 * Errors inside nested values name the token by its path from the top
 * level and describe the top-level argument or option.
 */
TEST_ONCE(opts_spec_nested_err)
{
    nsExpectErr(pddl_false, "foo",
                "Unknown option 'foo' in the argument 'pot'.");
    nsExpectErr(pddl_true, "foo",
                "Unknown option 'foo' in the option --pot.");
    nsExpectErr(pddl_false, "lp=[foo=1]",
                "Unknown option 'lp.foo' in the argument 'pot'.");
    nsExpectErr(pddl_true, "lp=[foo=1]",
                "Unknown option 'lp.foo' in the option --pot.");
    nsExpectErr(pddl_false, "in=[deep=[foo=1]]",
                "Unknown option 'in.deep.foo' in the argument 'pot'.");
    nsExpectErr(pddl_false, "lp=[tm=1",
                "Missing ']' in the value of 'lp' in the argument 'pot'.");
    nsExpectErr(pddl_false, "in=[y='a]",
                "Missing ']' in the value of 'in' in the argument 'pot'.");
    nsExpectErr(pddl_false, "lp=[tm=1]x",
                "Unexpected text after ']' in the value of 'lp' in the"
                " argument 'pot'.");
    nsExpectErr(pddl_true, "in=[deep=[x=1]x]",
                "Unexpected text after ']' in the value of 'in.deep' in the"
                " option --pot.");
    nsExpectErr(pddl_false, "lp=[tm=-]",
                "Invalid value '-' for 'lp.tm' in the argument 'pot'.");
    nsExpectErr(pddl_false, "lp=abc",
                "Invalid value 'abc' for 'lp.tm' in the argument 'pot'.");
    nsExpectErr(pddl_true, "in=z",
                "Invalid value 'z' for 'in.deep.x' in the option --pot.");
    nsExpectErr(pddl_false, "blind=[on]",
                "The option 'blind' in the argument 'pot' does not take a"
                " nested value.");
    nsExpectErr(pddl_false, "lp=[tm=[1]]",
                "The option 'lp.tm' in the argument 'pot' does not take a"
                " nested value.");
    nsExpectErr(pddl_false, "e=1",
                "The option 'e' in the argument 'pot' does not take a"
                " value.");
    nsExpectErr(pddl_false, "in=[y=a],in=[y=b]",
                "The option 'in.y' in the argument 'pot' is given more"
                " than once.");
    nsExpectErr(pddl_false, "lp=[tm=1,tm=2]",
                "The option 'lp.tm' in the argument 'pot' is given more"
                " than once.");
    nsExpectErr(pddl_false, "in=[deep=[x]]",
                "The option 'in.deep.x' in the argument 'pot' requires a"
                " value (use x=VALUE).");
    nsExpectErr(pddl_false, "s=\"abc",
                "Unterminated quoted string in the argument 'pot'.");
}

/*
 * The help prints nested specs as name=[SPEC] and nested multi-specs as
 * name=[PARAMS], with the forms they can be given in and their inner
 * options indented one level deeper.
 */
TEST_ONCE(opts_spec_nested_help)
{
    pddl_opts_t opts;
    nsSetup(&opts, pddl_true);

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

    const char *expected =
        "Usage: prog [OPTIONS]\n"
        "\n"
        "OPTIONS:\n"
        "  --pot SPEC\n"
        "      Potentials.\n"
        "      SPEC is a comma-separated list of:\n"
        "        blind [value: off]\n"
        "            Blind.\n"
        "\n"
        "        lp=[PARAMS] [repeatable]\n"
        "            LP.\n"
        "            Given as lp (all parameters at their defaults),"
        " lp=VALUE (sets tm), or lp=[PARAMS].\n"
        "            PARAMS is a comma-separated list of:\n"
        "              tm=FLOAT [value: -1]\n"
        "                  Time limit.\n"
        "\n"
        "              disamb [value: on]\n"
        "                  Disambiguation.\n"
        "\n"
        "        in=[SPEC]\n"
        "            Inner.\n"
        "            Given as in=VALUE (sets deep) or in=[SPEC].\n"
        "            SPEC is a comma-separated list of:\n"
        "              deep=[SPEC]\n"
        "                  Deep.\n"
        "                  Given as deep=VALUE (sets x) or"
        " deep=[SPEC].\n"
        "                  SPEC is a comma-separated list of:\n"
        "                    x=INT [value: 0]\n"
        "                        X.\n"
        "\n"
        "              y=STR\n"
        "                  Y.\n"
        "\n"
        "        s=[SPEC]\n"
        "            String.\n"
        "            Given as s=VALUE (sets name) or s=[SPEC].\n"
        "            SPEC is a comma-separated list of:\n"
        "              name=STR\n"
        "                  Name.\n"
        "\n"
        "        e [repeatable]\n"
        "            Empty.\n"
        "\n"
        "        cnt=INT [repeatable]\n"
        "            Counter.\n"
        "\n";
    assert(strcmp(buf, expected) == 0);

    free(buf);
    pddlOptsFree(&opts);
}

/* A specification referencing itself panics. */
TEST_PANIC_ONCE(opts_spec_self)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int id = pddlOptsSpec(&opts);
    pddlOptsOptSpec(&opts, id, "self", 0x0, "Self.");
}

/* A specification bound before the end of its definition panics. */
TEST_PANIC_ONCE(opts_spec_not_ended)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int id = pddlOptsSpec(&opts);
    pddlOptsReqSpec(&opts, id, "spec", "Spec.");
}

/* A sub-option of a specification with a short name panics. */
TEST_PANIC_ONCE(opts_spec_short_name)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int x = 0;
    int id = pddlOptsSpec(&opts);
    (void)id;
    pddlOptsInt(&opts, "x", 'x', &x, "X.");
}

/* A nested specification with a short name panics. */
TEST_PANIC_ONCE(opts_spec_nested_short_name)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    int x = 0;
    int inner = pddlOptsSpec(&opts);
    pddlOptsInt(&opts, "x", 0x0, &x, "X.");
    pddlOptsSpecEnd(&opts);
    int outer = pddlOptsSpec(&opts);
    (void)outer;
    pddlOptsOptSpec(&opts, inner, "in", 'i', "Inner.");
}

/* -----------------------------------------------------------------------
 * Implicit command arguments
 * ----------------------------------------------------------------------- */

static void msEnumCb(pddl_opts_t *o, int val, void *data)
{
    (void)o;
    (void)data;
    msEventAdd('E')->ival = val;
}

static int g_ca_num;
static int g_ca_count;
static pddl_bool_t g_ca_verbose;
static pddl_bool_t g_ca_dis;
static char *g_ca_reason;
static char *g_ca_file;

/*
 * Registers:
 *   global: --verbose/-v (bool), --dis (bool, disabled in run)
 *   group Shared (in both commands): --a PARAMS (see msSetup()), --c (no
 *     parameters), --clr (multi flag), --mb (multi bool), --mi (multi
 *     int), --me {x|y} (multi enum), --num/-n (int), and --al (alias for
 *     --clr --mi 5)
 *   command stop: group Shared, --reason (str)
 *   command run: group Shared, --count (int), required argument file
 * The command run is defined last, so pddlOptsCmdAddArg() can be called
 * for it after this function returns.
 */
static void caSetup(pddl_opts_t *opts)
{
    pddlOptsInit(opts);
    g_ms_ev_size = 0;
    g_ca_num = 0;
    g_ca_count = 0;
    g_ca_verbose = pddl_false;
    g_ca_dis = pddl_false;
    g_ca_reason = NULL;
    g_ca_file = NULL;

    pddlOptsBool(opts, "verbose", 'v', &g_ca_verbose, "Verbose.");
    int dis_id = pddlOptsBool(opts, "dis", 0x0, &g_ca_dis, "Disabled.");

    int grp = pddlOptsGroup(opts, "Shared", "Shared options.");
    int ms = msDefineA(opts);
    pddlOptsOptMultiSpec(opts, ms, "a", 0x0, msACb, NULL, "Option a.");
    struct ms_b b = { 3, 2.5, pddl_true };
    ms = pddlOptsMultiSpec(opts, &b);
    pddlOptsMultiSpecEnd(opts);
    pddlOptsOptMultiSpec(opts, ms, "c", 0x0, msBCb, NULL, "Option c.");
    pddlOptsMultiFlag(opts, "clr", 0x0, msFlagCb, NULL, "Clear.");
    pddlOptsMultiBool(opts, "mb", 0x0, msBoolCb, NULL, "Multi bool.");
    pddlOptsMultiInt(opts, "mi", 0x0, msIntCb, NULL, "Multi int.");
    pddlOptsMultiEnum(opts, "me", 0x0, msEnumCb, NULL, "Multi enum.",
                      "x", MS_X, "Value x.",
                      "y", MS_Y, "Value y.",
                      NULL);
    pddlOptsInt(opts, "num", 'n', &g_ca_num, "Number.");
    pddlOptsAlias(opts, "al", 0x0, "--clr", "--mi", "5", NULL);
    pddlOptsGroupEnd(opts);

    pddlOptsCmd(opts, CMD_STOP, "stop", "Stop.");
    pddlOptsAddGroup(opts, grp);
    pddlOptsStr(opts, "reason", 0x0, &g_ca_reason, "Reason.");

    pddlOptsCmd(opts, CMD_RUN, "run", "Run.");
    pddlOptsAddGroup(opts, grp);
    pddlOptsInt(opts, "count", 0x0, &g_ca_count, "Count.");
    pddlOptsReqStr(opts, "file", &g_ca_file, "File.");
    pddlOptsCmdDisableOpt(opts, CMD_RUN, dis_id);
}

/* Adds the implicit argument NAME VAL to the current command */
static void caAddArg(pddl_opts_t *opts, const char *name, const char *val)
{
    pddl_err_t err;
    pddlErrInit(&err);
    int ret = pddlOptsCmdAddArg(opts, name, val, &err);
    assert(ret == 0);
    assert(!pddlErrIsSet(&err));
}

/*
 * Implicit arguments of a command (given by long and short names, global
 * and group options, ordinary and multi-val options) are parsed right
 * after the command name, so the callbacks of the user's multi-val
 * options come after theirs and the user's ordinary options override
 * theirs. Another command does not get them.
 */
TEST_ONCE(opts_cmd_args)
{
    pddl_opts_t opts;
    caSetup(&opts);
    caAddArg(&opts, "--a", "num=1");
    caAddArg(&opts, "-n", "3");
    caAddArg(&opts, "--clr", NULL);
    caAddArg(&opts, "--no-mb", NULL);
    caAddArg(&opts, "-v", NULL);
    caAddArg(&opts, "--count", "8");

    const char *argv[] = { "prog", "run", "--num", "4", "--a", "n=2",
                           "--mi", "7", "F", NULL };
    int ret = msParse(&opts, argv);
    assert(ret == 0);
    assert(!opts.err);
    assert(g_ms_ev_size == 5);
    assert(g_ms_ev[0].kind == 'A' && g_ms_ev[0].a.num == 1);
    assert(g_ms_ev[1].kind == 'F');
    assert(g_ms_ev[2].kind == 'M' && !g_ms_ev[2].bval);
    assert(g_ms_ev[3].kind == 'A' && g_ms_ev[3].a.num == 2);
    assert(g_ms_ev[4].kind == 'I' && g_ms_ev[4].ival == 7);
    assert(g_ca_num == 4);
    assert(g_ca_count == 8);
    assert(g_ca_verbose);
    assert(g_ca_file != NULL && strcmp(g_ca_file, "F") == 0);
    pddlOptsFree(&opts);

    caSetup(&opts);
    caAddArg(&opts, "--a", "num=1");
    caAddArg(&opts, "-n", "3");
    const char *argv2[] = { "prog", "run", "--mi", "7", "F", NULL };
    ret = msParse(&opts, argv2);
    assert(ret == 0);
    assert(g_ms_ev_size == 2);
    assert(g_ms_ev[0].kind == 'A' && g_ms_ev[0].a.num == 1);
    assert(g_ms_ev[1].kind == 'I' && g_ms_ev[1].ival == 7);
    assert(g_ca_num == 3);
    pddlOptsFree(&opts);

    caSetup(&opts);
    caAddArg(&opts, "--a", "num=1");
    caAddArg(&opts, "-n", "3");
    const char *argv3[] = { "prog", "stop", "--mi", "1", NULL };
    ret = msParse(&opts, argv3);
    assert(ret == 0);
    assert(g_ms_ev_size == 1);
    assert(g_ms_ev[0].kind == 'I' && g_ms_ev[0].ival == 1);
    assert(g_ca_num == 0);
    pddlOptsFree(&opts);
}

/*
 * Implicit arguments are parsed as options even if "--" precedes the
 * command name, also when one of them is an alias; the words after them
 * are still positional.
 */
TEST_ONCE(opts_cmd_args_two_dashes)
{
    pddl_opts_t opts;
    caSetup(&opts);
    caAddArg(&opts, "--al", NULL);
    caAddArg(&opts, "--num", "3");

    const char *argv[] = { "prog", "--", "run", "--count", NULL };
    int ret = msParse(&opts, argv);
    assert(ret == 0);
    assert(!opts.err);
    assert(g_ms_ev_size == 2);
    assert(g_ms_ev[0].kind == 'F');
    assert(g_ms_ev[1].kind == 'I' && g_ms_ev[1].ival == 5);
    assert(g_ca_num == 3);
    assert(g_ca_count == 0);
    assert(g_ca_file != NULL && strcmp(g_ca_file, "--count") == 0);
    pddlOptsFree(&opts);
}

/*
 * pddlOptsCmdAddArg() fails with an error for an unknown option, a name
 * not in the form --long or -s, an option of another command, a value
 * given for an option without a value, a missing value, and an option
 * disabled in the command. Nothing is added on failure.
 */
TEST_ONCE(opts_cmd_args_err)
{
    pddl_opts_t opts;
    caSetup(&opts);

    struct {
        const char *name;
        const char *val;
        const char *msg;
    } cases[] = {
        { "--unknown", NULL, "Unknown option --unknown" },
        { "num", "1", "Unknown option num" },
        { "-num", "1", "Unknown option -num" },
        { "--reason", "x", "Unknown option --reason" },
        { "--verbose", "1", "does not take a value" },
        { "--clr", "x", "does not take a value" },
        { "--c", "-", "does not take a value" },
        { "--al", "x", "does not take a value" },
        { "--num", NULL, "requires a value" },
        { "--a", NULL, "requires a value" },
        { "--dis", NULL, "not allowed in the command run" },
    };
    int cases_size = sizeof(cases) / sizeof(cases[0]);
    for (int i = 0; i < cases_size; ++i){
        pddl_err_t err;
        pddlErrInit(&err);
        int ret = pddlOptsCmdAddArg(&opts, cases[i].name, cases[i].val, &err);
        assert(ret == -1);
        assert(pddlErrIsSet(&err));
        assert(strstr(pddlErrMsg(&err), cases[i].msg) != NULL);
    }

    const char *argv[] = { "prog", "run", "F", NULL };
    int ret = msParse(&opts, argv);
    assert(ret == 0);
    assert(g_ms_ev_size == 0);
    assert(g_ca_num == 0);
    pddlOptsFree(&opts);
}

/*
 * An implicit argument with an invalid value is accepted by
 * pddlOptsCmdAddArg() and gives an ordinary parse error.
 */
TEST_ONCE(opts_cmd_args_bad_val)
{
    pddl_opts_t opts;
    caSetup(&opts);
    caAddArg(&opts, "--num", "abc");
    caAddArg(&opts, "--a", "bad=1");

    const char *argv[] = { "prog", "run", "F", NULL };
    int ret = msParse(&opts, argv);
    assert(ret != 0);
    assert(opts.err);
    assert(opts.err_msg != NULL);
    assert(strstr(opts.err_msg, "'abc'") != NULL);
    pddlOptsFree(&opts);
}

/* -----------------------------------------------------------------------
 * The "[Currently set: ...]" line
 * ----------------------------------------------------------------------- */

/* Template of the multi-spec option --p with all parameter types */
struct pc_all {
    int i;
    uint32_t u;
    size_t z;
    float f;
    double d;
    pddl_bool_t b;
    int e;
    char *s;
    char *s2;
    pddl_cost_t c;
    pddl_num_t n;
};

/* One recorded callback call */
struct pc_event {
    /* 'P' (--p), 'F' (--f), 'B' (--b), 'I' (--i), 'E' (--e), 'G' (--gm) */
    char kind;
    struct pc_all p;
    int ival;
    pddl_bool_t bval;
};

#define PC_MAX_EVENTS 16
static struct pc_event g_pc_ev[PC_MAX_EVENTS];
static int g_pc_ev_size;
static char *g_pc_file;
static int g_pc_o;
static int g_pc_plain;

static struct pc_event *pcEventAdd(char kind)
{
    assert(g_pc_ev_size < PC_MAX_EVENTS);
    struct pc_event *e = g_pc_ev + g_pc_ev_size++;
    memset(e, 0, sizeof(*e));
    e->kind = kind;
    return e;
}

static void pcPCb(pddl_opts_t *o, const void *val, void *data)
{
    (void)o;
    (void)data;
    memcpy(&pcEventAdd('P')->p, val, sizeof(struct pc_all));
}

static void pcFCb(pddl_opts_t *o, void *data)
{
    (void)o;
    (void)data;
    pcEventAdd('F');
}

static void pcBCb(pddl_opts_t *o, pddl_bool_t val, void *data)
{
    (void)o;
    (void)data;
    pcEventAdd('B')->bval = val;
}

static void pcICb(pddl_opts_t *o, int val, void *data)
{
    (void)o;
    pcEventAdd(*(const char *)data)->ival = val;
}

/*
 * Registers:
 *   global (unnamed default group): --verbose (bool)
 *   global group "Global Multi": --gm (multi int)
 *   group "Current": --p PARAMS (all parameter types), --f (multi flag),
 *     --b (multi bool), --i (multi int), --e {x|y} (multi enum), --o (int)
 *   group "Plain": --plain (int)
 *   command stop: groups Current and Plain
 *   command run: groups Current and Plain, required argument file
 */
static void pcSetup(pddl_opts_t *opts)
{
    static pddl_bool_t verbose;
    static const char kind_i = 'I';
    static const char kind_e = 'E';
    static const char kind_g = 'G';

    pddlOptsInit(opts);
    g_pc_ev_size = 0;
    g_pc_file = NULL;
    g_pc_o = 0;
    g_pc_plain = 0;

    pddlOptsBool(opts, "verbose", 0x0, &verbose, "Verbose.");
    int grp_gm = pddlOptsGroup(opts, "Global Multi", NULL);
    pddlOptsMultiInt(opts, "gm", 0x0, pcICb, (void *)&kind_g, "Multi int.");
    pddlOptsGroupEnd(opts);
    pddlOptsAddGroup(opts, grp_gm);

    int grp_cur = pddlOptsGroup(opts, "Current", "Group with multi-vals.");
    struct pc_all p;
    memset(&p, 0, sizeof(p));
    p.i = 1;
    p.u = 2;
    p.z = 3;
    p.f = -1.f;
    p.d = 2.5;
    p.b = pddl_true;
    p.e = MS_X;
    p.s = NULL;
    p.s2 = "def";
    p.c.cost = 0;
    p.c.zero_cost = 0;
    pddlNumSetIntDelta(&p.n, 10, -1);
    int ms = pddlOptsMultiSpec(opts, &p);
    int id = pddlOptsInt(opts, "i", 0x0, &p.i, "Int.");
    pddlOptsAddName(opts, id, "ii");
    pddlOptsUInt32(opts, "u", 0x0, &p.u, "UInt32.");
    pddlOptsSizeT(opts, "z", 0x0, &p.z, "Size.");
    pddlOptsFlt(opts, "f", 0x0, &p.f, "Float.");
    pddlOptsDbl(opts, "d", 0x0, &p.d, "Double.");
    pddlOptsBool(opts, "b", 0x0, &p.b, "Bool.");
    pddlOptsEnum(opts, "e", 0x0, &p.e, "Enum.",
                 "x", MS_X, "Value x.",
                 "y", MS_Y, "Value y.",
                 NULL);
    pddlOptsStr(opts, "s", 0x0, &p.s, "Str.");
    pddlOptsStr(opts, "s2", 0x0, &p.s2, "Str 2.");
    pddlOptsCost(opts, "c", 0x0, &p.c, "Cost.");
    pddlOptsNum(opts, "n", 0x0, &p.n, "Num.");
    pddlOptsMultiSpecEnd(opts);
    pddlOptsOptMultiSpec(opts, ms, "p", 0x0, pcPCb, NULL, "All types.");
    id = pddlOptsMultiFlag(opts, "f", 0x0, pcFCb, NULL, "Flag.");
    pddlOptsAddName(opts, id, "ff");
    pddlOptsMultiBool(opts, "b", 0x0, pcBCb, NULL, "Multi bool.");
    pddlOptsMultiInt(opts, "i", 0x0, pcICb, (void *)&kind_i, "Multi int.");
    pddlOptsMultiEnum(opts, "e", 0x0, pcICb, (void *)&kind_e, "Multi enum.",
                      "x", MS_X, "Value x.",
                      "y", MS_Y, "Value y.",
                      NULL);
    pddlOptsInt(opts, "o", 0x0, &g_pc_o, "Ordinary int.");
    pddlOptsGroupEnd(opts);

    int grp_plain = pddlOptsGroup(opts, "Plain", "Group without multi-vals.");
    pddlOptsInt(opts, "plain", 0x0, &g_pc_plain, "Plain int.");
    pddlOptsGroupEnd(opts);

    pddlOptsCmd(opts, CMD_STOP, "stop", "Stop.");
    pddlOptsAddGroup(opts, grp_cur);
    pddlOptsAddGroup(opts, grp_plain);

    pddlOptsCmd(opts, CMD_RUN, "run", "Run.");
    pddlOptsAddGroup(opts, grp_cur);
    pddlOptsAddGroup(opts, grp_plain);
    pddlOptsReqStr(opts, "file", &g_pc_file, "File.");
}

/* Returns the malloc()ed output of pddlOptsPrintCmd() or pddlOptsPrint() */
static char *pcHelp(const pddl_opts_t *opts, int cmd_id)
{
    FILE *fout = tmpfile();
    assert(fout != NULL);
    if (cmd_id > 0){
        pddlOptsPrintCmd(opts, "prog", cmd_id, fout);
    }else{
        pddlOptsPrint(opts, "prog", pddl_true, fout);
    }
    long size = ftell(fout);
    assert(size > 0);
    rewind(fout);
    char *buf = malloc(size + 1);
    assert(buf != NULL);
    size_t read = fread(buf, 1, size, fout);
    assert(read == (size_t)size);
    buf[size] = 0x0;
    fclose(fout);
    return buf;
}

/*
 * Returns the malloc()ed content of the IDX-th "[Currently set: ...]" line
 * of HELP (without the brackets and the prefix) with the line breaks and
 * the indentation of the wrapped line replaced by single spaces, or NULL
 * if there is no such line. If POS is non-NULL, the offset of the line in
 * HELP is stored there.
 */
static char *pcCurrent(const char *help, int idx, long *pos)
{
    const char *prefix = "[Currently set: ";
    const char *s = strstr(help, prefix);
    for (int i = 0; i < idx && s != NULL; ++i)
        s = strstr(s + 1, prefix);
    if (s == NULL)
        return NULL;
    if (pos != NULL)
        *pos = s - help;

    s += strlen(prefix);
    const char *end = strchr(s, ']');
    assert(end != NULL);
    char *out = malloc(end - s + 1);
    assert(out != NULL);
    int len = 0;
    for (const char *c = s; c < end; ++c){
        if (*c == '\n'){
            out[len++] = ' ';
            while (c + 1 < end && c[1] == ' ')
                ++c;
        }else{
            out[len++] = *c;
        }
    }
    out[len] = 0x0;
    return out;
}

static const char *pc_argv[] = {
    "prog", "run",
    "--p", "-",
    "--ff",
    "--gm", "2",
    "--o", "3",
    "--p", "ii=-3,u=7,z=9,f=1234567,d=0.1,b=off,e=y,s=\"a,b\","
           "s2='x\"y',c=5:2,n=2.5",
    "--no-b",
    "--b",
    "--i", "-4",
    "--e", "y",
    "--plain", "1",
    "F",
    NULL
};

static const char *pc_expected =
    "--p i=1,u=2,z=3,f=-1,d=2.5,b=on,e=x,s2=def,c=0:0,n=10-1e"
    " --f"
    " --p i=-3,u=7,z=9,f=1234567,d=0.1,b=off,e=y,s=\"a,b\",s2='x\"y',"
    "c=5:2,n=2.5"
    " --no-b --b --i -4 --e y";

/*
 * The help of the parsed command shows "[Currently set: ...]" for each
 * group with a multi-val option: the occurrences of its multi-val options
 * in parse order and in their typed forms (primary names, all parameters,
 * NULL strings left out, quoted strings), or "(nothing)". Groups without
 * multi-val options have no such line, and in the full help the line is
 * shown only for the parsed command, not for another command sharing the
 * group.
 */
TEST_ONCE(opts_print_current)
{
    pddl_opts_t opts;
    pcSetup(&opts);
    int ret = msParse(&opts, pc_argv);
    assert(ret == 0);
    assert(!opts.err);

    char *help = pcHelp(&opts, CMD_RUN);
    char *gm = pcCurrent(help, 0, NULL);
    assert(gm != NULL && strcmp(gm, "--gm 2") == 0);
    char *cur = pcCurrent(help, 1, NULL);
    assert(cur != NULL && strcmp(cur, pc_expected) == 0);
    assert(pcCurrent(help, 2, NULL) == NULL);
    // The line is right below the group description
    assert(strstr(help, "Group with multi-vals.\n    [Currently set: ")
                != NULL);
    free(gm);
    free(cur);
    free(help);

    help = pcHelp(&opts, -1);
    long pos_gm, pos_cur;
    gm = pcCurrent(help, 0, &pos_gm);
    cur = pcCurrent(help, 1, &pos_cur);
    assert(gm != NULL && strcmp(gm, "--gm 2") == 0);
    assert(cur != NULL && strcmp(cur, pc_expected) == 0);
    assert(pcCurrent(help, 2, NULL) == NULL);
    const char *stop = strstr(help, "COMMAND stop");
    const char *run = strstr(help, "COMMAND run");
    assert(stop != NULL && run != NULL && stop < run);
    assert(help + pos_gm < stop);
    assert(help + pos_cur > run);
    free(gm);
    free(cur);
    free(help);
    pddlOptsFree(&opts);

    // Nothing parsed
    pcSetup(&opts);
    const char *argv[] = { "prog", "run", "F", NULL };
    ret = msParse(&opts, argv);
    assert(ret == 0);
    help = pcHelp(&opts, CMD_RUN);
    gm = pcCurrent(help, 0, NULL);
    cur = pcCurrent(help, 1, NULL);
    assert(gm != NULL && strcmp(gm, "(nothing)") == 0);
    assert(cur != NULL && strcmp(cur, "(nothing)") == 0);
    assert(pcCurrent(help, 2, NULL) == NULL);
    free(gm);
    free(cur);
    free(help);
    pddlOptsFree(&opts);
}

/* Returns true if the two recorded events are equal */
static pddl_bool_t pcEventEq(const struct pc_event *a,
                             const struct pc_event *b)
{
    if (a->kind != b->kind || a->ival != b->ival || a->bval != b->bval)
        return pddl_false;
    if (a->kind != 'P')
        return pddl_true;
    const struct pc_all *x = &a->p;
    const struct pc_all *y = &b->p;
    if ((x->s == NULL) != (y->s == NULL))
        return pddl_false;
    if (x->s != NULL && strcmp(x->s, y->s) != 0)
        return pddl_false;
    return x->i == y->i
            && x->u == y->u
            && x->z == y->z
            && x->f == y->f
            && x->d == y->d
            && x->b == y->b
            && x->e == y->e
            && strcmp(x->s2, y->s2) == 0
            && x->c.cost == y->c.cost
            && x->c.zero_cost == y->c.zero_cost
            && pddlNumEq(&x->n, &y->n);
}

/*
 * The sequence printed in "[Currently set: ...]", parsed again, gives the
 * same callback calls with the same values, including float values that
 * need more than 6 significant digits.
 */
TEST_ONCE(opts_print_current_roundtrip)
{
    pddl_opts_t opts;
    pcSetup(&opts);
    int ret = msParse(&opts, pc_argv);
    assert(ret == 0);
    char *help = pcHelp(&opts, CMD_RUN);
    char *cur = pcCurrent(help, 1, NULL);
    assert(cur != NULL);
    free(help);

    // Events of the multi-val options of the group Current only
    struct pc_event ev[PC_MAX_EVENTS];
    int ev_size = 0;
    for (int i = 0; i < g_pc_ev_size; ++i){
        if (g_pc_ev[i].kind != 'G')
            ev[ev_size++] = g_pc_ev[i];
    }
    // The strings are still owned by opts, so it is freed at the end

    // The printed values contain no spaces, so the words are separated by
    // single spaces
    const char *argv[64];
    int argc = 0;
    argv[argc++] = "prog";
    argv[argc++] = "run";
    for (char *w = strtok(cur, " "); w != NULL; w = strtok(NULL, " ")){
        assert(argc < 62);
        argv[argc++] = w;
    }
    argv[argc++] = "F";
    argv[argc] = NULL;

    pddl_opts_t opts2;
    pcSetup(&opts2);
    ret = msParse(&opts2, argv);
    assert(ret == 0);
    assert(!opts2.err);
    assert(g_pc_ev_size == ev_size);
    for (int i = 0; i < ev_size; ++i)
        assert(pcEventEq(ev + i, g_pc_ev + i));

    pddlOptsFree(&opts2);
    free(cur);
    pddlOptsFree(&opts);
}

/*
 * [value: ...] of float and double options prints the shortest form that
 * is parsed back to the same value (at least the 6 digits of %g).
 */
TEST_ONCE(opts_print_float_roundtrip)
{
    pddl_opts_t opts;
    pddlOptsInit(&opts);
    float f1 = 1234567.f;
    float f2 = 0.1f;
    double d1 = 0.1 + 0.2;
    double d2 = 2.5;
    pddlOptsFlt(&opts, "f1", 0x0, &f1, "Float 1.");
    pddlOptsFlt(&opts, "f2", 0x0, &f2, "Float 2.");
    pddlOptsDbl(&opts, "d1", 0x0, &d1, "Double 1.");
    pddlOptsDbl(&opts, "d2", 0x0, &d2, "Double 2.");

    char *help = pcHelp(&opts, -1);
    assert(strstr(help, "--f1 FLOAT [value: 1234567]\n") != NULL);
    assert(strstr(help, "--f2 FLOAT [value: 0.1]\n") != NULL);
    assert(strstr(help, "--d1 FLOAT [value: 0.30000000000000004]\n")
                != NULL);
    assert(strstr(help, "--d2 FLOAT [value: 2.5]\n") != NULL);
    free(help);
    pddlOptsFree(&opts);
}
