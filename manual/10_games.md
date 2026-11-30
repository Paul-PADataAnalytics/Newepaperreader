# Chapter 10: Games

> **App Version**: v3.0.0  
> **Last Verified**: 2026-11-30 (the twelve games from Channel Balloon onwards: in the simulator only, not yet on the device)  

The **Games** tile on the home screen opens a list of short, touch-only games, eight to a page (*Previous* / *Next* at the bottom). Leaving a game returns to the page of the list it was opened from. Each game remembers your best result.

| Story and strategy | Deduction | Boards, cards and dice |
|---|---|---|
| Tea Race 1866 | Codebreaker 1917 | Word Search |
| The Keeper | The Labyrinth | Number Place |
| Channel Balloon 1785 | Dig 1922 | Klondike 1897 |
| Summit 1924 | Crevasse 1911 | Reversi 1883 |
| Ten Harvests | | Peg Solitaire 1697 |
| Eagle 1969 | | Fifteen 1880 |
| Hansa 1392 | | Riverboat 1857 |
| | | Yacht 1938 |

The games from Channel Balloon onwards share one frame: a title screen with *How to play*, a *Continue* button whenever a game is in progress, and a *Rules* button on the playing screens. A game in progress is saved after every move, so it survives leaving the game, the reader going to sleep, and a restart.

---

## Tea Race 1866

A short (10-15 minute), touch-only sailing strategy game. Captain the clipper *Taeping* in the Great Tea Race of 1866, from Foochow to London, against *Ariel*, *Fiery Cross* and *Serica*.

### How a voyage plays
1. **Choose your cargo.** Fine first-flush pays the most if you are first home but falls away fast if you are beaten; congou pays less but is steadier.
2. **Nine legs.** Each leg shows the race standings, your ship (hull & rigging, crew, wet chests) and **the glass**, a forecast that is right about seven times in ten.
3. **Pick a sail plan.** *Shorten sail*, *Steady as she goes* or *Crack on!* Each button shows the expected days, the chance of damage and the effect on the crew, for the forecast weather.
4. **See what the weather actually did**: days taken, damage, water in the hold, rival news.
5. **Dilemmas** turn up on about a third of legs: pirates, fever, a leak, becalming, a rival on the horizon, an albatross, a grumbling crew, a whaler, and a Channel pilot.
6. **Ports.** Put into Anjer or St Helena to repair (2.5 days, £40), or sail on.
7. **London.** The owners' account: the price for your finishing place, minus wet chests, a stale cargo after a slow passage, and expenses. Your best voyage is remembered.

### Design notes
- A damaged ship is slower and a tired crew makes more mistakes, so pushing hard early makes later legs harder. Repairs cost days and money.
- Balanced with a Monte Carlo model: sensible play averages about £3,100 and wins roughly a third of races; always cracking on is a high-variance gamble; always shortening sail never wins.
- The back chevron returns to the title screen, which offers *Continue voyage*; nothing is lost by a stray tap.
- Code: `src/apps/TeaRaceApp.cpp`. Best score: `/data/tearace_best.txt`.

---

## The Keeper

Winter, 1891: twenty-one days alone on the Skerry lighthouse until the relief boat comes.

- **Days**: two tasks a day. *Fish* (less in rough weather), *gather fuel* (wreckage washes up after a storm), *trim the lamp*, *rest*, or spend the whole day *rowing to the harbour* for oil, food, fuel and a rocket (calm or fresh weather only; a fresh breeze can swamp the boat).
- **Nights**: the lamp burns oil (more in storm and fog), the stove burns fuel (more in a gale), and you eat. *Keep watch* (or ring the fog bell) to catch a guttering lamp, at a cost to your spirit, or *sleep* and hope.
- **Ships**: when the light is dark, or the fog bell is silent, ships strike the reef. In gales a ship may come into distress: fire rockets, launch the boat, or watch and pray.
- **Spirit**: hunger, cold and long watches wear you down; if your spirit breaks you are taken off the rock.
- **Score**: ships guided safely, lives saved, minus ships lost. Balanced with a Monte Carlo model (careful play survives almost every winter with about two wrecks).
- Code: `src/apps/KeeperApp.cpp`. Best score: `/data/keeper_best.txt`.

