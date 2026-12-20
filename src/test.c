#define _DEFAULT_SOURCE
#include <sys/resource.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#include <sys/wait.h>
#include <unistd.h>
#include <strings.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <semaphore.h>
#include <dirent.h>
#include <getopt.h>
#include <pthread.h>
#include <assert.h>
#include "pddl/pddl.h"
#include "tasks_tests.h"

#define DEFAULT_PARALLEL 6
#define DEFAULT_TIMEOUT 180
#define PROGRESS_COLUMNS 180
#define PROGRESS_STR_MAX_SIZE 50
#define PANIC_EXIT_STATUS 213

const char *TEST_TASK = NULL;
int __test_skip_children = 0;

struct test_stat {
    int run;
    int succeeded;
    int failed;
    int skipped;
    float time;
};
typedef struct test_stat test_stat_t;

struct worker {
    int id;
    pid_t pid;
    int task_id;
    pddl_timer_t timer;
};
typedef struct worker worker_t;

struct shared {
    int jobs_done;
    int jobs_tear_down_done;
    int jobs_skipped;
    int tasks_done;
    sem_t lock;
};
typedef struct shared shared_t;

struct progress_info {
    char task[PROGRESS_STR_MAX_SIZE + 1];
    char test[PROGRESS_STR_MAX_SIZE + 1];
    pddl_timer_t timer;
    int in_progress;
};
typedef struct progress_info progress_info_t;

static void (*global_tear_down)(void) = NULL;

static int num_tasks;
static int num_tests;
static int num_enabled_tasks;
static int num_enabled_jobs;
static shared_t *shared = NULL;
static progress_info_t *progress_info = NULL;
static test_stat_t *test_stat = NULL;
static worker_t *worker;

static int verbose = 0;
static int no_progress = 0;
static int parallel = DEFAULT_PARALLEL;
static int timeout_s = DEFAULT_TIMEOUT;
static int supress_fail = 0;
static int print_plan = 0;
static int print_tasks = 0;
static int print_tests = 0;
static int clean_reg_all = 0;
static int clean_reg_exit = 0;
static int only_failed = 0;

static FILE *log_fout = NULL;

/** Wall-clock time of the whole program */
static pddl_timer_t overall_timer;
/** Wall-clock time of running the tests only */
static pddl_timer_t tests_timer;
/** Accumulated wall-clock time of all task workers */
static double tasks_total_time = 0.;

static void setMemLimit(void)
{
    struct rlimit mem_limit;
    mem_limit.rlim_cur = mem_limit.rlim_max = 4096ul * 1024ul * 1024ul;
    setrlimit(RLIMIT_AS, &mem_limit);
}

static void openLogFile(const char *logfile)
{
    if (log_fout != NULL)
        fclose(log_fout);

    if (logfile == NULL)
        logfile = "check.log";

    log_fout = fopen(logfile, "w");
    if (log_fout == NULL){
        perror("Opening log file failed");
        exit(-1);
    }
}

#define __VPRINT(OUT) \
    do { \
        va_list args; \
        va_start(args, fmt); \
        vfprintf(OUT, fmt, args); \
        fflush(OUT); \
        va_end(args); \
    } while(0)

static void printLog(const char *fmt, ...)
{
    sem_wait(&shared->lock);
    __VPRINT(stdout);
    if (log_fout != NULL){
        __VPRINT(log_fout);
    }
    sem_post(&shared->lock);
}

static void printLogFailed(const char *task_name,
                           const char *test_name,
                           const char *fmt, ...)
{
    sem_wait(&shared->lock);
    fprintf(stdout, "%s / %s \x1b[31mFAILED\x1b[0m: ", task_name, test_name);
    fflush(stdout);
    __VPRINT(stdout);
    if (log_fout != NULL){
        fprintf(log_fout, "%s / %s FAILED: ", task_name, test_name);
        fflush(log_fout);
        __VPRINT(log_fout);
    }
    sem_post(&shared->lock);
}

