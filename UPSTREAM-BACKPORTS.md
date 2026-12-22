# Upstream Backport Ledger

Baseline: upstream `00.11.0` (`7c186e5`, 2020-04-30). Synced to: upstream `master` @ `93acc7b` (`1.10.0-dev`).
Re-derive upstream commits with: `git -C <upstream> log --format="%h %s" 7c186e5..93acc7b -- src/lib_json include/json`

## 1. Backported from upstream

| Upstream | Issue | Summary | Test |
|---|---|---|---|
| `6aba23f` | #1180 | BOM heap-buffer-overflow on <3-byte input | `CharReaderTest/*` |
| `9be5895` | #1183 | Single quotes accepted when disallowed | `ReaderTest/strictModeParseNumber` |
| `3c2205c` | #1503 | OOB read in `getLocationLineAndColumn` on trailing `\r` | error-formatting tests |
| `94aee4f` | #1663 | Unescaped control characters accepted in strings | `CharReaderTest/rejectRawControlCharInString` |
| `2d55c74`, `1127961` | #1353, #1427 | Overflow to `+inf`; preserve subnormal doubles | `CharReaderTest/numericOverflowHandling`, `subnormalIsPreserved`, `parseSubnormal` |
| `8661f9e` | #1662 | Number parsing under non-C locales (`imbue(classic)`) | manual (locale-dependent) |
| `715735a` | #1657 | Default `stackLimit` reduced 1000 -> 256 | `CharReaderTest/defaultStackLimitIs256` |
| `54fc4e2`, `dca8a24` | #1519 | `asInt`/`asUInt` range checks | `ValueTest/asInt64UInt64Boundary` |
| `9409824` | #1246 | `valueToString` precision (`fixZerosInTheEnd`) | `ValueTest/precision` |
| `034976a`, `affc500` | #1397, #1701 | `valueToQuotedString(ptr, len)` for embedded NULs (`equiv`) | `StyledWriterTest/embeddedNULInKey`, `StreamWriterTest/quotedStringHonorsLength` |
| `b3189a0`, `75b360a`, `e36cff1` | #1187, #1171 | Locale-independent printable check (`equiv`: `< ' ' \|\| >= 0x80`) | `StreamWriterTest/unicode` |
| `fda274d` | #1265 | `Value::resize(n)` populates dense nulls | `ValueTest/resizePopulatesAllMissingElements` |
| `43f3834` | #1611 | `arr[n] = x` fills gap with nulls | `ValueTest/assignBeyondEndPopulatesGapsWithNull` |
| `ed1ab7a`, `ce757be` | #1288, #1665 | `parse(istream)` `0xFF` truncation and `begin_`/`end_` UAF | `ReaderStreamTest/parseStreamWithFFByte` |
| `c161f4a` | #1178 | `emitUTF8=true` escapes C0 control bytes | `StreamWriterTest/escapeControlCharactersWithUTF8` |
| `30e7528`, `85b88e9` | #1619, #1710 | `JSON_USE_EXCEPTION=0` reports `stackLimit` error instead of `abort()` | `CharReaderTest/parseWithStackLimit`, `defaultStackLimitIs256`, `NoExceptionsTest/legacyStackLimitReturnsError` (run in the `JSON_USE_EXCEPTION=0` test gates) |
| `22c7ec3` | #1500 | Comment between trailing comma and `]` | `CharReaderTest/parseTrailingCommaWithComment` |
| `0a9b9d9` | #1502 | Enforce `allowComments=false` across all token positions | `CharReaderTest/strictModeRejectsComments`, `commentIsNotAComma` |
| `8519b83`, `93acc7b` | #1689 | Linear-time comment scan (`lastValueHasAComment_`, scan counter) | `CharReaderTest/parseCommentsAfterValueScansLinearly` |
| `19a794d` | #1673 | Guard `JSON_HAS_INT64` against redefinition | header compile |
| `42e892d` | #1378 | `#pragma pack(push)` instead of hardcoded alignment 8 | full compiler matrix |
| `fe9663e` | -- | `const`-qualified `ValueIterator::operator*` / `operator->` | full compiler matrix |
| `64f54a4`, `941802d`, `ba00447`, `7f36cdb`, `3d9bf8e`, `3aa1192`, `c04c0c2`, `60ccc1f`, `9a5bbec` | -- | Public APIs: `Json::version()`, `find*()`, `front()`/`back()`, `members()`, C++17 `std::string_view`, `ecma404Mode()`, `getStructuredErrors()`, `valueToQuotedString(ptr, len)`, `JSONCPP_USE_SECURE_MEMORY` | `ValueTest/findTypedMembers`, `frontAndBack`, `membersView`, `stringViewOverloads`, `versionAndQuotedStringLength`, `CharReaderTest/ecma404Mode`, `getStructuredErrors` |
| `f1ec138` | #1706 | Deep copy in `CZString::operator=` (double-free/leak) | `ValueTest/CZStringCoverage` |
| `4167fa7` | #1721 | `removeMember(String)` honors embedded NULs | `ValueTest/removeMemberStringWithEmbeddedNul` |
| `839a454` | #1730 | Fix misspelled fuzzer setting keys and `validate()` check | `FuzzTest/allSettingsAndSmallStackLimit` |
| `c6f68ac` | #1709 | `JSONCPP_USE_SECURE_MEMORY` volatile wipe (`equiv`) | `SecureAllocator` + `secureZeroMemory` |
| `94cda30` | #1278 | `Comments::set` bounds-checks `slot` before allocating (`equiv`: local `set` already bounds-checks before `ptr_` allocation) | existing comment tests |
| `c9a9762` | -- | 64-bit writer cleanups (`equiv`): `size_t` length args without `unsigned` narrowing, parenthesized `isnan` | `StreamWriterTest/*`, `StyledWriterTest/*` |