---

## Codebreaker 1917

Room 40, 1917: recover the enemy's cipher key before the attack. It plays like Mastermind.

- Each guess costs a day; you have ten. After each guess, solid dots count symbols in the right place and hollow dots count right symbols in the wrong place.
- Tap a slot, then a symbol; *Send* when the row is full.
- **Recruit**: 4 symbols from A-F, no repeats. **Analyst**: 4 from A-H, repeats allowed. **Room 40**: 5 from A-H, repeats allowed.
- Break the key and the intercepted dispatch is decrypted; fail and the key is revealed along with what the attack did.
- Service record (played, won, streaks, fewest days per difficulty) and the game in progress are kept in `/data/codebreaker.txt`. Abandoning a key part-way counts as a loss.
- Code: `src/apps/CodebreakerApp.cpp`.

---

## Channel Balloon 1785

7 January 1785: with Dr Jeffries, cross from Dover to France in a hydrogen balloon that leaks from the moment it leaves the ground.

- **Each turn is ten minutes.** The chart shows five bands of air and the wind in each, in miles an hour towards France. The winds shift a little every turn; the lowest band is light and may set back towards England.
- **Height costs ballast.** *Drop a sandbag* rises one band, *Drop two* rises two, *Open the valve* sinks one, *Hold on* rides the present wind. The balloon then sinks by itself, more often the higher it flies and the later in the day. Sink from the lowest band and you are in the sea.
- **When the sand is gone** the belongings go over the side in order: pamphlets, provisions, oars, anchors, brandy, greatcoats and, last, trousers (as they did on the day).
- **Score**: 100 for reaching France, 20 for each belonging kept, 10 for each sandbag, and a bonus for a quick passage; a flight that ends in the sea scores the miles made.
- Measured with the model: keeping clear of the water and moving to the best wind when it is worth the sand reaches France about three flights in four; riding as high as possible gets there less often and nearly naked; throwing nothing out until the car touches the waves fails most flights.
- Code: `src/apps/BalloonApp.cpp`. Save: `/data/balloon.txt`.

---

## Summit 1924

The third Everest expedition, from Base Camp to the summit ridge, before the monsoon.

- **Each day**: climb to the next camp, rest, or go down. Climbing costs strength; the night then restores it at the low camps and drains it at Camp V and above. Each button shows what the day and the night will do.
- **Acclimatise.** The first climb to a new camp costs more and the first night there is a bad one; after that you are used to the height. Climb high, sleep, and come down to the North Col to recover.
- **Weather**: wind makes climbs dearer; a blizzard stops all climbing. Each day shows a forecast for tomorrow, right about three times in four. The monsoon breaks between 10 and 15 June and ends the expedition.
- **Summit day**: from Camp VI the ridge is four stretches (Yellow Band, First Step, Second Step, summit). Before each you see its likely cost and what the descent will take; *Go on* or *Turn back*. Run out of strength on the ridge and you do not come down; be caught by dark and the descent costs far more.
- **Oxygen or not**: chosen at the start. Oxygen makes the ridge much easier but weighs on every climb above Camp III; without it the summit is worth more.
- **Score**: the height reached, plus a bonus for the summit (larger without oxygen).
- Measured with the model: a cautious climber with oxygen summits about one expedition in four; pressing on along the ridge doubles that but some do not return; without oxygen the summit is rare; rushing the mountain always fails.
- Code: `src/apps/SummitApp.cpp`. Save: `/data/summit.txt`.

---

## Ten Harvests

The 1968 game *Hamurabi*: ten years as steward of the grain and fields of Ur.