static void usage(const char *progname)
{
    fprintf(stderr, "Usage: %s [-a] [-v]"
                    " [-S task_substr] [-T task_name]"
                    " [-s test_substr] [-t test_name]"
                    " [-D] [-p num-parallel] [-m timeout-sec]"
                    " [-f] [-F]\n",
                    progname);
    fprintf(stderr, "  -a       Enable all tests\n");
    fprintf(stderr, "  -B       Enable base tasks\n");
    fprintf(stderr, "  -Q       Enable quick tasks\n");
    fprintf(stderr, "  -A       Enable all tasks\n");
    fprintf(stderr, "  -v       Increase logging (e.g., -vvv)\n");
    fprintf(stderr, "  -x       Turn off progress\n");
    fprintf(stderr, "  -S  str  Enable tasks containing str\n");
    fprintf(stderr, "  -T  str  Enable tasks exactly equal to str\n");
    fprintf(stderr, "  -s  str  Enable tests containing str\n");
    fprintf(stderr, "  -t  str  Enable tests exactly equal to str\n");
    fprintf(stderr, "  -D       Print tree of tasks and tests\n");
    fprintf(stderr, "  -L       Print tasks\n");
    fprintf(stderr, "  -K       Print tests\n");
    fprintf(stderr, "  -p  int  Run specified number of tasks in parallel"
            " (default: %d)\n", DEFAULT_PARALLEL);
    fprintf(stderr, "  -m  int  Timeout in seconds (default: %d)\n",
            DEFAULT_TIMEOUT);
    fprintf(stderr, "  -f       Suppress printing failures\n");
    fprintf(stderr, "  -l  str  Log filename (default: check.log)\n");
    fprintf(stderr, "  -c       Clean *.tmp of ALL tasks in reg/ before running"
            " (default cleans only enabled tasks)\n");
    fprintf(stderr, "  -F       Run only tests that failed in the last run"
            " (*.fail.tmp in reg/),\n"
            "           their descendants, and the ancestors they need;"
            " applied on top\n"
            "           of the other filters\n");
    fprintf(stderr, "  --failed Same as -F\n");
    fprintf(stderr, "  --clean-reg-and-exit"
            "  Clean *.tmp of ALL tasks in reg/ and exit\n");
    exit(-1);
}

static void parseOptions(int argc, char *argv[])
{
    static struct option long_options[] = {
        {"clean-reg-and-exit", no_argument, 0, 'C'},
        {"failed", no_argument, 0, 'F'},
        {0, 0, 0, 0}
    };
    int opt;
    while ((opt = getopt_long(argc, argv, "haBQAvxS:T:s:t:p:DLKm:fl:cCF",
                              long_options, NULL)) != -1) {
        switch (opt){
        case 'a':
            tasksTestsEnableAllTests();
            break;
        case 'B':
            tasksTestsEnableAllTasks(PDDL_TASK_SET_BASE);
            break;
        case 'Q':
            tasksTestsEnableAllTasks(PDDL_TASK_SET_QUICK);
            break;
        case 'A':
            tasksTestsEnableAllTasks(PDDL_TASK_SET_ALL);
            break;
        case 'S':
            tasksTestsEnableTaskMatch(optarg);
            break;
        case 'T':
            tasksTestsEnableTaskEq(optarg);
            break;
        case 's':
            tasksTestsEnableTestMatch(optarg);
            break;
        case 't':
            tasksTestsEnableTestEq(optarg);
            break;
        case 'v':
            verbose++;
            break;
        case 'x':
            no_progress = 1;
            break;
        case 'p':
            parallel = atoi(optarg);
            break;
        case 'D':
            print_plan = 1;
            break;
        case 'L':
            print_tasks = 1;
            break;
        case 'K':
            print_tests = 1;
            break;
        case 'm':
            timeout_s = atoi(optarg);
            break;
        case 'f':
            supress_fail = 1;
            break;
        case 'l':
            openLogFile(optarg);
            break;
        case 'c':
            clean_reg_all = 1;
            break;
        case 'C':
            clean_reg_exit = 1;
            break;
        case 'F':
            only_failed = 1;
            break;
        default:
            usage(argv[0]);
        }
    }
    if (optind != argc)
        usage(argv[0]);

    if (parallel < 1)
        parallel = DEFAULT_PARALLEL;
    if (timeout_s < 1)
        timeout_s = DEFAULT_TIMEOUT;
}

static void updateTestStatRun(int test_id)
{
    sem_wait(&shared->lock);
    test_stat[test_id].run = 1;
    sem_post(&shared->lock);
}

static void updateTestStatTime(int test_id, float time)
{
    sem_wait(&shared->lock);
    test_stat[test_id].time += time;
    sem_post(&shared->lock);
}

static void updateTestStatFailed(int test_id)
{
    sem_wait(&shared->lock);
    test_stat[test_id].failed += 1;
    sem_post(&shared->lock);
}

static void updateTestStatSucceeded(int test_id)
{
    sem_wait(&shared->lock);
    test_stat[test_id].succeeded += 1;
    sem_post(&shared->lock);
}

static void skipChildren(int task_id, const test_def_t *test)
{
    for (int i = 0; i < test->children_size; ++i){
        if (!tasksTestsIsEnabled(task_id, test->children[i]))
            continue;
        const test_def_t *child = tasksTestsGetTest(test->children[i]);
        sem_wait(&shared->lock);
        test_stat[child->id].skipped += 1;
        shared->jobs_skipped += 1;
        sem_post(&shared->lock);
        skipChildren(task_id, child);
    }
}

