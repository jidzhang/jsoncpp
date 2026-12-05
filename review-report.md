# jsoncpp-00.11.0 Full-Library Code Review Report

Date: 2026-07-30
Scope: Plan B (full-library sweep) -- core sources `src/lib_json/` (json_reader.cpp / json_value.cpp / json_writer.cpp / json_tool.h / json_valueiterator.inl) + public headers + three-copy sync verification.
Method: 4 independent search agents (reader / value / writer / copy sync) + manual line-by-line re-review of all core sources + adversarial verification + item-by-item comparison against local upstream master (`D:\work\aicode\jsoncpp-master`, HEAD b5ab350).

## I. Three-copy sync check: in sync, no functional divergence

Each pair of copies was compared by content hash after stripping comments and all whitespace (include-path differences removed first):

| Item | src/lib_json vs src-flat | src/lib_json vs dist |
|------|--------------------------|----------------------|
| json_reader.cpp / json_value.cpp / json_writer.cpp | identical | identical |
| json_tool.h / json_valueiterator.inl | identical | identical |
| version/allocator/forwards/json_features/value/reader/writer/assertions headers | identical | identical |
| config.h | identical | see note below |

Note: the config.h section of `dist/json/json.h` lacks the `JSONCPP_CXX_STD_11` definition block, but that block exists in the amalgamation preamble (dist/json/json.h:76-83) and at `dist/json/json-forwards.h:82`, before all use sites; the preprocessed results of the three copies are equivalent. This is an arrangement difference, not a defect; when regenerating dist next time, it is recommended to keep them consistent so future comparisons are not misled.

## II. Confirmed defects (ordered by severity)

### 1. [High] In decimalPlaces precision mode numbers are silently shrunk / invalid JSON is emitted -- fixed upstream

- Location: `src/lib_json/json_writer.cpp:153-164` (order of zero-stripping and ".0" appending inside valueToString(double,...)), together with `src/lib_json/json_tool.h:119` (fixZerosInTheEnd)
- Defect: with `precisionType=decimalPlaces`, trailing zeros are stripped first and ".0" appended afterwards.
  - `StreamWriterBuilder b; b["precisionType"]="decimal"; b["precision"]=2;` writing `Json::Value(10.0)`: `%.2f` -> "10.00" -> strip zeros -> "10." -> output **"10."**, invalid strict JSON (jsoncpp itself reads it back; other parsers reject it).
  - With `precision=0`, `Json::Value(10.0)`: `%.0f` -> "10" -> strip zeros -> "1" -> append ".0" -> **"1.0", the value silently shrunk 10x**; `Json::Value(0.0)` -> "0" -> stripped bare -> append ".0" -> **".0"**, invalid JSON. Same for 100.0 -> "1.0".
- Upstream status: fixed in master -- ".0" appending moved before stripping, and fixZerosInTheEnd gained a precision parameter and a `begin != (end-2)` guard.
- Fix approach (C++03): copy master's two changes verbatim, both are C++03 code: swap the order of the two erases in valueToString; give fixZerosInTheEnd an `unsigned precision` parameter (when 0, return end-2 to keep the integer part).

### 2. [High] StyledWriter / StyledStreamWriter truncate object keys containing embedded NULs -- fixed upstream

- Location: `src/lib_json/json_writer.cpp:492` (StyledWriter), `:711` (StyledStreamWriter)
- Defect: the objectValue branch uses `valueToQuotedString(name.c_str())` (strlen-based length). Keys may legitimately contain `\u0000` (CZString stores by length). With `root[String("a\0b",3)]=1;`, FastWriter/BuiltStyledStreamWriter emit the full key `"a\u0000b"` while StyledWriter emits only `"a"`; two keys "a\0b" and "a\0c" produce duplicate `"a"` keys.
- Upstream status: fixed in master (`valueToQuotedString(name.c_str(), name.size())`).
- Fix approach (C++03): switch to `valueToQuotedStringN(name.data(), static_cast<unsigned>(name.length()))`, already present in the same file, consistent with BuiltStyledStreamWriter.

