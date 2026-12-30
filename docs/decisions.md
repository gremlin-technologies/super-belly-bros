# Decisions

Newest first. This file wins over anything older, including `spec.md`.
**Settled** means the owner decided it. **Default** means the plan picked it and the
owner can still change it.

## 2026-12-30: Picking the arena (SUMO-102)

### Defaults

- **The arena is the last line in everyone's list** while they dress. There's one for all, and whoever changed it
  last wins.
- **The basic ring comes first,** and the game remembers what was picked.
- **Automatic checks and linked copies play in the basic ring,** unless `--arena Cookie` says otherwise.

## 2026-12-30: Two arenas (SUMO-100, SUMO-101)

### Settled

- **Two arenas:** a basic ring with a simple crowd, and a big glass of milk with a cookie for a ring.
- **The ring breaks off in one piece** when it shrinks, all around.
- **The crowd looks like the wrestlers,** with their heads, hair and bellies.
- **The cookie looks like a classic stamped sandwich cookie,** without any brand on it.

### Defaults

- **The stamp on the cookie is our own design.** No pattern from a real cookie.
- **Everything around the ring grows with it** when three or four play, as much as the camera backs off.
- **The crowd is dimmer than the wrestlers, and has no shadows.** That's faster, and nobody loses their own.
- **Whoever falls out is drawn nearer than the match has them,** so every fall ends in the milk, or on the mat in
  front of the crowd. The match doesn't know, and huge hits still fly highest.
- **Softer lights,** because the old ones washed out the colors. That makes the wrestlers' colors deeper too.
- **Breakfast watches the cookie.** Everyone who watches jumps after a hard hit and when someone
  falls out.
- **An arena stays out of Unreal's skin cache,** and none of its models has a shape. A material moves the edge of the
  ring instead. The wrestlers need that room, and either could stop the game (SUMO-106).
## 2026-12-30: Every build gets played (SUMO-107)

### Defaults

- **The packaged game is played eight times with real key presses** before a run is green. The crash of SUMO-106
  stopped about every second game, so eight of them miss one like it once in 250 times.
- **It draws nothing.** `tools/ci/play/no_draw_layer.c` makes up the pipelines and drops the draws. Everything on
  Unreal's side still runs, and fast enough to play: 25 pictures a second instead of 1 or 2.
- **It takes the older of Unreal's two ways to draw,** `-sm5`. The newer one needs more than the software driver
  has. Graphics cards without mesh shaders take the older one too.
- **Pictures from GitHub work after all.** Without the layer, `-sm5` draws the whole game with the software driver, at
  1 or 2 pictures a second after a slow start. A trial run compared SUMO-106 before and after that way. Making it a
  part of every build is for a ticket of its own.
- **The package has `Sumo.sym`,** so a crash log names functions instead of numbers.

## 2026-12-30: The wrestlers are bent once for each picture (SUMO-106)

### Defaults

- **Unreal's skin cache is on:** `r.SkinCache.CompileShaders` and `r.SkinCache.Mode`. Without it, Unreal 5.9
  keeps two copies of a model's shapes, this picture's and the last one's, and one of its threads can read a copy
  before it's written. It then stops the game with `Assertion failed: Index == 1` in `SkeletalRenderGPUSkin.cpp`.
  That happened in about half of all games, mostly at the first attack. The skin cache doesn't use those copies.
- **The build that crashed, played by itself with real key presses:** 27 of 48 games stopped. With the skin cache none
  of 32 did.
- **What didn't help:** keeping every shape a little bit switched on (10 of 24 stopped), other kinds of smoothing,
  shapes on the processor, and updating them for every picture. Without any shapes, or with all of Unreal's drawing on
  one thread (`-onethread`), no game stopped.
- **Try without it after an update of Unreal.** It costs some graphics memory, 128 MB at most.

## 2026-12-29: Inked screens (SUMO-87)

### Settled

- **Little bursts instead of "Perfect: 0 of 3".** They are the drawing behind WHAM, without words.
- **The rest of the screen is as artful as that,** in the same ink and marker.

### Defaults

