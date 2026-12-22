#!/usr/bin/env python3
# Copyright 2007-2019 The JsonCpp Authors
# Distributed under MIT license, or public domain if desired and
# recognized in your jurisdiction.
# See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

"""Build the initial libFuzzer corpus from the checked-in JSON fixtures.

LLVMFuzzerTestOneInput() in src/test_lib_json/fuzz.cpp consumes a 4-byte
little-endian settings header followed by the document. Feeding raw fixture
files would be interpreted as if their first four bytes were settings, so this
script prefixes every fixture with a few representative headers.
"""

from __future__ import print_function

import glob
import os
import struct
import sys
from typing import Sequence

# bits 0..10: reader feature switches
# bit 11:     enable the small stackLimit field in bits 16..25
# bits 12..15, 26..27: writer boolean settings (see exerciseWriter in fuzz.cpp)
# bits 28..31: writer precision (0 = default 17, 1..15 -> precision 1..15)
# writer precisionType is derived from a hash mix of the whole header.
HEADERS = (
    0x00000000,  # reader/writer defaults path
    0x000007FF,  # all reader feature switches on
    0x00040FFF,  # all reader switches + stackLimit = 4
    0xFC00F000,  # writer boolean flags on + precision 15, parser defaults
)


def main(argv: Sequence[str]) -> int:
    if len(argv) != 3:
        print("usage: %s <output-dir> <test-dir>" % argv[0], file=sys.stderr)
        return 2
    output_dir = argv[1]
    test_dir = argv[2]
    sources = sorted(glob.glob(os.path.join(test_dir, "data", "*.json")))
    sources += sorted(glob.glob(os.path.join(test_dir, "jsonchecker", "*.json")))
    if not sources:
        print("no JSON fixtures found under %s" % test_dir, file=sys.stderr)
        return 1
    os.makedirs(output_dir, exist_ok=True)

    for source in sources:
        with open(source, "rb") as handle:
            payload = handle.read()
        base = os.path.splitext(os.path.basename(source))[0]
        parent = os.path.basename(os.path.dirname(source))
        for index, header in enumerate(HEADERS):
            name = "%s-%s-%d.seed" % (parent, base, index)
            with open(os.path.join(output_dir, name), "wb") as handle:
                handle.write(struct.pack("<I", header))
                handle.write(payload)
    print("wrote %d fuzz corpus seeds from %d fixtures" %
          (len(sources) * len(HEADERS), len(sources)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