### 3. [Medium] A bare "-" parses as the number 0

- Location: `src/lib_json/json_reader.cpp:560` (Reader::decodeNumber), `:1598` (OurReader::decodeNumber)
- Defect: no check that digits follow the sign. Parsing `[-]`: readNumber gets nothing, the token is "-", decodeNumber skips '-' and the loop body never runs, value=0, decoded=0, parse succeeds.
- Upstream status: unfixed in master too (existing lenient behavior).
- Fix approach: before the loop, check `current == token.end_` (no digits) and fall through to decodeDouble (stream-parsing "-" always fails -> reports "is not a number").
- **Fixed (2026-11-30, local fork):** superseded by the general RFC 8259 number-grammar check in decodeNumber (see #10); `[-]` -> "'-' is not a number". Permanent divergence from upstream. Tests: `CharReaderTest/parseNumberRejectsNonJsonGrammar`, `ReaderTest/bareMinusIsNotANumber`.

### 4. [Medium] Reader::parse(std::istream&) silently truncates at a 0xFF byte

- Location: `src/lib_json/json_reader.cpp:113`
- Defect: `std::getline(is, doc, static_cast<char>(EOF))`, and (char)EOF is 0xFF. Any 0xFF byte in the stream is treated as end of input: `"1\xFFgarbage"` -> doc="1" -> parse succeeds, the tail silently ignored. Only affects the deprecated Reader; the modern parseFromStream goes through rdbuf and is unaffected.
- Upstream status: unfixed in master too.
- Fix approach: use `OStringStream s; s << is.rdbuf();` (same as parseFromStream).
- **Disposition (2026-07-31): evaluated, decided not to fix.** (Historical; see below.)
- **Correction and fix (2026-11-30):** the "unfixed upstream" claim above was wrong. Upstream fixed this in `ed1ab7a` (#1288, 2021, `istreambuf_iterator` instead of `getline`) and then in `ce757be` (#1665, 2026) fixed a use-after-free in the same function: the local `String doc` died on return while `begin_`/`end_` kept pointing into it, so `getFormattedErrorMessages()` read freed memory. The original "don't fix" reasoning (avoid a permanent fork) no longer applies -- the fix *is* upstream. Both backported: the stream is read into the member `document_`. `ReaderStreamTest/parseStreamWithFFByte` now pins the fixed behavior (0xFF inside a string is kept, error messages stay valid after parse returns). The reader.h doc for `parse(const char*, const char*)` now states the buffer-lifetime requirement.

### 5. [Medium] Embedded NULs in length-bounded buffers are treated as end-of-stream, defeating failIfExtra

- Location: `src/lib_json/json_reader.cpp:301` (Reader::readToken), `:1285` (OurReader::readToken)
- Defect: getNextChar returns 0 both at end_ and at an embedded '\0', and `case 0` always yields tokenEndOfStream. Calling parse on a 9-byte buffer "1\0garbage" with failIfExtra=true: the NUL is taken as end of document and the trailing 7 bytes of garbage are silently accepted.
- Upstream status: unfixed in master too.
- Fix approach: in readToken, check `current_ == end_` before taking a character and only then return tokenEndOfStream; embedded NULs fall into default -> tokenError.

### 6. [Medium] asInt64 / asUInt64 range assertions on realValue fail at the 2^63 / 2^64 boundaries -> UB

- Location: `src/lib_json/json_value.cpp:712` (asInt64), `:733` (asUInt64)
- Defect: in `InRange(d, minInt64, maxInt64)`, `double(maxInt64)` rounds up to 2^63 and `double(maxUInt64)` is 2^64, so `Json::Value(9223372036854775808.0).asInt64()` and `Json::Value(18446744073709551616.0).asUInt64()` pass the assertion and then perform an out-of-range double -> integer conversion (UB; MSVC yields INT64_MIN/0x8000000000000000). isInt64()/isUInt64() in the same file use strict `<` comparisons -- the behavior is self-contradictory.
- Upstream status: unfixed in master too (asInt64 only gained an exact minInt64 assertion).
- Fix approach: make the realValue branches use the same strict comparisons as isInt64()/isUInt64() (`< double(maxInt64)` / `< maxUInt64AsDouble`).
- **Fixed (2026-07-31):** the realValue assertions in all three copies now use strict `<` (aligned with isInt64/isUInt64); regression test `ValueTest/asInt64UInt64Boundary` (failed before the fix, passes after); all three run_test*.bat green.

### 7. [Medium-low] Path::make does not abort on type mismatch; release builds dereference a wild pointer

- Location: `src/lib_json/json_value.cpp:1627-1645`
- Defect: `// Error: node is not an array` is comment-only. With `Json::Value root(42); Json::Path(".[0].name").make(root);`, in release the assertion in operator[](ArrayIndex) is compiled out and value_.map_ (actually the integer 42) is used as a map pointer to call lower_bound -> crash/heap corruption. In debug the assertion catches it.
- Upstream status: unfixed in master too.
- Fix approach: throwLogicError on type mismatch (consistent with other failure paths in the library).
- **Fixed (2026-07-31):** the two empty `// Error:` placeholders in `Path::make` now throwLogicError, synced to all three copies; regression test `ValueTest/pathMakeTypeMismatch`; all three run_test*.bat green.

### 8. [Medium-low] emitUTF8=true passes control characters through verbatim -> invalid JSON

- Location: `src/lib_json/json_writer.cpp:315-316`
- Defect: the emitUTF8 branch does `result += *c` for any character unmatched by the switch, so 0x00-0x1F (except \b\f\n\r\t) enters the output verbatim. With `b["emitUTF8"]=true`, writing a string containing `\x01` emits bare control characters that jsoncpp itself cannot read back.
- Upstream status: **fixed in master** -- `c161f4a` (#1178, 2020-05-21). The earlier "unfixed in master" note was wrong.
- Fix approach: the emitUTF8 branch admits only characters >= 0x20; < 0x20 still goes through `\u00XX`.
- **Fixed (2026-11-30):** backported; test `StreamWriterTest/escapeControlCharactersWithUTF8`.

### 9. [Medium-low] The second half of a surrogate pair is not validated as a low surrogate -> wrong code point produced silently

- Location: `src/lib_json/json_reader.cpp:709-713` and `:1789-1793` (OurReader)
- Defect: `"\uD800\u0041"` decodes to U+10041 instead of erroring; a lone low surrogate `"\uDC00"` goes straight into codePointToUTF8 and emits 3-byte CESU-8 (invalid UTF-8).
- Upstream status: unfixed in master too (verified against b5ab350).
- Fix approach: validate surrogatePair in [0xDC00,0xDFFF], else addError; a lone low surrogate errors likewise.
- **Fixed (2026-11-30, local fork):** both readers, all three copies; test `CharReaderTest/parseStringRejectsBadSurrogates`. Permanent divergence from upstream.

### 10. [Low] Non-JSON numbers like "+5" / "-.5" are accepted

- Location: `src/lib_json/json_reader.cpp:1243-1250` (the '+' branch), and readNumber allows an empty integer part
- Defect: with default settings, `+5` -> 5 and `-.5` -> -0.5; both violate JSON syntax yet parse successfully. The '+' branch is meant to support +Infinity; its side effect is admitting any leading-'+' number.
- Upstream status: unfixed in master too (verified against b5ab350).
- Fix approach: admit '+' only when allowSpecialFloats is on and Infinity matches; readNumber requires at least one digit in the integer part, else tokenError.
- **Fixed (2026-11-30, local fork):** implemented as a single RFC 8259 grammar check (`isValidJsonNumber`) at the top of `decodeNumber` in both readers, which also covers `1.`, `1e`, `1e+`, `--1` and a bare `-` (#3). Leading zeros (`01`) stay tolerated. Note: the pre-existing test `CharReaderTest/parseWithNoErrorsTestingOffsets` relied on `"num" : +123` and was updated to `123`. Permanent divergence from upstream. Test: `CharReaderTest/parseNumberRejectsNonJsonGrammar`.

## III. Low priority / watch items (confirmed present, not recommended for this round)

| # | Location | Problem | Upstream |
|---|----------|---------|----------|
| L1 | json_reader.cpp:390 / :1398 | A trailing `/*/` is accepted as a complete comment (unterminated-comment underreport) | unfixed |
| L2 | json_writer.cpp:197-205 | utf8ToCodepoint treats a stray continuation byte (0x80-0xBF) as a 2-byte lead and does s+=1, swallowing the next character (input is already invalid UTF-8; GIGO in nature) | unfixed |
| L3 | json_reader.cpp:215 / :1155 | The dropped-null placeholder's offset points at the preceding comma (offset metadata skew; only affects getOffsetStart/Limit consumers) | unfixed |
| L4 | json_value.cpp:463-466 | copyPayload releases before dup; if dup throws (OOM), value_ dangles -> double free at destruction | unfixed |
| L5 | json_value.cpp (`Value::insert`) | insert(i, std::move(same-array element)) self-aliases to a wrong result (C++11 builds) | **fixed 2026-12-05** (`ValueTest/insertMoveOfOwnElement`) |
| L6 | json_value.cpp:1399-1403 | Comments::has/get lack the bounds checking set() has; an invalid CommentPlacement reads out of bounds | unfixed |
| L7 | json_value.cpp:280-284 | CZString copy assignment shallow-copies (leak/double-free hazard); no call path in the current library (map keys are const) -- a latent mine | unfixed |
| L8 | json_valueiterator.inl:48 | computeDistance with one side isNull_ iterates a dangling singular map iterator (UB; requires the user to mix unrelated iterators) | unfixed |

## IV. Rejected candidates (false positives and why)

1. **decodeDouble treating "1e-999" (total underflow to 0) as "is not a number"** -- upstream master's current behavior is exactly the same (`!isinf && fpclassify != FP_SUBNORMAL -> error`); an intentional upstream decision, not a defect.
2. **StreamWriterBuilder's dropNullPlaceholders producing invalid JSON** -- writer.h documents that the option deliberately emits non-strict JSON (to feed browser JS); intentional behavior.
3. **fixNumericLocale handling only the ',' decimal point** -- in practice the C locale decimal point is only '.'/','; a purely theoretical concern.
4. **BuiltStyledStreamWriter reused across write() calls with stale childValues_** -- verified unreachable: when cs_==All, isMultilineArray short-circuits and childValues_ is never filled; when cs_!=All, isMultilineArray clears it first every time. A given writer's cs_ is fixed, so the two paths never interleave.
5. **dist missing the JSONCPP_CXX_STD_11 definition block (from the interrupted sync-agent report)** -- the block exists in the json.h:76-83 preamble and in json-forwards.h; functionally equivalent; hash comparison confirmed the three copies' remaining content fully identical.

## V. Additional notes

- The hand-backported decodeDouble overflow handling (json_reader.cpp:613-627 / :1693-1707) was compared branch-by-branch against master and is semantically equivalent (under C++03, value==0.0 / ==+/-DBL_MAX checks replace master's isinf/fpclassify); no backport-introduced divergence found.
- The backported `if (name.length() >= (1U << 30)) throwRuntimeError` (:1503) matches master.
- Recommended priority: fix #1 and #2 (upstream fixes exist; low backport cost, clear benefit); #3-#10 and L1-L8 are unfixed upstream -- decide per your own compatibility policy, bearing the ongoing divergence-maintenance cost. Any library code change must be synced across the three copies and verified with all three run_test*.bat.
- **Disposition update (2026-07-31):** #1 and #2 (high severity, fixed upstream) are backported; #6 (asInt64/asUInt64 boundary UB) and #7 (Path::make wild pointer in release) were assessed as "real bugs, local changes, low regression risk" and fixed. #4 was implemented and verified, but since it would loosen a deprecated interface on invalid input, it was judged not worth it and the **code change was reverted** (characterization test `ReaderTest/parseStreamWithFFByte` kept as a tripwire; see II.4). The remaining #3, #5, #8, #9, #10 and L1-L8 stay unfixed. Current state: 127/127 unit tests green across the three copies.
- **Disposition update (2026-11-30):** #4 and #8 backported from upstream (the earlier "unfixed upstream" claims were wrong, see the entries); #3, #9, #10 fixed locally and are permanent forks; #5 and L1-L8 remain unfixed. Seven further upstream fixes backported, see section VI. The full upstream gap audit lives in `UPSTREAM-BACKPORTS.md`.
- **Disposition update (2026-12-05):** #5, L1, L2, L4 and L7 fixed (see section VII). **L6 was already fixed** (both `Comments::has` and `Comments::get` carry bounds checks); the "unfixed" status above was stale. L3, L5 and L8 remain unfixed: L5 was fixed afterwards (`ValueTest/insertMoveOfOwnElement`): the source element is moved to a temporary before the shift. L3 and L8 stay unfixed by choice: L3 is a cosmetic offset skew, L8 needs iterators from unrelated containers. The line numbers quoted in section III predate several rounds of edits; locate the items by function name.

## VI. Backport pass 2026-11-30 (baseline: upstream 00.11.0 tag vs master b5ab350)

Scope: every upstream commit since the 00.11.0 base that touches `src/lib_json` or `include/json` (78 commits) was classified. Full ledger with status per commit: `UPSTREAM-BACKPORTS.md`.

### Upstream fixes backported in this pass

Per-commit ledger (authoritative; 11 rows for this pass, each naming its
regression test): `UPSTREAM-BACKPORTS.md` section A. Highlights: #1265 resize
density; #1611 dense `operator[]` (behaviour change like upstream 1.10);
#1288+#1665 istream parse (0xFF delimiter + use-after-free); #1178 emitUTF8 C0
controls; #1619 stackLimit error return; #1500/#1502 comment handling;
#1689 quadratic comment rescan; #1673; #1378; fe9663e.
Local-only defects fixed in the same pass (not in upstream):

- gcc 4.7.1 could not build the C++11 configuration: `map::emplace` is missing from libstdc++ 4.7. Replaced by `insert(value_type(...))`.
- The test suite did not compile in C++03 / VS2005: `fuzz.h` included `<stdint.h>` (absent on MSVC 8), `legacyNumericOverflowHandling` used the C++11-gated `ReaderTest` fixture from outside the gate, `czStringMoveAssignNoLeak` used `std::move` ungated, `std::isnan` and `%zu` are not available on MSVC 8. Fixed; the suite is now built and run by `run_test_vs2005.bat` (x86 + x64) and the gcc matrix.
- `_copies_check.py` had two false positives (adjacent string literals, the relocated `JSONCPP_CXX_STD_11` block in dist); it now exits 0 on the three copies and is a real gate.

### Verification matrix for this pass

| Gate | Result |
|---|---|
| `run_test.bat` / `run_test_dist.bat` / `run_test_flat.bat` (VS2019, C++14) | 136/136 each |
| `run_test_vs2005.bat` (MSVC 8.0, x86 and x86_amd64, C++03) | 3 copies compile; 116/116 each (the C++11-gated tests are skipped; +1 since the 2026-11-30 review moved parseStreamWithFFByte out of the gate) |
| `run_test_oldgcc.bat` (gcc 4.7.1 / 4.8.1 x86_64, gcc 12.2 i686) | 7 cells: c++98 116/116, c++11 and c++17 136/136 |
| `JSON_USE_EXCEPTION=0` compile step (`run_test.bat` VS2019/C++14; `run_test_vs2005.bat` MSVC 8/C++03) | library compiles; no runtime test in that configuration |
| `JSON_USE_EXCEPTION=0` compile step (`run_test.bat` VS2019/C++14; `run_test_vs2005.bat` MSVC 8/C++03) | library compiles; no runtime test in that configuration |
| `python _copies_check.py` | DIFF_COUNT=0 |
| `build_all.bat` (CMake, VS2019) | see the commit that lands this pass |

Known remaining divergence from upstream by decision: leading zeros (`01`) are still accepted; `Value::operator[]` past the end now materializes nulls (upstream 1.10 behaviour).