- **Three empty bursts under each score fill in as they are earned,** and the newest one jumps. For a
  moment after a perfect one they show over the wrestler's head too. During a mega belly they turn pink and run
  out one after the other, so there is no number for it.
- **The score is a row of golden bellies,** one for each round it takes to win.
- **The letters are a font of our own,** with the strokes of the hit words. Capitals and small letters are both
  capitals, a little different from each other, so it looks written by hand.
- **On the arena letters are cut out of paper,** with an ink edge and a paper edge, so they read on any
  arena. Lists, hints and the menu are plain ink on paper cards.
- **The clock is an alarm clock** that turns red for the last three seconds.
- **`Art/screen/draw_screen.py` draws all of it,** and its files are in the repo. The build doesn't run it.
  They are small, so they go straight into Git and not through LFS.
- **They are loose files in a packaged game,** in `Sumo/Content/Screen`, like the tuning. Whoever swaps a
  picture there sees it after a restart.

## 2026-12-29: More beat up with every hit (SUMO-93)

### Settled

- **The higher their damage, the more beat up someone looks.** There is no number on the screen.

### Defaults

- **Silly, and no blood.** It builds up in four stages, and each pops up with a wobble:

  | From | What shows |
  | --- | --- |
  | 25% | A plaster on the nose and on the belly, and hair that starts to stand out |
  | 50% | A big red lump with crossed plasters, so it shows in red hair too, and a black eye that doesn't open all the way |
  | 80% | Two big crossed plasters in front and behind, a second lump, and a missing tooth |
  | 115% | Stars around the head |

- **In between, lumps grow and hair gets messier,** and from 40% on they sway and slump a little more.
- **It never hides the player's color,** and every stage has something that shows from behind too.
- **Everything is on every head and body** and is tucked away until it's needed, so any mix works. The
  plasters on the body bend with the belly, a mega belly included.
- **`FSumoActing::BruisedAt` has the stages.** They only change the look.

## 2026-12-29: The look of mega belly (SUMO-92)

### Settled

- **All of them is 30% bigger, and the belly grows on top of that.** The funny face stays.

### Defaults

- **The belly gets much wider, rounder and lower,** in the shape `belly_mega` of every body. At its
  widest it is about 1.8 times what it was.
- **It ends where the match says it does.** The extra belly in front pushes the rest of the body back,
  so a hit still lands where the bellies touch.
- **It pops up a little past its size and settles,** and the belly keeps the changing colors.
- **The mark on the floor grows along,** so you still see whose it is.

## 2026-12-29: Arms stay outside (SUMO-83)

### Settled

- **Arms don't go through bodies,** in any move and with any clothes. The owner saw them do that most
  of all in the chicken dance.

### Defaults

- **`SumoActing` knows how big the body is,** as the same two eggs that `Art/wrestler/model.py` starts
  from, with the clothes on top. A move says where it wants the arms, and they get as close to that as
  the body lets them. Close to the belly the hands lie flat on it.
- **An arm goes on from where it was,** by 25 degrees in a 60th of a second at the most. Where two ways
  around a belly are about as short, it would flicker between them otherwise.
- **The arms of a model start away from the belly,** or the two would melt together.
- **`Sumo.Arms` measures it** on the real models, and a build stops at 1.5 cm.

## 2026-12-29: First to three (SUMO-86)

### Settled

- **A match of two is longer than best of three.** The owner asked for "best out of 3 instead of 2".

### Defaults

- **That reads as first to three round wins,** because a match was best of three already. Three and four
  play to three as before, so one value, `wins_needed`, is for everyone.
- **A match of two takes 39 seconds between equal bots,** 4.1 rounds, and was 24. With three it is 73 and with
  four 110, as before.
- **The first one who gets a mega belly wins 72% of the matches of two,** and it was 81% with first to two.

## 2026-12-29: Damage (SUMO-85)

This replaces wobble, which added about 13% to the next knock for a full launch and faded.

### Settled

- **Whoever takes hits gets easier to knock off,** and looks more beat up. Behind the scenes it is
  a percentage.
- **There is no HP.** A round is still only won by a ring-out.

### Defaults

