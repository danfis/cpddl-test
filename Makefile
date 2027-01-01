
# bash with pipefail, so that piping into tee (check-valgrind, check-segfault)
# does not hide failures
SHELL := /bin/bash
.SHELLFLAGS := -o pipefail -c

ifneq '$(DEBUG)' 'no'
  DEBUG := yes
endif

TOPDIR ?= ..

-include $(TOPDIR)/Makefile.config
include $(TOPDIR)/Makefile.include

PYTHON ?= python3

VALGRIND ?= valgrind
VALGRIND_MEMLEAK_OPTS  = --quiet
VALGRIND_MEMLEAK_OPTS += --leak-check=full --show-reachable=yes --show-leak-kinds=all
VALGRIND_MEMLEAK_OPTS += --trace-children=yes --error-limit=no
VALGRIND_MEMLEAK_OPTS += --trace-children-skip-by-arg=find*,diff*,cat*,head*,*validate*
VALGRIND_MEMLEAK_OPTS += --trace-children-skip=*minizinc*,/usr/bin/ls
VALGRIND_MEMLEAK_OPTS += --suppressions=test.supp
VALGRIND_MEMLEAK_OPTS += --num-callers=50
#VALGRIND_MEMLEAK_OPTS += --gen-suppressions=yes

VALGRIND_SEGFAULT_OPTS  = --quiet
VALGRIND_SEGFAULT_OPTS += --trace-children=yes --error-limit=no
VALGRIND_SEGFAULT_OPTS += --suppressions=test.supp

T ?= -a -B -p6
T_QUICK ?= -Q -a -p6
T_ALL ?= -A -a -p6
T_FULL ?= -A -a -p6 -m 300

TOOL ?=
CXX_HEADERS ?=

CFLAGS += -I./

TARGETS = test

TESTS  = context
TESTS += rand_task
TESTS += pddl
TESTS += lifted_mgroup
TESTS += strips
TESTS += mgroup
TESTS += mutex
TESTS += h1
TESTS += hm
TESTS += disamb
TESTS += disamb_task
TESTS += sym
TESTS += irrelevance
TESTS += invertible
TESTS += prune_strips
TESTS += red_black_fdr
TESTS += fdr
TESTS += fdr_op
TESTS += fdr_app_op
TESTS += hff
TESTS += hm_heur
TESTS += pot
TESTS += heur_op_pot
TESTS += hpot_fixed
TESTS += lmc
TESTS += heur_disamb
TESTS += flow
TESTS += clique
TESTS += symbolic_search
TESTS += symbolic_plan
TESTS += datalog
TESTS += homomorphism
TESTS += endomorphism
TESTS += lifted_heur
TESTS += subprocess
TESTS += lifted_search
TESTS += strips_maker
TESTS += strips_state_pool
TESTS += fdr_state_packer
TESTS += fdr_state_pool
TESTS += search_space
TESTS += search
TESTS += search_trans
TESTS += search_backend
TESTS += plan
TESTS += gaifman
TESTS += set
TESTS += sort
TESTS += ivec
TESTS += svec
TESTS += segvec
TESTS += slab
TESTS += idx_set
TESTS += splaytree
TESTS += open_list
TESTS += open_list_trans
TESTS += ipq
TESTS += opts
TESTS += unify
TESTS += num
TESTS += fm
TESTS += fm_num_exp
TESTS += fm_num_eval
TESTS += fm_num_exp_fold
TESTS += pddl_props
TESTS += pddl_init_state
TESTS += hfunc
TESTS += build_info
#TESTS += asnets

OBJS := $(foreach test,$(TESTS),.objs/$(test).o)
TESTS_C := $(foreach test,$(TESTS),src/$(test).c)

C_IN = src/tests_tasks.in.c

all: $(TARGETS)

test: src/test.c src/tasks_tests.c $(C_IN) $(TOPDIR)/libpddl.a $(OBJS) val/validate
	$(CC) $(CFLAGS) -o $@ $< src/tasks_tests.c $(OBJS) $(LDFLAGS)
src/tests_tasks.in.c: scripts/gen-tests-tasks.py config.toml $(TESTS_C) $(TOPDIR)/pddl/config.h
	$(PYTHON) scripts/gen-tests-tasks.py config.toml $(TESTS_C) >$@

.objs/%.o: src/%.c src/%.h $(TOPDIR)/libpddl.a
	$(CC) $(CFLAGS) -c -o $@ $<
.objs/%.o: src/%.c $(TOPDIR)/libpddl.a
	$(CC) $(CFLAGS) -c -o $@ $<

val/validate: val/Makefile val/src/*.cpp
	$(MAKE) -C val

check: all
	./test -c $(T)
check-quick: all
	./test -c $(T_QUICK)
check-all: all
	./test -c $(T_ALL)
check-tool: ./scripts/test-tool.py config-tool.toml $(TOPDIR)/bin/pddl-tool
	$(PYTHON) ./scripts/test-tool.py $(TOOL)
check-cxx-headers: ./scripts/test-cxx-headers.py $(TOPDIR)/pddl/config.h
	$(PYTHON) ./scripts/test-cxx-headers.py --cxx "$(CXX)" $(CXX_HEADERS)

check-valgrind: all
	$(VALGRIND) $(VALGRIND_MEMLEAK_OPTS) ./test -c $(T) -vvv -p 1 2>&1 | tee check.log
check-segfault: all
	$(VALGRIND) $(VALGRIND_SEGFAULT_OPTS) ./test -c $(T) -vvv -p 1 2>&1 | tee check.log
check-gdb: all
	gdb --ex 'set follow-fork-mode child' --ex run --args ./test -c $(T)

# Run all test suites, but fail if any of them fails
full-tests: all ./scripts/test-tool.py config-tool.toml $(TOPDIR)/bin/pddl-tool \
            ./scripts/test-cxx-headers.py $(TOPDIR)/pddl/config.h
	./test -c $(T_FULL); r=$$?; \
	$(PYTHON) ./scripts/test-tool.py -q $(TOOL); s=$$?; \
	$(PYTHON) ./scripts/test-cxx-headers.py --cxx "$(CXX)" $(CXX_HEADERS); h=$$?; \
	test $$r -eq 0 -a $$s -eq 0 -a $$h -eq 0

clean:
	rm -f check.log
	rm -f *.o
	rm -f .objs/*.o
	rm -f src/*.in.c
	if [ -x ./test ]; then ./test --clean-reg-and-exit; else find reg/ -name '*.tmp' -exec rm '{}' ';'; fi
	rm -f $(TARGETS)

mrproper: clean
	$(MAKE) -C val clean

clean-reg:
	if [ -x ./test ]; then ./test --clean-reg-and-exit; else find reg/ -name '*.tmp' -exec rm '{}' ';'; fi

.PHONY: all clean mrproper clean-reg check check-quick check-all \
        check-valgrind check-gdb check-segfault \
        check-tool check-cxx-headers full-tests
