#!/usr/bin/env python3
"""Check that the public headers (pddl/*.h) can be used from C++.

Every header is included on its own in a C++ source file, which is compiled
with every tested C++ standard. Two things are checked:

  1. The header compiles without errors and warnings (-Wall -Werror). Note
     that extern "C" does not turn C++ into C: bodies of inline functions
     and expanded macros must be valid C++.
  2. Every function declared in the header has the C linkage, i.e., the
     declarations are wrapped in extern "C". Without it, the header can be
     included, but the calls cannot be linked with libpddl.a.

Moreover, all headers are included together in a single file to detect
conflicts between them.

Language extensions that compilers accept silently (e.g., designated
initializers before C++20) are reported only with --pedantic.

pddl/config.h must be already generated; `make check-cxx-headers` takes care
of that.
"""

import argparse
import os
import re
import shlex
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

TOPDIR = os.path.realpath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))

ALL_HEADERS = "(all headers together)"

# ANSI color codes
RED = "\033[31m"
GREEN = "\033[32m"
RESET = "\033[0m"


def parse_args():
    p = argparse.ArgumentParser(
        description="Check that the headers in pddl/ can be used from C++")
    p.add_argument(
        "--cxx", default=os.environ.get("CXX", "g++"),
        help="C++ compiler (default: $CXX or g++)")
    p.add_argument(
        "--nm", default=os.environ.get("NM", "nm"),
        help="nm(1) used for listing symbols (default: $NM or nm)")
    p.add_argument(
        "--std", action="append", metavar="STD",
        help="Tested C++ standard, may be repeated"
             " (default: c++11 and c++20)")
    p.add_argument(
        "--pedantic", action="store_true",
        help="Compile with -pedantic, i.e., reject also language extensions")
    p.add_argument(
        "-p", "--parallel", type=int, default=6,
        help="Number of parallel workers (default: 6)")
    p.add_argument(
        "-t", "--test", action="append", dest="tests", metavar="REGEX",
        help="Check only headers whose name matches REGEX (may be repeated)")
    p.add_argument(
        "--topdir", default=TOPDIR,
        help="Directory containing pddl/ (default: %(default)s)")
    return p.parse_args()


def run(cmd, stdin=""):
    env = dict(os.environ, LC_ALL="C")
    return subprocess.run(cmd, input=stdin, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True, env=env)


def strip_bodies(text):
    """Remove everything enclosed in braces (bodies of inline functions,
    structs, enums) except for the extern "C" blocks."""
    text = re.sub(r'extern\s*"C"\s*\{', "", text)
    out = []
    depth = 0
    for token in re.split(r"([{}])", text):
        if token == "{":
            depth += 1
        elif token == "}":
            # Closing braces of extern "C" blocks are unmatched
            depth = max(depth - 1, 0)
            out.append(";")
        elif depth == 0:
            out.append(token)
    return "".join(out)


def find_functions(cxx_cmd, topdir, header):
    """Return names of the functions declared directly in the header, i.e.,
    not in the headers it includes, or None if it cannot be preprocessed.
    Preprocessing gets rid of comments and macros."""
    res = run(cxx_cmd + ["-E", "-"], f"#include <{header}>\n")
    if res.returncode != 0:
        return None

    path = os.path.join(topdir, header)
    active = False
    text = []
    for line in res.stdout.splitlines():
        m = re.match(r'#\s*(?:line\s+)?\d+\s+"([^"]*)"', line)
        if m:
            active = os.path.normpath(m.group(1)) == path
        elif active:
            text.append(line)
    names = re.findall(r"\b(_*pddl\w*)\s*\(", strip_bodies("\n".join(text)))
    # Names of types can be also followed by a parenthesis, e.g., in
    # declarations of function pointers: pddl_bool_t (*fn)(void)
    return sorted({n for n in names if not n.endswith("_t")})


def diagnostics(stderr, topdir):
    """Extract error and warning lines from the output of the compiler."""
    lines = [line.replace(topdir + os.sep, "")
             for line in stderr.splitlines()
             if re.search(r"\b(error|warning): ", line)]
    # Fall back to the whole output, e.g., if the compiler crashed
    return lines or [stderr.strip() or "compiler failed without any output"]