- **At 100% a knock is twice as hard,** and 150% is the most. On open ground a full launch sends someone fresh
  1.7 m, 3.9 m at 50% and 6.8 m at 100%. The ring of two is 4.55 m from the middle to the rope.
- **2.5% for each m/s of knock.** A full launch into someone standing costs 22%, a quick tap 10%. What a hit costs
  doesn't grow with the damage they already have.
- **Landing a clean hit costs nothing,** and neither does a perfect block, dodge or bump. Whoever runs into
  one pays for it: 27% for a full launch into a perfect block. Into a normal block the launcher pays 16% and
  the blocker 4%. An even clash costs both the same.
- **It never fades, and starts at 0% in every round.** There is no number on the screen.
- **`bounce` goes from 0.675 to 0.55,** so the first hits send you less far than before and the later
  ones further. From about 15% on, a full launch hits harder than it used to. The presets `bouncy` and
  `soft` move along with it.
- **What it does, in 1,000 bot rounds each,** together with mega belly's size where a match has one:

  | | Two | Three | Four |
  | --- | --- | --- | --- |
  | Round length | 8.2 s, was 8.8 | 14.3 s, was 15.7 | 19.3 s, was 21.1 |
  | Hits in a round | 10, was 10 | 22, was 25 | 38, was 43 |
  | Rounds over after one hit | 3%, was 6% | 0%, was 0% | 0%, was 0% |
  | Rounds that reach the shrinking ring | 5%, was 10% | 3%, was 10% | 2%, was 5% |
  | Damage of whoever goes out | 88% | 115% | 132% |

- **In a match, a mega belly causes 28% of the ring-outs with two,** 37% with three and 39% with four.
  7% of the rounds of two end on the first hit there. The first one who gets a mega belly wins 81%
  of the matches of two, 54% with three and 35% with four.
- **Good timing still beats only attacking,** and blocking blindly still loses to it. Never attacking
  first got better: with good timing it wins 57% to 62% against someone who only attacks.
- **`damage_gain` and `damage_most` change it,** and 0 for the first turns it off.

## 2026-12-29: Mega belly (SUMO-84)

This replaces ridiculous mode, in name and in looks. How it is earned and how long it lasts stay the
same, so SUMO-68 below still counts for that.

### Settled

- **It is called mega belly.** The fighter gets a bigger belly and grows by 30%. The funny face stays.

### Defaults

- **The huge launches stay:** 2.5 times as hard and 1.2 times as fast.
- **Size is part of the rules,** so a hit lands where the drawing says it does. The belly of
  someone 30% bigger reaches 30% further: 0.98 m instead of 0.75. `MegaSize` in the core gives the
  size, and whoever draws a wrestler scales it by that.
- **They grow in a quarter of a second,** softly, and shrink the same way. It stands still in a hit
  pause. Growing next to someone pushes both away and never counts as a hit.
- **The rope still goes by the middle of the body,** so being big doesn't make you fall sooner.
- **The size hardly changes who wins.** In 400 bot matches each, with ridiculous mode before it:

  | | Two | Three | Four |
  | --- | --- | --- | --- |
  | Matches won by the first one who gets it | 79%, was 77% | 54%, was 49% | 37%, was 37% |
  | Launches in it that land | 67%, was 64% | 63%, was 62% | 64%, was 61% |
  | Of those, that send someone out | 92%, was 97% | 81%, was 83% | 72%, was 73% |
  | Match length | 26 s, was 26 | 78 s, was 80 | 122 s, was 116 |

- **`mega_size`, `mega_grow`, `mega_power` and `mega_time` change it,** and the preset `no-mega` turns
  it off. The preset `ridiculous` keeps its name, because it is only about how bouncy everything is.

## 2026-12-29: Dressing up (SUMO-80)

### Settled

- **Players make their own wrestler,** the way other party games do it: parts, colors and a
  victory dance.

### Defaults

- **Everyone dresses at once,** in a row close to the camera, each with their own list and their own
  controller. Belly is ready, block picks something at random, and the menu button leaves.
- **The match waits for everyone.** Once all are ready they bump around as before, and it starts 4
  seconds later, or 1.5 when all four seats are taken. Two presses of one button are still enough.
