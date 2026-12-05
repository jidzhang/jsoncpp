# Upstream backport ledger

Baseline: upstream tag `00.11.0` (7c186e5, 2020-04-30). Reference: upstream
`master` at b5ab350 (1.10.0-dev), extended to 93acc7b on 2026-12-05. Every
upstream commit since the baseline that touches `src/lib_json/` or
`include/json/` is listed (78 commits up to b5ab350, plus the 11 since), along
with the handful of build-system commits that matter for this tree.

Status values:

- **done (2026-07-31)** / **done (2026-11-30)** / **done (2026-12-05)** -- backported, with the test that pins it
- **equivalent** -- already present locally in a different form
- **local** -- fixed here, upstream has no fix (permanent fork)
- **n/a** -- not applicable to this tree (C++11+-only API, build system, refactors
  of code this tree does not have)
- **open** -- applicable, not done yet

Item identifiers of the form `review-report #n` / `review-report Ln` refer
to the numbered findings of a 2026-07 defect analysis whose report has since
been removed; the tables below carry each finding's description, so the
identifiers are kept as stable labels.

Re-derive the commit list with:

    git -C <upstream> log --format="%h %s" 7c186e5..b5ab350 -- src/lib_json include/json

## A. Backported

| Upstream | Issue | What it fixes | Status | Regression test |
|---|---|---|---|---|
| 6aba23f | #1180 | Oss-Fuzz 21916: heap-buffer-overflow reading the BOM on a <3-byte buffer | done 07-31 | `CharReaderTest/*` (data-driven) |
| 9be5895 | #1183 | fuzzing bug: single quotes accepted when disallowed | done 07-31 | `ReaderTest/strictModeParseNumber` family |
| 3c2205c | #1503 | out-of-bounds read in `getLocationLineAndColumn` when the document ends in `\r` | done 07-31 | covered by error-formatting tests |
| 94aee4f | #1663 | unescaped control characters accepted inside strings | done 07-31 | `CharReaderTest/rejectRawControlCharInString` |
| 2d55c74 | #1353 | large floats parsed as infinity / subnormals rejected | done 07-31 | `CharReaderTest/numericOverflowHandling` |
| 1127961 | #1427 | subnormal doubles rejected instead of preserved | done 07-31 | `CharReaderTest/subnormalIsPreserved` |
| 8661f9e | #1662 | number parsing fails under non-C locales (`imbue(classic)`) | done 07-31 | -- (locale-dependent; manual) |
| 715735a | #1657 | stack depth limit 1000 -> 256 | done 07-31 | `CharReaderTest/defaultStackLimitIs256` |
| 54fc4e2 + dca8a24 | #1519 | int/uint edge checks in `asInt/asUInt/...` | done 07-31 (strict form, see review-report #6) | `ValueTest/asInt64UInt64Boundary` |
| 9409824 | #1246 | `valueToString` precision bug (`fixZerosInTheEnd`) | done 07-31 | `ValueTest/precision` |
| 034976a | #1397 | `valueToQuotedString` length overload (keys with embedded NUL) | done 07-31 | `StyledWriterTest/embeddedNULInKey`, `StyledStreamWriterTest/embeddedNULInKey` |
| b3189a0 + 75b360a + e36cff1 | #1187 #1171 | `isprint` is locale-specific | equivalent (local predicate is `< ' ' \|\| >= 0x80`, no `isprint`) | `StreamWriterTest/unicode` |
| fda274d | #1265 | `Value::resize(n)` left a sparse map behind | done 11-30 | `ValueTest/resizePopulatesAllMissingElements` |
| 43f3834 | #1611 | `arr[5]=x` stored a sparse array (size/iteration/serialization disagree) | done 11-30 (behaviour change, as upstream 1.10) | `ValueTest/assignBeyondEndPopulatesGapsWithNull` |
| ed1ab7a | #1288 | `getline(is, doc, (char)EOF)` truncated at 0xFF | done 11-30 | `ReaderStreamTest/parseStreamWithFFByte` |
| ce757be | #1665 | use-after-free: `begin_`/`end_` pointed into a local `String` after `parse(istream)` returned | done 11-30 | `ReaderStreamTest/parseStreamWithFFByte` |
| c161f4a | #1178 | `emitUTF8=true` emitted raw C0 control characters | done 11-30 | `StreamWriterTest/escapeControlCharactersWithUTF8` |
| 30e7528 | #1619 | with `JSON_USE_EXCEPTION=0`, stack overflow called `abort()` from the library | done 11-30 (both readers; the addError form is a local improvement -- upstream Reader just returns false) | compile gate `-DJSON_USE_EXCEPTION=0` |
| 22c7ec3 | #1500 | comment between a trailing comma and `]` rejected | done 11-30 | `CharReaderTest/parseTrailingCommaWithComment` |
| 0a9b9d9 | #1502 | `allowComments=false` ignored in several positions; comment consumed as a missing `,` | done 11-30 (`readTokenSkippingComments` refactor) | `CharReaderTest/strictModeRejectsComments`, `CharReaderTest/commentIsNotAComma` |
| 8519b83 | #1689 | quadratic re-scan of comments after a value (DoS: 400 KB -> 18 s) | done 11-30 (`lastValueHasAComment_` set unconditionally) | -- (perf; output identical by construction) |
| 19a794d | #1673 | `JSON_HAS_INT64` redefined without `#ifndef` | done 11-30 | header-only |
| 42e892d | #1378 | `#pragma pack(push, 8)` hardcoded alignment -> push + reset to default | done 11-30 | compiled by every gate (VS2005 x86/x64, gcc 4.7/4.8/12) |
| fe9663e | -- | `ValueIterator::operator*` / `operator->` were non-const | done 11-30 | compiled by every gate |
| 64f54a4, 941802d, ba00447, 7f36cdb, 3d9bf8e, 3aa1192, c04c0c2, 60ccc1f, 9a5bbec | -- | Upstream public APIs: `Json::version()`, `Value::find(String)` + 12 typed `find*`, `front()`/`back()`, `members()` view, C++17 inline `std::string_view` overloads, `CharReaderBuilder::ecma404Mode()`, `CharReader::getStructuredErrors()`, `valueToQuotedString(ptr, len)`, `JSONCPP_USE_SECURE_MEMORY` + volatile wipe | done 12-02 | `ValueTest/findTypedMembers`, `frontAndBack`, `membersView`, `stringViewOverloads`, `versionAndQuotedStringLength`, `CharReaderTest/ecma404Mode`, `getStructuredErrors` |
| f1ec138 | #1706 | `CZString` copy assignment shallow-copied the buffer: double free at scope exit, leak of the overwritten string | done 12-05 | `ValueTest/CZStringCoverage` (static builds; the DLL does not export `CZString`) |
| 4167fa7 | #1721 | `removeMember(String)` looked the key up as a C string, truncating it at an embedded NUL | done 12-05 | `ValueTest/removeMemberStringWithEmbeddedNul` |
| affc500 | #1701 | `valueToQuotedString(ptr, len)` ignored `len` on the no-escape fast path | equivalent (`writeQuotedStringToSink` is length-bounded everywhere) | `StreamWriterTest/quotedStringHonorsLength` |
| 839a454 | #1730 | fuzz harness set nine reader settings under misspelled keys, so only `failIfExtra`/`collectComments` ever varied | done 12-05 (plus `validate()` abort and the small-`stackLimit` bit) | `FuzzTest/allSettingsAndSmallStackLimit` |
| 93acc7b | -- | prototype for the `newlineScanByteCountForTesting` scan counter | done 12-05 (plain `static`, not `thread_local`: MinGW gcc 4.7/4.8 lack emutls) | `CharReaderTest/parseCommentsAfterValueScansLinearly` |
| 85b88e9 | #1710 | stack-limit error instead of `abort()` with `JSON_USE_EXCEPTION=0` | done 11-30 (see 30e7528) | compile gate `-DJSON_USE_EXCEPTION=0` |
| c6f68ac | #1709 | `JSONCPP_USE_SECURE_MEMORY` build | equivalent (local `SecureAllocator` wipes with a volatile loop; no `memset_s`/`RtlSecureZeroMemory`) | not in the gate matrix |
| edc01ab | -- | `ValueTest/objects` float comparison robust against x87 precision | n/a (this tree's test does not compare `float` against `Value`) | -- |

Upstream fixtures this fork did not carry, ported on 2026-12-05 (C++03 form
unless gated): `CharReaderTest/parseCommentsAfterValueScansLinearly`,
`parseSubnormal`, `ReaderTest/allowDroppedNullPlaceholders` (C++11),
`StreamWriterTest/escapeControlCharacters`, `escapeTabCharacterWindows`,
`quotedStringHonorsLength`, `ValueTest/CZStringCoverage`, `copyMoveArray`
(C++11), `IteratorTest/members` (C++11), `VersionTest/RuntimeVersionString`,
`ParseWithStructuredErrorsTest/success`, `singleError`; plus the data files
`fail_invalid_quote`, `fail_strict_comment_01..03`, `fail_test_control_char_01`,
`fail_test_object_02` and `legacy_test_real_13`. Not ported:
`VersionTest/VersionNumbersMatch` (this tree's `JSONCPP_VERSION_MAJOR` is `00`,
which does not print back as `00.11.0`).

## B. Fixed locally, upstream has no fix (permanent forks)

| Item | Defect | Test |
|---|---|---|
| review-report #3 | a bare `-` decoded to integer 0 | `ReaderTest/bareMinusIsNotANumber` |
| review-report #10 | `+5`, `-.5`, `1.`, `1e`, `1e+` accepted (RFC 8259 grammar check `isValidJsonNumber` in `decodeNumber`) | `CharReaderTest/parseNumberRejectsNonJsonGrammar` |
| review-report #9 | surrogate pair second half not validated; lone low surrogate emitted CESU-8 | `CharReaderTest/parseStringRejectsBadSurrogates` |
| review-report #6 | `asInt64/asUInt64` boundary assertion used `<=` against a rounded-up double | `ValueTest/asInt64UInt64Boundary` |
| review-report #7 | `Path::make` dereferenced a wild pointer in release on type mismatch | `ValueTest/pathMakeTypeMismatch` |
| gcc 4.7 C++11 | `map::emplace` missing in libstdc++ 4.7 -> `insert(value_type(...))` | every gcc 4.7 `-std=c++11` gate cell |
| test suite portability | `<stdint.h>`, `std::isnan`, `%zu`, C++11-only fixtures outside their gate | `run_test_vs2005.bat`, all `-std=c++98` cells |

## C. Not applicable

| Upstream | Why |
|---|---|
| 07a8fe6 | "Drop pre-C++11 alternatives" -- the exact thing this tree exists to keep |
| c8453d3 | deletes the `nullptr` `Value` ctor -- API break |
| 54a5432 | deprecation-attribute shuffle for `Reader`/`Writer`; no behaviour change |
| d4d0721 | nicer assertion messages (needs `valueTypeToString`, a 1.9.8 helper) |
| d4742c2 | MSAN uninitialised-read in `CZString` copy/move; written against master's prefixed-string storage, which this tree does not have. No MSAN in the support matrix |
| e1a3c64 | `setComment` asserts -- this tree's `setComment` has no asserts |
| 48d2e10, 30170d6 (C++20 half) | C++20-only optimisations |
| 755d0a6, 5c003ec, ceae0e3, e36cff1, a1f1613, 8190e06, 1ee39a6, 94a6220, 72db276, c4904b2, 8281fff, 8e9b4e4, 871f0cc, 9059f5c | formatting, typos, docs, version bumps |
| 483f1c3 | clang-on-Windows STL workaround; clang is not a supported compiler here (the installed clang 18 cannot load the VS 2022 STL) |
| 215b025, 037752d, 4bcbc6a, 6f6aca1, f459022, 29f9853, 65bb1b1, 09c5ecd, bf0cfa5, cfc1ad7, 3f86349, eab8ebe, 9af09c4, 60de77f, 07b067e, 3347a4b | Bazel / warning-pragma / include-what-you-use / CI and doxygen workflows (the upstream CMake build system including `dbd0850` and `ef08771` has since been ported; see `CMakeLists.txt`) |

## D. Still open

| Upstream | What | Note |
|---|---|---|
| 94cda30 | `Comments::set` rearrangement (#1278) | small, candidate for the next pass. Review-report L6 turned out to be already fixed here (`Comments::has/get` do carry bounds checks) |
| c9a9762 | "minor fixes for 64 bits" in `json_writer.cpp` | needs a line-by-line look; not classified as security |

Review-report items still unfixed and absent upstream: L3, L8 (left alone on purpose: cosmetic offset skew; misuse with unrelated iterators).

## E. Fixed locally after the 2026-12-05 security review (permanent forks)

Upstream has no fix for any of these. Each has a test that failed before the fix.

| Item | Defect | Test |
|---|---|---|
| security-review L1 | a `"` inside a single-quoted string ended the string, silently truncating keys and values | `CharReaderTest/singleQuotedStringKeepsDoubleQuote` |
| review-report #5 / security-review L4 | an embedded NUL byte was treated as end of stream, hiding the rest of the buffer from `failIfExtra` (both readers) | `CharReaderTest/embeddedNulIsNotEndOfStream` |
| review-report L1 | a trailing `/*/` was accepted as a complete comment (both readers) | `CharReaderTest/trailingSlashStarSlashIsUnterminated` |
| security-review L8 | deprecated `Reader` rescanned the whole same-line comment prefix per comment (quadratic; 80k comments took 4.4 s) | `CharReaderTest/legacyCommentsAfterValueScanLinearly` |
| security-review L11 | `Path` numeric index wrapped around (`[4294967296]` addressed element 0) | `ValueTest/pathIndexOverflowIsOutOfRange` |
| review-report L2 | a stray UTF-8 continuation byte swallowed the following character instead of becoming one U+FFFD | `StreamWriterTest/strayContinuationByteIsReplaced` |
| review-report L5 | `Value::insert(i, std::move(arr[j]))` read its source after the shift had overwritten it (C++11 builds) | `ValueTest/insertMoveOfOwnElement` |
| review-report L4 | `copyPayload` released the target before duplicating, leaving it dangling on `bad_alloc` | `ValueTest/copyPayloadKeepsCommentsAndOffsets` (contract only; the allocation failure cannot be provoked) |
| security-review L9 | `precision` of 0 or above 17 silently mangled every real; `StreamWriterBuilder::validate` now reports it | `StreamWriterTest/precisionIsValidated` |

Not changed on purpose, to stay with upstream: a comment between an object key
and its `:` is rejected (upstream's `CharReaderTest/parseComment` pins that),
and `stackLimit` still throws from `parse()` under `JSON_USE_EXCEPTION`
(pinned by `CharReaderTest/defaultStackLimitIs256`; documented in `reader.h`
and the README instead).

## Known accepted divergence

- Leading zeros (`01`) are accepted, as in every jsoncpp release.
- `Value::operator[]` past the end materializes nulls (upstream 1.10 behaviour).
- A comment after the root value is swallowed when comments are allowed, so
  `failIfExtra=true` alone does not report it; it is reported only when
  comments are disallowed **and** `failIfExtra=true` (strict mode). Same as
  upstream.
