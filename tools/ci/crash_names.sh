#!/usr/bin/env bash
# Throwaway, never merge. Names the functions of a crash. Prints names and line numbers only,
# never the engine's code.
set -uo pipefail
bin="$PWD/Game/Binaries/Linux"
ls -la "$bin"
sym=$(find "$UNREAL" -name 'llvm-symbolizer*' -type f 2>/dev/null | head -1)
[ -n "$sym" ] || sym=$(command -v llvm-symbolizer addr2line | head -1)
echo "symbolizer: $sym"
addresses="3a8d3c8 7bace35 738f544 7bad9af 7bae3b6 7bda575 7bda34d 37534eb 375511e 3733143 37350ef 37359d9 39e09ee 39b78d2 391eaed"
for a in $addresses; do
  echo "== 0x$a"
  if [[ "$sym" == *symbolizer* ]]; then "$sym" --obj="$bin/Sumo" --functions=linkage --demangle --inlines "0x$a" | sed "s#$UNREAL##"
  elif [ -n "$sym" ]; then "$sym" -Cfie "$bin/Sumo" "0x$a"; fi
done
nm=$(find "$UNREAL" -name 'llvm-nm*' 2>/dev/null | head -1); nm=${nm:-$(command -v nm)}
echo "nm: $nm"
if [ -n "$nm" ]; then
  "$nm" -nC "$bin/Sumo" 2>/dev/null | grep -i ' t ' > /tmp/names || true
  for a in $addresses; do awk -v want="$(printf '%016x' $((16#$a)))" '$1 > want {print "nearest " want " " last; exit} {last=$0}' /tmp/names; done
fi
py=$(command -v python3 || find "$UNREAL/Engine/Binaries/ThirdParty/Python3/Linux/bin" -name 'python3*' | head -1)
"$py" - "$UNREAL/Engine/Source/Runtime" <<'P'
import re, sys, pathlib
root = pathlib.Path(sys.argv[1])
word = re.compile(r'[A-Za-z_]\w+')
want = re.compile(r'MorphVertexBuffer|DoubleBuffer|ReadingIndex')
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
for path in list(root.glob('Engine/Private/SkeletalRender*')) + list(root.glob('Engine/Private/GPUSkin*')) + list(root.glob('Engine/P*/*GPUSkin*')):
    lines = path.read_text(errors='replace').splitlines()
    if not any(want.search(l) for l in lines): continue
    print('FILE', path.name)
    for name, a, b in spans(lines):
        text = [re.sub(r'//.*', '', l) for l in lines[a-1:b]]
        hits = [a + i for i, l in enumerate(text) if want.search(l)]
        inside = path.name == 'SkeletalRenderGPUSkin.cpp' and a <= 337 <= b
        if not hits and not inside: continue
        print(('>>> ' if inside else '') + name, a, b, 'at', hits[:30])
        if 'Pool' in name or inside or (b - a) < 45:
            seen = []
            for l in text:
                for w in word.findall(l):
                    if w not in seen: seen.append(w)
            print('    names:', ' '.join(seen))
P
grep -rnoE '^\+?(TargetedRHIs|.*Bindless[A-Za-z]*)=[A-Za-z0-9_]*' "$UNREAL/Engine/Config" --include='*.ini' | sed "s#$UNREAL##" | head -60