static void progress(void)
{
    // overall_timer is stopped by the main thread only after this thread
    // is joined, so stopping a local copy is race-free.
    pddl_timer_t elapsed = overall_timer;
    pddlTimerStop(&elapsed);

    sem_wait(&shared->lock);
    int cnt = printf("Done: tasks %d / %d, jobs %d+%d / %d,"
                     " tear-down: %d+%d / %d, time: %.2fs",
                     shared->tasks_done, num_enabled_tasks,
                     shared->jobs_done, shared->jobs_skipped,
                     num_enabled_jobs,
                     shared->jobs_tear_down_done, shared->jobs_skipped,
                     num_enabled_jobs,
                     pddlTimerElapsedInSF(&elapsed));
    for (; cnt < PROGRESS_COLUMNS; ++cnt)
        printf(" ");
    printf("\n");
    for (int i = 0; i < parallel; ++i){
        if (progress_info[i].in_progress)
            pddlTimerStop(&progress_info[i].timer);
        cnt = printf("%d: %-50s :: %-50s :: %.2fs", i, progress_info[i].task,
                     progress_info[i].test,
                     pddlTimerElapsedInSF(&progress_info[i].timer));
        for (; cnt < PROGRESS_COLUMNS; ++cnt)
            printf(" ");
        printf("\n");
    }
    printf("\033[%dA", parallel + 1);
    fflush(stdout);
    sem_post(&shared->lock);
}

static void progressEnd(void)
{
    sem_wait(&shared->lock);
    printf("\033[%dB", parallel + 1);
    fflush(stdout);
    sem_post(&shared->lock);
}

static void reportSignal(const char *task_name,
                         const char *test_name,
                         int status)
{
    printLogFailed(task_name, test_name,
                   "terminated by signal %d (%s).\n",
                   WTERMSIG(status), strsignal(WTERMSIG(status)));
}

static void reportAbnormal(const char *task_name, const char *test_name)
{
    printLogFailed(task_name, test_name, "terminated abnormaly!\n");
}

static void reportExitStatus(const char *task_name, const char *test_name,
                             int exit_status)
{
    printLogFailed(task_name, test_name,
                  "terminated with exit status %d.\n",
                  exit_status);
}

static void reportNonEmptyOut(const char *task_name, const char *test_name)
{
    printLogFailed(task_name, test_name, "non-empty *.out file.\n");
}

static void reportDiffOut(const char *task_name,
                          const char *test_name,
                          const char *base_fn,
                          const char *out_fn)
{
    printLogFailed(task_name, test_name, "diff on .out files: %s %s\n",
                   base_fn, out_fn);
}

static int fmtFilename(const char *task_name,
                       const char *test_name,
                       char *filename)
{
    int ret = sprintf(filename, "%s/%s", task_name, test_name);
    /*
    char *c = filename;
    for (; *c != 0x0; ++c){
        if (*c == '/'){
            *c = '-';
        }
    }
    */
    return ret;
}

static void fmtBaseFilename(const char *task,
                            const char *test_name,
                            const char *suff,
                            char *filename)
{
    int siz = sprintf(filename, "reg/");
    siz += fmtFilename(task, test_name, filename + siz);
    sprintf(filename + siz, ".%s", suff);
}

static void makeDirsForFile(const char *filename)
{
    char path[512];
    for (int i = 0; filename[i] != 0x0; ++i){
        if (filename[i] == '/' && i > 0){
            path[i] = 0x0;
            if (mkdir(path, 0755) != 0 && errno != EEXIST){
                perror("Creating output directory failed");
                exit(-1);
            }
        }
        path[i] = filename[i];
    }
}

static void fmtOutputFilename(const char *task,
                              const char *test_name,
                              const char *suff,
                              char *filename)
{
    int siz = sprintf(filename, "reg/");
    siz += fmtFilename(task, test_name, filename + siz);
    sprintf(filename + siz, ".%s.tmp", suff);
    makeDirsForFile(filename);
}

static size_t filesize(const char *fn)
{
    FILE *fp = fopen(fn, "r");
    if (fp == NULL)
        return 0;
    fseek(fp, 0L, SEEK_END);
    size_t sz = ftell(fp);
    fclose(fp);
    return sz;
}

/* Returns 1 if the two files have identical contents, 0 otherwise. */
static int filesEqual(const char *fn1, const char *fn2)
{
    FILE *f1 = fopen(fn1, "rb");
    if (f1 == NULL)
        return 0;
    FILE *f2 = fopen(fn2, "rb");
    if (f2 == NULL){
        fclose(f1);
        return 0;
    }

    int equal = 1;
    char buf1[4096], buf2[4096];
    while (1){
        size_t n1 = fread(buf1, 1, sizeof(buf1), f1);
        size_t n2 = fread(buf2, 1, sizeof(buf2), f2);
        if (n1 != n2 || memcmp(buf1, buf2, n1) != 0){
            equal = 0;
            break;
        }
        if (n1 == 0)
            break;
    }

    fclose(f1);
    fclose(f2);
    return equal;
}

