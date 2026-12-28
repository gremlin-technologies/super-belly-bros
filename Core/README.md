# Core

The bounce, match rules and rollback, in plain C++17 with no Unreal code. It needs only
CMake 3.20 and a compiler.

```sh
cmake -S Core -B build/core
cmake --build build/core
ctest --test-dir build/core --output-on-failure
```

Add `-DSUMO_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug` to catch undefined behavior and memory
mistakes (GCC or Clang).

| File | What it holds |
| --- | --- |
| `include/sumo/Fixed.h` | Whole-number math, with a defined result for every input |
| `include/sumo/Vec2.h` | Positions and speeds on the ring floor |
| `include/sumo/Random.h` | Random numbers that are the same everywhere |
| `include/sumo/Sim.h` | The match state, `Step` and `HashState` |
| `include/sumo/KnownHashes.h` | Hashes that every build must reproduce, Unreal's included |

The build stops when `include` or `src` uses floating point, a block comment, a raw
string, or a file that isn't `.h`, `.cpp` or `.inl`. Each of those could hide a float.

`sumo_hashes` runs a scripted match and prints a hash every 100 ticks. Every push builds
it with GCC, Clang and MSVC, and the check fails when one prints something different.
