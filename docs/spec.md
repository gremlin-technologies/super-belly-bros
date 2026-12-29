# Sumo belly-bounce game: design spec and milestones

This is a snapshot of the owner's design doc, taken December 28, 2026. The doc is
the live version. Where this file and `decisions.md` differ, `decisions.md` wins.
In here, "you" is the owner.

Round wrestlers charge up, launch belly first and try to bounce each other out of the ring, first to three rounds, two to four players on one screen. Online play comes later, and the code is built so it can. The plan puts the bounce in a small, plain C++ core that Claude can test in seconds, and lets Unreal draw it.

Choices still open are listed in [decisions.md](decisions.md).

## The game

A round should take 10 to 20 seconds, and a rematch should be one button away. With bots, a round now takes about 9 seconds with two players, 16 with three and 21 with four.

### Controls: a stick and two buttons

- **Move:** waddle around the ring. It's slow, with a little slide.
- **Hold the button:** the belly swells as you charge, and you slow to about a third of your speed.
- **Let go:** you launch belly first where the stick points, with a small aim assist toward the other wrestler. A tap is a short bump.
- **Perfect bump:** let go just before the other belly lands and you send most of the hit back.
- **Tap the second button to block:** a launch that lands just after the tap sends you back only a little, and the launcher bounces off you.
- **Tap it with a direction to sidestep:** you take a quick step that way, and launches go past you. Right at them it's a block.
- **At the last moment it's perfect:** you don't move at all, or they stumble on toward the edge, and your next press of the belly button is a full launch at once.

The risk is built in. A full charge that misses carries you toward the edge, and a tap when nothing comes leaves you open for a quarter of a second.

### Match rules

- **First to three:** the last one standing wins the round, and the first to win three rounds wins the match, however many play.
- **Ring-out:** you're out of the round when the middle of your body crosses the rope.
- **Teeter:** at low speed on the rope you windmill your arms for a moment and can still save yourself. A hard hit skips it.
- **Both out:** whoever crossed last wins. If it's the same instant, replay the round.

### Mega belly

- **Earning it:** three perfect blocks, dodges or bumps, in any mix. Each one fills in a little burst under your score. The count stays from round to round and starts over with a new match. Plain hits don't count.
- **Seeing it coming:** the whole wrestler grows by 30% in a quarter of a second and gets a much bigger belly, with a silly face, so everyone knows. They reach that much further too.
- **Using it:** the 6 seconds start with your first launch, and every launch until then goes 2.5 times as hard. A new round ends it, but one you haven't used yet stays.
- **Living with it:** a sidestep dodges it, and a perfect block or bump sends all of it back.
- **Turning it off:** press F2, or View on a controller, until it says `no-mega`.

### What stops a stalemate

1. **Damage:** every hit you take makes the next one send you further, and you look more beat up. Behind the scenes it is a percentage. It starts over with every round, and there is no number on the screen.
2. **Shrinking ring:** after 15 seconds with two players, 23 with three and 31 with four, the edge shakes and drops piece by piece until someone falls.

### Close neighbors