- **Someone new after a match only dresses themselves.** The others keep what they wear and wait.
  "Change wrestlers" in the pause menu lets everyone pick again. Whoever is unplugged then loses their seat,
  and joins again once they're back.
- **A look belongs to a controller,** and is there again the next time the game starts.
- **All parts are free from the start.** Earning some by playing can come later.

## 2026-12-29: Silly people (SUMO-79)

### Settled

- **No dumplings.** The owner wants silly people instead, like the ones in a child's drawing, and
  picked the style closest to it: tall blocky heads on a neck, huge bellies, striped legs and
  chunky shoes. They have no gender. The surprised face sticks out a small tongue.
- **Players mix heads, bodies and shoes.** There is no HP.

### Defaults

- **8 heads, 6 bodies and 6 pairs of shoes,** each a model of its own on the same joints, so all of
  them go together. Hair comes with the head.
- **The player's color is on the clothes and on a ring on the floor,** whatever they wear. With
  a mega belly the skin runs through the rainbow, and the clothes keep their color.
- **Eight skin colors, two of them silly ones,** and eight for hair. A face makes its own blush and
  lips from the skin, so every color works on every head.
- **Four victory dances.** The winner turns to the camera for it.
- **Everyone turns their face toward the camera,** up to 56 degrees, as in a play. From above and
  behind the ring you'd mostly see the backs of heads otherwise. The match doesn't know about it.
- **Faces switch, they don't blend:** eight mouths and three kinds of eyes, each a piece of its own
  that pops in. It reads faster from far away, and it's sillier. Every head has a face of its own
  for when nothing happens.
- **The game moves the bones itself, from the match state.** There are no animation files, so every
  motion is text that can be reviewed and tuned.

## 2026-12-29: Hit words (SUMO-77)

### Settled

- **A word pops up when bellies meet,** flat and illustrated, with no blocky 3D letters. The
  owner's first set: WHAM, BONK, WHAP, KERPLUNK, BOOP, BOP and BAM. There can be more later.

### Defaults

- **How hard the hit is picks the word:** BOOP, BOP, BAM, WHAP and WHAM, from the gentlest to the
  hardest. The softest fifth of the hits says nothing. Between bots each of the five gets about
  as many as the next.
- **BONK is for blocks and perfect bumps,** whatever the hit was, and **KERPLUNK** for falling out,
  a moment after they leave the edge.
- **A word lasts three quarters of a second,** at the spot of the hit, and is bigger for harder ones.
- **Models are built from their scripts in every build,** on a machine of its own. It installs
  packages from the internet, so it never sees the token for Epic's image. Neither the exports nor
  Unreal's own files are committed, so a model is reviewed as text.
- **Blender works in centimeters** and faces -Y, so nothing is scaled on the way to Unreal.
- **`--plain` leaves out everything from `Art/`.** The check with two copies uses it on one side, to
  see that looks never change a match.

## 2026-12-28: Art starts now

### Settled

- **The art no longer waits for the feel.** After playing the couch match the owner decided
  that gameplay only needs adjustments, so both go on side by side. This replaces "no art
  before the gray capsules are fun".

## 2026-12-28: Ridiculous mode (SUMO-68)

This replaces the combos of SUMO-57.

### Settled

- **Three perfect ones earn it.** The owner found the combo a bit easy to earn, and suggested
  three perfect blocks or dodges for a ridiculous mode.

### Defaults

- **A perfect bump counts too,** because it is timed the same way. Plain hits don't count.
- **It is a mode, not one launch.** For 6 seconds every launch is ridiculous, short ones too: 2.5
  times as hard and 1.2 times as fast, as before. The time starts with the first launch in it.
- **The count stays from round to round,** because rounds are short. So does a mode that nobody
  has seen in use yet. One in use ends with the round, or the next one would be decided too.
- **A hit doesn't take anything away.** Before, two players lost most of what they earned that
  way.
