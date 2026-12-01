# -*- coding: utf-8 -*-
"""Regenerate the derived library trees from the single source copy.

Only include/json/ and src/lib_json/ are source.  Two trees are derived from
them and are git-ignored (never commit them, never edit them by hand):

  dist/      amalgamated single-file release, produced by upstream
             amalgamate.py:  dist/jsoncpp.cpp, dist/json/json.h,
             dist/json/json-forwards.h
  src-flat/  flat tree: every include/json/*.h plus src/lib_json/{*.cpp,*.h,*.inl}
             with <json/x.h> rewritten to "./x.h", so the sources compile with
             no -I at all (headers sit next to them).

A fix belongs in src/lib_json/ or include/json/; then re-run this script.
`python -I _copies_check.py` verifies the regenerated trees against the source.

Every file is written to a private temporary name and then renamed into place,
so two gates may regenerate concurrently without seeing a half-written tree.

Usage: python gen_copies.py [dist] [flat]     (no argument: both)
"""
import os
import re
import shutil
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
INC = os.path.join(ROOT, 'include', 'json')
SRC = os.path.join(ROOT, 'src', 'lib_json')
DIST = os.path.join(ROOT, 'dist')
FLAT = os.path.join(ROOT, 'src-flat', 'json')

# <json/value.h> or "json/value.h" -> "./value.h"
INCLUDE_JSON = re.compile(r'#include\s*[<"]json/([A-Za-z0-9_.\-]+)[>"]')


def read_text(path):
    with open(path, 'rb') as f:
        data = f.read()
    for enc in ('utf-8-sig', 'gbk', 'latin-1'):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            continue
    return data.decode('latin-1')


def write_text(path, text):
    data = text.encode('utf-8')
    parent = os.path.dirname(path)
    if parent and not os.path.isdir(parent):
        os.makedirs(parent)
    tmp = '%s.tmp%d' % (path, os.getpid())
    try:
        with open(tmp, 'wb') as f:
            f.write(data)
        os.replace(tmp, path)
    finally:
        if os.path.exists(tmp):
            os.remove(tmp)


def prune(directory, keep):
    """Drop files the generator no longer produces (renamed/removed sources)."""
    for name in os.listdir(directory):
        path = os.path.join(directory, name)
        if os.path.isfile(path) and name not in keep:
            os.remove(path)


def flat_inputs():
    """Flat-tree inputs as (source path, target file name), in stable order."""
    items = [(os.path.join(INC, n), n)
             for n in sorted(os.listdir(INC)) if n.endswith('.h')]
    items += [(os.path.join(SRC, n), n)
              for n in sorted(os.listdir(SRC))
              if n.endswith(('.cpp', '.h', '.inl'))]
    return items


def gen_flat():
    if not os.path.isdir(FLAT):
        os.makedirs(FLAT)
    items = flat_inputs()
    for src, name in items:
        text = INCLUDE_JSON.sub(r'#include "./\1"', read_text(src))
        write_text(os.path.join(FLAT, name), text)
    prune(FLAT, {name for _src, name in items})
    print('src-flat/json: %d files' % len(items))


def gen_dist():
    # Import the upstream generator from this directory (gen_copies.py is meant
    # to be run without -I, which would drop the script directory from sys.path).
    sys.path.insert(0, ROOT)
    import amalgamate

    # Build into a private directory, then rename the three results into place.
    stage = os.path.join(DIST, '.gen%d' % os.getpid())
    try:
        amalgamate.amalgamate_source(source_top_dir=ROOT,
                                     target_source_path=os.path.join(
                                         stage, 'jsoncpp.cpp'),
                                     header_include_path='json/json.h')
        files = [('jsoncpp.cpp', os.path.join(DIST, 'jsoncpp.cpp')),
                 (os.path.join('json', 'json.h'),
                  os.path.join(DIST, 'json', 'json.h')),
                 (os.path.join('json', 'json-forwards.h'),
                  os.path.join(DIST, 'json', 'json-forwards.h'))]
        for rel, dest in files:
            parent = os.path.dirname(dest)
            if not os.path.isdir(parent):
                os.makedirs(parent)
            os.replace(os.path.join(stage, rel), dest)
        prune(os.path.join(DIST, 'json'), {'json.h', 'json-forwards.h'})
    finally:
        shutil.rmtree(stage, ignore_errors=True)
    print('dist: %d files' % 3)


def main(argv):
    targets = argv[1:] or ['dist', 'flat']
    for t in targets:
        if t == 'dist':
            gen_dist()
        elif t == 'flat':
            gen_flat()
        else:
            sys.stderr.write('unknown target %r (use dist and/or flat)\n' % t)
            return 2
    print('done; verify with: python -I _copies_check.py')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