static void redirectStdOutErr(const char *task_name,
                              const char *test_name,
                              int *fd_stdout,
                              int *fd_stderr)
{
    char stdout_fn[256];
    fmtOutputFilename(task_name, test_name, "out", stdout_fn);
    fflush(stdout);
    *fd_stdout = dup(fileno(stdout));
    if (freopen(stdout_fn, "w", stdout) == NULL){
        fprintf(stderr, "F: %s\n", stdout_fn);
        fflush(stderr);
        perror("Redirecting of stdout failed");
        exit(-1);
    }

    char stderr_fn[256];
    fmtOutputFilename(task_name, test_name, "err", stderr_fn);
    fflush(stderr);
    *fd_stderr = dup(fileno(stderr));
    if (freopen(stderr_fn, "w", stderr) == NULL){
        perror("Redirecting of stderr failed");
        exit(-1);
    }
}

static void restoreStdOutErr(int fd_stdout, int fd_stderr)
{
    fflush(stdout);
    dup2(fd_stdout, fileno(stdout));
    close(fd_stdout);
    clearerr(stdout);

    fflush(stderr);
    dup2(fd_stderr, fileno(stderr));
    close(fd_stderr);
    clearerr(stderr);
}

static void writeRet(const char *task_name, const char *test_name, int ret)
{
    char ret_fn[256];
    fmtOutputFilename(task_name, test_name, "ret", ret_fn);
    FILE *retout = fopen(ret_fn, "w");
    if (retout == NULL){
        perror("Opening .ret file failed");
        exit(-1);
    }
    fprintf(retout, "%d", ret);
    fclose(retout);
}

static void writeTime(const char *task_name, const char *test_name, float elapsed)
{
    char time_fn[256];
    fmtOutputFilename(task_name, test_name, "time", time_fn);
    FILE *timeout = fopen(time_fn, "w");
    if (timeout == NULL){
        perror("Opening .time file failed");
        exit(-1);
    }
    fprintf(timeout, "%.6f", elapsed);
    fclose(timeout);
}

static void addFail(const char *task_name, const char *test_name, int status)
{
    char fail_fn[256];
    fmtOutputFilename(task_name, test_name, "fail", fail_fn);
    FILE *failout = fopen(fail_fn, "w");
    if (failout == NULL){
        perror("Opening file for failures failed");
        exit(-1);
    }
    fprintf(failout, "%s %s --> %d", task_name, test_name, WEXITSTATUS(status));
    if (!WIFEXITED(status)){
        if (WIFSIGNALED(status)){
            fprintf(failout, " | signal %d (%s)",
                    WTERMSIG(status), strsignal(WTERMSIG(status)));
        }else{
            fprintf(failout, " | terminated abnormaly");
        }
    }

    char fn[512];
    fmtOutputFilename(task_name, test_name, "out", fn);
    fprintf(failout, " | %s", fn);
    fmtOutputFilename(task_name, test_name, "err", fn);
    fprintf(failout, " | %s", fn);
    fprintf(failout, "\n");
    fflush(failout);
    fclose(failout);

    char base[512];
    fmtOutputFilename(task_name, test_name, "out", fn);
    fmtBaseFilename(task_name, test_name, "out", base);
    if (access(base, F_OK) == 0){
        char cmd[2048];
        sprintf(cmd, "diff -y --suppress-common-lines -W150 %s %s"
                     " | head -15 | awk '{print \"  >OUT>\", $0}' >>%s",
                base, fn, fail_fn);
        system(cmd);
    }else if (filesize(fn) > 0){
        char cmd[2048];
        sprintf(cmd, "cat %s | head -15 | awk '{print \"  >OUT>\", substr($0, 0, 150)}'>>%s",
                fn, fail_fn);
        system(cmd);
    }

    fmtOutputFilename(task_name, test_name, "err", fn);
    char cmd[2048];
    sprintf(cmd, "cat %s | head -15 | awk '{print \"  >ERR>\", substr($0, 0, 150)}'>>%s",
            fn, fail_fn);
    system(cmd);
}

static void tearDown(const test_def_t *t)
{
    if (t->fn_tear_down != NULL)
        t->fn_tear_down();
    if (t->parent >= 0)
        tearDown(tasksTestsGetTest(t->parent));
}

static void *thTimeout(void *_)
{
    sleep(timeout_s);
    kill(getpid(), SIGALRM);
    return NULL;
}