def check_header(cxx_cmd, nm_cmd, topdir, header, funcs, tmpdir):
    """Return (list of problems, number of functions checked for linkage)."""
    include = f"#include <{header}>\n"
    # Refer to every function so that it appears in the symbol table
    src = include
    if funcs:
        src += "typedef void (*fn_t)();\nextern fn_t fns[];\nfn_t fns[] = {\n"
        src += "".join(f"    reinterpret_cast<fn_t>(&{f}),\n" for f in funcs)
        src += "};\n"
    obj = os.path.join(tmpdir, re.sub(r"\W", "_", header) + ".o")
    res = run(cxx_cmd + ["-O0", "-c", "-o", obj, "-"], src)
    if res.returncode != 0:
        # Compile the header alone, so that its problems are not mixed up
        # with problems of the code generated above
        alone = run(cxx_cmd + ["-fsyntax-only", "-"], include)
        if alone.returncode != 0:
            return diagnostics(alone.stderr, topdir), 0
        return [f"{header}: cannot check linkage: {d}"
                for d in diagnostics(res.stderr, topdir)], 0
    if not funcs:
        # Never skip the linkage check silently
        if funcs is None:
            return [f"{header}: cannot find declared functions"], 0
        return [], 0

    res = run(nm_cmd + ["-u", obj])
    if res.returncode != 0:
        return [f"{header}: nm failed: {res.stderr.strip()}"], 0

    # Mangled name of a global function: _Z<length><name><parameters>
    symbols = res.stdout.split()
    bad = [f for f in funcs
           if any(re.match(rf"_*_Z{len(f)}{f}", sym) for sym in symbols)]
    if bad:
        names = ", ".join(bad[:3]) + (", ..." if len(bad) > 3 else "")
        return [f'{header}: error: missing extern "C": {len(bad)} function(s)'
                f" with C++ linkage: {names}"], len(funcs)
    return [], len(funcs)


def check_all_together(cxx_cmd, topdir, headers):
    src = "".join(f"#include <{h}>\n" for h in headers)
    res = run(cxx_cmd + ["-fsyntax-only", "-"], src)
    if res.returncode != 0:
        return diagnostics(res.stderr, topdir), 0
    return [], 0


def main():
    args = parse_args()
    topdir = os.path.realpath(args.topdir)
    if not os.path.isfile(os.path.join(topdir, "pddl", "config.h")):
        print("error: pddl/config.h is missing; run `make pddl/config.h` or"
              " use `make check-cxx-headers`", file=sys.stderr)
        return 2

    headers = sorted(f"pddl/{f}"
                     for f in os.listdir(os.path.join(topdir, "pddl"))
                     if f.endswith(".h"))
    if args.tests:
        headers = [h for h in headers
                   if any(re.search(t, h) for t in args.tests)]
    if not headers:
        print("error: no headers to check", file=sys.stderr)
        return 2

    flags = ["-x", "c++", "-Wall", "-Werror", "-I" + topdir]
    if args.pedantic:
        flags.append("-pedantic")
    nm_cmd = shlex.split(args.nm)

    failed = False
    functions = None
    for std in args.std or ["c++11", "c++20"]:
        cxx_cmd = shlex.split(args.cxx) + [f"-std={std}"] + flags
        try:
            res = run(cxx_cmd + ["-fsyntax-only", "-"], "int x;\n")
        except OSError as exc:
            print(f"error: cannot run the compiler: {exc}", file=sys.stderr)
            return 2
        if res.returncode != 0:
            print(f"error: {args.cxx} does not work with -std={std}:\n"
                  f"{res.stderr}", file=sys.stderr)
            return 2

        with tempfile.TemporaryDirectory() as tmpdir, \
                ThreadPoolExecutor(max(args.parallel, 1)) as pool:
            if functions is None:
                # The declared functions do not depend on the C++ standard
                functions = dict(zip(headers, pool.map(
                    lambda h: find_functions(cxx_cmd, topdir, h), headers)))
            jobs = {h: pool.submit(check_header, cxx_cmd, nm_cmd, topdir, h,
                                   functions[h], tmpdir)
                    for h in headers}
            jobs[ALL_HEADERS] = pool.submit(check_all_together, cxx_cmd,
                                            topdir, headers)
            results = {h: job.result() for h, job in jobs.items()}

        # The same problem is typically reported for every header that
        # (transitively) includes the broken one, so report it only once
        problems = {}
        for header, (header_problems, _) in results.items():
            for problem in header_problems:
                problems.setdefault(problem, set()).add(header)
        for problem, affected in problems.items():
            print(problem)
            if len(affected) > 1:
                print(f"    affects {len(affected)} checks:"
                      f" {', '.join(sorted(affected))}")

        num_failed = sum(1 for p, _ in results.values() if p)
        num_funcs = sum(n for _, n in results.values())
        status = f"{RED}FAIL{RESET}" if num_failed else f"{GREEN}PASS{RESET}"
        print(f"{status} {args.cxx} -std={std}: {len(headers)} headers,"
              f" {num_funcs} functions checked for linkage,"
              f" {num_failed} failed checks", flush=True)
        failed = failed or num_failed > 0
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