[Circle of Sumo: Online Rumble](https://store.steampowered.com/app/1181790/Circle_of_Sumo_Online_Rumble/) is the one to play first: free, online, up to four players, 92% positive from about 1,000 reviews. [Sumo Fumble](https://store.steampowered.com/app/4357300/Sumo_Fumble_Physics_Party/) is a newer couch game with floppy physics and no online play listed. The opening here is one very good belly bounce, for up to four players and just as good with two.

## Bounce feel

The bounce is designed, not simulated: a short formula decides each hit, and everything you see and hear exaggerates it. That is how Smash Bros. treats a hit, and it's what makes the result tunable.

### What happens in one hit

1. **Contact:** the game measures how fast the two bellies are closing and who brought the speed.
2. **Hit pause:** both wrestlers freeze for 3 to 11 frames, longer for bigger hits. Smash does the same, [up to 30 frames](https://ssbwiki.com/Hitlag).
3. **Squash:** during the pause the bellies flatten against each other and the camera punches in.
4. **Launch:** both fly apart. The wrestler who drove the hit keeps more ground, and damage makes the knock harder: at 50% it is half as hard again, and sends you more than twice as far.
5. **Stun:** the one who got hit has no control for a moment and skids.
6. **Settle:** the belly jiggles like a spring until it calms down.

### Values you can change while the game runs

They live in one text file that reloads on save. The standard feel is halfway between the first build you played and its bouncy preset, as you asked after that playtest, with damage on top since then. The really silly range is earned with three perfects.

| Value | Start | Turn it up for |
| --- | --- | --- |
| Walk speed | 4.2 m/s | A faster, more slippery game |
| Launch speed, tap to full charge | 3.3 to 9.5 m/s | Bigger commitment and bigger misses |
| Time to full charge | 0.7 s | More reading of the other player |
| Bounce strength | 0.55 × closing speed | Longer flights |
| Smallest pop | 2.1 m/s | Funnier light bumps |
| Damage per hit | 2.5% per m/s of knock, so about 22% for a full launch | Shorter rounds |
| Stun | 0.04 s per m/s of launch | More helpless skidding |
| Hit pause | 3 to 11 frames | Heavier hits |
| Perfect bump window | 5 frames | An easier counter |
| Teeter window | 36 frames | More last-second saves |
| Belly spring and damping | set in milestone 1 | More jiggle |
| Camera punch, shake and sound layers | set in milestone 1 | More drama |

The first ten change the outcome, so both players must run the same numbers and the game checks that when they connect. Jiggle, camera and sound are only for show and can differ.

### Who does the physics

| Approach | Fits online belly bumps? | Verdict |
| --- | --- | --- |
| Our own small bounce code | Yes. The same button presses give the same result on both computers | **Use this** |
| Unreal's Chaos physics with its networked rewind | Partly. It needs one side in charge, is built by hand in C++, and [Epic says](https://dev.epicgames.com/documentation/en-us/unreal-engine/networked-physics-overview) colliding objects get harder with speed and lag | Only for harmless extras like flying sand |
| Unreal's Mover system | Not yet. [Epic still calls it experimental](https://dev.epicgames.com/documentation/unreal-engine/mover-in-unreal-engine) | Skip |

## Online play

This is milestone 5. Local play comes first, and the plan below is why the code is already built for it.

Use rollback, the method modern fighting games use. The two computers swap only button presses, each guesses the other's next press, and when a guess is wrong the game rewinds a few frames and replays them.

### Why it fits

- **Your own moves feel instant.** A server in charge would add its round trip to every bump.
- **The whole match is tiny.** Two bodies take 76 bytes, so rewinding is nearly free.
- **No game server to rent.** The players connect to each other.

### What a quick test showed

I wrote a small version of the bounce and ran two simulated players through 10 minutes of play at five lag levels. All 72,000 frames per level matched, with two compilers and two optimization settings.

| Round trip | Packets lost | Typical rewind | Biggest rewind | 95% of position corrections are under |
| --- | --- | --- | --- | --- |
| 66 ms | 0% | 1 frame | 1 frame | 0.12 m |
| 100 ms | 2% | 2 frames | 3 frames | 0.17 m |
| 166 ms | 5% | 4 frames | 6 frames | 0.43 m |
| 266 ms | 5% | 7 frames | 10 frames | 0.73 m |

Up to about 100 ms it should feel clean. Past 150 ms you'd see wrestlers jump, so matchmaking should prefer nearby players. The test used scripted players on one Linux machine, so Windows and real internet are still unproven.

### Finding each other, dropping out, and cost

| Topic | Plan |
| --- | --- |
| Playing a friend | A short room code, from milestone 5 |
| Playing a stranger | Quick match, from milestone 6 |
| Connecting | [Epic Online Services](https://onlineservices.epicgames.com/multiplayer): it connects home networks directly, and [passes traffic through a relay when it can't](https://github.com/Majik-Gaming/majik.client/issues/104) |
| Sign-in | None while testing, then the player's Steam account at release |
| A player drops | Pause and wait up to 10 seconds. If they don't return, the other player wins the match |
| Both drop, or nobody has won a round | The match doesn't count |
| Cheating | Friends only at first. No rankings until there's a way to check results |
| Running cost | $0 for matches: Epic lists the service with no hosting fee or royalty |

I found no published cap on relay traffic, so check that before a big launch.

## How the code fits together

```text
 Tuning files (text) --> Bounce core <-- Rollback      plain C++, no Unreal
        ^                     |              ^
--------|---------------------v--------------|----------------------------
  Menus and tuning        The show     Input and network      Unreal (C++)
```

The top row builds and tests without Unreal, so Claude gets an answer in seconds and Unreal builds stay for things you look at.

- **Engine:** Unreal 5.9, released December 10, pinned to one exact version. If its build image gives trouble, use the last 5.8 release.
- **Folders:** `Core` (bounce and rollback), `Game` (the Unreal project), `Tuning` (text values), `Art` (Blender scripts and previews), `docs`.
- **Unreal modules:** `SumoCore` wraps the core, `SumoGame` runs matches and the show, `SumoNet` carries packets.

### Keeping work in text

Unreal saves most editor work as binary files that Claude can't review line by line, so the plan avoids making them.

| Piece | Where it lives |
| --- | --- |
| Rules, camera, menus, belly jiggle | C++ |
| Tuning values and arena layout | Text files |
| Ring, lights and wrestlers in the level | Placed by C++ in one nearly empty map |
| Models, sounds and materials | Source files plus an import script that rebuilds the Unreal files |
| Blueprints | None at first. Allowed later for one-off visual work you do by hand |

## Models with Claude and Blender

Claude writes a Blender script for each model, and the script is the source, so changing a belly means changing a number. I tried it here: one script built a rough wrestler with bones and a belly-squash shape, exported it for Unreal and rendered a preview in about 10 seconds, with no screen attached.

### Style

Silly people from a child's drawing: a blocky head on a neck, a huge belly, thin arms, chunky shoes and big faces, with clothes in the player's color. The two must read apart at a glance from the match camera. The comedy comes from the physics, never from mocking sumo or the people who do it.

### The path from Blender to Unreal

| Step | Rule |
| --- | --- |
| Blender | 5.3, pinned, run as a script |
| Size | Centimeters, about 200 tall, feet at zero, facing Blender's -Y |
| Bones | One shared skeleton for every wrestler, about 20 bones, plus one for the belly |
| Belly | Two shapes, `belly_squash` and `belly_bulge`, driven by the game |
| Export | FBX, at scale 1.0, no extra end bones |
| Names | `SK_` for wrestlers, `SM_` for props, `M_` for materials |
| Import | An Unreal script. Unproven until its milestone 3 ticket runs |

FBX is the safer choice for characters with bones, and glTF is fine for props.

### How you approve a model

1. Claude opens a pull request with a preview sheet: front, side, back, full squash, and the match-camera view.
2. A script checks size, triangle count, bone names and shapes.
3. You add `art-approved`, or comment with what to change. Nothing merges on looks alone without you.

## What Claude can do on its own

Claude can build and test the bounce, the netcode and the models unattended. Unreal is the weak spot: Claude's own workspace can't hold the engine, so those builds run on GitHub and take far longer.

| Work | Where it runs | Confidence |
| --- | --- | --- |
| Bounce and rollback code, with tests | Claude's workspace, in seconds | Tried here, works |
| Blender models and previews | Claude's workspace, in seconds | Tried here, works |
| Compile Unreal, run tests without a screen, package a Linux game | GitHub's free machines, using Epic's build image | [Others do this](https://github.com/sniff-yt/unreal-relay), but I couldn't try it without your Epic access |
| Screenshots from the running game | GitHub, with software drawing | Unproven. One early ticket finds out |
| Windows build | A Windows PC with Unreal | Epic's image is Linux only, and its Wine version [doesn't compile C++](https://forums.unrealengine.com/t/building-windows-projects-in-a-container/2650463) |
| Judging whether it's fun | You | Nobody else can |

### Why the repo choice matters

- **Public:** Epic's 5.8 image is about 24 GB to download and 57 GB unpacked. One project that runs it on GitHub's free public machines reports 30 to 90 minutes a build.
- **Private:** the same project found the image doesn't fit GitHub's private machines. You'd run the builder on your Linux box, with about 150 GB free to be comfortable.
- **Don't mix them:** GitHub says your own runner [should almost never serve a public repo](https://docs.github.com/en/actions/reference/security/secure-use), since a stranger's pull request could run code on your machine.

If the GitHub route fails its first ticket, go private with a runner on your box.

### Setup only you can do

- [ ] Link your GitHub account to an Epic Games account and accept Unreal's license.
- [ ] Create a classic GitHub token that can only read packages, and save it in the repo as the secret `EPIC_GHCR_TOKEN`.
- [ ] Merge the two pull requests that add the build workflows ([#3](https://github.com/gremlin-technologies/super-belly-bros/issues/3) and [#5](https://github.com/gremlin-technologies/super-belly-bros/issues/5)).
- [ ] Before milestone 5, create the game in Epic's developer portal.

### Your computer

Playing a build needs only a graphics card with current Vulkan drivers. The full editor is optional: [Epic recommends](https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-requirements-for-unreal-engine) 32 GB of memory and an RTX 2080-class card, and [one user measured](https://forums.unrealengine.com/t/storage-required-to-install-unreal-engine-5-8-1/2740177) a 39 GB download that unpacks to about 70 GB.

### What Unreal costs

Nothing until a game has earned $1 million over its life, then [5% of revenue](https://www.unrealengine.com/eula/unrealengine) above that. Paid seats start only when a company makes $10 million a year. Steam charges [$100 per game](https://partner.steamgames.com/doc/gettingstarted/appfee), credited back after $1,000 in sales.

## Milestones

Each milestone ends with something you play, and the next one's tickets wait until you've said what to change. Art runs alongside the gameplay, as you decided on December 28 after playing the couch match.

| Milestone | You play or look at | You judge | What may change |
| --- | --- | --- | --- |
| **0. It runs** (passed December 28) | A Linux build with two capsules on a disc, moving in step on two copies | Does it start on your machine? Is getting a build easy? | Build setup, engine version |
| **1. First bounce** (passed December 28) | Two gray capsules on one screen, with charge, launch, hit pause, squash and one thud sound, and sliders for the feel | Do you laugh? Do you want another go? | Every bounce value, the one-button idea |
| **2. Couch match** (played December 28, one more round on the feel) | A full match for two to four on one couch: title screen, joining with controllers, first to three rounds, round clock, shrinking ring, blocks and sidesteps, and a mega belly to earn | Round length, the shrinking ring, blocking and dodging, the mega belly, how two compares with four, learning it with no instructions | Rules, timer, controls, screens |
| **3. The look** | One finished wrestler, a ring, camera work and real sound | Style, telling the players apart, and whether big hits read clearly | Art direction, belly motion, camera |
| **4. Reasons to replay** | Four different wrestlers and more to do on one couch, with power-ups if mega belly isn't enough | Do wrestlers feel different but fair? What's missing? | Wrestler traits, what to cut |
| **5. Online** | The finished match against a friend in another house, joined by room code | Where lag stops feeling fair, and whether drops make sense | Input delay, how corrections are hidden, whether rollback stays |
| **6. Ready for strangers** | A Steam test build with settings, controller prompts and crash reports, and a try of Steam Remote Play Together, where a friend joins your couch match from another house | Would you hand this to someone you don't know? | Launch scope, price, platforms |

**The gate after 2:** passed on December 28. Gameplay only needs adjustments now, so the art goes ahead while they happen.

## How the tickets flow

The [backlog](https://github.com/gremlin-technologies/super-belly-bros/milestones) holds the tickets, with plain outlines for what comes later. Tickets get the `queued` label one milestone at a time, when the owner says to start. The mailgoose loop carries over: `queued` issues are built lowest number first, a separate reviewer checks each pull request, and nobody merges their own. Three things are new because a reviewer can't judge fun or looks.

- **Playtest gates:** each milestone ends in one `playtest` issue for you, with a build link and three or four questions. Tickets for the next milestone aren't marked `queued` until you close it, and your notes become tickets first.
- **`needs-feel`:** a change to feel ships as a named preset you can switch to in the game. The reviewer can merge it because the default doesn't change until you pick it.
- **`needs-art`:** the reviewer checks the script and the numbers, then waits for your `art-approved`.

### Two speeds of checks

- **Every push:** the plain C++ core, on Linux and Windows compilers, plus model checks.
- **When a pull request is ready for review and touches Unreal:** the full Unreal build and its tests, with a playable build attached.

You still merge anything that touches the build workflows or scripts. As in mailgoose, the repo names only Gremlin Technologies.

## Sources

Read December 28, 2026. Build sizes and times, and the connection details for Epic Online Services, come from other developers' write-ups, because Epic's own pages didn't give them or didn't load.

- Unreal: [5.9 release](https://www.unrealengine.com/news/unreal-engine-5-9-is-now-available), [license](https://www.unrealengine.com/eula/unrealengine), [networked physics](https://dev.epicgames.com/documentation/en-us/unreal-engine/networked-physics-overview), [Mover](https://dev.epicgames.com/documentation/unreal-engine/mover-in-unreal-engine), [Linux requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-requirements-for-unreal-engine), [command-line tests](https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine), [build image access](https://dev.epicgames.com/documentation/unreal-engine/quickstart-guide-for-using-container-images-in-unreal-engine)
- Building without your machine: [Unreal on GitHub's free runners](https://github.com/sniff-yt/unreal-relay), [Unreal tests in Epic's image](https://forums.unrealengine.com/t/unreal-tests-on-github-actions-with-test-reporter/2763115), [Windows builds in containers](https://forums.unrealengine.com/t/building-windows-projects-in-a-container/2650463), [GitHub on self-hosted runners](https://docs.github.com/en/actions/reference/security/secure-use)
- Online: [how rollback works](https://words.infil.net/w02-netcode-p5.html), [Epic Online Services](https://onlineservices.epicgames.com/multiplayer), [a developer's tests of its relay](https://github.com/Majik-Gaming/majik.client/issues/104)
- Feel and art: [hit pause in Smash Bros.](https://ssbwiki.com/Hitlag), [Blender to Unreal settings](https://www.strayspark.studio/blog/blender-5-unreal-engine-asset-pipeline-2026)
- Similar games: [Circle of Sumo: Online Rumble](https://store.steampowered.com/app/1181790/Circle_of_Sumo_Online_Rumble/), [Sumo Fumble](https://store.steampowered.com/app/4357300/Sumo_Fumble_Physics_Party/)
