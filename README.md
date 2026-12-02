# JsonCpp

[JSON][json-org] is a lightweight data-interchange format. It can represent
numbers, strings, ordered sequences of values, and collections of name/value
pairs.

[json-org]: http://json.org/

JsonCpp is a C++ library that allows manipulating JSON values, including
serialization and deserialization to and from strings. It can also preserve
existing comment in unserialization/serialization steps, making it a convenient
format to store user input files.

## Release notes
The 00.11.z branch is a new version, its major version number `00` is to shows that it is
different from branch 0.y.z and 1.y.z. The main purpose of this branch is to give users a
third choice, that is, users can only have a copy of the code, but can build in different environments,
so it can be used with old or newer compilers.
The benefit is that users can used some new features in this new branch that introduced in 1.y.z,
but can hardly applied into 0.y.z.

## Documentation

[JsonCpp documentation][JsonCpp-documentation] is generated using [Doxygen][].

[JsonCpp-documentation]: http://open-source-parsers.github.io/jsoncpp-docs/doxygen/index.html
[Doxygen]: http://www.doxygen.org


## A note on backward-compatibility

* `1.y.z` is built with C++11.
* `0.y.z` can be used with older compilers.
* `00.11.z` can be used with older compilers , with new features from `1.y.z`
* Major versions maintain binary-compatibility.


## Using JsonCpp in your project