- **Your count stands under your score,** and the seconds that are left while it lasts.
- **How often, in 400 bot matches each:**

  | | Two | Three | Four |
  | --- | --- | --- | --- |
  | Earned in a match | 0.9 | 3.5 | 5.3 |
  | Of those, used | 93% | 99% | 99% |
  | Launches in it, in a match | 1.3 | 8.4 | 17.2 |
  | That land | 64% | 62% | 61% |
  | Of those, that send someone out | 97% | 83% | 73% |
  | Matches won by the first one who gets it | 77% | 49% | 37% |

- **With two, it nearly always wins the round it is used in.** The first of two to time three
  perfectly wins 63% of the matches even when the launches are plain ones, so about 14 points of
  the 77% are the mode. `super_power` and `perfects_needed` change that.
- **Bot rounds take 8.8 seconds** with two, 15.7 with three and 21.1 with four. The ring starts to
  shrink in 10, 10 and 5 out of 100 of them.
- **The preset `no-ridiculous` turns it off.** It was `no-combos`.
- **The feel report no longer counts launches after a round is over,** when nobody can be hit.

## 2026-12-28: Blocks and sidesteps (SUMO-67)

### Settled

- **There are ways to block or dodge a bump.** The owner likes how it feels and finds it a bit
  one-note, and wants to dial in the back-and-forth.

### Defaults

- **One more button does both.** A tap without the stick blocks for 0.3 seconds. A tap with the
  stick is a quick step of 0.2 seconds, and launches go past it. Holding the button is one tap.
- **A tap right at someone near is a block too,** within 45 degrees. People walk that way when a
  launch comes. As a step into the launcher it was by far the easiest answer, because it could
  be tapped early and still be perfect. Now a block and a step to the side leave the same time.
- **A launch that went past someone can't hit them any more,** and neither can the skid after it.
  Until the launcher is back in control only a new launch hits either of them.
- **A tap at most 0.13 seconds before the launch lands is perfect.** A perfect block sends none
  of it on and all of it back, and a perfect dodge makes the launcher stumble on for half a
  second more. After either one, the next press of the belly button within 0.6 seconds is a
  full charge at once. Bots needed that reward, or blocking lost to attacking.
- **A tap that meets nothing leaves you open for 0.25 seconds.** It also gives up your charge.
- **A step can't take you out of the ring by itself.** Over the rope it is a teeter.
- **A block doesn't stop all of a ridiculous launch.** What gets through is 2.5 times as much. A
  perfect block sends all of it back, and a step dodges it like any other.
- **Neither attacking nor blocking wins alone.** This is
  `sumo_feel_report Tuning 4000 1 2 styles`, the share of rounds that each style wins:

  | Style | Against only attacking | Against a bit of everything |
  | --- | --- | --- |
  | Only attacks | | 41% |
  | Attacks, and blocks 10% of the time on a guess | 48% | 38% |
  | The same, and feels 1 launch in 4 coming | 57% | 48% |
  | The same with 1 in 2 | 66% | 55% |
  | The same with 3 in 4 | 73% | 63% |
  | Attacks, and blocks 60% of the time on a guess | 38% | 34% |
  | Never attacks first, blocks 60% on a guess | 20% | 18% |
  | The same, and feels 3 launches in 4 coming | 50% | 46% |
  | The same, but only 10% on a guess | 59% | 53% |

  So good timing wins, tapping on a guess loses, and with the same timing it pays to attack too.
- **The bots changed too.** They block, step, use the full charge after a perfect one and go for
  someone who is open. Better ones feel more launches coming. They don't bluff.
- **Bot rounds take 8.2 seconds with two,** instead of 6.6, 13.9 with three and 18.9 with four.
- **The ring starts to shrink at 23 seconds with three and 31 with four.** It was 20 and 25. The
  bigger ring and the blocks make rounds longer, and with four 15 out of 100 got that far. Now
  it is 10, 6 and 3 out of 100 with two, three and four.
- **Controllers have two buttons for belly and two for block,** and block is on the shoulders and
  triggers as well. Any of the four was belly before.
- **The preset `no-blocks` turns it all off.** Without the second button everything plays as
  before, tick for tick.

## 2026-12-28: A bigger ring for three and four (SUMO-66)

### Settled

