# -*- coding: utf-8 -*-
"""Verify the generated trees against the single source copy.

`dist/` and `src-flat/` are produced by `gen_copies.py` from `src/lib_json/` and
`include/json/`; this compares them after stripping comments and whitespace, so
a DIFF means the generator is broken or a generated file was edited by hand
(never do that -- re-run gen_copies.bat instead).

Usage: python -I _copies_check.py
Prints SAME/DIFF per file; exit code 1 if any DIFF.
"""
import re
import sys

BS = chr(92)  # backslash


def read(path):
    data = open(path, 'rb').read()
    for enc in ('utf-8', 'gbk', 'latin-1'):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            continue
    return data.decode('latin-1')


def strip_comments(text):
    out = []
    i, n = 0, len(text)
    state = 'code'
    while i < n:
        c = text[i]
        if state == 'code':
            if c == '/' and i + 1 < n and text[i + 1] == '/':
                state = 'lc'; i += 2; continue
            if c == '/' and i + 1 < n and text[i + 1] == '*':
                state = 'bc'; i += 2; continue
            if c == '"':
                state = 'str'; out.append(c); i += 1; continue
            if c == "'":
                state = 'chr'; out.append(c); i += 1; continue
            out.append(c); i += 1; continue
        if state == 'lc':
            if c == '\n':
                state = 'code'; out.append(c)
            i += 1; continue
        if state == 'bc':
            if c == '*' and i + 1 < n and text[i + 1] == '/':
                state = 'code'; i += 2; continue
            i += 1; continue
        if state == 'str':
            if c == BS:
                out.append(text[i:i + 2]); i += 2; continue
            out.append(c); i += 1
            if c == '"':
                state = 'code'
            continue
        if state == 'chr':
            if c == BS:
                out.append(text[i:i + 2]); i += 2; continue
            out.append(c); i += 1
            if c == "'":
                state = 'code'
            continue
    return ''.join(out)


# The JSONCPP_CXX_STD_11 detection block sits at the top of the amalgamated
# header but at the bottom of include/json/config.h. Same content, different
# place; drop it so whole-file comparison is about content, not ordering.
CXX11_BLOCK = re.compile(
    r'\(defined\(__GNUC__\)&&__cplusplus>=201103L\)\|\|'
    r'\(defined\(__clang__\)&&__cplusplus>=201103L&&'
    r'\(__clang_major__>3\|\|\(__clang_major__==3&&__clang_minor__>=3\)\)\)')


# String/char literals, after comment stripping and # line removal.
LIT = re.compile(r'"(?:\\.|[^"\\])*"' r"|'(?:\\.|[^'\\])*'")


def strip_code(text):
    """strip_comments plus dropping preprocessor lines: the shared
    preprocessing that both comparisons run on."""
    text = strip_comments(text)
    lines = [ln for ln in text.split('\n') if not ln.lstrip().startswith('#')]
    return '\n'.join(lines)


def normalize(stripped):
    text = re.sub(r'\s+', '', stripped)
    # Line-continuation backslashes left behind by dropped #if lines.
    text = text.replace('\\', '')
    # Adjacent string literals ("a " "b" vs "a b") are the same string.
    text = text.replace('""', '')
    return CXX11_BLOCK.sub('', text)


def literals(stripped):
    """Exact sequence of string/char literal bodies, adjacent literals merged,
    escapes preserved. normalize() strips backslashes and whitespace inside
    literals (so an escape typo would pass); this strict complement keeps
    them."""
    bodies = []
    prev_end = None
    for m in LIT.finditer(stripped):
        if prev_end is not None and not stripped[prev_end:m.start()].strip(BS + ' \t\r\n'):
            bodies[-1] += m.group(0)[1:-1]
        else:
            bodies.append(m.group(0)[1:-1])
        prev_end = m.end()
    return bodies


