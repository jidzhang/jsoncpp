# Contributing to JsonCpp

This repository is a maintained fork of JsonCpp `00.11.0` that keeps a single
source tree compiling as both C++03 and C++11/17/20, with fixes and APIs
backported from upstream `master`. See `README.md` and `UPSTREAM-BACKPORTS.md`
for the feature set, build options, and backport policy.

## Source layout and generated trees

Edit only `src/lib_json/` and `include/json/` (plus tests under
`src/test_lib_json/`). Keep that code compatible with C++03 unless a feature is
guarded by the project feature macros (for example `JSONCPP_CXX_STD_11` or
`JSONCPP_CXX_STD_17`).

`dist/` and `src-flat/` are generated from the source copy and are not tracked
by git. After changing `src/lib_json/` or `include/json/`, regenerate and check
them before running any gate that compiles them:

    gen_copies.bat
    python -I _copies_check.py

On non-Windows hosts use `python gen_copies.py` instead of `gen_copies.bat`.
Never hand-edit files in `dist/` or `src-flat/`.

## Building

### CMake (primary)

See `README.md` for the full CMake option list. A typical local build:

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ctest --test-dir build --output-on-failure

`BUILD_WITH_CXX_11` defaults to `ON`. For a C++03 CMake build pass
`-DBUILD_WITH_CXX_11=OFF -DCMAKE_CXX_STANDARD=98`. On MSVC the CMake files add
`/utf-8`; if you override `CMAKE_CXX_FLAGS` on MSVC, keep `/EHsc` in it.

### Meson

`meson.build` is a secondary build script:

    meson setup build-meson --buildtype=release
    meson compile -C build-meson
    meson test -C build-meson --print-errorlogs

## Running the tests

CTest builds and runs both suites (`jsoncpp_test`, `jsontestrunner_exe`, and the
Python reader/writer drivers). You only need to run them manually when
troubleshooting.

### Unit tests (`jsoncpp_test`)

The CMake executable target is `jsoncpp_test` (typically under
`build/bin/` or `build/bin/<Config>/`). Running it with no arguments runs all
tests; it also accepts `--list-tests` and `--test <Suite/Name>`.

The wrapper script runs every unit test in its own process (useful on Linux
with `--valgrind`):

    python -B test/rununittests.py build/bin/jsoncpp_test

### Reader/writer tests (`jsontestrunner_exe`)

Prefer running these through `ctest -R jsoncpp_readerwriter` so the working
directory and test locks match CI. To run the driver directly:

    python -B test/runjsontests.py path/to/jsontestrunner_exe test/data
    python -B test/runjsontests.py --with-json-checker path/to/jsontestrunner_exe test/data

Notes:
- The second command also runs the JSONChecker files under `test/jsonchecker/`.
  JsonCpp intentionally stays lenient on some inputs (for example leading
  zeros), so not every strict checker case is expected to pass; the script
  carries the known exceptions.
- Running `runjsontests.py` directly writes `.actual` / `.rewrite` files beside
  the inputs in `test/data/`. These are ignored by git; remove them with
  `cd test && python -B cleantests.py`.

### Windows compatibility gates

From Git Bash, prefix batch invocations with
`MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL="*" cmd /c "name.bat"`:

- `run_test.bat` -- VS2019 unit tests on `src/lib_json`, plus unit tests built and run with `JSON_USE_EXCEPTION=0` (Debug CRT).
- `run_test_dist.bat` / `run_test_flat.bat` -- VS2019 unit tests on `dist/jsoncpp.cpp` and `src-flat/`.
- `run_test_vs2005.bat` -- VS2005 (C++03) x86 and x64 unit tests, including `JSON_USE_EXCEPTION=0` runs.
- `run_test_oldgcc.bat` -- MinGW GCC 4.7.1 / 4.8.1 / 12.2.0 matrix (`OLDGCC_ONLY="MinGW-12"` runs one row), plus a C++98 `JSON_USE_EXCEPTION=0` runtime run per toolchain.
- `run_test_extra.bat` -- `JSON_NO_INT64` runtime checks and i686 x87/SSE2 bit-exact float parsing.

GitHub Actions (`.github/workflows/ci.yml`) runs Linux GCC CMake builds across
C++98/11/17/20 (with `JSONCPP_USE_SECURE_MEMORY` and full CTest runs under
`JSON_USE_EXCEPTION=0`), a Windows MSVC shared/static and Debug/Release matrix
(also running CTest under `JSON_USE_EXCEPTION=0`), and generated-tree checks.

## Adding tests

### Unit tests

Add fixtures to `src/test_lib_json/main.cpp` with `JSONTEST_FIXTURE_LOCAL`. Keep
test code C++03-clean unless guarded by a feature macro. Under
`JSON_USE_EXCEPTION=0` the `Json::Exception`/`Json::LogicError` types do not
exist and fatal error paths call `abort()`; guard throw assertions with
`#if JSON_USE_EXCEPTION` and put abort checks in the subprocess probes used by
`NoExceptionsTest`.

### Reader/writer test data

Add a pair of files in `test/data/`:

* `NAME.json`: the input JSON document.
* `NAME.expected`: the flattened representation of the parsed tree, one line
  per value in `path=value` form. Array and object values have empty values
  (`[]` or `{}`). `.` is the root, object members append `.member`, and array
  elements append `[N]` (for example `.[0]=1`, `.count=1234`).

Example: `test/data/test_array_08.json` and `test_array_08.expected`. Files
starting with `fail` must be rejected by the parser (`jsontestrunner_exe`
returns a non-zero exit code); files starting with `legacy_` are additionally
run through the legacy `Json::Reader`.

When a test runs, the runner writes these ignored artifacts next to the input:

* `NAME.actual`: flattened tree produced from `NAME.json`.
* `NAME.rewrite`: re-serialized JSON from `NAME.json` (using `StyledWriter` or the selected writer class).
* `NAME.actual-rewrite`: flattened tree parsed back from `NAME.rewrite`.
* `NAME.process-output`: `jsontestrunner_exe` standard output, useful for inspecting parse errors.

## Building the documentation

The API reference is generated with Doxygen from `doc/web_doxyfile.in`. The
published upstream reference is at
<https://open-source-parsers.github.io/jsoncpp-docs/doxygen/>.

## Versioning rules

Consumers of this library rely on strict ABI/version rules:

* New public symbols require a minor version bump.
* Removing or changing public symbols, including changing class sizes, requires a major version bump.

This fork intentionally preserves the `00.11.0` package version metadata while
backporting upstream fixes; coordinate version-number changes with the
maintainer.

## Preparing code for submission

Match `.clang-format` (LLVM style, 2-space indentation, attached braces) and the surrounding file's conventions:

* Functions and variables use lower camel case (`parseValue`, `collectComments`).
* Classes use PascalCase (`OurReader`); member variables have a trailing underscore.
* Use `JSONCPP_NULL` (not bare `nullptr`) in C++03-compiled code unless guarded by `JSONCPP_CXX_STD_11`.
* Prefer `const` correctness and `const&` for input parameters; non-const references are used by the existing code where mutation is the API.
* Keep public behavior compatible with C++03 consumers as well as C++11 and later.

Run the gates relevant to your change (at minimum a normal unit-test build and
`python -I _copies_check.py` after regenerating the derived trees) before
opening a pull request. Commits should describe the change cleanly without
listing every touched file.