- **The ring grows more above two players.** The owner played with two and expects the old
  sizes to be cramped with three or more. Two keep the ring they have.

### Defaults

- **1.05 m for the third player, and again for the fourth.** That is a rope at 5.6 m and at
  6.65 m, and it gives everyone at least as much floor as each of two has. Before it was 0.5 m,
  which left each of four with 25% less.
- **Bot rounds get a little longer:** 12.4 seconds with three instead of 11.6, and 16.8 with
  four instead of 14.3. The ring shrinks as before, and 4 rounds out of 100 get that far. Both
  changed again with SUMO-67.
- **The camera backs off with the ring,** so everyone is about a third smaller on the screen
  with four than with two.

## 2026-12-28: Combos (SUMO-57)

SUMO-68 replaces all of this. The counts of launches below were too high, because the feel report
took in the ones made after a round was over. They are corrected here. The share of them that
land was too low for the same reason, and wasn't counted again.

### Defaults

- **Two clean hits in a row earn one ridiculous launch,** and a perfect bump counts as two, so
  it earns one alone. The plan was three, but then only 2 out of 5 matches between two bots
  had one at all. With two bots there is one launch in every three matches, 1.4 a match with
  three and 3.3 with four. `combo_needed` changes it. The preset `no-combos` turns them off.
- **A clean hit is a launch that brings more speed than the other one and hits at least 0.45
  as hard as a full launch.** That same hit ends the other one's row, also when they had
  already earned one. Two bots earn 3.6 a match: 1.3 go that way, 1.9 are left over when the
  round ends, and 0.4 get launched.
- **The next full charge uses it up,** whether it lands or not. Shorter launches save it.
- **It sends them 2.5 times as hard and flies 1.2 times as fast.** In bot matches 84% to 100%
  of those that land end in a ring-out. A perfect bump sends all of it back.
- **Everyone can see it:** the belly grows, trembles and runs through all colors, and the name
  over the head gets three exclamation marks. The rest of the body keeps its color.
- **A row starts from nothing every round.**
- **Rounds get a little shorter:** 6.6 seconds with two bots, 11.6 with three and 14.3 with
  four.

## 2026-12-28: The screens (SUMO-27)

### Defaults

- **The title and the join screen are the ring itself.** The first press of the belly button
  joins, and whoever is in can bump around right away. That is also where people learn the
  button, before anything counts.
- **The match starts 4 seconds after the last one joins,** so two people press once each and
  play. Four players start after 1.5 seconds.
- **Nobody joins in the middle of a match,** so a stray key can't spoil it. Once the result is
  up, someone new can press in, and everyone gathers in the ring again.
- **The match waits for an unplugged controller.** The menu then has one more line, to go on
  without that player.
- **The menu button leaves before a match and pauses during one.** The belly button picks,
  because every device has it.
- **The hint "hold to charge, let go to launch" shows while joining and in the first seconds
  of a match,** with each player's own button under their name. A controller's button is
  called a face button, because the game can't tell yet which kind of controller it is.
- **The first countdown takes 3 seconds,** the later ones 1.2.
- **The scores are in the two corners at the top.** With three or four players the bench is in
  the middle there, so the clock moves next to the scores on the left. The words about the
  falling edge only come before the first drop.

## 2026-12-28: The shrinking ring (SUMO-26)

### Defaults

- **The outer 0.6 m of the ring drops after 15 seconds with two players,** 20 with three and
  25 with four, and then every 3 seconds. The spec said 30 seconds, but rounds are short: with
  bots, 5.5% of the rounds with two get that far, 7.1% with three and 3.2% with four.
- **The part that is about to drop turns red and shakes for 1.5 seconds.** Whoever still
  stands on it is out, even in the middle of a save or of the freeze after a hit.
- **It never gets smaller than 0.6 m.** Two bellies can't both fit on that, so every round
  ends, also when everyone only runs away.
- **When a drop would take everyone who is left, whoever is closest to the middle wins.** Two
  people who both hold the middle would otherwise replay the round again and again. Only an
  exact tie is played again.
- **The top of the screen counts down to the next drop.** Nothing shrinks for one player
  alone.