All corresponding upstream fixtures were ported in C++03-compatible form (with C++11/C++17 guards where required), except `VersionTest/VersionNumbersMatch` (`JSONCPP_VERSION_MAJOR` is `00`).

## 2. Local fixes (not fixed upstream)

| Area | Fix | Verification |
|---|---|---|
| Parser | Bare `-` decoded to integer `0` | `ReaderTest/bareMinusIsNotANumber` |
| Parser | Reject non-RFC-8259 numbers (`+5`, `-.5`, `1.`, `1e`, `1e+`) | `CharReaderTest/parseNumberRejectsNonJsonGrammar` |
| Parser | Validate surrogate-pair low half; reject lone low surrogate | `CharReaderTest/parseStringRejectsBadSurrogates` |
| Parser | Single-quoted string truncated on embedded `"` | `CharReaderTest/singleQuotedStringKeepsDoubleQuote` |
| Parser | Embedded NUL treated as EOF, bypassing `failIfExtra` (both readers) | `CharReaderTest/embeddedNulIsNotEndOfStream` |
| Parser | Trailing `/*/` accepted as closed comment (both readers) | `CharReaderTest/trailingSlashStarSlashIsUnterminated` |
| Parser | Legacy `Reader` quadratic comment rescan | `CharReaderTest/legacyCommentsAfterValueScanLinearly` |
| Writer | Stray UTF-8 continuation byte swallowed following byte | `StreamWriterTest/strayContinuationByteIsReplaced` |
| Writer | `utf8ToCodepoint` accepted `> U+10FFFF` (bad surrogates) and skipped continuation checks | `StreamWriterTest/invalidUtf8EncodingIsReplaced` |
| Writer | `StreamWriterBuilder::validate` rejects `precision == 0` or `> 17` | `StreamWriterTest/precisionIsValidated` |
| Value | Strict `<` upper bound in `asInt64`/`asUInt64` against rounded-up double | `ValueTest/asInt64UInt64Boundary` |
| Value | `Path::make` wild-pointer dereference on type mismatch | `ValueTest/pathMakeTypeMismatch` |
| Value | `Path` array index wrap-around (`[4294967296]` -> `0`) | `ValueTest/pathIndexOverflowIsOutOfRange` |
| Value | `Value::insert` self-aliasing in both C++11 move and C++03 copy paths | `ValueTest/insertMoveOfOwnElement`, `insertCopyOfOwnElement` |
| Value | `copyPayload` strong exception safety (copy-then-swap) | `ValueTest/copyPayloadKeepsCommentsAndOffsets` |
| Value | `CZString::operator=(CZString&&)` self-move freed and nulled buffer | `ValueTest/CZStringCoverage` |
| Value | `void removeMember(std::string_view)` asserts object/null precondition | `ValueTest/stringViewOverloads` |
| Value | C++20 array/object ordering compared booleans via implicit `operator bool` in `std::map`/`pair<=>` | `ValueTest/compareArray`, `compareObject` with `CMAKE_CXX_STANDARD=20` |
| Memory | `JSONCPP_USE_SECURE_MEMORY` string release uses volatile loop instead of optimizable `memset` | GCC `-O2` assembly check; VS2019 CMake build + tests with option `ON` |
| Build / Portability | CMake propagates `INTERFACE JSON_DLL` and `PUBLIC JSONCPP_USE_SECURE_MEMORY=1`; no `.obj` install into `lib/` | VS2019 install + `find_package` consumers |
| Build / Portability | Tests, examples, and `jsontestrunner` build with `Json::String` under `JSONCPP_USE_SECURE_MEMORY=1` and in C++03 CMake builds | VS2019 and GCC 12 CMake builds with `JSONCPP_USE_SECURE_MEMORY=ON`; GCC 4.7 CMake C++98 build |
| Build / Portability | GCC 4.7 C++11 (`insert` instead of missing `map::emplace`), C++03 test portability, and `JSON_NO_INT64` with GCC (`JSON_USE_INT64_DOUBLE_CONVERSION` disabled) | `run_test_oldgcc.bat`, `run_test_vs2005.bat`, GCC 12 CMake `-DJSON_NO_INT64` build |

