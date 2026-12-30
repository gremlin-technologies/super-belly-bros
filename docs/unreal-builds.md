# Unreal builds on GitHub

`.github/workflows/unreal.yml` compiles the game, runs its tests without a screen and
packages a Linux build, inside Epic's own build image on a free GitHub machine.

## When it runs

- When a pull request from this repo gets the `ready-for-review` label and touches the
  core, the game, tuning, art or the build itself. To run it again, take the label off
  and put it back.
- By hand: **Actions**, **Unreal**, **Run workflow**. This also takes another image tag.

## Playing it before anyone else does

The last job, **Play the packaged game**, starts the build eight times on a machine without a
graphics card, presses real keys to join, dress and fight, and fails when the game stops by itself.
Unreal's drawing code runs too, but a small Vulkan layer throws away everything that would be
drawn, so it can't say how anything looks. The build is there to download either way.

`Sumo.sym` in the package gives the functions in a crash log their names.

## One-time setup for the owner

1. On Epic's site, open **Account settings**, **Apps and accounts**, and link the GitHub
   account that owns this repo. Accept the Unreal Engine license there.
2. GitHub emails an invitation to join **EpicGames**. Accept it. It expires, so don't
   leave it long. To check, open `github.com/EpicGames/UnrealEngine`: a "not found" page
   means it hasn't worked yet.
3. On GitHub, open **Settings**, **Developer settings**, **Personal access tokens**,
   **Tokens (classic)**, and generate one with only `read:packages` ticked.
4. In this repo, open **Settings**, **Secrets and variables**, **Actions**, and add the
   token as a repository secret named `EPIC_GHCR_TOKEN`.
5. If the token belongs to another account than the repo's owner, add a repository
   variable `EPIC_GHCR_USER` with that account's name.

## Playing a build

1. Open the run and download **super-belly-bros-linux** from its artifacts.
2. Unpack the zip, then the `.tar.gz` inside it.
3. Run the `.sh` file in the `Linux` folder. It needs a graphics card with Vulkan drivers.

### Two to four players on one screen

Press the belly button to join. The first to join is P1. The match starts by itself
4 seconds after the last one is ready, and until then you can bump around. The first to
win three rounds wins the match. With three or four, the last one standing wins the round, and
whoever is out can jump on the bench with the belly button.

**Menu on a controller, Esc, or Backspace for the right half of the keyboard** leaves before a
match starts. During a match it pauses, with a menu to go on, start over, go back to the title
or quit. Nobody can join in the middle of a match. When it is over, someone new can press their
belly button, and everyone gathers in the ring again.

| Device | Move | Belly | Block |
| --- | --- | --- | --- |
| A controller | Left stick or D-pad | Bottom or left face button | Right or top face button, a shoulder button or a trigger |
| Left half of the keyboard | W A S D | Space | E or Left Shift |
| Right half of the keyboard | Arrow keys | Right Ctrl or Enter | / or Right Shift |

Hold belly to charge and let go to launch. Tap block just before someone hits you to block it,
or tap it with a direction to step out of the way. Right at them it stays a block. At the last
moment it is a perfect one, and the next press of belly is a full launch at once. A tap when
nothing comes leaves you open.

Three perfect blocks, dodges or bumps earn a mega belly. You grow by 30% and reach that much
further, and every launch goes 2.5 times as hard. Its 6 seconds start with your next launch. The
little bursts under your score fill in as you earn them, and run out with it.

Every hit you take makes the next one send you further, until the next round. Clean hits and perfect
timing cost you nothing.

Any of these work together. A keyboard has room for two, so a third and a fourth player need
controllers. If a controller comes unplugged, the match waits until it's
back or until someone presses the belly button on another device. The menu can also go on
without that player.

### Changing the feel

All of this works while you play.

- **F2, or View on a controller:** the next preset: `bouncy`, `no-blocks`,
  `no-mega`, `ridiculous`, `roomy` and `soft`, and then the values without a preset. `roomy` is the
  standard feel in a wider ring, for longer rounds. `no-mega` is the standard feel
  without mega bellies, and `no-blocks` is the one without the second button.
- **F1 or Tab:** a slider for every value. Hover over one to see what it does. **Save** keeps
  your values as a preset of your own, and **Copy** gives you the changes as text for an issue.
- **A text editor:** the files are in `Sumo/Tuning`. The game picks up a saved file right
  away, or says on the screen what's wrong with it.

### Two copies against each other

Run these in the `Linux` folder, in two terminals. It works on one machine or on two in the
same home network. Across the internet it needs an open port, until milestone 5.

```sh
./Sumo.sh --host
./Sumo.sh --join 127.0.0.1
```

Use the host's own address instead of `127.0.0.1` when it's another machine. The host plays
the left wrestler. The match waits until both copies are there, and the hash in the corner
has to be the same on both for the same tick.

Every build checks this by itself: two copies play 10,000 scripted ticks, and the run fails
when their hashes differ.

### Without the models

`./Sumo.sh --plain` leaves out everything from `Art/`. Both play exactly the same.

### Taking a picture

`./Sumo.sh --picture /full/path/picture.png` saves the screen after one second and quits.
Add `--arena Cookie` for the glass of milk, whatever was picked while dressing, and `--scripted --players 4` for
four wrestlers who move by script.
GitHub can't take pictures itself yet. `decisions.md` says why.

This repo is public, so anyone signed in to GitHub can download a build while it's kept,
14 days.

## When the image version changes

The tag is pinned in the workflow. A wrong tag stops the run in seconds and lists the
newest ones. Stay away from `5.8.1`: other developers report that its image unpacks to a
file of about 1 TB.

## If it doesn't fit

If the image doesn't fit or runs aren't dependable after three tries, the fallback is a
private repo with a runner on the owner's machine. Never add a runner of our own while
the repo is public: a stranger's pull request could run code on it.