## 2026-12-28: Matches (SUMO-25)

### Defaults

- **Two play best of three. Three or four play first to three wins.** With bots, first to two
  among four is over after 3.3 rounds, and everyone has won a round in only 1 match out of 10.
  First to three makes that 1 in 3.
- **A match takes about 23 seconds with two, 80 with three and 116 with four,** countdowns and
  pauses included, between equal bots.
- **1.2 seconds of standing still before each round,** so everyone finds themselves first.
- **A rematch starts when everyone has pressed the belly button.** A button that was still
  held from the match doesn't count.
- **One player alone has no match,** only rounds, until someone joins.
- All of these are in `Tuning/default.json` under Match.

## 2026-12-28: Four on one screen (SUMO-56)

### Defaults

- **Red, blue, yellow and mint, each with its own hat:** a topknot, a pointed hat, a top hat
  and a cap with a propeller. The hats are stand-ins until the art milestone, but telling
  players apart by outline stays.
- **A third or fourth player joins with the belly button at any time,** and that starts the
  match over. The join screen (SUMO-27) changes when people can join.
- **Two on the keyboard at most.** Many keyboards lose keys when three people press at once.
- **Whoever is out watches from a bench behind the ring** and can jump with the belly button.
  It is only for show, and only with three or four.
- **The camera backs off as the ring grows,** and still shows everyone who plays.
- **`roomy` is the lever for round length.** Bot rounds of two take 7.3 seconds, under the 10
  to 20 the spec aims for. This preset only moves the rope out to 5.6 m, which gives 9.2
  seconds, and leaves the bounce alone. The owner played two and didn't mention round length, so it stays a preset (SUMO-69 asks again).

## 2026-12-28: Up to four in the ring (SUMO-55)

### Defaults

- **The last one standing wins the round.** Whoever is out stays out until the next one. If
  the last ones fall in the same tick, nobody wins it and it is played again.
- **The rope is 0.5 m further out for each player above two,** so 5.05 m for three and 5.55 m
  for four. `ring_extra` in `Tuning/default.json` changes it. Equal bots take 7.3 seconds a
  round with two, 13.1 with three and 17.0 with four, and with three or four the first one is
  out after about 9.
- **A ring-out counts for whoever hit that wrestler last in the round,** however long ago.
  Someone who was never hit gives nobody the credit. Nothing shows the credit yet.
- **Only the wrestlers in a hit freeze.** The others play on, and a third belly can hit
  someone in the freeze. Then both knocks add up.
- **All hits in a tick count at once,** so someone between two bellies gets both, and the
  order of the players never matters.
- **Letting go without the stick goes for the nearest one who still stands.** On the marks
  that picks everyone exactly once. With the stick, aim help goes to whoever is closest to
  the line.
- **Online stays at two players** until its milestone.

## 2026-12-28: The first bounce passed its playtest

### Settled

- **Normal play sits between the standard feel of that build and `bouncy`** (SUMO-54).
- **The `ridiculous` range belongs in a match as something you earn,** because it is very
  funny and too much for normal play. The owner named combos or power-ups.
- **The ring holds up to four players,** and the game works just as well with two.

### Defaults

- **The new standard feel is exactly halfway** between the numbers the owner played, with
  bounce at 0.65, and `bouncy`. Bounce is 0.675 now, the smallest pop 2.1 and skid drag 23.5,
  and the belly, hop and sound sit halfway too. The three presets play as they did.
- **Rounds between equal bots now take 7.3 seconds on average with 9 hits.** 9.2% end after
  one hit or none, and 50.1% are won from the left. The numbers under "First feel numbers"
  are for bounce 0.55, which nobody has played. The spec aims for 10 to 20 seconds a round,
  so the couch match playtest asks whether rounds are too short.