### The vcpkg dependency manager
You can download and install JsonCpp using the [vcpkg](https://github.com/Microsoft/vcpkg/) dependency manager:

    git clone https://github.com/Microsoft/vcpkg.git
    cd vcpkg
    ./bootstrap-vcpkg.sh
    ./vcpkg integrate install
    vcpkg install jsoncpp

The JsonCpp port in vcpkg is kept up to date by Microsoft team members and community contributors. If the version is out of date, please [create an issue or pull request](https://github.com/Microsoft/vcpkg) on the vcpkg repository.

### Amalgamated source
https://github.com/open-source-parsers/jsoncpp/wiki/Amalgamated-(Possibly-outdated)

### Generated trees (`dist/` and `src-flat/`)

`dist/jsoncpp.cpp` + `dist/json/json.h` + `dist/json/json-forwards.h` (the
amalgamated release) and `src-flat/json/` (the same code with local `"./x.h"`
includes, so it builds without any `-I`) are **generated** from `src/lib_json/`
and `include/json/`. They are not tracked by git, and must not be edited by
hand. Rebuild them with:

    gen_copies.bat               # both trees
    gen_copies.bat dist          # dist/ only
    gen_copies.bat flat          # src-flat/ only
    python -I _copies_check.py   # verify the generated trees against the source

`gen_copies.bat` locates a Python 3 interpreter itself; `python gen_copies.py
[dist|flat]` is the equivalent direct call. The test scripts
(`run_test_dist.bat`, `run_test_flat.bat`, `run_test_oldgcc.bat`,
`run_test_vs2005.bat`, `run_test_extra.bat`) run the generator themselves, so
this is only needed when you want the trees standalone.

### The Meson Build System
If you are using the [Meson Build System](http://mesonbuild.com), then you can get a wrap file by downloading it from [Meson WrapDB](https://wrapdb.mesonbuild.com/jsoncpp), or simply use `meson wrap install jsoncpp`.

### Other ways
If you have trouble, see the [Wiki](https://github.com/open-source-parsers/jsoncpp/wiki), or post a question as an Issue.

## Benchmarks

Measured with [miloyip/nativejson-benchmark](https://github.com/miloyip/nativejson-benchmark) on Windows x64 (MSVC 2019 `/O2 /MT /std:c++17`) across its three standard datasets (`canada.json` 2.15 MB, `citm_catalog.json` 1.65 MB, `twitter.json` 0.60 MB). Throughput numbers are geometric means of 4 interleaved rounds (10 trials/round, `USE_MEMORYSTAT=0`); conformance and DOM memory/allocation counts are measured with `USE_MEMORYSTAT=1`.

### Throughput (GeoMean MB/s, median ms for `canada` / `citm` / `twitter`)

| Library | Parse | Stringify | Prettify | Statistics |
|---|---:|---:|---:|---:|
| **JsonCpp (this fork)** | **165.4 MB/s** (`38.3 / 5.30 / 2.32 ms`) | **353.5 MB/s** (`34.0 / 1.26 / 1.13 ms`) | **258.5 MB/s** (`39.3 / 2.22 / 1.41 ms`) | **2092.6 MB/s** |
| JsonCpp (upstream `master` 1.10.0) | 80.6 MB/s (`115.5 / 8.53 / 4.13 ms`) | 129.1 MB/s (`49.2 / 5.26 / 3.83 ms`) | 96.8 MB/s (`61.2 / 8.12 / 4.72 ms`) | 1803.3 MB/s |
| cJSON | 239.5 MB/s (`24.8 / 3.62 / 1.73 ms`) | 317.2 MB/s (`63.0 / 1.24 / 0.86 ms`) | 288.2 MB/s (`62.5 / 1.42 / 1.00 ms`) | 5145.5 MB/s |
| nlohmann/json | 424.5 MB/s (`6.25 / 2.84 / 1.57 ms`) | 1876.3 MB/s (`4.82 / 0.33 / 0.21 ms`) | 963.0 MB/s (`9.72 / 0.97 / 0.25 ms`) | 5836.0 MB/s |
| RapidJSON | 786.1 MB/s (`3.40 / 1.29 / 1.00 ms`) | 963.3 MB/s (`6.98 / 0.72 / 0.48 ms`) | 643.7 MB/s (`11.4 / 1.12 / 0.62 ms`) | 14988.3 MB/s |
| yyjson | 2305.9 MB/s (`1.82 / 0.65 / 0.15 ms`) | 3690.9 MB/s (`1.95 / 0.21 / 0.10 ms`) | 1850.2 MB/s (`5.81 / 0.42 / 0.14 ms`) | 11902.3 MB/s |

### Conformance & DOM Memory

| Library | Conformance | `canada.json` DOM (allocs) | `citm_catalog.json` DOM (allocs) | `twitter.json` DOM (allocs) |
|---|---:|---:|---:|---:|
| **JsonCpp (this fork)** | **127 / 136** | 19.59 MB (**279k**) | 5.29 MB (**81k**) | 1.40 MB (**19k**) |
| JsonCpp (upstream `master` 1.10.0) | 127 / 136 | 19.59 MB (721k) | 5.29 MB (82k) | 1.40 MB (22k) |
| cJSON | 123 / 136 | 10.20 MB (278k) | 2.57 MB (79k) | 1.23 MB (34k) |
| nlohmann/json | 135 / 136 | 4.09 MB (113k) | 3.46 MB (62k) | 1.64 MB (29k) |
| RapidJSON (default) | 117 / 136 | 3.02 MB (62) | 1.07 MB (30) | 0.76 MB (26) |
| yyjson | 136 / 136 | 7.87 MB (3) | 3.29 MB (3) | 1.20 MB (3) |

Compared to upstream JsonCpp `master`, this fork delivers **2.05x** parse, **2.74x** compact stringify (**4.17x** on `citm_catalog.json`), and **2.67x** prettify throughput while cutting parse-time heap allocations by up to **61%** (`canada.json`) with identical conformance (`127/136`). Remaining gaps versus `nlohmann/json`, `RapidJSON`, and `yyjson` stem from preserving JsonCpp's `std::map`-backed array storage and `snprintf("%.17g")` float formatting for ABI/compatibility reasons.

## License

See the `LICENSE` file for details. In summary, JsonCpp is licensed under the
MIT license, or public domain if desired and recognized in your jurisdiction.