// Runs FN() in a forked subprocess and returns true if it terminated with
// PANIC, i.e., with exit(-1) which amounts to the exit status 255.
// The subprocess inherits the already redirected stdout/stderr, therefore its
// output (including the PANIC message) is captured in the test's .out.tmp and
// .err.tmp files exactly as for any other test.
static int runPanicTest(void (*fn)(void))
{
    // Flush all streams, not just stdout/stderr: the subprocess inherits
    // every open FILE * and its exit() would flush the buffers once more.
    fflush(NULL);
    pid_t pid = fork();
    if (pid < 0){
        perror("Fork error");
        exit(-1);

    }else if (pid == 0){
        // The timeout thread of the parent is not inherited, so arm a plain
        // alarm to make sure that a hanging fn() cannot survive as an orphan
        // still holding a write file descriptor of the .out.tmp file.
        alarm(timeout_s);
        pddlErrSetPanicExitStatus(PANIC_EXIT_STATUS);
        fn();
        exit(0);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0){
        if (errno != EINTR)
            return 0;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == PANIC_EXIT_STATUS;
}

static void runTest(worker_t *worker, int task_id, const test_def_t *test)
{
    fflush(stdout);
    fflush(stderr);
    int pid = fork();
    if (pid < 0){
        perror("Fork error");
        exit(-1);

    }else if (pid == 0){
        TEST_TASK = tasksTestsGetTaskName(task_id);
        __test_skip_children = 0;

        int fd_stdout, fd_stderr;
        redirectStdOutErr(tasksTestsGetTaskName(task_id), test->name,
                          &fd_stdout, &fd_stderr);

        pddl_timer_t timer;
        pddlTimerStart(&timer);
        updateTestStatRun(test->id);

        pthread_t thtimeout;
        pthread_create(&thtimeout, NULL, thTimeout, NULL);

        sem_wait(&shared->lock);
        strncpy(progress_info[worker->id].task, TEST_TASK, PROGRESS_STR_MAX_SIZE);
        strncpy(progress_info[worker->id].test, test->name, PROGRESS_STR_MAX_SIZE);
        pddlTimerStart(&progress_info[worker->id].timer);
        progress_info[worker->id].in_progress = 1;
        sem_post(&shared->lock);
        if (test->is_panic){
            if (!runPanicTest(test->fn)){
                fprintf(stderr, "Test %s did not PANIC as expected.\n",
                        test->name);
                sem_wait(&shared->lock);
                progress_info[worker->id].in_progress = 0;
                sem_post(&shared->lock);
                exit(1);
            }

        }else{
            test->fn();
        }

        pthread_cancel(thtimeout);
        pthread_join(thtimeout, NULL);

        pddlTimerStop(&timer);
        float time_elapsed = pddlTimerElapsedInSF(&timer);
        updateTestStatTime(test->id, time_elapsed);
        writeTime(TEST_TASK, test->name, time_elapsed);

        restoreStdOutErr(fd_stdout, fd_stderr);
        if (verbose > 3){
            sem_wait(&shared->lock);
            fprintf(stderr, "Time of test %s on task %s: %.2fs\n",
                    test->name, TEST_TASK, pddlTimerElapsedInSF(&timer));
            fflush(stderr);
            sem_post(&shared->lock);
        }

        sem_wait(&shared->lock);
        shared->jobs_done += 1;
        pddlTimerStop(&progress_info[worker->id].timer);
        progress_info[worker->id].in_progress = 0;
        sem_post(&shared->lock);

        if (__test_skip_children){
            skipChildren(task_id, test);
        }else{
            for (int i = 0; i < test->children_size; ++i){
                if (!tasksTestsIsEnabled(task_id, test->children[i]))
                    continue;
                runTest(worker, task_id, tasksTestsGetTest(test->children[i]));
            }
        }

        if (verbose > 3){
            sem_wait(&shared->lock);
            fprintf(stderr, "Tear-Down of test %s on task %s running in"
                    " process %d (global tear down: %s)\n",
                    test->name, TEST_TASK, (int)getpid(),
                    (global_tear_down != NULL ? "yes" : "no"));
            fflush(stderr);
            sem_post(&shared->lock);
        }
        tearDown(test);
        if (global_tear_down != NULL)
            global_tear_down();

        sem_wait(&shared->lock);
        shared->jobs_tear_down_done += 1;
        sem_post(&shared->lock);

        if (log_fout != NULL)
            fclose(log_fout);
        exit(0);

    }else{
        if (verbose > 2){
            sem_wait(&shared->lock);
            fprintf(stderr, "Test %s on task %s running in process %d\n",
                    test->name, TEST_TASK, (int)pid);
            fflush(stderr);
            sem_post(&shared->lock);
        }

        int status;
        wait(&status);

        const char *task_name = tasksTestsGetTaskName(task_id);
        int failed = 0;
        if (!WIFEXITED(status)){ /* if child process ends up abnormaly */
            if (WIFSIGNALED(status)){
                reportSignal(task_name, test->name, status);
            }else{
                reportAbnormal(task_name, test->name);
            }
            writeRet(task_name, test->name, 1);
            failed = 1;

        }else{
            int exit_status = WEXITSTATUS(status);
            if (exit_status != 0){
                reportExitStatus(task_name, test->name, exit_status);
                failed = 1;
            }
            writeRet(task_name, test->name, exit_status);
        }

        char fn[512];
        fmtOutputFilename(task_name, test->name, "out", fn);

        char base[512];
        fmtBaseFilename(task_name, test->name, "out", base);
        if (access(base, F_OK) == 0){
            if (!filesEqual(base, fn)){
                reportDiffOut(task_name, test->name, base, fn);
                failed = 1;
            }

        }else if (filesize(fn) > 0){
            reportNonEmptyOut(task_name, test->name);
            failed = 1;
        }

        if (failed){
            addFail(task_name, test->name, status);
            updateTestStatFailed(test->id);
        }else{
            updateTestStatSucceeded(test->id);
        }
    }
}

static int _runWorker(worker_t *worker, int task_id)
{
    worker->task_id = task_id;
    pddlTimerStart(&worker->timer);
    pid_t pid = fork();

    if (pid < 0){
        perror("Fork error");
        exit(-1);

    }else if (pid == 0){
        for (int ti = 0; ti < num_tests; ++ti){
            const test_def_t *test = tasksTestsGetTest(ti);
            assert(test->id == ti);
            if (test->parent < 0 && tasksTestsIsEnabled(task_id, ti)){
                runTest(worker, task_id, test);
            }
        }

        if (log_fout != NULL)
            fclose(log_fout);
        exit(0);

    }else{ // pid > 0
        if (verbose >= 1){
            sem_wait(&shared->lock);
            printf("Task %s | worker: %d, pid: %d\n",
                   tasksTestsGetTaskName(task_id), worker->id, (int)pid);
            fflush(stdout);
            sem_post(&shared->lock);
        }
        worker->pid = pid;
        return 1;
    }
}

static int runWorker(worker_t *worker, int task_id)
{
    for (int i = 0; i < parallel; ++i){
        if (worker[i].pid == -1)
            return _runWorker(worker + i, task_id);
    }
    assert(0);
}

static int _waitForWorker(worker_t *worker, int status)
{
    assert(worker->task_id >= 0);
    assert(worker->pid >= 0);
    pddlTimerStop(&worker->timer);
    tasks_total_time += pddlTimerElapsedInSF(&worker->timer);
    if (verbose >= 1){
        sem_wait(&shared->lock);
        printf("Task %s | worker: %d, pid: %d | DONE\n",
               tasksTestsGetTaskName(worker->task_id), worker->id,
               (int)worker->pid);
        fflush(stdout);
        sem_post(&shared->lock);
    }
    worker->pid = -1;
    worker->task_id = -1;
    return 0;
}

static int waitForWorker(worker_t *worker)
{
    int status;
    pid_t pid = wait(&status);
    for (int i = 0; i < parallel; ++i){
        if (worker[i].pid == pid){
            return _waitForWorker(worker + i, status);
        }
    }
    assert(0);
    return 0;
}

static void printReportFailures(void)
{
    static const char *cmd
        = "find reg/ -name '*.fail.tmp' | sort | xargs -n1 cat";

    FILE *fin = popen(cmd, "r");
    if (fin == NULL){
        perror("Printing failures failed");
        exit(-1);
    }

    char buf[4096];
    while (fgets(buf, sizeof(buf), fin) != NULL){
        fputs(buf, stdout);
        if (log_fout != NULL)
            fputs(buf, log_fout);
    }

    pclose(fin);
}

static void printReportTest(const char *test_name,
                            const test_stat_t *stat,
                            int name_len,
                            int succ_len,
                            int fail_len,
                            int skip_len)
{
    printLog("%s", test_name);
    for (int i = strlen(test_name); i < name_len; ++i)
        printLog(" ");

    printLog(" | ");
    printLog("%*i", succ_len, stat->succeeded);

    printLog(" | ");
    printLog("%*i", fail_len, stat->failed);

    printLog(" | ");
    printLog("%*i", skip_len, stat->skipped);

    printLog(" | ");
    printLog("%7.2fs", stat->time);

    printLog("\n");
}

static void printReport(void)
{
    int name_len = 5;
    int num_succeeded = 0;
    int num_failed = 0;
    int num_skipped = 0;
    float time = 0;
    for (int i = 0; i < num_tests; ++i){
        const test_def_t *test = tasksTestsGetTest(i);
        if (!test_stat[i].run && !test_stat[i].skipped)
            continue;
        if (strlen(test->name) > name_len)
            name_len = strlen(test->name);
        num_succeeded += test_stat[i].succeeded;
        num_failed += test_stat[i].failed;
        num_skipped += test_stat[i].skipped;
        time += test_stat[i].time;
    }

    int succ_len = 4;
    int n = num_succeeded;
    int s = 1;
    while ((n = n / 10))
        ++s;
    if (s > succ_len)
        succ_len = s;

    int fail_len = 4;
    n = num_failed;
    s = 1;
    while ((n = n / 10))
        ++s;
    if (s > fail_len)
        fail_len = s;

    int skip_len = 4;
    n = num_skipped;
    s = 1;
    while ((n = n / 10))
        ++s;
    if (s > skip_len)
        skip_len = s;

    printLog("\n");
    printLog("test");
    for (int i = 0; i < name_len - 4; ++i)
        printLog(" ");
    printLog(" | succ | fail | skip | time\n");
    for (int i = 0; i < name_len + succ_len + fail_len + skip_len; ++i)
        printLog("-");
    printLog("---------------------\n");

    for (int i = 0; i < num_tests; ++i){
        if (!test_stat[i].run && !test_stat[i].skipped)
            continue;
        const test_def_t *test = tasksTestsGetTest(i);
        printReportTest(test->name, test_stat + i, name_len, succ_len,
                        fail_len, skip_len);
    }

    for (int i = 0; i < name_len + succ_len + fail_len + skip_len; ++i)
        printLog("-");
    printLog("---------------------\n");
    printLog("sum");
    for (int i = 3; i < name_len; ++i)
        printLog(" ");

    printLog(" | ");
    printLog("%*i", succ_len, num_succeeded);

    printLog(" | ");
    printLog("%*i", fail_len, num_failed);

    printLog(" | ");
    printLog("%*i", skip_len, num_skipped);
    printLog(" | %7.2fs", time);
    printLog("\n");

    fflush(stdout);
    fflush(stderr);

    if (!supress_fail)
        printReportFailures();
}

static void printStatusLine(void)
{
    int num_succeeded = 0;
    int num_failed = 0;
    int num_skipped = 0;
    for (int i = 0; i < num_tests; ++i){
        if (!test_stat[i].run && !test_stat[i].skipped)
            continue;
        num_succeeded += test_stat[i].succeeded;
        num_failed += test_stat[i].failed;
        num_skipped += test_stat[i].skipped;
    }

    pddlTimerStop(&overall_timer);

    printLog("==> tasks: %d | jobs: %d | succ: %d | fail: %d | skip: %d%s\n",
             num_enabled_tasks, num_enabled_jobs, num_succeeded, num_failed,
             num_skipped, (num_failed == 0 ? " | OK" : ""));
    printLog("==> time: overall %.2fs | overall tests %.2fs"
             " | accumulative %.2fs\n",
             pddlTimerElapsedInSF(&overall_timer),
             pddlTimerElapsedInSF(&tests_timer),
             tasks_total_time);
}

static void cleanRegDirRecursive(const char *dirpath, size_t dirpath_len)
{
    DIR *dir = opendir(dirpath);
    if (dir == NULL)
        return;

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL){
        if (entry->d_name[0] == '.')
            continue;

        char fullpath[4096];
        size_t entry_len = strlen(entry->d_name);
        if (dirpath_len + 1 + entry_len >= sizeof(fullpath)){
            continue;
        }

        memcpy(fullpath, dirpath, dirpath_len);
        fullpath[dirpath_len] = '/';
        memcpy(fullpath + dirpath_len + 1, entry->d_name, entry_len + 1);

        if (entry->d_type == DT_DIR){
            cleanRegDirRecursive(fullpath, dirpath_len + 1 + entry_len);
        }else if (entry->d_type == DT_REG){
            if (entry_len >= 4 &&
                entry->d_name[entry_len - 4] == '.' &&
                entry->d_name[entry_len - 3] == 't' &&
                entry->d_name[entry_len - 2] == 'm' &&
                entry->d_name[entry_len - 1] == 'p'){
                if (!no_progress){
                    printf("Cleaning reg/: %-100s\r", fullpath);
                    fflush(stdout);
                }
                unlink(fullpath);
            }
        }
    }

    closedir(dir);
    if (!no_progress)
        printf("Cleaning reg/: %-100s\r", "DONE");
    fflush(stdout);
}

