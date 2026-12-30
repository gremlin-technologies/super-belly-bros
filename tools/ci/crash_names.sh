#!/usr/bin/env bash
# Throwaway, never merge. Names the functions of a crash. Prints names and line numbers only,
# never the engine's code.
set -uo pipefail
py=$(command -v python3 || find "$UNREAL/Engine/Binaries/ThirdParty/Python3/Linux/bin" -name 'python3*' | head -1)
"$py" - "$UNREAL/Engine/Source/Runtime" <<'P'
import re, sys, pathlib
root = pathlib.Path(sys.argv[1])
word = re.compile(r'[A-Za-z_]\w+')
want = re.compile(r'MorphVertexBuffer|DoubleBuffer|ReadingIndex|RevisionNumber|bMorphTarget|ActiveMorph')
define = re.compile(r'^(?:\t)?[\w:<>,&*~ ]*?([\w:~]+)\([^;]*$')
def spans(lines):
    # Each function's name, first and last line, by its braces.
    depth, start, name, last = 0, None, None, ('', 0)
    for n, raw in enumerate(lines, 1):
        s = re.sub(r'//.*|"[^"]*"', '', raw)
        m = define.match(s)
        if m and depth <= 1 and not s.strip().startswith(('if', 'for', 'while', 'switch', 'else', '#', 'return')):
            last = (m.group(1), n)
        for c in s:
            if c == '{':
                depth += 1
                if name is None and last[0]:
                    name, start, base = last[0], last[1], depth
                    last = ('', 0)
            elif c == '}':
                if name is not None and depth == base:
                    yield name, start, n
                    name = None
                depth -= 1
for path in list(root.glob('Engine/Private/SkeletalRenderGPUSkin.cpp')) + list(root.glob('Engine/Private/SkeletalRender.cpp')) + list(root.glob('Engine/Private/GPUSkinVertexFactory.cpp')):
    lines = path.read_text(errors='replace').splitlines()
    if not any(want.search(l) for l in lines): continue
    print('FILE', path.name)
    for name, a, b in spans(lines):
        text = [re.sub(r'//.*', '', l) for l in lines[a-1:b]]
        hits = [a + i for i, l in enumerate(text) if want.search(l)]
        inside = path.name == 'SkeletalRenderGPUSkin.cpp' and a <= 337 <= b
        if not hits and not inside: continue
        print(('>>> ' if inside else '') + name, a, b, 'at', hits[:30])
        if True:
            for at in range(0, len(text), 12):
                seen = []
                for l in text[at:at + 12]:
                    for w in word.findall(l):
                        if w not in seen: seen.append(w)
                print('    names', a + at, ' '.join(seen))
P
grep -rnoE 'r\.RenderCommandPipe[A-Za-z.]*|r\.MorphTarget\.[A-Za-z.]*' "$UNREAL/Engine/Source/Runtime" --include=*.cpp | sed "s#$UNREAL##" | sort -u | head -40
