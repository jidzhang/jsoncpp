# jsoncpp-00.11.0 Project Notes

This directory is jsoncpp **00.11.0** (upstream tag `00.11.0`, 2020-04-30: the "third branch" whose single source builds as both C++03 and C++11; master dropped C++03 in 2025), with upstream fixes hand-backported and a few local fixes. It is not the pristine upstream release. Version control here is **git** (no remote). Per-upstream-commit status of every backport: `UPSTREAM-BACKPORTS.md`; defect analysis: `review-report.md`.

## Three library copies; a change to one must be synced to the other two

- `src/lib_json/` -- primary copy, used by the CMake build (2-space, clang-format style)
- `dist/jsoncpp.cpp` + `dist/json/json.h` + `dist/json/json-forwards.h` -- amalgamated version. **Hand-maintained, Tab-indented**: do NOT regenerate it with `amalgamate.py` (that produces a different formatting and a 10k-line diff); patch it in place.
- `src-flat/json/` -- flattened copy (local includes, `//#include "StdAfx.h"` disabled; Tab-indented, brace-on-own-line)

`python -I _copies_check.py` compares all three after stripping comments/whitespace and exits non-zero on any difference; run it after every library change. The `run_test*.bat` gate scripts then verify the copies by compiling and running the tests.

## Build and test

- `build_all.bat` -- VS2019 devenv.com full rebuild of the CMake build (Debug|x64), log in build-log.txt. **Requires `build/` to exist**: it does not configure. If `build/` is missing run first: `D:\Apps\cmake\bin\cmake.exe -S . -B build -G "Visual Studio 16 2019" -A x64`. Post-build unit tests run automatically (JSONCPP_WITH_POST_BUILD_UNITTEST=ON); test failures show up as `error MSB3073 x N` -- **not a compile error**; look for "Testing xxx: FAILED" and "N/136 tests passed" in the log.
- `run_test.bat` / `run_test_dist.bat` / `run_test_flat.bat` -- one library copy each, VS2019 cl /MTd /std:c++14, output in `_test*/`. `run_test.bat` (and `run_test_vs2005.bat`) additionally compile the library with `-DJSON_USE_EXCEPTION=0`: that configuration has no runtime test, so the compile is the gate for the `#else` branches (stack-limit error return, `throwRuntimeError`). `run_test.bat` (and `run_test_vs2005.bat`) additionally compile the library with `-DJSON_USE_EXCEPTION=0`: that configuration has no runtime test, so the compile is the gate for the `#else` branches (stack-limit error return, `throwRuntimeError`).
- `run_test_vs2005.bat` -- VS2005 (MSVC 8.0, C++03), x86 **and** x86_amd64: compiles all three copies, builds and runs the tests (116: the C++11-gated tests are skipped). No `/utf-8` -- VS2005 has none, which is why test expectations are written as explicit UTF-8 byte escapes.
- `run_test_oldgcc.bat` (shell wrapper `run_test_oldgcc.sh`) -- matrix of old gcc: MinGW-4 (4.7.1, x86_64), mingw481 (4.8.1, x86_64), MinGW-12 (12.2.0, **i686**), each with every standard it accepts (c++98/c++11/c++17): compiles the three copies and runs the tests per cell. Roots come from `MINGW4_HOME` / `MINGW481_HOME` / `MINGW12_HOME` (D:\dev\... defaults); `OLDGCC_ONLY="MinGW-12"` runs one row.
- When invoking these bats from git-bash: `MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL="*" cmd /c "name.bat"`. (`cmd //c` is wrong once path conversion is off: it opens an interactive cmd.)

## Two platform behaviors verified by testing (know these before writing tests)

1. **MSVC must get /utf-8.** main.cpp is UTF-8 without BOM; without /utf-8, \u escapes become GBK bytes, while jsoncpp treats strings as UTF-8, so the WideString-family tests fail (with C4819). The MSVC branch of CMakeLists.txt already adds /utf-8 and all three bats carry it too; do not leave it out of new build configs.
2. **Numeric overflow behavior varies with CRT linkage**: `istringstream >> double` parsing "1e999" always sets failbit, but /MT(d) stores 0.0 while /MD(d) stores +inf (and /MD's actual value depends on the target machine's VC++ Redistributable version). So the overflow tests (numericOverflowHandling / legacyNumericOverflowHandling) are written in the tolerant form "if it succeeds it must be +inf, if it fails it must report is not a number" -- do **not** split them with #if _MSC_VER again.

## Environment facts

- VS2019 is on **C**: `C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise` (only VS2010 is on D: -- do not mix them up)
- cmake at `D:\Apps\cmake\bin\cmake.exe` (3.28)
- Python 3.13: `C:\Program Files\Python313\python3.exe` (used by CMake's readerwriter tests)
- devenv /Out logs are GBK; decode with Python before grepping; grepping the raw bytes directly misses matches

## Do not

- `build/` is the CMake build directory; never hand-edit generated files inside it; always build via build_all.bat. To change generators/options, delete the whole build/ directory and reconfigure; never edit CMakeCache in place.
- When editing sources containing Chinese comments, use the fileencoding MCP tool (tolerant of line endings); do not use bare Edit/Write.
