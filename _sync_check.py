# -*- coding: utf-8 -*-
"""Normalize C++ sources (strip comments/whitespace) and compare copies."""
import re
import sys

def strip_comments(text: str) -> str:
    out = []
    i, n = 0, len(text)
    state = 'code'  # code, line_comment, block_comment, string, char
    while i < n:
        c = text[i]
        if state == 'code':
            if c == '/' and i + 1 < n and text[i+1] == '/':
                state = 'line_comment'; i += 2; continue
            if c == '/' and i + 1 < n and text[i+1] == '*':
                state = 'block_comment'; i += 2; continue
            if c == '"':
                state = 'string'; out.append(c); i += 1; continue
            if c == "'":
                state = 'char'; out.append(c); i += 1; continue
            out.append(c); i += 1; continue
        if state == 'line_comment':
            if c == '\n':
                state = 'code'; out.append(c)
            i += 1; continue
        if state == 'block_comment':
            if c == '*' and i + 1 < n and text[i+1] == '/':
                state = 'code'; i += 2; continue
            i += 1; continue
        if state == 'string':
            if c == '\\':
                out.append(text[i:i+2]); i += 2; continue
            out.append(c); i += 1
            if c == '"':
                state = 'code'
            continue
        if state == 'char':
            if c == '\\':
                out.append(text[i:i+2]); i += 2; continue
            out.append(c); i += 1
            if c == "'":
                state = 'code'
            continue
    return ''.join(out)

def normalize(text: str) -> str:
    text = strip_comments(text)
    # drop preprocessor lines (includes differ between copies by design)
    lines = [ln for ln in text.split('\n') if not ln.lstrip().startswith('#')]
    text = '\n'.join(lines)
    text = re.sub(r'\s+', '', text)
    return text

def read(path: str) -> str:
    with open(path, 'rb') as f:
        data = f.read()
    for enc in ('utf-8', 'gbk', 'latin-1'):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            continue
    return data.decode('latin-1')

def dist_section(path: str, name: str) -> str:
    text = read(path)
    begin = text.index('Beginning of content of file: ' + name)
    begin = text.index('\n', begin)
    end = text.index('End of content of file: ' + name)
    return text[begin:end]

def diff_summary(a: str, b: str) -> str:
    """Return first difference context."""
    m = min(len(a), len(b))
    i = 0
    while i < m and a[i] == b[i]:
        i += 1
    if i == len(a) and i == len(b):
        return ''
    ctx = 120
    sa = a[max(0, i-ctx):i+ctx]
    sb = b[max(0, i-ctx):i+ctx]
    return f'first diff at char {i} (lenA={len(a)}, lenB={len(b)})\n  A: ...{sa}...\n  B: ...{sb}...'

pairs = [
    ('src/lib_json/json_tool.h', 'src-flat/json/json_tool.h', 'src/lib_json/json_tool.h'),
    ('src/lib_json/json_reader.cpp', 'src-flat/json/json_reader.cpp', 'src/lib_json/json_reader.cpp'),
    ('src/lib_json/json_value.cpp', 'src-flat/json/json_value.cpp', 'src/lib_json/json_value.cpp'),
    ('src/lib_json/json_writer.cpp', 'src-flat/json/json_writer.cpp', 'src/lib_json/json_writer.cpp'),
    ('src/lib_json/json_valueiterator.inl', 'src-flat/json/json_valueiterator.inl', 'src/lib_json/json_valueiterator.inl'),
]

for master, flat, distname in pairs:
    nm = normalize(read(master))
    nf = normalize(read(flat))
    nd = normalize(dist_section('dist/jsoncpp.cpp', distname))
    print(f'== {master}')
    print(f'  master vs flat: {"SAME" if nm == nf else "DIFF"}')
    if nm != nf:
        print('   ', diff_summary(nm, nf).replace('\n', '\n    '))
    print(f'  master vs dist: {"SAME" if nm == nd else "DIFF"}')
    if nm != nd:
        print('   ', diff_summary(nm, nd).replace('\n', '\n    '))

print('== headers ==')
hdrs = ['version.h', 'allocator.h', 'config.h', 'forwards.h', 'json_features.h',
        'value.h', 'reader.h', 'writer.h', 'assertions.h']
for h in hdrs:
    nm = normalize(read('include/json/' + h))
    nf = normalize(read('src-flat/json/' + h))
    nd = normalize(dist_section('dist/json/json.h', 'include/json/' + h))
    r1 = 'SAME' if nm == nf else 'DIFF'
    r2 = 'SAME' if nm == nd else 'DIFF'
    print(f'== include/json/{h}: master vs flat {r1}, master vs dist {r2}')
    if nm != nf:
        print('   flat:', diff_summary(nm, nf).replace('\n', '\n    '))
    if nm != nd:
        print('   dist:', diff_summary(nm, nd).replace('\n', '\n    '))