def first_literal_diff(a, b):
    for k in range(min(len(a), len(b))):
        if a[k] != b[k]:
            return 'literal #%d differs:\n    src : %s\n    copy: %s' % (
                k, a[k][:60], b[k][:60])
    if len(a) != len(b):
        longer, which = (a, 'src') if len(a) > len(b) else (b, 'copy')
        return 'literal counts differ (%d vs %d); extra %s literal #%d: %s' % (
            len(a), len(b), which,
            min(len(a), len(b)), longer[min(len(a), len(b))][:60])
    return None


# Policy lint, not a sync check: no header may hardcode a pragma pack
# alignment. DIFF_COUNT cannot see an in-sync violation (all three copies once
# agreed on `push, 8`).
HARD_PACK = re.compile(r'#pragma\s+pack\(\s*push\s*,\s*\d')


def check_hardcoded_pack():
    paths = (['include/json/' + h for h in HEADERS]
             + ['src-flat/json/' + h for h in HEADERS]
             + ['dist/json/json.h', 'dist/json/json-forwards.h'])
    bad = 0
    for p in paths:
        for m in HARD_PACK.finditer(strip_comments(read(p))):
            print('== %s: hardcoded pragma pack alignment: %s' % (p, m.group(0)))
            bad += 1
    return bad


def compare(src_raw, flat_raw, dist_raw):
    """Token-stream comparison (whitespace/comment-insensitive) plus a strict
    string/char-literal-sequence comparison; returns the number of DIFFs."""
    bad = 0
    s = strip_code(src_raw)
    f = strip_code(flat_raw)
    d = strip_code(dist_raw)
    src = normalize(s)
    flat = normalize(f)
    dist = normalize(d)
    ls = literals(s)
    for label, other in (('flat', (flat, literals(f))), ('dist', (dist, literals(d)))):
        same = src == other[0]
        print('   vs %-4s %s' % (label, 'SAME' if same else 'DIFF'))
        if not same:
            bad += 1
            print('   ' + first_diff(src, other[0]).replace('\n', '\n   '))
        msg = first_literal_diff(ls, other[1])
        print('   literals vs %-4s %s' % (label, 'SAME' if msg is None else 'DIFF'))
        if msg is not None:
            bad += 1
            print('   ' + msg)
    return bad


_DIST_CACHE = {}


def dist_section(path, name):
    text = _DIST_CACHE.get(path)
    if text is None:
        text = _DIST_CACHE[path] = read(path)
    b = text.index('Beginning of content of file: ' + name)
    b = text.index('\n', b)
    e = text.index('End of content of file: ' + name)
    return text[b:e]


def first_diff(a, b, width=60):
    limit = min(len(a), len(b))
    i = 0
    while i < limit and a[i] == b[i]:
        i += 1
    return 'at char %d\n    src : %s\n    copy: %s' % (
        i, a[max(0, i - 20):i + width], b[max(0, i - 20):i + width])


SOURCES = [
    'json_tool.h',
    'json_reader.cpp',
    'json_value.cpp',
    'json_writer.cpp',
    'json_valueiterator.inl',
]
HEADERS = [
    'version.h',
    'allocator.h',
    'config.h',
    'forwards.h',
    'json_features.h',
    'value.h',
    'reader.h',
    'writer.h',
    'assertions.h',
]


def main():
    bad = 0
    bad += check_hardcoded_pack()
    for name in SOURCES:
        src_raw = read('src/lib_json/' + name)
        flat_raw = read('src-flat/json/' + name)
        dist_raw = dist_section('dist/jsoncpp.cpp', 'src/lib_json/' + name)
        print('== src/lib_json/' + name)
        bad += compare(src_raw, flat_raw, dist_raw)
    for name in HEADERS:
        src_raw = read('include/json/' + name)
        flat_raw = read('src-flat/json/' + name)
        dist_raw = dist_section('dist/json/json.h', 'include/json/' + name)
        print('== include/json/' + name)
        bad += compare(src_raw, flat_raw, dist_raw)
    print('DIFF_COUNT=%d' % bad)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
