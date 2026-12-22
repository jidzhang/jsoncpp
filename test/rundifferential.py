#!/usr/bin/env python3
# Copyright 2007-2019 The JsonCpp Authors
# Distributed under MIT license, or public domain if desired and
# recognized in your jurisdiction.
# See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

"""Differential test: JsonCpp parsing versus Python's json module.

Every document below is accepted by Python's strict JSON decoder (RFC 8259
grammar, no duplicate keys, no non-finite numbers). JsonCpp parses it, writes
it back with its default precision, and Python reloads that output. Both value
trees must agree, including exact IEEE-754 bits for floating-point numbers.

The corpus consists of checked-in fixtures accepted by Python plus a fixed set
of generated documents covering Unicode, escapes, embedded NULs, numeric
boundaries, nesting, and whitespace variations.
Requires Python 3.5 or newer.
"""

from __future__ import print_function

import glob
import json
import math
import os
import random
import struct
import subprocess
import sys
import tempfile
from typing import Any, Dict, List, Sequence, Tuple

_Document = Tuple[str, bytes, Any]


class DuplicateKeyError(Exception):
    pass


def _reject_duplicate_keys(pairs: List[Tuple[str, Any]]) -> Dict[str, Any]:
    result = {}  # type: Dict[str, Any]
    for key, value in pairs:
        if key in result:
            raise DuplicateKeyError(key)
        result[key] = value
    return result


def _reject_constant(name: str) -> None:
    raise ValueError("non-finite constant: %s" % name)


def _all_finite(value: Any) -> bool:
    stack = [(value, 0)]
    while stack:
        item, depth = stack.pop()
        if depth > 200:
            return False
        if item is None or isinstance(item, bool):
            continue
        if isinstance(item, str):
            try:
                item.encode("utf-8")
            except UnicodeEncodeError:
                return False
            continue
        if isinstance(item, int):
            if -(1 << 63) <= item <= (1 << 64) - 1:
                continue
            try:
                if math.isfinite(float(item)):
                    continue
            except OverflowError:
                pass
            return False
        if isinstance(item, float):
            if not math.isfinite(item):
                return False
            continue
        if isinstance(item, list):
            stack.extend((child, depth + 1) for child in item)
            continue
        if isinstance(item, dict):
            for key, child in item.items():
                stack.append((key, depth + 1))
                stack.append((child, depth + 1))
            continue
        return False
    return True


def _load_reference(raw: bytes) -> Tuple[bool, Any]:
    # Returns (True, value) on acceptance (value may be None for JSON null),
    # and (False, None) when Python's strict decoder rejects the document.
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError:
        return False, None
    try:
        value = json.loads(
            text,
            object_pairs_hook=_reject_duplicate_keys,
            parse_constant=_reject_constant,
        )
    except Exception:
        return False, None
    if not _all_finite(value):
        return False, None
    return True, value


