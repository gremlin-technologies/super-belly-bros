# Decisions

Newest first. This file wins over anything older, including `spec.md`.
**Settled** means the owner decided it. **Default** means the plan picked it and the
owner can still change it.

## 2026-12-28: Walking (SUMO-06)

### Defaults

- **The rope is a wall for now.** Wrestlers slide along it until SUMO-13 adds ring-outs.
  They also walk through each other until SUMO-12 adds the belly hit.
- **Walking closes a fixed share of the gap to the wanted speed each tick.** One number,
  `grip`, sets both how fast they get going and how far they slide.
- **What you see is up to one tick behind the match,** 17 ms, so motion is smooth on
  any screen.
- **Unreal's plain input classes,** not Enhanced Input. SUMO-14 can change that when it
  hands out devices.

## 2026-12-28: Starting point

### Settled

- An arcade sumo game: quick, funny, best of three, two players bouncing each other
  out of the ring with their bellies. Fun over realism.
- Online from day one.
- Unreal Engine with C++, and models made with Claude and Blender.
- Work runs from GitHub issues, with regular check-ins where the owner plays and
  adjusts design and gameplay.
- Building started with milestone 0. Later milestones wait for the playtest before them.

### Defaults

- **Our own bounce code decides every hit.** It is plain C++ with whole-number math, so
  the same inputs give the same result on every machine. Unreal's physics is only for
  things that can't change a match. Ruled out: Unreal's networked physics (needs one
  side in charge, and colliding objects get harder with speed and lag) and Mover (still
  experimental).
- **Rollback, player to player.** No game servers.
- **Unreal 5.9,** pinned to one exact version. Fallback: the last 5.8 release.
- **The simulation runs at 60 ticks a second.**
- **No art before the gray capsules are fun.** The gate is the playtest after milestone 1b.
- **No Blueprints at first,** and as few binary files as possible.
- **Unreal builds run on GitHub's free machines,** which depends on this repo being
  public. Untested until SUMO-05. Fallback: a private repo with a runner on the owner's
  machine. Never attach a self-hosted runner while the repo is public.

### Open for the owner

- Same-screen play as well as online. Suggested: yes, from milestone 1a.
- Which platforms ship first. Suggested: Windows and Linux. Windows builds need a
  Windows PC with Unreal, because Epic's Linux image can't compile C++ for Windows.
- The final name. The repo name is a working title.