- Each year set three things with the arrow buttons (single arrows change a figure a little, double arrows a lot): **land** to buy or sell at this year's price, how many **people to feed** (20 bushels each), and how many **acres to sow** (half a bushel of seed an acre; each person can till 10 acres).
- The screen shows what will be left in the granary and warns, in bold, if anyone will starve. *Reset plan* returns to feeding everyone and sowing all that can be tilled, with no land changing hands.
- Then the harvest comes in (one to five bushels an acre), rats may eat part of the store, plague may halve the city, and people arrive if nobody starved.
- Let more than 45 in 100 starve in one year and you are driven out at once. After ten harvests you are judged on how many starved and on the land per citizen.
- The plan that is proposed never trades land, and a steward who never trades land is driven out in about half of all reigns: sell fields in a lean year, buy them back when they are cheap.
- Code: `src/apps/HarvestApp.cpp`. Save: `/data/harvests.txt`.

---

## Eagle 1969

The lunar landing, after the 1969 teletype game *Lunar*.

- The lander starts 7,500 ft up, falling at 125 ft/s. Each turn pick one of six burns, from *Engine off* to *Full burn*; every button shows the height and speed that burn would leave you with, so the choice is planning rather than arithmetic.
- Turns are 10 seconds long high up, 5 below 1,500 ft and 2 below 250 ft. A 40% burn roughly holds the speed steady.
- Touch down at 12 ft/s or less to land; 5 ft/s or less is a perfect landing. Up to 25 ft/s the crew live but the lander is wrecked.
- Three fuel loads: *The simulator* (300), *The flight plan* (235) and *As it was flown* (190). The least a perfect pilot can use is 158.
- **Score**: 100 plus the fuel left, and 50 more for a perfect landing. Best score and landings are kept for each fuel load.
- Code: `src/apps/EagleApp.cpp`. Save: `/data/eagle.txt`.

---

## Hansa 1392

One sailing season, thirty weeks, trading between Lübeck, Bergen, London, Bruges and Novgorod in a cog with sixty lasts of hold and 300 marks.

- **Each port** is cheap in what it makes (salt, stockfish, wool, cloth, furs in that order) and pays well for what it lacks. *Buy* and *Sell* deal in ten lasts at a time; each price is marked cheap, fair or dear.
- **Put to sea** lists the other ports with the weeks each passage takes (one to five).
- **Rumours** on the quay tell of a glut or a dearth in another port. They are true, and last until you call there.
- **Your own cargoes move the market**: what you land in a port depresses its price there for some weeks, so the same run pays less each time.
- **At sea**: storms spoil cargo, a fair wind saves a week, and the Victual Brothers may stop you: pay their toll, run (3 in 5, or lose half the cargo) or fight (9 in 20 for their plunder, or lose the whole cargo and a fifth of your silver).
- When no port can be reached before the season ends, lay up for the winter: the cargo is sold where you lie and the marks are your score. About twelve thousand is a good season.
- Code: `src/apps/HansaApp.cpp`. Save: `/data/hansa.txt`.

---

## The Labyrinth

*Hunt the Wumpus* (1973) under the palace of Knossos.

- Twenty chambers, three passages from each, drawn as a map. Tap a chamber joined to yours to walk there.
- You sense what is next door, and each chamber you have stood in keeps the letters: **S** the smell of the Minotaur, **D** the draught from a pit, **W** the wings of bats (which carry you to another chamber).
- When you have worked out where the beast lies, choose *Hurl a spear* and tap its chamber. A miss costs the spear and usually wakes the beast, which moves one chamber, perhaps into yours.
- Three levels: *Youth of Athens* (1 pit, 1 flock of bats, 5 spears), *Hero* (2, 2, 3) and *Legend* (3 pits, 2 spears, and the Minotaur moves every fourth step).
- The game always starts in a chamber with nothing deadly next door. Kills, hunts and the fewest moves are kept for each level.
- Code: `src/apps/LabyrinthApp.cpp`. Save: `/data/labyrinth.txt`.

---

## Dig 1922

Find the tomb in the Valley of the Kings before Lord Carnarvon's money runs out.

- An 8 by 9 site hides four things, each a straight row of squares: the tomb (4), a shrine (3), a workmen's hut (2) and a cache (1). No two touch, not even corner to corner.
- Tap a square to trench it; each trench costs a day. A trench that finds nothing shows how many of the eight squares around it hide something (a dot for none).
- Uncover all ten buried squares to win. Three seasons: 30, 25 and 22 days; a methodical digger needs about 21.
- Code: `src/apps/DigApp.cpp`. Save: `/data/dig.txt`.