def _compare_values(
    expected: Any, actual: Any, path: str, failures: List[str]
) -> None:
    if isinstance(expected, bool) or expected is None or isinstance(expected, str):
        if type(actual) is not type(expected) or actual != expected:
            failures.append(
                "%s: expected %s, got %s" % (path, ascii(expected), ascii(actual))
            )
        return
    if isinstance(expected, int):
        if -(1 << 63) <= expected <= (1 << 64) - 1:
            if (
                not isinstance(actual, int)
                or isinstance(actual, bool)
                or actual != expected
            ):
                failures.append(
                    "%s: expected integer %s, got %s"
                    % (path, ascii(expected), ascii(actual))
                )
        else:
            # JsonCpp stores integers outside [minInt64, maxUInt64] as doubles.
            expected_float = float(expected)
            if not isinstance(actual, float):
                failures.append(
                    "%s: expected out-of-range integer %s as float, got %s"
                    % (path, ascii(expected), ascii(actual))
                )
            elif struct.pack(">d", expected_float) != struct.pack(">d", actual):
                failures.append(
                    "%s: out-of-range integer %s float bits differ"
                    % (path, ascii(expected))
                )
        return
    if isinstance(expected, float):
        if not isinstance(actual, float):
            failures.append(
                "%s: expected float %s, got %s"
                % (path, ascii(expected), ascii(actual))
            )
        elif struct.pack(">d", expected) != struct.pack(">d", actual):
            failures.append(
                "%s: float bits differ: expected %s (%s), got %s (%s)"
                % (
                    path,
                    ascii(expected),
                    struct.pack(">d", expected).hex(),
                    ascii(actual),
                    struct.pack(">d", actual).hex(),
                )
            )
        return
    if isinstance(expected, list):
        if not isinstance(actual, list):
            failures.append(
                "%s: expected array, got %s" % (path, ascii(actual))
            )
            return
        if len(expected) != len(actual):
            failures.append(
                "%s: array length %d != %d" % (path, len(expected), len(actual))
            )
            return
        for index, item in enumerate(expected):
            _compare_values(item, actual[index], "%s[%d]" % (path, index), failures)
        return
    if isinstance(expected, dict):
        if not isinstance(actual, dict):
            failures.append(
                "%s: expected object, got %s" % (path, ascii(actual))
            )
            return
        if set(expected.keys()) != set(actual.keys()):
            failures.append(
                "%s: object keys differ: expected %s, got %s"
                % (
                    path,
                    ascii(sorted(expected.keys())),
                    ascii(sorted(actual.keys())),
                )
            )
            return
        for key in sorted(expected.keys()):
            _compare_values(
                expected[key], actual[key], "%s[%s]" % (path, ascii(key)), failures
            )
        return
    failures.append(
        "%s: unsupported expected type %s" % (path, ascii(type(expected)))
    )


def _random_string(rng: random.Random) -> str:
    pieces = [
        "",
        "a",
        "Z",
        "hello",
        " ",
        "\"",
        "\\",
        "/",
        "\b",
        "\f",
        "\n",
        "\r",
        "\t",
        "\x00",
        "\x01",
        "\x1f",
        "caf\u00e9",
        "\u4e2d\u6587",
        "\U0001f600",
        "\u2028",
        "\u2029",
        "<>&",
    ]
    return "".join(rng.choice(pieces) for _ in range(rng.randrange(0, 5)))


def _random_value(rng: random.Random, depth: int) -> Any:
    if depth <= 0:
        choices = 4
    else:
        choices = 6
    kind = rng.randrange(choices)
    if kind == 0:
        return None
    if kind == 1:
        return bool(rng.getrandbits(1))
    if kind == 2:
        if rng.randrange(3) == 0:
            return rng.choice(
                [
                    0,
                    1,
                    -1,
                    42,
                    -42,
                    2147483647,
                    -2147483648,
                    4294967296,
                    9223372036854775807,
                    9223372036854775808,
                    18446744073709551615,
                ]
            )
        return rng.choice(
            [
                0.0,
                -0.0,
                0.1,
                -2.25,
                1.5,
                1234.56789,
                3.141592653589793,
                5e-324,
                1e22,
                1e-22,
                1e300,
                1e-300,
                1.7976931348623157e308,
                2.2250738585072014e-308,
            ]
        )
    if kind == 3:
        return _random_string(rng)
    if kind == 4:
        return [_random_value(rng, depth - 1) for _ in range(rng.randrange(0, 4))]
    keys = [
        "",
        "a",
        "key",
        "key with space",
        "\"quote\"",
        "back\\slash",
        "line\nbreak",
        "caf\u00e9",
        "\u4e2d\u6587",
        "zero\x00key",
    ]
    members = {}  # type: Dict[str, Any]
    for key in keys:
        if rng.randrange(3) == 0:
            members[key] = _random_value(rng, depth - 1)
    return members


def _generated_documents() -> List[_Document]:
    rng = random.Random(0x51E227)
    documents = []  # type: List[_Document]
    for index in range(220):
        value = _random_value(rng, 4)
        text = json.dumps(
            value,
            ensure_ascii=(index % 2 == 0),
            indent=(2 if index % 9 == 0 else None),
            allow_nan=False,
        )
        documents.append(("generated-%03d" % index, text.encode("utf-8"), value))
    return documents