## 3. Skipped upstream commits

| Commits | Reason |
|---|---|
| `07a8fe6` | Drops C++03 support (this fork's core purpose) |
| `c8453d3` | Deletes `nullptr` `Value` ctor (API break) |
| `e1a3c64` | `setComment` asserts (local `setComment` has none) |
| `54a5432`, `d4d0721`, `d4742c2`, `edc01ab`, `483f1c3` | Deprecation shuffle; `valueTypeToString` asserts; MSAN fix for master's string storage; x87 float test; clang-on-Windows STL workaround |
| `48d2e10`, `30170d6` | C++20-only optimizations |
| `755d0a6`, `5c003ec`, `ceae0e3`, `e36cff1`, `a1f1613`, `8190e06`, `1ee39a6`, `94a6220`, `72db276`, `c4904b2`, `8281fff`, `8e9b4e4`, `871f0cc`, `9059f5c` | Formatting, typos, docs, version bumps |
| `215b025`, `037752d`, `4bcbc6a`, `6f6aca1`, `f459022`, `29f9853`, `65bb1b1`, `09c5ecd`, `bf0cfa5`, `cfc1ad7`, `3f86349`, `eab8ebe`, `9af09c4`, `60de77f`, `07b067e`, `3347a4b` | Bazel, warning pragmas, IWYU, CI, Doxygen (CMake targets from `dbd0850` / `ef08771` are ported) |

## 4. Intentional upstream-compatible behaviors

- Leading zeros (`01`) are accepted.
- `Value::operator[](ArrayIndex)` past the end materializes nulls (upstream 1.10).
- `stackLimit` throws `Json::RuntimeError` from `parse()` when `JSON_USE_EXCEPTION=1` (documented in `reader.h` and `README.md`).
- Comments between an object key and `:` are rejected; a comment after the root value is swallowed when `allowComments=true` (even with `failIfExtra=true`).