static void cleanRegDirAll(void)
{
    if (no_progress){
        printf("Cleaning reg/ (all tasks) ... ");
        fflush(stdout);
    }
    cleanRegDirRecursive("reg", 3);
    if (no_progress)
        printf("done\n");
}

static void cleanRegDirEnabled(void)
{
    if (no_progress){
        printf("Cleaning reg/ (enabled tasks) ... ");
        fflush(stdout);
    }
    int n = tasksTestsNumTasks();
    for (int task_id = 0; task_id < n; ++task_id){
        if (!tasksTestsTaskIsEnabled(task_id))
            continue;
        char dirpath[4096];
        snprintf(dirpath, sizeof(dirpath), "reg/%s",
                 tasksTestsGetTaskName(task_id));
        cleanRegDirRecursive(dirpath, strlen(dirpath));
    }
    if (no_progress)
        printf("done\n");
}

static void cleanRegDirEnabledJobs(void)
{
    static const char *suffs[] = { "out.tmp", "err.tmp", "ret.tmp",
                                   "time.tmp", "fail.tmp" };
    static const int suffs_size = sizeof(suffs) / sizeof(suffs[0]);

    if (no_progress){
        printf("Cleaning reg/ (enabled jobs) ... ");
        fflush(stdout);
    }
    int num_tasks = tasksTestsNumTasks();
    int num_tests = tasksTestsNumTests();
    for (int task_id = 0; task_id < num_tasks; ++task_id){
        if (!tasksTestsTaskIsEnabled(task_id))
            continue;
        const char *task_name = tasksTestsGetTaskName(task_id);
        for (int test_id = 0; test_id < num_tests; ++test_id){
            if (!tasksTestsIsEnabled(task_id, test_id))
                continue;
            const char *test_name = tasksTestsGetTest(test_id)->name;
            for (int i = 0; i < suffs_size; ++i){
                char fn[512];
                fmtBaseFilename(task_name, test_name, suffs[i], fn);
                unlink(fn);
            }
        }
    }
    if (no_progress)
        printf("done\n");
}

