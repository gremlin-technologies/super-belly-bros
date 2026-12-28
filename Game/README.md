# Game

The Unreal project, for Unreal Engine 5.9.

| Module | What it does |
| --- | --- |
| `SumoCore` | Builds the plain C++ in `/Core` for Unreal. No code of its own |
| `SumoNet` | Carries packets between two copies. For now a direct link over UDP |
| `SumoGame` | Builds the scene, runs matches and shows them |

## Controls for now

| Wrestler | Move | Belly button |
| --- | --- | --- |
| Left (red) | W A S D, or a controller's left stick | Space, or the bottom face button |
| Right (blue) | Arrow keys | Right Ctrl |

The belly button does nothing until SUMO-11. The top left corner shows the tick, ticks per
second and a number that must be the same on both copies of an online match.

Two copies can play each other: start one with `--host` and the other with
`--join <address>`. Each moves its own wrestler, with either half of the keyboard. See
`docs/unreal-builds.md`.

## How it's put together

There's no map or Blueprint. The game mode builds the ring, lights and camera in
Unreal's empty `/Engine/Maps/Entry` map when play starts.

`Sumo.uproject` turns off every engine plugin by default. Add one to its `Plugins` list
when the game needs it. Two are on because the engine's own settings expect them, and
packaging fails or warns without them: `Cascade` (old particle effects) and `ACLPlugin`
(animation compression).

To open it with an installed engine:

```sh
<engine>/Engine/Binaries/Linux/UnrealEditor "$PWD/Game/Sumo.uproject"
```

To run its tests without a screen:

```sh
<engine>/Engine/Binaries/Linux/UnrealEditor-Cmd "$PWD/Game/Sumo.uproject" \
  -ExecCmds="Automation RunTests Sumo.;Quit" -unattended -nullrhi -nosplash -stdout
```