- **Combos come before power-ups** (SUMO-57). They reward skill and put no new objects in the
  ring. Power-ups wait as an outline (#58).

## 2026-12-28: First feel numbers (SUMO-10 to SUMO-17)

### Defaults

- **The starting numbers come from bots, not from people.** Two equal bots finish a round in
  10.6 seconds on average with 15 hits, and neither side of the screen has an edge. The owner's
  playtest (SUMO-18) decides what they become.
- **Bounce is 0.55 and wobble is 1.2% for each m/s of knock,** where the spec started with
  1.35 and 9%. With those, one full launch from the middle ends the round.
- **A skid loses the same speed every tick,** so a skid that starts twice as fast goes about
  four times as far. Small bumps stay small.
- **Every pull request shows its feel report next to main's,** as a note and on the run's page.

### Open

- The bots barely show skill: the middle one beats the weakest in 51% of rounds, and the
  strongest beats the middle one in 57%. Either the bots are too simple to tell, or timing
  matters too little. People will show which.

## 2026-12-28: Local play first

### Settled

- **The game is mainly for two people on one screen.** Online play stays supported and
  comes later. The owner wants the local game right first, then the netcode.
- **Two players on one screen from milestone 1** (SUMO-14).
- **Milestone 0 passed its playtest.** Two copies started and joined on the owner's Linux
  machine, with no changes asked for.

### What changes

- **New order:** 1 first bounce, 2 couch match, 3 the look, 4 reasons to replay, 5 online,
  6 ready for strangers. Online holds SUMO-19 to 24 and 28 to 30. The Windows build
  (SUMO-31) moved to milestone 6.
- **Netcode is deferred, not dropped.** What keeps it cheap to come back to stays: the
  whole-number core, the same result on every machine, and the checks for both, including
  the two linked copies in each Unreal build. A change that breaks one of them gets fixed.
  Nothing else is spent on online until its milestone.
- **One shared camera** always shows both wrestlers. No split screen.
- **Players have to be told apart from across a room,** by color and by something else,
  such as a P1 and P2 marker.
- **Every screen works with only a controller,** and each player joins by pressing the
  button on their own one. The first to join plays the left wrestler.
- **No art before the gray capsules are fun** still holds. The gate is now the couch match
  playtest (SUMO-32).

## 2026-12-28: No pictures from GitHub yet (SUMO-08)

### Defaults

- **Screenshots come from the owner's machine for now.** `./Sumo.sh --picture /path/file.png`
  saves one after a second and quits.

### What was tried

GitHub's free machines have no graphics card, so Mesa's software driver (lavapipe) has to
draw. Unreal 5.9 accepts it and starts, then the driver crashes, always while it's making a
shader pipeline:

1. The driver in Epic's own image, Mesa 23.2.
2. Newer drivers, Mesa 25.2 and 26.2, also with Unreal's shader preparation, bindless
   resources, dynamic rendering, async compute and render threads turned off one by one.
3. A small Vulkan layer in between that fills in what the driver crashes on.

The cause, from Vulkan's own checks: Unreal makes these pipelines without a pipeline layout.
The third try gave them an empty one, which showed that the shaders do need a real one. The
best guess is that the shaders are built for bindless resources in a way this driver can't
offer. Worth trying next: build the shaders with bindless turned off, or a newer Unreal.

## 2026-12-28: The direct link (SUMO-07)

### Defaults

- **Lockstep first.** Both copies wait for each other's presses, and presses count three
  ticks (50 ms) after they're made. SUMO-19 replaces the waiting with rollback.
- **Every packet repeats all presses the other side hasn't confirmed,** plus a hash of the
  sender's state. If the hashes ever differ, both copies stop and say so.
- **The UDP link is for testing.** It isn't encrypted and doesn't get through home routers.
  Epic Online Services takes over in milestone 5.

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
- Online from day one. Changed later the same day: local play comes first.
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
- **No art before the gray capsules are fun.** The gate was the playtest after milestone 1b,
  and is now SUMO-32.
- **No Blueprints at first,** and as few binary files as possible.
- **Unreal builds run on GitHub's free machines,** which depends on this repo being
  public. Untested until SUMO-05. Fallback: a private repo with a runner on the owner's
  machine. Never attach a self-hosted runner while the repo is public.

### Open for the owner

- Which platforms ship first. Suggested: Windows and Linux. Windows builds need a
  Windows PC with Unreal, because Epic's Linux image can't compile C++ for Windows.
- The final name. The repo name is a working title.
