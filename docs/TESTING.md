# Testing

Back up the saves first: `%LOCALAPPDATA%\MarioPartyRecompiled\` (MP1; the other recomps keep theirs beside it).
A backup from before any change is in `saves-backup-2026-11-23`.

## Incremental builds: the survey

Each recomp ships a survey (`patches/survey.c`, `src/game/survey.cpp`, hook at `omOvlGotoEx`'s start): a script
writes an overlay index into a struct found in RDRAM by its two magic words, and the next time the game changes
overlay it goes there instead. Use it to jump straight to the screen a change touches (a board, a menu, a result
screen) instead of playing up to it.

## MP2 boards with four computers: the test warp (build-046)

Start MP2 by itself (no handoff file) with `MP_TEST_BOARD` set to a board's index (0 Western Land, 1 Pirate Land,
2 Horror Land, 3 Space Land, 4 Mystery Land, 5 Bowser Land). It boots as always (the logos, so its data loads), skips
the title, Mario Land opens on Rules Land without Toad's greeting, and the survey sends Rules Land's trip to its board
to the chosen board with four computer players. Hold A (Space) through Rules Land's lines; the board then plays itself
(a human-only Start is still asked on a minigame's rules screen when a human takes part).

    $env:MP_TEST_BOARD = "3"; Start-Process recomp\mp2\build\MarioParty2Recompiled.exe -WorkingDirectory recomp\mp2; Remove-Item Env:\MP_TEST_BOARD

`MP_TEST_COMPUTERS` (a hex mask of players 1-4, default `F`) picks which players the computer plays: `E` keeps
player 1 human (Space at the dice block and the start banner; Enter on a minigame's rules screen).

Without the variable nothing changes (`recomp_collection_test_board`, MP2 0x8F000058, returns -1).

## MP1's Boo: the test switch (build-066)

Run MP1 with `COLLECTION_TEST_BOO=1`, start a party and hold L+R through a player's start banner. At the dice block the debug menu opens, and Add 20 Coins to P1 also sends that player to Boo (`2` sends them to Bowser instead, for comparison). Arm it on a computer's banner to test a human victim's A presses. After the event, the restarted turn crashes in `func_80064D38`. Bowser does the same, so the trigger causes it, not Boo: start a new party for the next test. Back up and restore MP1's saves around it.

## Milestone builds: full scripted tests

`tools\drive_game.ps1` starts a recomp (or `-Attach`es), presses keys and saves screenshots (PrintWindow,
DPI-aware). Steps: `wait:<s>`, `key:<k>`, `keys:A+B:<s>` (held together), `shot:<name>`. Keys: Enter = Start,
Space = A, LShift = B, E = L, R = R, WASD = stick. A `build\` exe needs `-WorkDir` = its repo root (it needs
`assets\`); a `bin\build-NNN` exe runs from its own folder. `-Keep` leaves the game running.

A milestone pass runs the whole loop: MP1 village → Warp Pipe → Pick a Mario Party → MP2 (and MP3) → debug menu
End Party → results → back in MP1 with the totals added; Quit Game and Reset from each game; B paths.

## Transitions between games

Start the build's `MarioPartyCollection.exe`. A handoff file with `state=quit` makes MP1 boot straight into the
village (skips its title and file screens). `tools\capture_screen.ps1 -OutDir <dir> -Count 40 -IntervalMs 350`
captures the whole screen (what the player sees, desktop included) and saves a contact sheet; run it as a job while
`drive_game.ps1 -Attach` presses the key that starts the handover. F11 toggles fullscreen (`key:F11`).

## Checking addresses on the real game: ares

ares (`emu\ares-148-release`) runs the original ROM with a GDB server (Settings > Debug; port 9123). Use it to confirm
an address before hooking it, or to compare the recomp against the original:

    powershell -File tools\ares_gdb.ps1 -Read 0x800ED140 -Length 8
    powershell -File tools\ares_gdb.ps1 -Write 0x800ED140 -Hex 000003E7
    powershell -File tools\ares_gdb.ps1 -Packet "Z2,800ed140,4"     # write watchpoint (a stop shows the writer's PC)

ares halts the game while a client is asking; the script detaches (`D`) at the end, which resumes it. Any GDB client
works too (e.g. `gdb-multiarch` in WSL with `target remote <Windows IP>:9123`), but ares drops a client whose first
byte isn't `+`. Leave "Use IPv4" off unless WSL needs it: with it on, ares listens on every network interface.

## Crashes

From build-054 each game writes `crashes\crash-log.txt` (time, program, build, exception, module+offset) and a minidump
(`crash-<date>-<time>-<program>.dmp`) in the collection folder (`src\collection_crash.hpp`); read an offset against that
build's `bin\build-NNN\pdb\` (the same `llvm-symbolizer` line), or open the dump in Visual Studio or WinDbg with that folder
as the symbol path. Otherwise:

Windows event log, event ID 1000, gives the fault offset. Symbolize with the RelWithDebInfo `.pdb`:
`llvm-symbolizer --obj=build\MarioPartyRecompiled.exe 0x<140000000 + offset>`.
