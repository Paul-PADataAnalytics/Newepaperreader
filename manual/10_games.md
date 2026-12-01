# Chapter 10: Games

> **App Version**: v3.0.0  
> **Last Verified**: 2026-12-01 (the twenty-seven games from Channel Balloon onwards: in the simulator only, not yet on the device)  

The **Games** tile on the home screen opens a list of short, touch-only games, eight to a page (*Previous* / *Next* at the bottom). Leaving a game returns to the page of the list it was opened from. Each game remembers your best result.

| Story and strategy | Deduction and puzzles | Boards, cards and dice |
|---|---|---|
| Tea Race 1866 | The Labyrinth | Reversi 1883 |
| The Keeper | Dig 1922 | The Captain's Mistress |
| Codebreaker 1917 | Rutherford 1911 | MENACE 1961 |
| Channel Balloon 1785 | Cipher 1586 | Peg Solitaire 1697 |
| Summit 1924 | Crevasse 1911 | Fifteen 1880 |
| Ten Harvests | Mosaic 79 | Klondike 1897 |
| Eagle 1969 | Number Place | Nine Holes |
| Hansa 1392 | Word Search | Riverboat 1857 |
| Wagon West 1848 | Lamplighter 1807 | Yacht 1938 |
| Odyssey 1970 | | Shut the Box |
| South Sea 1720 | | |
| Ginger Beer 1851 | | |
| Lifeline 1808 | | |
| Great Fire 1666 | | |
| Wireless 1912 | | |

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

## Wagon West 1848

*The Oregon Trail* (1971): five people, six oxen and one wagon, two thousand miles from Independence, Missouri.