def _corpus_documents(directories: Sequence[str]) -> Tuple[List[_Document], int]:
    documents = []  # type: List[_Document]
    skipped = 0
    for directory in directories:
        for path in sorted(glob.glob(os.path.join(directory, "*.json"))):
            try:
                with open(path, "rb") as handle:
                    raw = handle.read()
            except OSError:
                skipped += 1
                continue
            ok, value = _load_reference(raw)
            if not ok:
                skipped += 1
                continue
            label = os.path.basename(os.path.dirname(path)) + "/" + os.path.basename(path)
            documents.append((label, raw, value))
    return documents, skipped


def main(argv: Sequence[str]) -> int:
    if len(argv) < 4:
        print(
            "usage: %s <diff-dump-exe> <data-dir> <jsonchecker-dir>" % argv[0],
            file=sys.stderr,
        )
        return 2
    # Keep CTest output readable on non-UTF-8 consoles (cp1252, gbk, ...).
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="backslashreplace")
    helper = os.path.abspath(argv[1])
    for directory in argv[2:]:
        if not os.path.isdir(directory):
            print("fixture directory not found: %s" % directory, file=sys.stderr)
            return 2
    corpus, skipped = _corpus_documents(argv[2:])
    if not corpus:
        print(
            "no Python-accepted JSON fixtures found in: %s" % ", ".join(argv[2:]),
            file=sys.stderr,
        )
        return 1
    documents = _generated_documents() + corpus

    with tempfile.TemporaryDirectory(prefix="jsoncpp-diff-") as temporary:
        input_dir = os.path.join(temporary, "in")
        output_dir = os.path.join(temporary, "out")
        os.makedirs(input_dir)
        os.makedirs(output_dir)
        manifest_path = os.path.join(temporary, "manifest.txt")
        # Manifest lines and output-dir argument are pure-ASCII relative paths,
        # resolved by the helper against cwd=temporary. This works even when
        # `temporary` contains non-ASCII or non-ACP characters on Windows.
        with open(manifest_path, "w", encoding="ascii", newline="\n") as manifest:
            for index, (_, raw, _) in enumerate(documents):
                path = os.path.join(input_dir, "%05d.json" % index)
                with open(path, "wb") as handle:
                    handle.write(raw)
                manifest.write("in/%05d.json\n" % index)

        process = subprocess.Popen(
            [helper, "manifest.txt", "out"],
            cwd=temporary,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        stdout, stderr = process.communicate()
        if process.returncode != 0:
            print("helper failed with exit code %d" % process.returncode)
            if stdout:
                print(stdout.decode("utf-8", "backslashreplace"))
            if stderr:
                print(stderr.decode("utf-8", "backslashreplace"))
            return 1

        failures = []  # type: List[str]
        for index, (label, _, expected) in enumerate(documents):
            output_path = os.path.join(output_dir, "%d.out" % index)
            try:
                with open(output_path, "rb") as handle:
                    raw_output = handle.read()
            except OSError:
                failures.append("%s: missing helper output" % label)
                continue
            if raw_output.startswith(b"ERR:"):
                failures.append(
                    "%s: JsonCpp rejected input accepted by Python: %s"
                    % (label, ascii(raw_output.decode("utf-8", "replace")))
                )
                continue
            try:
                text = raw_output.decode("utf-8")
                actual = json.loads(
                    text,
                    object_pairs_hook=_reject_duplicate_keys,
                    parse_constant=_reject_constant,
                )
            except Exception as error:
                failures.append(
                    "%s: JsonCpp output is not valid JSON for Python: %s"
                    % (label, ascii(str(error)))
                )
                continue
            _compare_values(expected, actual, label, failures)

        if failures:
            print("Differential test FAILED (%d mismatches):" % len(failures))
            for failure in failures[:40]:
                print("  " + failure)
            if len(failures) > 40:
                print("  ... and %d more" % (len(failures) - 40))
            return 1

    print(
        "All %d differential documents passed (%d generated + %d fixtures, %d fixtures skipped)"
        % (
            len(documents),
            len(documents) - len(corpus),
            len(corpus),
            skipped,
        )
    )
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
