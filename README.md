# JsonCpp

[JSON][json-org] is a lightweight data-interchange format. It can represent
numbers, strings, ordered sequences of values, and collections of name/value
pairs.

[json-org]: https://www.json.org/

JsonCpp is a C++ library for parsing, manipulating, and serializing JSON values,
including optional preservation of comments during round-tripping.

## About this fork

This repository (`git@github.com:jidzhang/jsoncpp.git`) is a maintained fork of
[open-source-parsers/jsoncpp](https://github.com/open-source-parsers/jsoncpp),
branched from upstream tag `00.11.0` (the last single-source C++03 + C++11
baseline; upstream `master` dropped C++03 in 2025).

Key differences from upstream:

- **Single source from C++03 to C++20**: verified continuously on VS2005
  (x86/x64, C++03), VS2019/VS2022 (C++14/17/20, `/MT` & `/MD`, `/GR-`,
  `JSON_USE_EXCEPTION=0`), and GCC 4.7.1 / 4.8.1 / 12.2.0 (C++98/11/17,
  x64/i686).
- **Upstream `master` API & CMake parity**: backports upstream security/correctness
  fixes and modern public APIs (`Value::find*`, `front()`/`back()`, `members()`,
  header-only C++17 `std::string_view` overloads, `Json::version()`,
  `CharReaderBuilder::ecma404Mode()`, `CharReader::getStructuredErrors()`,
  `valueToQuotedString(ptr, len)`, `JSONCPP_USE_SECURE_MEMORY`), plus upstream
  `master`'s CMake targets and package config.
- **Additional RFC 8259 fixes**: rejects non-standard numbers (`-`, `+5`, `-.5`,
  `1.`, `1e+`) and malformed UTF-16 surrogate pairs, fixes `asInt64`/`asUInt64`
  boundary checks and `Path::make` type-mismatch safety. See
  [UPSTREAM-BACKPORTS.md](UPSTREAM-BACKPORTS.md).
- **Optimized parse & write hot paths**: 1.96x-2.40x higher
  [nativejson-benchmark](https://github.com/miloyip/nativejson-benchmark)
  GeoMean throughput than latest upstream `master` (2.01x-2.69x over release
  `1.9.8`; up to 3.4x / 4.2x on individual datasets) with up to 61% fewer parse
  allocations and identical conformance (see [Benchmarks](#benchmarks)).

## Using JsonCpp in your project

### CMake (`FetchContent` or `add_subdirectory`)

This fork provides the same CMake targets as upstream `master`: `jsoncpp_lib`
(shared), `jsoncpp_static` (static), `jsoncpp_object` (object), and the
namespaced target `JsonCpp::JsonCpp` (available both in-tree and via
`find_package`).

```cmake
include(FetchContent)
FetchContent_Declare(
  jsoncpp
  GIT_REPOSITORY https://github.com/jidzhang/jsoncpp.git
  GIT_TAG        main
)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(JSONCPP_WITH_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(jsoncpp)

target_link_libraries(my_app PRIVATE JsonCpp::JsonCpp)
# or explicitly: jsoncpp_static / jsoncpp_lib
```

Or with a git submodule:

```cmake
add_subdirectory(third_party/jsoncpp EXCLUDE_FROM_ALL)
target_link_libraries(my_app PRIVATE JsonCpp::JsonCpp)
```

### CMake (build, install, and `find_package`)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --install build --prefix /path/to/install
```

Downstream consumer:

```cmake
find_package(jsoncpp CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE JsonCpp::JsonCpp)
```

Common CMake options:

| Option | Default | Description |
|---|---:|---|
| `BUILD_SHARED_LIBS` | `ON` | Build `jsoncpp_lib` shared library (`PRIVATE JSON_DLL_BUILD`, `INTERFACE JSON_DLL` on Windows; consumers linking `jsoncpp_lib` do not need to define `JSON_DLL` manually) |
| `BUILD_STATIC_LIBS` | `ON` | Build `jsoncpp_static` static library (`jsoncpp_static.lib` on MSVC when shared is also `ON`, otherwise `jsoncpp.lib`) |
| `BUILD_OBJECT_LIBS` | `ON` | Build `jsoncpp_object` object library |
| `BUILD_WITH_CXX_11` | `ON` | Request C++11 when supported; set `OFF` (or `CMAKE_CXX_STANDARD=98`) for C++03/C++98 builds |
| `JSONCPP_STATIC_WINDOWS_RUNTIME` | `OFF` | Use static MSVC runtime (`/MT`/`/MTd`) |
| `JSONCPP_USE_SECURE_MEMORY` | `OFF` | Zero allocated strings before freeing (`PUBLIC` CMake compile definition; changes `Json::String`'s allocator/ABI, so non-CMake consumers must compile with the same definition) |
| `JSONCPP_WITH_TESTS` | `ON` | Build unit and reader/writer tests |
| `JSONCPP_WITH_POST_BUILD_UNITTEST` | `ON` | Run `jsoncpp_test` as a post-build step |
| `JSONCPP_WITH_FUZZER` | `OFF` | Build `jsoncpp_fuzzer` (libFuzzer harness; requires upstream Clang — not AppleClang — and `JSONCPP_WITH_TESTS=ON`; also pass `-DCMAKE_CXX_FLAGS=-fsanitize=fuzzer-no-link,address,undefined` so the library itself is instrumented) |
| `JSONCPP_WITH_EXAMPLE` | `OFF` | Build the 4 examples under `example/` |
| `JSONCPP_WITH_INSTALL` | `ON` | Include headers, libraries, CMake package, and `.pc` file in install target |

### Handling untrusted input

- `CharReader::parse()` returns `false` for syntax errors but **throws**
  `Json::RuntimeError` when the nesting exceeds `stackLimit` (256 by default);
  a few hundred bytes of `[[[[...` are enough. Wrap the call in `try/catch`, or
  build with `JSON_USE_EXCEPTION=0`, where it is reported through `errs` like
  any other error (both `CharReader` and the legacy `Json::Reader`).
- `JSON_USE_EXCEPTION=0` does not make every error recoverable: `parse()`
  errors return `false`, but `operator>>(istream&, Value&)` on invalid input,
  `Path::make()` on an index/type mismatch, invalid `StreamWriterBuilder`
  `commentStyle`/`precisionType`, `throwRuntimeError`/`throwLogicError`, and
  `JSON_ASSERT_MESSAGE` precondition violations still call `abort()` (the
  `throw*` paths also print their message to stderr; `JSON_ASSERT_MESSAGE`
  aborts even under `NDEBUG`). Precondition checks written with bare
  `JSON_ASSERT` are plain `assert()` and compile away under `NDEBUG`.
- `stackLimit` only counts nesting levels. Each level costs roughly 260 bytes
  of stack in a VS2019 x64 release build (the 1 MB main stack overflowed
  between 3500 and 4000 levels), more in debug builds. On a thread with a small
  stack even the default limit can overflow, so do not parse deep documents on
  such threads and do not raise `stackLimit` without checking the stack.
- Strings are not validated as UTF-8 on input; malformed bytes are stored as
  received. On output they become U+FFFD (default) or are passed through with
  `emitUTF8`. Validate upstream if you need guaranteed UTF-8.
- The writer never escapes `<`, `>` or `&`, and with `emitUTF8` it passes
  U+2028/U+2029 through. Do not embed its output directly in HTML or
  JavaScript; escape it for the target context first.
- `Value::operator[](ArrayIndex)` and `resize()` fill the gap up to the index
  with nulls, so an index taken from untrusted input can exhaust memory.
  Range-check it against the array size first.
- Duplicate object keys are accepted and the last one wins unless
  `rejectDupKeys` is set.

### Generated trees (`dist/` and `src-flat/`)

For legacy projects that drop sources directly into a build without CMake, two
derived trees are generated from the single source copy (`src/lib_json/` and
`include/json/`):

- **`dist/`**: amalgamated single-file release (`dist/jsoncpp.cpp`,
  `dist/json/json.h`, `dist/json/json-forwards.h`).
- **`src-flat/json/`**: flat directory containing every header and source with
  `<json/x.h>` rewritten to `"./x.h"`, so it compiles with no `-I` flag at all.

Neither tree is tracked by git, and neither should be edited by hand. Generate
and verify them with:

```sh
gen_copies.bat               # generate both dist/ and src-flat/
gen_copies.bat dist          # dist/ only
gen_copies.bat flat          # src-flat/ only
python -I _copies_check.py   # verify generated trees match the source (DIFF_COUNT=0)
```

`python gen_copies.py [dist|flat]` is the direct cross-platform equivalent.

### Testing and benchmarks

Windows verification scripts in the repository root:

- `build_all.bat` -- full VS2019 Debug x64 CMake rebuild (`build/jsoncpp.sln`) + post-build unit tests.
- `run_test.bat` / `run_test_dist.bat` / `run_test_flat.bat` -- VS2019 unit tests across source, amalgamated, and flat trees; `run_test.bat` also builds and runs the unit tests with `JSON_USE_EXCEPTION=0` (Debug CRT).
- `run_test_vs2005.bat` -- VS2005 (MSVC 8.0, C++03) x86 & x64 gate across all three trees, plus `JSON_USE_EXCEPTION=0` unit tests per architecture.
- `run_test_oldgcc.bat` -- MinGW GCC 4.7.1, 4.8.1, and 12.2.0 (i686) across C++98/C++11/C++17, plus a C++98 `JSON_USE_EXCEPTION=0` unit-test run per toolchain.
- `run_test_extra.bat` -- `JSON_NO_INT64` and i686 x87/SSE2 bit-exact float parse gates.
- `run_bench.bat` -- large-document + small-payload (with allocation tracking) microbenchmarks.
- `reformat.sh` -- run `clang-format` over `src/` and `include/`; `reformat.sh --check` verifies formatting without editing (POSIX `sh` and Bash both work; other arguments exit non-zero; the CI `format` job runs `bash reformat.sh --check`).
- `test/rundifferential.py` -- differential test against Python's `json` module over
  `test/data`, `test/jsonchecker`, and deterministic generated documents; registered
  as the CTest `jsoncpp_differential` test (the unit suite also includes deterministic
  random round-trip and mutation property tests in `PropertyTest`).
- `test/make_fuzz_corpus.py` -- prefixes fixture files with the settings header for
  `src/test_lib_json/fuzz.cpp`; build the harness with upstream Clang (on macOS
  install Homebrew/LLVM Clang rather than AppleClang) and
  `-DJSONCPP_WITH_FUZZER=ON` (instrument the library itself with global
  `-DCMAKE_CXX_FLAGS=-fsanitize=fuzzer-no-link,address,undefined` and matching
  linker flags; CMake warns if these are omitted).

GitHub Actions (`.github/workflows/ci.yml`) runs Linux GCC CMake builds across
C++98/11/14/17/20 (including `JSONCPP_USE_SECURE_MEMORY=ON`, full CTest runs with
`JSON_USE_EXCEPTION=0`, a `JSON_NO_INT64` compile gate, install/package checks,
and generated-tree builds), plus a Windows MSVC matrix covering
shared/static, Debug/Release, examples, `JSONCPP_STATIC_WINDOWS_RUNTIME`, and
Release CTest runs with `JSON_USE_EXCEPTION=0`. Additional Linux jobs run GCC and
Clang ASan+UBSan CTest suites (including a no-exception sanitizer build), a
60-second libFuzzer run seeded from the fixtures, and a coverage report job.

## Documentation

Upstream API reference (Doxygen):
[open-source-parsers.github.io/jsoncpp-docs/doxygen](https://open-source-parsers.github.io/jsoncpp-docs/doxygen/index.html)

## Benchmarks

Re-measured **2026-12-22** with [miloyip/nativejson-benchmark](https://github.com/miloyip/nativejson-benchmark) on Windows 10 x64 (Intel Core i7-13700K, MSVC 2019 `cl 19.29`, `/O2 /MT /std:c++17 /DNDEBUG`, `USE_MEMORYSTAT=0` for speed) across the suite's three standard datasets (`canada.json` 2.25 MB, `citm_catalog.json` 1.73 MB, `twitter.json` 0.63 MB).

To compare three JsonCpp versions head-to-head without symbol collisions, each is built into its own binary using the same adapter (`CharReaderBuilder::strictMode` for parsing, `StreamWriterBuilder` for writing):

- **This fork** at library commit `a9daf67`
- **Upstream `master`** at `b4599d3` (2026-12-22; `version.h` reports the in-development version 1.10.0)
- **Upstream release `1.9.8`** at `8519b83` (latest published upstream release tag)

Third-party libraries (`yyjson`, `RapidJSON`, `nlohmann/json`, `cJSON`) are built into the fork binary and measured alongside it. Pure-speed numbers come from **9 Latin-square-balanced interleaved rounds** across the three JsonCpp binaries (rounds run in rotating orders so each occupies every position equally). Per round the suite reports the min of 10 trials; round aggregation discards rounds outside `[0.75x, 1.25x]` of the 9-round median and takes the median of the remaining rounds. Throughput is file size in MiB divided by seconds (`/ 1048576`), labelled MB/s for consistency with the benchmark harness. Absolute numbers vary with CPU frequency state, so the interleaved fork-vs-upstream ratios are the primary comparison.

### Throughput (GeoMean MB/s, median ms for `canada` / `citm` / `twitter`)

| Library | Parse | Stringify | Prettify | Statistics |
|---|---:|---:|---:|---:|
| **JsonCpp (this fork, `a9daf67`)** | **167.2 MB/s** (`36.55 / 5.37 / 2.32 ms`) | **363.4 MB/s** (`33.11 / 1.18 / 1.14 ms`) | **262.6 MB/s** (`37.73 / 2.08 / 1.50 ms`) | **2401.8 MB/s** (`1.58 / 0.42 / 0.23 ms`) |
| JsonCpp (upstream `master`, `b4599d3`) | 85.5 MB/s (`109.95 / 7.91 / 3.92 ms`) | 152.4 MB/s (`46.80 / 3.96 / 3.25 ms`) | 109.5 MB/s (`57.97 / 6.76 / 4.14 ms`) | 1906.1 MB/s (`2.26 / 0.52 / 0.26 ms`) |
| JsonCpp (release `1.9.8`) | 83.4 MB/s (`110.16 / 8.28 / 4.03 ms`) | 135.2 MB/s (`46.43 / 4.90 / 3.79 ms`) | 100.4 MB/s (`57.20 / 7.83 / 4.70 ms`) | 1833.6 MB/s (`2.41 / 0.54 / 0.26 ms`) |
| cJSON | 243.1 MB/s (`24.30 / 3.53 / 1.73 ms`) | 322.4 MB/s (`60.69 / 1.24 / 0.85 ms`) | 288.6 MB/s (`60.70 / 1.47 / 0.99 ms`) | 5150.7 MB/s (`0.61 / 0.18 / 0.14 ms`) |
| nlohmann/json | 425.7 MB/s (`6.23 / 2.89 / 1.53 ms`) | 1926.3 MB/s (`4.69 / 0.31 / 0.20 ms`) | 994.2 MB/s (`8.91 / 1.00 / 0.24 ms`) | 5542.3 MB/s (`0.64 / 0.26 / 0.08 ms`) |
| RapidJSON | 793.1 MB/s (`3.37 / 1.30 / 0.98 ms`) | 1029.2 MB/s (`6.88 / 0.54 / 0.53 ms`) | 592.4 MB/s (`10.63 / 1.12 / 0.86 ms`) | 15039.6 MB/s (`0.24 / 0.08 / 0.03 ms`) |
| yyjson | 2282.0 MB/s (`1.78 / 0.68 / 0.15 ms`) | 3728.9 MB/s (`1.90 / 0.22 / 0.10 ms`) | 1832.8 MB/s (`5.46 / 0.45 / 0.14 ms`) | 12578.1 MB/s (`0.33 / 0.10 / 0.03 ms`) |

**Fork throughput vs upstream baselines** (GeoMean ratio, with best per-dataset ms ratio in parentheses):

| Operation | Fork vs `master` (`b4599d3`) | Fork vs release `1.9.8` |
|---|---:|---:|
| Parse | **1.96x** (up to 3.01x) | **2.01x** (up to 3.01x) |
| Stringify | **2.38x** (up to 3.36x on `citm_catalog`) | **2.69x** (up to 4.15x on `citm_catalog`) |
| Prettify | **2.40x** (up to 3.26x on `citm_catalog`) | **2.62x** (up to 3.77x on `citm_catalog`) |
| Statistics | **1.26x** | **1.31x** |

### Conformance & DOM Memory

Conformance below is scored with the harness's strict-mode adapter (`strictMode`), so it is stricter than JsonCpp's default parsing mode. Memory is peak DOM allocation (in MiB, labelled MB in both tables) with parse heap allocation count in parentheses. The fork binary passes `--verify-only` (statistics match RapidJSON reference values on all three datasets), as do both upstream JsonCpp binaries.

| Library | Conformance | `canada.json` DOM (allocs) | `citm_catalog.json` DOM (allocs) | `twitter.json` DOM (allocs) |
|---|---:|---:|---:|---:|
| **JsonCpp (this fork, `a9daf67`)** | **127 / 136** | 19.59 MB (**279,299**) | 5.29 MB (**80,577**) | 1.40 MB (**18,567**) |
| JsonCpp (upstream `master`, `b4599d3`) | 127 / 136 | 19.59 MB (721,427) | 5.29 MB (81,938) | 1.40 MB (22,392) |
| JsonCpp (release `1.9.8`) | 127 / 136 | 19.59 MB (721,426) | 5.29 MB (81,937) | 1.40 MB (22,391) |
| cJSON | 123 / 136 | 10.20 MB (278,318) | 2.57 MB (78,775) | 1.23 MB (34,123) |
| nlohmann/json | 135 / 136 | 4.09 MB (112,502) | 3.46 MB (62,054) | 1.64 MB (29,024) |
| RapidJSON (default) | 117 / 136 | 3.02 MB (62) | 1.07 MB (30) | 0.76 MB (26) |
| yyjson | 136 / 136 | 7.87 MB (3) | 3.29 MB (3) | 1.20 MB (3) |

Summary for choosing this fork:

- **Faster than every JsonCpp upstream baseline on every operation**: 1.96x-2.40x GeoMean throughput over latest `master` (`b4599d3`) and 2.01x-2.69x over release `1.9.8` (up to 3.36x and 4.15x on individual datasets), beating `cJSON` on Stringify (363 vs 322 MB/s). Note that recent upstream `master` commits (`93acc7b` -> `b4599d3`) already improved upstream Stringify by ~12% over release `1.9.8`, so this fork's lead is measured against a moving, actively maintained target.
- **Same compatibility and conformance**: identical strict-mode conformance score and identical failing cases (`127/136`) across all three JsonCpp versions, and identical public API/CMake targets to upstream `master` while also building as C++03.
- **Substantially fewer parser heap allocations** on numeric-heavy input (61% fewer on `canada.json`: 279,299 vs 721,426), at the same DOM peak/resident memory footprint as upstream (19.59 / 5.29 / 1.40 MB).
- **Honest context on other libraries**: C libraries such as `yyjson` and `RapidJSON` are still several times faster at raw parsing and use much less DOM memory (and allocate from arenas/pools rather than per-node). Remaining gaps versus `nlohmann/json`, `RapidJSON`, and `yyjson` stem from preserving JsonCpp's `std::map`-backed object storage and `snprintf("%.17g")` float formatting for ABI and formatting compatibility. For in-repo microbenchmarks of large documents and small payloads (with allocation stats), run `run_bench.bat`.

## License

See the `LICENSE` file for details. In summary, JsonCpp is licensed under the
MIT license, or public domain if desired and recognized in your jurisdiction.