---

## Reversi 1883

The London drawing-room game, against the reader.

- You play dark and move first. Tap a square to place a disc that traps light discs in a line between it and another dark disc; they are turned over. Small dots mark your legal moves, and the reader's last move is marked and named (files a-h, ranks 1-8).
- A side with no legal move misses its turn. When neither can move, the side with more discs wins.
- Three opponents: *A novice*, *A club player* and *A master* (the master looks four moves ahead and plays the last eight squares perfectly; it takes about a second on the device). Won, lost and drawn are kept for each.
- Code: `src/apps/ReversiApp.cpp`. Save: `/data/reversi.txt`.

---

## Peg Solitaire 1697

The English board, with seven classic patterns from *The Cross* (6 pegs) to *The Full Board* (32).

- Tap a peg and the holes it can jump to are marked; tap one to jump. The peg jumped over is removed.
- Finish with a single peg in the centre hole. Every pattern can be solved that way.
- *Undo* takes back jumps one at a time, as far as the start. When no jump is left, the pegs remaining are your result; the fewest is kept for each pattern.
- Code: `src/apps/PegsApp.cpp`. Save: `/data/pegs.txt`.

---

## Fifteen 1880

The sliding puzzle of 1880, in three sizes: Eight (3 x 3), Fifteen (4 x 4) and Twenty-four (5 x 5).

- Tap a tile in line with the space and it slides towards it, pushing any tiles in between. Tiles in their final places are shaded.
- Every shuffle can be solved. Moves and time are counted (the clock stops when the puzzle is put down), and the best of each are kept for each size.
- Code: `src/apps/FifteenApp.cpp`. Save: `/data/fifteen.txt`.

---

## Riverboat 1857

Vingt-et-un in the saloon of a Mississippi steamboat: fifteen hands, starting with $100.

- Stake $5, $10, $25 or $50, then *Hit*, *Stand* or *Double* (on the first two cards, for one more card). The dealer draws to seventeen. A natural pays three to two; equal hands are a stand-off.
- The trip ends after fifteen hands, or when you cannot cover a $5 stake. Your best purse is kept.
- Code: `src/apps/RiverboatApp.cpp`. Save: `/data/riverboat.txt`.

---

## Yacht 1938

The dice game Yahtzee was made from: twelve turns, twelve boxes, 297 for a perfect sheet.

- Roll five dice up to three times a turn; tap dice to keep them between rolls. Then tap a box to enter the dice; every open box shows what it would score.
- Ones to Sixes score the dice of that number; *Full house* the total of all five; *Four of a kind* the total of the four; the two straights 30 each; *Choice* the total; *Yacht* (five alike) 50.
- Code: `src/apps/YachtApp.cpp`. Save: `/data/yacht.txt`.

---

## For developers

- `GameShell` (`include/GameShell.h`) is the frame shared by the twelve games above: title screen, paged help, buttons, the refresh policy and the saved game. A game supplies its screens, its actions and one `io()` function that lists what it saves (`include/GameArchive.h`); a save that cannot be read in full is discarded rather than half loaded.
- The rules live in `include/GameModels.h` / `src/apps/GameModels.cpp`, free of drawing code. `tools/test_game_models.cpp` checks them on the host and plays each story game thousands of times with a few simple strategies; the figures quoted above come from it:

  ```bash
  g++ -std=c++11 -O2 -Iinclude -o test_game_models tools/test_game_models.cpp src/apps/GameModels.cpp && ./test_game_models
  ```

- Emblems for the list and title screens are generated by `tools/generate_ui_icons.py`.
- To add a game: write the model and its checks, derive an app from `GameShell`, give it an `AppId` at the end of the enum in `include/Launcher.h`, register it in `src/ui/Launcher.cpp` and add a row to `kGames` in `src/apps/GamesApp.cpp`.
