# Changelog

Mario Party N64 Collection joins the recompilations of Mario Party 1, 2 and 3 into one collection for PC. You supply your own ROMs; none are included.

Every test version is a numbered build (build-001, build-002, and so on). A star (★) marks a milestone build. An alpha is a build that was released to testers; its alpha number is shown in brackets. Newest builds are first. This list covers what a player would notice. `BUILDS.md` has the technical detail for each build.

## build-067

- Boo's coin stealing in Mario Party 1 now follows Mario Party Jamboree. The victim gets 5 seconds to press A. Pressing nothing loses 23 coins. One press loses 15 to 19. The more you press, the fewer you lose, down to 5 to 14 coins at 40 presses or more. Computer players count as one press.
- The little Boo over the victim's coins plays its sound more often while they press.
- At a fork, the space picture after "N to the [star] -" is no longer upside down.
- The Mario Party 1 debug menu has three new options at the bottom: Visit Boo, Visit Bowser and Visit Toad. Each sends the player whose turn it is to that event, then ends their turn. Visit Toad puts them on the star, buys it (giving them the coins if they're short), and the star moves on as usual. They count as having landed on a blue space, and their next turn starts where they were.
- Controller rumble is sent far less often, which should stop wireless controllers from disconnecting when all four rumble at once. This applies in all three games.
- Updated Mario Party 3's release notes from upstream (no change in the game).

## build-066

- Boo in Mario Party 1 now works as in Mario Party 2 and every Mario Party since. Boo asks "Shall I steal Coins or Stars from a rival and give them to you?". Stealing coins costs 5 coins, stealing a star 50. A choice you can't use is greyed out. With fewer than 5 coins, Boo won't help.
- "Steal from whom?" has a new Random choice above View Map. The cursor spins back and forth over the players, slowing down until it stops on one who has coins (or a star). Random is greyed out when only one player can be stolen from.
- When Boo steals coins, the victim is warned and gets a few seconds to press A as fast as they can to pull Boo away. Computer players press too, faster the harder they are. How many coins Boo takes follows Mario Party 2: more later in the party, fewer the more A was pressed. Boo then says how it went, as in Mario Party 2.
- The little Boo over the victim's coin panel now wiggles, with its sound, the whole time the victim is pressing A, instead of waiting still.
- The start screen's "Online" option is now called "Online Play" in Mario Party 1 and 3, as in the controller menu.
- Updated Mario Party 3 to v0.2.109.

## build-065

- The Online Play question now reads "Would you like to enable Online Play? Any unsaved progress will be lost."
- The controller menu's questions (Online Play, Restart, Quit Game) are laid out in two rows of equal length, and Yes and No sit centred in their highlight.
- Mario Party 1's start screen shows the MP1/MP2/MP3 ROM status right under Start Game, with Online below it.
- During an online match, Mushroom Village shows ONLINE in its lower left corner, in the game's own yellow-and-orange board-name letters, every time you're in the village.

## build-064

- New "Online Play" in the controller menu, under Continue, to try the recompilations' new online play: after Yes, the game restarts at its start screen, where "Online" hosts a room or joins one by address or room code. Mario Party 1 and 3 have it; Mario Party 2 shows it greyed until its recompilation gets online play.
- Mario Party 2's board select keeps Mini-Game Land and the Option Laboratory painted out, now also when the game draws more than usual before it.
- Updated Mario Party 1 to v0.2.100.

## build-063 ★ milestone (alpha-19)

- Updated to the latest Mario Party 1, 2 and 3 recompilations (Mario Party 1 v0.2.99, Mario Party 2 v0.2.92, Mario Party 3 v0.2.108). New from them: a Message Box Text setting, high-detail character models in Mario Party 1, and many more minigames, boards and Story Mode scenes drawn to the sides of a widescreen window, plus smoother pacing at 120 Hz and above.
- Includes everything since alpha-18: Reassign switches Bluetooth controllers off as the Switch does, closing the window asks the collection's Quit question straight away, and the controller menu works with the mouse and touch screens.

## build-062

- Assign Controllers' Reassign now really switches the controllers off, like the Switch's "Change Grip/Order": every Bluetooth controller (Switch Online N64, Pro Controller, Joy-Con, PlayStation) disconnects and its lights go out; it stays paired. Each player switches theirs back on (press a button) in turn, and it lights up as their player number and rumbles. Wired and other controllers have their lights cleared and join with any button. While you wait, the status bar shows only the players who have joined.
- Fixed Reassign ending early: once player 1 had joined, the next player's button also pressed the screen's buttons (A confirmed with one player, B cancelled). A controller's first press now only joins it.
- Closing the window (its close button or Alt+F4) shows the collection's "Would you like to Quit the game?" question straight away, without the menu flashing up first, and from the very start of the game. The recompilation's own "Are you sure you want to quit?" no longer appears.
- The controller menu works with the mouse and touch screens: point at an item to highlight it, click or tap it to choose it, the same for Yes and No.
- Updated to the latest Mario Party 1, 2 and 3 recompilations, with their widescreen and minigame fixes.

## build-061 ★ milestone (alpha-18)

- Nintendo Switch Online N64 controllers now have the right buttons in all three games: B is B, the C buttons are the C buttons, Z is Z (the ZR button on the back is Z too), and the Capture button opens the menu. Before, C-left acted as B, B acted as C-right, and C-right opened the menu. If you change a controller's buttons in Settings afterwards, your change is kept.
- Assign Controllers works like the Switch's "Change Grip/Order": choose Reassign and every controller's lights go out. Each player then presses a button, or switches their controller on, and it lights up as their player number and rumbles at once. Controllers nobody picks up stay out of the game until they are switched off and on again.
- Player 1's controller gives a short rumble when the collection starts, so the person in charge of the menus knows it without looking at the lights.
- A controller that runs out of battery and is plugged in with its cable now keeps its own player number.
- Fixed the stick moving by itself in Settings after you let go of it (up or left kept repeating).
- Updated to the latest Mario Party 1, 2 and 3 recompilations, with their fixes and their crash reports.

## build-060

- Controllers work like on a console. Each controller you turn on takes the next free player number and keeps it. If one is switched off or its battery dies, only that player shows as Disconnected; nobody else changes number, and the player lights stay as they are. Turn it back on and it is that player again. A new controller fills the first empty player.
- The player order is kept when you go from Mario Party 1 to 2 or 3 and back. A new launch starts fresh, in the order the controllers are found. Assign Controllers still lets you set the order by hand.
- Closing the window (its close button or Alt+F4) now asks the same "Would you like to Quit the game?" question as Quit Game in the menu. No takes you back to the game.
- The controller status at the bottom of the menu shows each controller's name under its player (for example "Xbox Series X Controller" or "PS5 Controller").
- Fixed the menus' random inputs: phantom stick moves when several controllers are connected, and the C buttons of a Nintendo 64 controller acting as B. Each controller's own B now goes back, including out of Settings.

## build-059

- The controller menu shows the Mario Party N64 Collection logo above it, fading in and out (a quarter of a second) as the menu opens and closes, and back in when you return from Settings or Assign Controllers.
- The controller status ("Player 1: Connected | ...") now has its own small window at the bottom of the screen. It stays up during the Restart and Quit questions and on the Assign Controllers screen, and is hidden in Settings.
- The build number is shown in small white text in the lower left of the menu, for testing.
- The "Assign Players" screen is now called "Assign Controllers", like the menu item, and B (or Star or Back) takes you straight back to the menu.
- Player lights: another fix for a controller keeping its old player lights after moving up a slot. The collection now really resends every controller's number when the order changes. It also writes what it sent to `controllers.log` in the collection's data folder; please send that file if the lights are still wrong.

## build-058

- The controller menu now asks before Restart and Quit Game, with No highlighted first so a stray press can't end your party: "Would you like to Restart the game? You will return to the Mushroom Village and all unsaved progress will be lost." and "Would you like to Quit the game? Any unsaved progress will be lost."
- The menu shows each player's controller: "Player 1: Connected | Player 2: Disconnected | ...", white when connected, grey when not, and it updates while the menu is open.
- Player lights follow the player order: when a controller leaves or joins and players move up (player 2 leaves, player 3 becomes player 2), every controller's lights are updated to its new player number.

## build-057 ★ milestone (alpha-17)

- New controller menu. Press the Star button (8BitDo 64 or NSO N64 controller), Back/View/Select on other controllers, or Escape on the keyboard during a game, and pick with Up/Down and A:
  - **Continue** (highlighted first): back to the game. B, Star or Back also close the menu.
  - **Restart**: straight back to Mario Party 1's Mushroom Village, from any of the three games, to pick something else to do. Nothing from the party in progress is kept.
  - **Assign Controllers**: the Assign Players screen; the menu comes back when you are done.
  - **Settings**: the usual settings. B now leaves them and returns to this menu, with Settings still highlighted.
  - **Quit Game**: closes the game, back to your desktop or game launcher.
- The Home button is left to Steam and the system.
- Fixed: "Player N Controller Connected" notices and player lights could stay off in MP2 and MP3 (and in MP1 after coming back from them) until a menu had been opened.

## build-056

- First launch only: on a tablet (a touch screen or tablet flag, plus a screen rotation sensor), or when started from Steam, another game launcher, SteamOS or Wine, the collection opens fullscreen. After that it keeps whatever you choose (Graphics tab, F11 or Alt+Enter), however it is started.
- Controllers are told which player they are, so pads whose player lights the system can drive (Switch Pro and NSO controllers, PlayStation pads) show P1-P4.

## build-055

- MP1 and MP2: the "N to the star" count at the dice block now appears a quarter of a second after the dice block (was half a second).
- 8BitDo 64 controller: its B button now works as the N64 B button (it was acting as C-right).
- Fixed players 1 and 2 swapping when switching between games with two controllers of the same model: the player order from the collection's list is now restored, and only Assign Players changes it.
- The three games now share one controller database: a controller mapping added to any game's `recompcontrollerdb.txt` reaches the other two the next time a game starts.
- MP3: all four players can be computers in Party Mode. Story Mode keeps one human player, because you have to win its boards yourself.
- New tool for testers: `TabletProbe.exe` (in the build folder, not in alphas) shows what Windows reports about touch, pen and screen rotation, to help detect tablets later.

## build-054

- MP1 and MP2: the "N to the star" count at the dice block now appears half a second after the dice block does, once the board has settled (looking into an occasional MP1 crash on the first turn after a minigame's results).
- New crash log: if a game crashes, a line saying when, which game and which build is added to `crashes\crash-log.txt` in the collection's data folder (`%LOCALAPPDATA%\MarioPartyCollection`, or `Data\` in Portable Mode), with a small crash dump beside it. Please send both with a crash report.
- MP3: checked that the pause menu's Control Settings can make all four players computers in Party Mode.
- From this build on, every build's changes are published on GitHub, with this changelog.

## build-053

- Updated all three games to the latest upstream versions, including the new Input Lag option on the Graphics tab and upstream's bug fixes.
- Internal: added a tool that checks the collection's changes against upstream's before each merge, and wrote down the merge rules.

## build-052 ★ milestone (alpha-16)

- Fixed the 8BitDo 64 controller not working in a game after a launch or a switch between games until it was switched off and on.
- Controller assignments from the previous build now hold for every controller, in all three games.

## build-051

- Controllers are assigned the way a console does it. The first four connected controllers play, in the order they were seen, and the order is remembered across games and launches.
- A new controller takes the next free player. If one disconnects, the players after it move up, and when it returns it gets its slot back.
- Controllers that are not game pads (flight sticks, wheels) never play. A Bluetooth pad's cabled copy is ignored.
- New popup "Player N Controller Is Now Player M" when a controller moves to another player.
- 8BitDo 64: both Z buttons act as the N64 Z button.

## build-050

- Added support for the 8BitDo 64 controller in all three games (it was not recognized as a game controller before).

## build-049 ★ milestone (alpha-15)

- Updated all three games to upstream's latest versions.
- New popup in all three games: "Player N Controller Connected" or "Disconnected" appears at the top of the screen for three seconds.
- MP1 village Start pages rest half a second after each move (was a full second).

## build-048 (alpha-14)

- MP2: the "spaces to the star" count only counts to Toad's star, never Baby Bowser's fake star.
- The launcher background now shows a notice: the software must not be sold, and you must use your own copies of MP1, 2 and 3.
- Settings, Save Data: new View License screen with the project and upstream credits and the GNU GPL v3 text.

## build-047

- MP1: hidden dedication in the Option House. Hold L+R for 3 seconds to show it, and press B to close it.
- MP2: each player's coins are kept between 0 and 999 and stars between 0 and 99, so debug menu maximums can no longer push them past the limits.
- A reported MP2 crash at the minigame roulette could not be reproduced.

## build-046 (alpha-13)

- MP2: "spaces to the star" now works on all six boards (including Western Land's train loop and Mystery Land's pipes).
- MP1: the village Start pages can now only move about once a second. Pressing left or right quickly could crash the game.

## build-045 ★ milestone (alpha-12)

- MP2: "N to the [star]" is shown at the dice block for every player, in one line above the help text. At a junction it shows the count for the highlighted way and the space you would land on.
- MP1: coming back to the village now fades in from black, without the N64 logo.
- Upstream updates merged into all three games.

## build-044 (alpha-11)

- MP2: Mini-Game Land's star and the Option Laboratory's spoon and wrench no longer show on Mario Land's board select.

## build-043 (alpha-10)

- MP1: the village Start screens get a fifth page, Mario Party 3 Records (Pump, Pump and Away, Mario Puzzle Party Pro, Bowser Toss, Cosmic Coaster, Water Whirled, Rockin' Raceway, Stardust Battle and Dizzy Dinghies). It reads from your MP3 save.
- Fixed a crash caused by the records pages.

## build-042 (alpha-09)

- MP2: Mini-Game Land and the Option Laboratory can no longer be chosen on the board select in collection mode, because they are reached from MP1's village.
- MP1: erasing data in the Option House now also erases MP2's and MP3's saves, and the message says so. MP3 makes a new file 1 "Mario" at its next start.

## build-041 (alpha-08)

- MP1's village is always drawn at 4:3, so a wide window no longer shows stray corners or the Start pages beside it.
- The Pot o' Skills (Mini-Game House) asks "Pick a Mario Party." You can pick MP1 or MP2 for the Mini-Game Stadium.
- MP2 opens on its Stadium's Trial Mode only. Pressing B asks "Go back to the Mushroom Village?"
- MP2's debug menu cannot give stars while the Stadium plays.

## build-040 (alpha-07)

- MP2 and MP3 now start straight away from MP1: no logos, intro or title. They fade in from black.
- MP1's village Start pages no longer show at the sides of a wide window.

## build-039 (alpha-06)

- Fullscreen now also works when the collection is started from the Xbox app or from a launcher that starts games through the desktop.
- The Playnite add-on now fills in the game's details by itself when Playnite starts. It also comes as a file you can drop onto Playnite to install.
- The launcher writes a log of how it was started, for troubleshooting.

## build-038 (alpha-05)

- When started from a game launcher (Steam, Xbox app, Epic, GOG Galaxy, Playnite and others) or on SteamOS, Wine or Proton, the collection now starts in fullscreen.
- Added library artwork (cover, banner, background and logo) for game launchers.
- Added a Playnite add-on that adds the game with its details.

## build-037 ★ milestone (alpha-04)

- The Settings tab "Collection" is now called "Save Data". It warns in red not to turn off Portable Mode on SteamOS, Wine or a gaming handheld PC.
- A portable install that is missing ROMs or saves now restores them from the normal data folder when the collection starts.
- New launcher icon: three dice showing 1, 2 and 3.
- Added a README with ROM requirements, MP1-only play, Save Data and Portable Mode.

## build-036 (alpha-03)

- ROMs can be loaded in any order and number from MP1's first screen with "Load Game ROMs". A status line shows which are ready, for example "MP1 Ready | MP2 Not Ready | MP3 Ready".
- MP1 is needed to start. MP2 and MP3 are optional: choosing one without its ROM says "Please load the MP2 ROM", and you can return to MP1 or quit.
- New Portable Mode: keeps all data in folders beside the program. It is off by default on Windows and native Linux, and on under Wine, Proton and SteamOS. It can be switched in Settings.

## build-035 (alpha-02)

- MP1's first screen can also load the MP2 and MP3 ROMs, so MP2 and MP3 never stop at a launcher of their own.
- The title then reads "MP2 & MP3 Ready" when both are loaded.
- Wrong ROM files get a message naming the file.

## build-034 (alpha-01)

- First alpha for testers.
- Rebuilt all three games on the latest upstream versions. This also fixes MP2's black screen when entering Woody's shop in Mini-Game Land.

## build-033

- Turn presets are now 15, 20 and 30 turns in all three games (were 20, 35 and 50). Custom "?" turns go from 10 to 50 in steps of 5.
- MP1's setup clock has a fourth "?" option. Toad asks "Please pick the number of turns."
- MP3's dial and Tumble's lines use the new presets.
- MP2's presets and dial are updated. MP2's custom "?" is not added yet.

## build-032

- MP1: Eternal Star opens once Bowser's Magma Mountain is bought and the bank holds 100 or more stars, so stars brought over from MP2 and MP3 count.
- MP1: no star counter on Eternal Star, because it would give away the Warp Pattern puzzle.
- MP1: at a fork, the space you would land on now shows correctly on every way, and the label is evenly spaced.

## build-031 ★ milestone

- MP1: "spaces to the star". While the dice block is up, "N to the [star]" is shown under the player, computers included.
- At a fork it shows the count for the highlighted way and the space you would land on.
- Wario's Battle Canyon shows the count only on the star's island, because its cannons fire at random.

## build-030

- MP1: the village Start pages get a fourth page, Mario Party 2 Records (Bobsled Run, Handcar Havoc, Sky Pilots, Mecha-Marathon, Slot Car Derby). It is read from your MP2 save each time.
- MP3 Story Mode: pressing B on the story map asks "Go back to the Mushroom Village?" (Yes by default) and returns to the village.
- MP2 Coaster: Leave the Coaster asks the same question, and every way out of the Coaster returns to the village.

## build-029

- MP2 Coaster opens straight in the Coaster's pipe room. Its "You're leaving?" question now reads "Go back to the Mushroom Village?"
- MP3 Story Mode always opens on the story map, not on the last chapter's clear scene.

## build-028 ★ milestone

- MP1's raft now asks "Pick a Mario Party.": MP1's Mini-Game Island, MP2's Mini-Game Coaster or MP3's Story Mode.
- MP2 in this mode opens the Coaster with every minigame unlocked.
- MP3 Story Mode continues your saved story.
- MP1: all players' ready-up buttons show as dimmed before the minigame starts.
- The launcher now has the game's icon.

## build-027

- New build folder layout: the launcher at the top, MP1 in its own folder, with MP2 and MP3 beside it.
- MP2: the warp pipe room's "Leave the Warp Pipe?" and pressing B on the board select (Toad asks "Go back to the Mushroom Village?") return to MP1's village.
- MP3: Tumble's question reads "Go back to the Mushroom Village?"

## build-026

- Internal: the collection's code is now portable to Linux (and macOS paths). Windows behaviour is unchanged. No Linux package was built.

## build-025

- MP1: ready-up on the minigame rules screen. MP2's START/PRESS button shows above each player, and the minigame starts only after every human has pressed Start. Computers follow.
- Practice still starts on one press.
- The game's own START sign by the preview is hidden.

## build-024 ★ milestone

- MP1: the village Start screens get a third page, Mario Party 1 Records (Slot Car Derby, Bobsled Run, Handcar Havoc, Bumper Ball Maze, Shy Guy Doll).
- Fixed the Stadium coin towers again: coin stacks with few coins no longer drop below the podiums.

## build-023

- MP1: a computer's one-player minigame in the Mini-Game Stadium is skipped to the results too.
- Fixed the Stadium's coin towers showing coins below the podiums.
- Mushroom Shop: every item (No Koopa, No Boo, Credits, Magma Mountain, Gameballs) is for sale from the start.

## build-022

- Message speed starts at Fast in each new party, in all three games.
- MP1: coin battles (Crane Game, Bash 'n' Cash, Grab Bag) give at most 30 coins a player.
- MP1: a computer's one-player minigame on a board is skipped straight to the results. It gives 10 coins at 50, 75 or 90 percent by skill level (Easy, Normal, Hard).

## build-021

- MP1: Crane Game returns to its own prizes (a third of a grabbed player's coins, 10 for the chest, 5 for the bag, 1 for a coin). The grabbed player still loses nothing.
- Bowser's events, Chance Time and Boo still take coins.

## build-020 ★ milestone

- MP1: no coins are lost in minigames, so results only give coins.
- Crane Game: the player with the crane wins 20 coins and nobody loses any.
- Bowser's events still take coins.

## build-019

- MP1: the minigame rules screen now uses MP2's look (pill buttons) when the MP2 ROM is loaded. Without it, the plain text windows remain.
- A QUIT PRACTICE R banner shows during practice. Holding R for a third of a second returns to the rules screen.
- Internal: a graphics cache is built from the MP2 ROM when MP1 starts. Nothing from it is shipped.

## build-018

- MP1: bank stars can go up to 9,999 after a party (they were limited to 100).
- Debug menu: Max Stars P1 is greyed out and refused in Mini-Game Island and the Stadium.
- The blinking PRACTICE R label no longer has a window background.

## build-017

- MP1: practice works from every rules screen: the Mini-Game House, Stadium and Island as well as the board. It is not offered for a computer's one-player game.
- The first page of the rules screen is now called ADVICE.

## build-016 ★ milestone

- MP1: new Practice mode on the minigame rules screen. Press R to arm PRACTICE, and Start plays the minigame as practice. The game then returns to the rules screen with the board's coins unchanged.
- The rules screen shows GAME RULES, NEXT and PRACTICE.
- Practice works on the board and only when a human plays.

## build-015

- Debug menus: the L+R hold now also counts on a player's start banner and stays armed. The menu opens as soon as the dice block is up.

## build-014 ★ milestone

- New launcher, `MarioPartyCollection.exe`. It starts MP1 and shows a black backdrop between games. The window mode and place are kept from one game to the next.
- MP1 and MP2 debug menus use a blue window.
- MP1 and MP2 debug menu items now act on controller 1's player.

## build-013

- Settings are shared: MP2 and MP3 use MP1's settings and send their changes back to MP1.
- MP3's Star Lift opens on "How many will play this time?" and skips the welcome and Tumble's two pages.

## build-012 ★ milestone

- MP3: new debug menu (hold L+R for 3 seconds at the start of a turn): End Party Mode Immediately, Add 20 Coins, Max Coins, Max Stars, Reset.
- It is blocked in the Koopa Bank, during CPU turns and during minigames.
- End Party in MP3 adds your stars and coins to MP1.

## build-011

- Internal: reorganized the project folders and builds. MP2 and MP3 now share one copy of the collection code.

## build-010 ★ milestone

- MP2: new debug menu (hold L+R for 3 seconds at the start of a turn) with End Party and Reset.
- A full MP2 to MP1 round trip works. MP2's end-of-party totals were reading as 0 and are now counted.
- MP1's debug menu now holds the turn like the pause menu does.

## build-009

- Setup opens on "Pick a Mario Party".
- The village's bank and the Item List show stars in four digits.
- Fixed the village's scripted A press leaking into the setup window.

## build-008 ★ milestone

- MP1: new board debug menu with End Party Mode Immediately, opened like the pause menu.

## build-007

- The village opens on its cursor with the Warp Pipe's line.

## build-006

- Returning to MP1 now adds the totals and goes straight to the village. Fixed wrong music and sound effects.

## build-005 ★ milestone

- All three games launch: MP2 to Mario Land's board select on Horror Land without Toad's greeting, and MP3 to the Battle Royal Star Lift with file 1 "Mario".

## build-004

- The village opens on "Choose the place..." instead of Toad's greeting.

## build-003

- Internal: MP1's side of switching games (handing off to MP2 or MP3 and back). Returning with totals saved works.

## build-002

- The Warp Pipe offers "Pick a Mario Party." (MP1, MP2 or MP3), and B returns to the village.
- B on the number of players returns to the menu.

## build-001 ★ milestone

- First test build. Toad's Warp Pipe menu now defaults to "Depart for Adventure".
