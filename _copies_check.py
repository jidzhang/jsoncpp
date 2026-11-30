# -*- coding: utf-8 -*-
"""Compare the three library copies after stripping comments and whitespace.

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


def normalize(text):
    text = strip_comments(text)
    lines = [ln for ln in text.split('\n') if not ln.lstrip().startswith('#')]
    return re.sub(r'\s+', '', '\n'.join(lines))


def dist_section(path, name):
    text = read(path)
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
    for name in SOURCES:
        src = normalize(read('src/lib_json/' + name))
        flat = normalize(read('src-flat/json/' + name))
        dist = normalize(dist_section('dist/jsoncpp.cpp', 'src/lib_json/' + name))
        print('== src/lib_json/' + name)
        for label, other in (('flat', flat), ('dist', dist)):
            same = src == other
            print('   vs %-4s %s' % (label, 'SAME' if same else 'DIFF'))
            if not same:
                bad += 1
                print('   ' + first_diff(src, other).replace('\n', '\n   '))
    for name in HEADERS:
        src = normalize(read('include/json/' + name))
        flat = normalize(read('src-flat/json/' + name))
        dist = normalize(dist_section('dist/json/json.h', 'include/json/' + name))
        print('== include/json/' + name)
        for label, other in (('flat', flat), ('dist', dist)):
            same = src == other
            print('   vs %-4s %s' % (label, 'SAME' if same else 'DIFF'))
            if not same:
                bad += 1
                print('   ' + first_diff(src, other).replace('\n', '\n   '))
    print('DIFF_COUNT=%d' % bad)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