- Each week choose *Travel steadily* (about 125 miles), *Drive hard* (further, but it wears everyone down and kills oxen), *Stop to hunt* (a box of powder for 120 to 300 lb of meat, and half a week's travel) or *Rest in camp*. Rations are *Filling*, *Meagre* or *Bare bones*: less food eaten, more health lost.
- At each of four rivers, ford it, caulk the wagon and float it, pay the ferryman $12, or wait a week for the water to change. The odds of swamping are shown. At six forts the sutler sells food, oxen, spare parts and powder, dearer the further west.
- Sickness, broken wheels, strayed oxen and thieves come at random. With no food left health falls fast, and nothing makes up for it. The going slows in the Rockies and again in the Blue Mountains, snow begins in mid-September, and a party still on the trail in mid-November is lost.
- Start as a banker ($350), a carpenter ($200, score doubled) or a farmer ($100, score trebled). The score counts those who arrive, their health and what is left.
- A prudent carpenter arrives about four times in five, with four of the five alive, in about 22 weeks. Driving hard all the way never gets there.
- Code: `src/apps/WagonApp.cpp`. Save: `/data/wagon.txt`.

---

## Odyssey 1970

Apollo 13: the command module is dead, and the lunar module, built to keep two men alive for two days, must keep three alive for four.

- Ten eight-hour watches to the edge of the atmosphere. Each watch choose the power to run (*Least* 100 Ah, *Low* 170, *Full* 300; more power also boils off more cooling water) and one thing for the crew to do.
- *Sleep* restores the crew. *Build the adaptor* fits the command module's square canisters to the lunar module's round holes; until it is built the carbon dioxide climbs every watch after the second. *Correct the course* costs 40 Ah more and may fail if the crew are worn out or the ship is cold. *The long burn*, in the first watch only, brings splashdown a watch nearer for 150 Ah.
- Least power is cold: it wears the crew down and they sleep badly. Venting gas pushes the ship off course from time to time.
- She must arrive inside the entry corridor with 250 Ah left to wake the command module, with water in the tanks, air fit to breathe and a crew able to run the checklist. The screen shows what the rest of the flight needs on least power.
- Splashdown scores 100, plus the crew's fitness, the power and water in hand, and 50 for a dead-centre entry. Careful flying comes home about three times in four; full power throughout never does.
- Code: `src/apps/OdysseyApp.cpp`. Save: `/data/odyssey.txt`.

---

## South Sea 1720

The South Sea Bubble, a fortnight at a time, with a thousand pounds.

- Each fortnight buy or sell South Sea shares at the day's price, five at a time or all at once, then *Wait a fortnight*. The price rises, with stumbles, until some fortnight between spring and autumn when it breaks; after that it falls by a third or more each fortnight.
- The talk of Exchange Alley is shown each fortnight. Uneasy talk is heard most often in the last weeks before the break, but sometimes for no reason and sometimes not at all.
- The Sword Blade Bank lends 500 pounds at a time against your shares, up to six-tenths of their value, at two in the hundred a fortnight. If the shares fall until the loan is nearly their whole value, the bank sells them.
- At the end of December everything is turned into money and the loan repaid: what is left is your score. Holding to the end returns about what you began with; selling on a warning does a good deal better; borrowing and holding usually ends in ruin.
- Code: `src/apps/SouthSeaApp.cpp`. Save: `/data/southsea.txt`.

---

## Ginger Beer 1851

*Lemonade Stand* (1973) outside the Great Exhibition: twelve trading days, starting with ten shillings.

- Each morning you see the sky and what kind of day it is, then decide how many dozen bottles to brew, the price of a glass (a penny to sixpence) and how many sandwich-board men to hire at sixpence each.
- Thirst follows the weather: a hot day sells half as much again as a fair one, a wet day a quarter. The morning sky is right about seven times in ten.
- Monday to Thursday are shilling days, with great crowds who will pay a penny or tuppence and not much more. Friday is a half-crown day and Saturday a five-shilling day: far fewer people, who hardly mind the price.
- Now and then the Queen visits and trade nearly doubles, or a thunderstorm empties the park. Half of what is not sold keeps until tomorrow; the brewer's price for a dozen rises as the summer goes on.
- Your purse after the twelfth day is the score. Setting the price by the kind of day roughly doubles what a flat tuppence earns.
- Code: `src/apps/GingerApp.cpp`. Save: `/data/ginger.txt`.

---

## Lifeline 1808

Captain Manby's mortar on the Norfolk coast: fire a line over a ship breaking up in the surf.

- Set the elevation (25 to 45 degrees) and the charge of powder (4 to 16 ounces), and fire. The shot must fall within ten yards of the wreck. In still air with good powder each ounce throws it 30 yards at 45 degrees; the screen works that sum for you.
- Nothing on a beach in a gale is as the table says. The wind holds the shot back, it gusts, and the cask of powder may be better or worse than it looks, the same for every shot at one wreck. So watch where each shot falls (they are numbered on the picture) and correct in proportion.
- Six shots at each wreck. The first two misses cost only time; after the third, and each miss after it, the sea takes a quarter of those still aboard. Once the line is across everyone left is hauled ashore.
- Five wrecks make a winter; the lives saved are your score. A gunner who corrects from each fall reaches nearly every wreck in two or three shots; the range table alone reaches about half.
- Code: `src/apps/LifelineApp.cpp`. Save: `/data/lifeline.txt`.

---

## Great Fire 1666

London, Sunday 2 September 1666: the fire has reached the warehouses of Thames Street.

- The City is 72 blocks, eight by nine, with the river along the bottom. Each turn (a third of a day) the fire may leap from a burning block to its neighbours: most likely downwind, less across the wind, seldom against it. A block burns for two turns and is then ash.
- Before the fire moves you may do three things, four once the King sends the Navy's men. With *Pull down* chosen, tap a standing block to make a gap the fire cannot cross. With *Soak* chosen, tap a block to make it harder to light for one turn. *Let it burn* ends the turn early.
- The east wind may veer after the first day, and after the second it may drop, which slows the fire everywhere.
- The fire ends when nothing is alight. Every block standing scores one, and each of the four great buildings (St Paul's, the Guildhall, the Royal Exchange and the Tower) scores four more. Left alone the fire takes two blocks in three; a firebreak in the right place saves about twice as much.
- Code: `src/apps/FireApp.cpp`. Save: `/data/fire.txt`.

---

## Wireless 1912

A Marconi operator's watch: five messages in Morse, read letter by letter.

- Each letter is shown as its dots and dashes on a strip of tape. Press the letter it stands for. A wrong key is a slip; three slips in one message and it is lost in the static.
- Three grades: *Probationer* (eight letters, with the code printed on the keys), *Operator* (the whole alphabet) and *Senior operator* (letters and figures). The whole code is on the second *Rules* page.
- You are marked on the letters read right in a hundred, with the speed in letters a minute; the best of each is kept for each grade. The clock stops when the reader is put down.
- Code: `src/apps/WirelessApp.cpp`. Save: `/data/wireless.txt`.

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

## Rutherford 1911

The board game *Black Box* (1977) in Rutherford's laboratory: find the atoms hidden in a square of gold foil by what happens to the particles you fire at it.

- The foil is eight squares by eight, with 32 points round the edge. Tap a point to fire a particle straight in from there. **A**: it struck an atom head on and was absorbed. **R**: it came back out where it went in. A number: it came out somewhere else, and both ends of its path carry that number.
- A particle about to pass an atom diagonally ahead of it is turned a right angle away from that atom. With an atom diagonally ahead on both sides it is turned right round, and an atom beside the square it would enter by sends it back at once.
- Tap squares of the foil to mark where you think the atoms are, then *Declare*. Each particle costs a point, two if it came out elsewhere; each mark in the wrong place costs five. The lowest score is best, and the atoms are then shown.
- Two levels: four atoms or five.
- Code: `src/apps/RutherfordApp.cpp`. Save: `/data/rutherford.txt`.

---

## Cipher 1586

Cryptograms at Sir Francis Walsingham's desk: forty well-known lines, each with every letter swapped for another.

- The small letters are the cipher. Tap one and every place it occurs is marked; then tap the letter you think it stands for on the keys below. Tap another key to change your mind, or *Clear* to take it away. Keys already used are shaded.
- *A hint* fills in one letter. The line is read when every letter is right, and its author is then named. Lines do not repeat until all forty have been seen.
- Lines read, and how many of them without a hint, are kept.
- Code: `src/apps/CipherApp.cpp`. Save: `/data/cipher.txt`.

---

## Mosaic 79

Nonograms, laid as a Roman floor in Pompeii.

- The numbers beside each row and above each column are the lengths of its runs of dark tiles, in order. With *Lay tiles* chosen, tap a square to lay a tile and again to lift it; with *Mark bare*, a tap puts a dot on a square you know is empty.
- A tally turns grey when its row or column agrees with it; the floor is finished when every tally is grey.
- Three sizes: six by six, eight by eight and ten by ten. Every floor is made so that it can be finished by reasoning a line at a time, without guessing. The best time is kept for each size.
- Code: `src/apps/MosaicApp.cpp`. Save: `/data/mosaic.txt`.

---

## Lamplighter 1807

The puzzle *Lights Out* on Pall Mall, the first street lit by gas.

- Touch a lamp and it changes, lit to dark or dark to lit, and so do the lamps directly above, below, left and right of it. Get every lamp alight.
- Three streets: sixteen lamps put out with four touches, twenty-five with six, and twenty-five with ten. Each can be lit again in as many touches as it was put out with; the fewest you have managed is kept.
- Code: `src/apps/LampsApp.cpp`. Save: `/data/lamps.txt`.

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

## The Captain's Mistress

Four in a row, the game Captain Cook is said to have played for hours in his cabin, against the reader.

- You play dark and move first. Tap a column and your disc falls to the lowest empty place in it. The first to get four in an unbroken line, upright, level or slanting, has won; the winning four are joined.
- Three opponents: *The cabin boy*, *The bosun* and *The captain*, who looks six moves ahead. Won, lost and drawn are kept for each.
- Code: `src/apps/MistressApp.cpp`. Save: `/data/mistress.txt`.

---

## MENACE 1961

Donald Michie's Matchbox Educable Noughts And Crosses Engine: a machine made of matchboxes and beads that learns the game by playing you.

- There is a matchbox for every position the machine can meet, holding beads for each square that is free. It plays noughts and moves first, by drawing a bead from the box for the position in front of it. The small figures on the board are the beads that were in the box it last opened.
- When it wins, three beads are added to every box it used; for a draw, one; when it loses, the beads it drew are taken away. It starts out hopeless. Play it well and after a few dozen games it stops losing (against perfect play its losses fall from about one game in two to one in a hundred).
- The tally and the strip beneath it show how the latest games went. What it has learnt is kept from one day to the next; *Empty the matchboxes* on the title screen, tapped twice, starts it again from nothing.
- Code: `src/apps/MenaceApp.cpp`. Save: `/data/menace.txt`.

---

## Nine Holes

Golf patience: nine deals make a round, and par is thirty-six.

- Thirty-five cards are dealt face up in seven columns and one more starts the pile. Tap the bottom card of a column to move it to the pile if it is one higher or one lower than the card showing there; suits do not matter, and aces and kings are neighbours. When nothing fits, tap the stock to turn its next card on to the pile.
- The hole ends when the stock of sixteen is gone and nothing more will go. Every card left on the table is a stroke; par for a hole is four. The best round is kept.
- Code: `src/apps/NineHolesApp.cpp`. Save: `/data/nineholes.txt`.

---

## Shut the Box

The old pub game of dice and nine hinged tiles.

- Throw the dice, tap open tiles that add up to the throw, and *Shut them*. Once the 7, 8 and 9 are down you may throw one die instead of two.
- A round ends when no open tiles will make the throw: the tiles left standing count against you. Shut all nine and you have shut the box, which counts nothing.
- A game is five rounds, and the lowest total is best. Taking the fewest, highest tiles each time scores about 56.
- Code: `src/apps/ShutBoxApp.cpp`. Save: `/data/shutbox.txt`.

---

## For developers

- `GameShell` (`include/GameShell.h`) is the frame shared by the twenty-seven games from Channel Balloon onwards: title screen, paged help, buttons, the refresh policy and the saved game. A game supplies its screens, its actions and one `io()` function that lists what it saves (`include/GameArchive.h`); a save that cannot be read in full is discarded rather than half loaded. Every saved number that is used as an index, a count or a divisor is read with `ranged()`, which refuses a value outside its limits (and, when writing, clamps to them, so that a file is never written that cannot be read back). A model's `io()` should also refuse combinations that leave the player with no move, but must accept every state that play can reach: `test_game_rules` saves and reloads games at every stage to check both.
- The rules live apart from the drawing code: `include/GameModels.h` / `src/apps/GameModels.cpp` for the twelve games from Channel Balloon to Yacht, and `include/GameRules.h` / `src/apps/GameRules.cpp` for the fifteen from Wagon West to Shut the Box. `tools/test_game_models.cpp` and `tools/test_game_rules.cpp` check them on the host and play each game thousands of times with a few simple strategies; the figures quoted above come from them:

  ```bash
  g++ -std=c++11 -O2 -Iinclude -o test_game_models tools/test_game_models.cpp src/apps/GameModels.cpp && ./test_game_models
  g++ -std=c++11 -O2 -Iinclude -o test_game_rules tools/test_game_rules.cpp src/apps/GameRules.cpp src/apps/GameModels.cpp && ./test_game_rules
  ```

  The last section of `test_game_rules` damages saved games at random and plays on from whatever still loads; add `-fsanitize=address,undefined -g` to the compile line to have a bad index or overflow reported.
- Model code is compiled for the device with the Arduino headers, whose macros include `LOW`, `HIGH`, `INPUT` and `DEFAULT`: do not use those names for enumerators. Only the device build (`pio run -e t5-47-s3`) will tell you.
- Emblems for the list and title screens are generated by `tools/generate_ui_icons.py`.
- To add a game: write the model and its checks, derive an app from `GameShell`, give it an `AppId` at the end of the enum in `include/Launcher.h`, register it in `src/ui/Launcher.cpp` and add a row to `kGames` in `src/apps/GamesApp.cpp`.
