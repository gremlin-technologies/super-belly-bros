# Super Belly Bros (working title)

An arcade sumo game. Two round wrestlers charge up and bounce each other out of the
ring, belly first, first to three rounds, two to four players on one screen. Online comes later.

## Where context lives

- `docs/decisions.md`: what is settled, what is a default, what is open. **Read it
  first; it wins over anything older.**
- `docs/spec.md`: the design: match rules, bounce feel, netcode, model pipeline,
  milestones. A snapshot of the owner's design doc.
- `docs/unreal-builds.md`: how the game gets compiled, tested and packaged on GitHub.
- GitHub issues: the backlog. Issue number equals ticket number (`SUMO-12` is #12).

Keep this file under 150 lines. History belongs in `docs/decisions.md`, not here.

## Folders

- `Core/`: the bounce, match rules and rollback. Plain C++17, no Unreal.
- `Game/`: the Unreal project. Reads input, shows the match, carries packets.
- `Tuning/`: every value that changes feel, as text.
- `Art/`: Blender scripts, their exports and preview pictures.
- `docs/`: spec and decisions.
- `tools/`: scripts. `tools/ci/` is what the GitHub workflows call.

## Rules the code must keep

1. **`Core` never uses `float`, `double` or anything from Unreal.** Use the fixed-point
   types. Two machines must get the same result from the same inputs.
2. **`Core` is a pure function of state, inputs and tuning.** No clock, no global state,
   no unseeded random, no pointer or container order that can change a result. Draw one
   random number per statement, since compilers may order two draws differently.
3. **Unreal reads the match state and never writes it.** Squash, camera, sound and
   particles are for show. Turning them off must not change a state hash.
4. **Outcome values live in `Tuning/`,** not in code. Both players must run the same ones.
5. **No undefined behavior.** Signed overflow and out-of-range shifts differ between
   compilers. Widen to 64 bits first.
6. **Hash state field by field,** never as raw bytes.
7. **Keep work in text.** No Blueprints. A new binary file (`.uasset`, `.umap`) needs a
   reason in the pull request.

## Working rules

- **The queue.** Build open issues labelled `queued`, lowest number first, once every
  issue on their "Build after" line is merged. Skip `blocked`. An `owner` label means
  part of the ticket is the owner's.
- **One ticket, one pull request.** Branch `sumo-NN-short-name`, title `SUMO-NN: ...`.
  The body starts with `Closes #N` and copies the ticket's "Done when" list, each item
  ticked with how it was checked. Say plainly what wasn't checked.
- **Never push to `main` and never merge your own pull request.** Label it
  `ready-for-review` when its checks are green. That label also starts the Unreal build
  when the change touches the game, and that build has to pass before a merge. After
  another push, take the label off and put it back to build the new code. The reviewer
  merges it, or labels it `changes-requested`; fix those before starting anything new.
- **The reviewer merges when** checks are green, the ticket's list is met and this file
  is followed.
- **Only the owner merges** changes to `.github/workflows/` and `tools/ci/`. Label them
  `owner-merge`. The reviewer still reviews them.
- **`needs-feel`:** the change ships as a named preset and the default stays as it was.
  The owner picks at the next playtest.
- **`needs-art`:** nothing merges on looks without the owner's `art-approved` label.
- **Playtest gates.** Each milestone ends in a `playtest` issue that only the owner
  closes. Don't build the next milestone before that.
- **Don't decide design questions silently.** Pick the default that is easiest to undo,
  add it to `docs/decisions.md` in the same pull request, and say so in the body.
- **No secrets in the repo,** and never use `pull_request_target`.
- **No engine files.** Never commit, cache or upload Unreal Engine files.
- **No personal names** in code, docs, commits, issues or pull requests. Write "the
  owner" or "Gremlin Technologies".
- **No licensed packs or copied art, sound or characters.** Everything here is made for
  this game.
