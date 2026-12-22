# jsoncpp Project Notes

This directory is a maintained fork of jsoncpp based on upstream tag `00.11.0` (2020-04-30: the "third branch" whose single source builds as both C++03 and C++11; upstream master dropped C++03 in 2025), with upstream fixes, public APIs, CMake build system, and performance optimizations backported alongside local fixes. It is not the pristine upstream release. Version control here is **git** (`origin` -> `git@github.com:jidzhang/jsoncpp.git`). Per-upstream-commit status of every backport and of every defect fixed here: `UPSTREAM-BACKPORTS.md`.

## One source copy; dist/ and src-flat/ are generated, not tracked

Real source is only `src/lib_json/` + `include/json/` (2-space, clang-format style; `.clang-format` in the root). The other two trees are **build products**, ignored by git, and rebuilt by `gen_copies.bat` (`gen_copies.py`):

- `dist/jsoncpp.cpp` + `dist/json/json.h` + `dist/json/json-forwards.h` -- amalgamated release build, produced by upstream `amalgamate.py` (plain concatenation, so it is 2-space like the source). Its emission order is load-bearing: `version.h`, **`allocator.h`**, `config.h`. The C++11 detection lives in `allocator.h` and `config.h` only consumes `JSONCPP_CXX_STD_11`, so do not reorder these files and do not move the detection block back into `config.h` -- that is what made the old hand-maintained `dist` necessary.
- `src-flat/json/` -- every `include/json/*.h` plus `src/lib_json/{*.cpp,*.h,*.inl}`, with `<json/x.h>` rewritten to `"./x.h"` so the sources compile with no `-I` at all.

**Never hand-edit either tree and never commit it**: change the source copy, then run `gen_copies.bat`. Gates that use them (`run_test_dist.bat`, `run_test_flat.bat`, `run_test_oldgcc.bat`, `run_test_vs2005.bat`, `run_test_extra.bat`) call the generator first, so they compile freshly generated trees. `python -I _copies_check.py` compares both generated trees against the source after stripping comments/whitespace and exits non-zero on any difference -- a DIFF now means the generator is broken or someone edited a generated file by hand.

## Build and test

- `build_all.bat` -- VS2019 devenv.com full rebuild of the CMake build (`build\jsoncpp.sln`, Debug|x64), log in build-log.txt. **Requires `build/` to exist**: it does not configure. If `build/` is missing run first: `D:\Apps\cmake\bin\cmake.exe -S . -B build -G "Visual Studio 16 2019" -A x64`. The CMake build system tracks upstream `master` (`jsoncpp_lib`, `jsoncpp_static`, `jsoncpp_object`, `JsonCpp::JsonCpp`, `JSONCPP_STATIC_WINDOWS_RUNTIME`, `JSONCPP_WITH_INSTALL`) while preserving `00.11.0` version metadata, C++03 support (`BUILD_WITH_CXX_11=OFF` / `CMAKE_CXX_STANDARD=98`; note the option **defaults to ON**, so the in-tree `build/` is a C++11 build unless configured with `-DBUILD_WITH_CXX_11=OFF`), and MSVC `/utf-8`. Post-build unit tests run automatically (JSONCPP_WITH_POST_BUILD_UNITTEST=ON); test failures show up as `error MSB3073 x N` -- **not a compile error**; look for "Testing xxx: FAILED" and "N/171 tests passed" in the log (147 in a C++03 build, 172 under C++17).
- `run_test.bat` / `run_test_dist.bat` / `run_test_flat.bat` -- VS2019 cl /MTd /std:c++14 unit tests on source, amalgamated, and flat trees, output in `_test*/`. `run_test.bat` step [2] also builds and runs the unit tests with `-DJSON_USE_EXCEPTION=0` (Debug CRT, 175 tests).
- `run_test_vs2005.bat` -- VS2005 (MSVC 8.0, C++03), x86 **and** x86_amd64: compiles all three builds, builds and runs the tests (147: the C++11/C++17-gated tests are skipped), and builds/runs them with `JSON_USE_EXCEPTION=0` (151 tests per arch). No `/utf-8` -- VS2005 has none, which is why test expectations are written as explicit UTF-8 byte escapes.
- `run_test_oldgcc.bat` (shell wrapper `run_test_oldgcc.sh`) -- matrix of old gcc: MinGW-4 (4.7.1, x86_64), mingw481 (4.8.1, x86_64), MinGW-12 (12.2.0, **i686**), each with every standard it accepts (c++98/c++11/c++17): compiles all three builds and runs the tests per cell, plus one c++98 `JSON_USE_EXCEPTION=0` test build+run per toolchain. Roots come from `MINGW4_HOME` / `MINGW481_HOME` / `MINGW12_HOME` (D:\dev\... defaults); `OLDGCC_ONLY="MinGW-12"` runs one row. Test executables must be invoked with an explicit path (`.\x.exe` or full path), never a bare `x.exe` (the environment sets `NoDefaultCurrentDirectoryInExePath=1`).
- `JSON_USE_EXCEPTION=0` test contract: `Json::Exception`/`Json::LogicError` are not declared; `stackLimit` returns `false` with `"Exceeded stackLimit in readValue()."` in `errs` for both `Reader` and `CharReader`; `throwRuntimeError`/`throwLogicError` print to stderr then `abort()`; `JSON_ASSERT_MESSAGE` aborts even under `NDEBUG`, while bare `JSON_ASSERT` is plain `assert()`. Guard `JSONTEST_ASSERT_THROWS` with `#if JSON_USE_EXCEPTION`; fatal-path tests live in `NoExceptionsTest` and run in a self-spawned `--noexc-abort-probe` child process (`main.cpp`).
- MSVC CMake: overriding `CMAKE_CXX_FLAGS` discards CMake's default `/EHsc` and causes C4530 warnings; include `/EHsc` explicitly (CI's noexc gate passes `-DCMAKE_CXX_FLAGS=/EHsc /DJSON_USE_EXCEPTION=0`).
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