static int th_progress_end = 0;
static void *thProgress(void *_)
{
    while (1){
        if (th_progress_end){
            progressEnd();
            return NULL;
        }
        sleep(1);
        progress();
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    setMemLimit();
    pddlTimerStart(&overall_timer);
    parseOptions(argc, argv);
    if (log_fout == NULL)
        openLogFile("check.log");

    tasksTestsSetEnableMatrix();
    if (only_failed){
        tasksTestsRestrictToFailed();
        if (tasksTestsNumEnabledTasks() == 0)
            printf("No failed tests found.\n");
    }

    if (print_plan){
        printf("Enabled Tasks: %d / %d\n",
               tasksTestsNumEnabledTasks(),
               tasksTestsNumTasks());
        printf("Enabled Tests: %d / %d\n",
               tasksTestsNumEnabledTests(),
               tasksTestsNumTests());
        printf("Num jobs: %d\n", tasksTestsNumEnabledJobs());
        tasksTestsPrintPlan();
        exit(0);
    }

    if (print_tasks){
        tasksTestsPrintTasks();
        exit(0);
    }

    if (print_tests){
        tasksTestsPrintTests();
        exit(0);
    }

    if (clean_reg_exit){
        cleanRegDirAll();
        exit(0);
    }

    if (clean_reg_all){
        cleanRegDirAll();
    }else if (only_failed){
        cleanRegDirEnabledJobs();
    }else{
        cleanRegDirEnabled();
    }
    global_tear_down = tasksTestsGlobalTearDown();

    num_tasks = tasksTestsNumTasks();
    num_tests = tasksTestsNumTests();
    num_enabled_tasks = tasksTestsNumEnabledTasks();
    num_enabled_jobs = tasksTestsNumEnabledJobs();

    printf("tasks: %d/%d, tests: %d/%d, jobs: %d, parallel: %d, timeout: %ds\n",
           num_enabled_tasks, num_tasks,
           tasksTestsNumEnabledTests(), num_tests,
           num_enabled_jobs,
           parallel, timeout_s);
    fflush(stdout);

    size_t shared_size = 0;
    shared_size += sizeof(shared_t);
    shared_size += sizeof(progress_info_t) * parallel;
    shared_size += sizeof(test_stat_t) * num_tests;
    void *shared_mem = mmap(NULL, shared_size, PROT_WRITE | PROT_READ,
                            MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    assert(shared_mem != NULL);
    bzero(shared_mem, shared_size);
    shared = shared_mem;
    progress_info = (progress_info_t *)(shared + 1);
    test_stat = (test_stat_t *)(progress_info + parallel);

    int ret;
    ret = sem_init(&shared->lock, 1, 1);
    assert(ret == 0);

    worker = alloca(sizeof(worker_t) * parallel);
    for (int w = 0; w < parallel; ++w){
        worker[w].id = w;
        worker[w].pid = -1;
    }

    pthread_t th_progress;
    if (verbose == 0 && !no_progress){
        pthread_create(&th_progress, NULL, thProgress, NULL);
    }

    pddlTimerStart(&tests_timer);
    int num_active_workers = 0;
    for (int task_id = 0; task_id < num_tasks; ++task_id){
        if (!tasksTestsTaskIsEnabled(task_id))
            continue;

        if (num_active_workers == parallel){
            waitForWorker(worker);
            --num_active_workers;
        }
        num_active_workers += runWorker(worker, task_id);

        sem_wait(&shared->lock);
        shared->tasks_done += 1;
        sem_post(&shared->lock);
    }

    while (num_active_workers > 0){
        waitForWorker(worker);
        --num_active_workers;
    }
    pddlTimerStop(&tests_timer);

    if (verbose == 0 && !no_progress){
        th_progress_end = 1;
        pthread_join(th_progress, NULL);
    }

    printReport();
    printStatusLine();

    int exit_code = 0;
    for (int i = 0; i < num_tests; ++i){
        if (test_stat[i].failed){
            exit_code = 1;
            break;
        }
    }

    ret = sem_destroy(&shared->lock);
    assert(ret == 0);
    ret = munmap(shared_mem, shared_size);
    assert(ret == 0);

    if (log_fout != NULL)
        fclose(log_fout);

    return exit_code;
}
