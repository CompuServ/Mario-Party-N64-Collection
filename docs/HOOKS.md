# Hooks and patches

Each recomp's changes live in its `collection` branch: `us.toml` (the section headed "Mario Party N64 Collection"),
`patches/collection.c` (MIPS C), two or three natives at the end of `patches/syms.ld` (dummy addresses 0x8F0000xx),
and `CMakeLists.txt` (compiles the collection's `src\` file). The natives' C++ is in the collection's `src\`:
`collection_mp1.cpp` (MP1) and `collection_game.cpp` (MP2 and MP3 both compile this one copy).

## How a hook is written

```toml
[[patches.hook]]
func = "func_800F731C_GameModeOverworld"
before_vram = 0x800F775C
text = "ctx->r5 = 0;"
```

`text` is C inserted into the generated code. To call a patch function and keep the registers:
`recomp_context saved=*ctx; f(rdram,ctx); gpr r=ctx->r2; *ctx=saved;`. Branch targets exist as labels
(`L_80106BF0`), so hook text can `goto` them. A native is `extern "C" void name(uint8_t* rdram, recomp_context* ctx)`.

## Mario Party 1

| Function | Before | What |
|---|---|---|
| func_800F731C_GameModeOverworld | 0x800F775C | Warp Pipe choice defaults to Depart (a1 = 0) |
| func_800F731C_GameModeOverworld | 0x800F7454 | 0x96/0x97 → empty message, records the window |
| func_800F731C_GameModeOverworld | 0x800F7508 | last-shown line −1, clears the village window |
| func_8006F9B0 | 0x8006FB60 | one scripted A (0x8000) in the text window's update |
| func_800F72E0_AdventureModeSetup | 0x800F77F4 | 0x284 → "Pick a Mario Party." menu text |
| func_800F72E0_AdventureModeSetup | 0x800F781C | runs the Party menu (`collection_run_menu`) |
| func_800F72E0_AdventureModeSetup | 0x800F7928 | B on the number of players → back to the menu |
| func_800F72E0_AdventureModeSetup | 0x800F86A0 | `collection_setup_frame` (fade + launch) |
| func_8001A0F0 | 0x8001A304 | boot: take the return, add totals, save (func_8005B244) |
| func_800F6704_LogosSequence | 0x800F6718 | Start counts as pressed on a return |
| func_800F6774_LogosSequence | 0x800F67B8 | omOvlCallEx(0x61) → 0x69 on a return |
| func_8005835C | 0x800583B4 | debug menu hold check (pause watcher) |
| func_8005835C | 0x8005844C | R suppressed while the menu is held |
| func_800F67B0_MushroomBank | 0x800F6874 | bank stars ";%5d" |
| func_8005A4C0 | 0x8005A73C | Item List stars "%4d" |
| func_8005835C | 0x80058394 | debug menu L+R count, every watcher frame (banner too) |
| func_800F6610_MinigameInstructions | 0x800F6610 | practice: restore players/system after a practice, disarm, allowed? |
| func_800F7C58_MinigameInstructions | 0x800F7FD0 | header process (0x800F84B0) → practice labels |
| func_800F7C58_MinigameInstructions | 0x800F808C | practice: R arms/disarms (C buttons masked while armed); ready up: Start held back until everyone is ready |
| func_800F7C58_MinigameInstructions | 0x800F82FC | practice: page shown taken as -1 → text redrawn |
| func_800F7C58_MinigameInstructions | 0x800F8314 | practice: armed → practice text, goto L_800F8440 (wait) |
| func_800F6990_MinigameInstructions | 0x800F6990 | a computer's 1-player board minigame skipped to the results (10 coins by skill); practice: frees windows, omOvlCallEx(minigame, 0, 0x14) itself, return (every mode) |
| func_800F7C58_MinigameInstructions | 0x800F8044 | practice labels come in as the text window opens |
| omInitObjMan | 0x8005D174 | practice minigame: blinking PRACTICE R process |
| omOvlGotoEx | 0x8005E054 | practice minigame leaving: func_80070ED4 frees its window system; going to results 0x7C/0x7B: minigame losses zeroed |
| func_800FA3A4_ResultsScene / _ResultsEternalStar2 | 0x800FA584 | bank stars kept to 9,999 instead of 100 |
| func_800FF0A0_AdventureModeSetup | 0x800FF320 | new party: message speed Fast (GwSystem+0x24 = 2) |
| func_800F7008_MushroomShop | 0x800F7038 | lock function skipped: every item not yet bought for sale |
| func_8005A4C0 / func_8005AA88 | 0x8005A99C / 0x8005AB4C, 0x8005ABA0, 0x8005AC20 | village Start pages: Mario Party 1 Records and Mario Party 2 Records pages made (their window pictures in the patches' memory, not the game's heap), 1280-wide cycle, moved, removed |
| LoadFormFile | 0x80017528, 0x80017554 | rules screen: characters' models noted for the ready-up buttons |
| func_800F8ED4_MinigameInstructions | 0x800F8F18 | the game's START sign hidden |
| 0x7B column moves (func_800F6DCC, F72B0, F75C0 x2, F7914, F7CCC) | 0x800F6ECC, 0x800F7598, 0x800F7798, 0x800F78C8, 0x800F7A20, 0x800F7D74 | Stadium coin towers: empty column hidden, a low column kept above the floor and scaled (0x800F6EF8 keeps the scale) |
| DataRead | 0x800145B0 | ID with a game in the top byte (2 = MP2) served from the graphics cache |
| func_8005727C (turn loop) | 0x800576FC, 0x8005771C | spaces to the star: dice block up (graph built, label made) / roll done (label removed) |
| func_800417B4 (dice block process) | 0x800417EC | label placed under the player each frame |
| func_8003C218 / func_8003BB48 / func_8003B908 | 0x8003C230, 0x8003BB98, 0x8003B908 | fork arrows: made (a1 = ways' first spaces), each frame (s1+0xC highlighted way), removed |
| func_800F6610_GameModeOverworld | 0x800F6880 | 100+ bank stars and Bowser's board bought: flag 0x17 set, so the village opens Eternal Star |
| omOvlReturnEx | 0x8005DFB8 | skipped once a practice was quit with R (no second return) |
| func_80056B78 | 0x80056CBC | turns at a new party: 15/20/30 or the picked count |
| func_800FF328_AdventureModeSetup | 0x800FF3A8, 0x800FFA70, 0x800FFC34, 0x800FF830, 0x800FFF70, 0x800FF610, 0x800FF6A8, 0x800FF74C, 0x80100148 | turn clock: targets 45/135/225, stick to four quarters, choice 1-4, B at ?, the custom picker, Yes on ?, Toad's lines |
| func_8010042C_AdventureModeSetup / func_80100198 | 0x801004A0 / start | clock numbers and stars laid out and painted; second models follow |
| func_800F6610_GameModeOverworld | start | village at 4:3 (collection_village_4x3) |
| func_800F7020_OptionsHouse | 0x800F7270, 0x800F7324 | erase warning text; Start on Erase Data deletes MP2/MP3 saves |
| func_800F72E0_AdventureModeSetup | 0x800F7854 | Stadium setup: 0x26D skipped, straight to 0x26E |
| func_8005AA88 | 0x8005AAA8 | village Start pages: left/right taken away while a slide runs and 15 frames (half a second) after (`collection_records_input`) |

## Mario Party 2

| Function | Before | What |
|---|---|---|
| func_80102C88_37F938_name_5B | 0x80102E08 | Mario Land cursor on Horror Land |
| func_801068C4_383574_name_5B | 0x801069B0 | skip Toad's greeting / Rules Land (`goto L_80106BF0`) |
| func_801076B8_357CC8_name_51 | 0x80107714 | latch the human players' totals |
| func_801076B8_357CC8_name_51 | 0x80107794 | party over → back to MP1 |
| func_80066994_67594 | 0x800669EC | debug menu hold check (turn-start gate, 3 s by osGetCount) |
| func_80066994_67594 | 0x80066ADC | R suppressed |
| func_8005DA20_5E620 | 0x8005DB1C | pause's menu process → `collection_debug_process` |
| func_8005DA20_5E620 | 0x8005DB90 | pause's quit branch: End Party / Reset / Quit Game |
| omOvlGotoEx | 0x800771EC | mode=coaster: Mario Land → the Coaster's pipe room; once in, the title (0x62) or Mini-Game Park event 4 → back to MP1 (`collection_mode_goto`) |
| func_8007388C_7448C | 0x80073B10, 0x80073B28, 0x80073B4C | Coaster pause, Leave: "Go back to the Mushroom Village?" (for 0x5C9), Yes default, 0x5CA skipped |
| func_80063308_63F08 | 0x8006358C | new party: message speed Fast (GwSystem+0x26 = 0) |
| func_80063308_63F08 | 0x80063538 | turns at a new party: 15/20/30 |
| func_8004AD34_4B934 | 0x8004B08C, 0x8004B0A0, 0x8004B0B4 | minigame reroll until total - 14 |
| func_8010C268_263368_ChanceTime | 0x8010C330 | Chance Time stage from the turns |
| func_8010881C (0x5F, 0x60) | start | turn tier tables from the turns |
| func_80109478_374B78_MinigameParkSetup | 0x801094EC | dial numbers painted 15/20/30 |
| func_80102AD8_36DC78_BootLogos | start | collection: no logos, black held, done flag (u16 0x801011FC) |
| func_80102800_3D4D20_TitleScreenAndIntro | start | collection: title's first start = its Start (Mario Land) | (also with MP_TEST_BOARD)
| func_80103B54_380804_name_5B | 0x80103D00 | board select: slots 6 (Option Laboratory) and 7 (Mini-Game Land) not choosable |
| omMain | start | in Mario Land (0x5B): those two icons painted out of the board picture |
| func_801033E0_36EAE0_MinigameParkSetup | 0x80103468 | Stadium state 6: Trial set and state 0, or the leave question after B |
| func_80110350_37BA50_MinigameParkSetup / func_801103A4_37BAA4 | start | Stadium welcome 0x687 skipped (message and its wait) |
| func_800650F0_65CF0 | 0x80065620 | spaces to the star: letter widths and pictures prepared at the turn's start, before its help lines (`collection_star_turn_start`) |
| func_800650F0_65CF0 | 0x80065658, 0x800656C0 | dice block made / ended: "N to the [star]" above the help lines (`collection_star_dice_up`, `_done`) |
| func_800419A4_425A4 | start, 0x80041A54 | junction arrows: their list (a1) kept; the label made once the arrows are (`collection_star_fork_list`, `_start`) |
| func_800412CC_41ECC | 0x8004131C | arrows each frame: the highlighted way (s1+0xC) shown (`collection_star_fork_frame`) |
| func_8004108C_41C8C | start | arrows removed: the label removed (`collection_star_fork_end`) |
| omMain | start | the label hidden while the board is paused or the help lines are down (`collection_star_frame`) |

## Mario Party 3

The survey's hooks come first in `us.toml`; the collection's title redirect is chained into the survey's
`omOvlGotoEx` hook text (0x80048228): `collection_title_goto`.

| Function | Before | What |
|---|---|---|
| omOvlGotoEx | 0x80048228 | 0x7A → 0x79 becomes file 1 "Mario" + Star Lift (0x78) |
| func_801096AC_boardresult2 | 0x801096DC | party over → back to MP1 |
| MBPauseCreate | 0x800F20E0 | pause quit branch: `collection_pause_quit` (Quit Game / debug Reset → MP1; End Party queues 0x4F, a0 = 1) |
| MBPauseCreate | 0x800F1FB4 | omAddPrcObj(MBPauseMain) → `collection_debug_process` while the debug menu opens |
| func_800FF158_shared_board_00112D78 | 0x800FF1B0 | debug menu hold check (pause watcher); opened → `goto L_800FF178` |
| func_800FF158_shared_board_00112D78 | 0x800FF2D0 | R (map) suppressed while L is held |
| func_80105DB4_msetup | 0x80105E08 | B on the Star Lift → back to MP1 |
| func_8010B82C_msetup | 0x8010B82C | Tumble's message helper: skip 0x1500 / 0x1502 in collection mode (`collection_lift_message`) |
| func_8010B858_msetup | 0x8010B858 | Tumble's wait helper: returns 0 after a skipped message (`collection_lift_wait`) |
| func_8010BA70_modesel | 0x8010BC74, 0x8010BC90, 0x8010BB00 | mode=story, B on the story map: the question noted, Yes default, "See you later!" (0x3116) skipped |
| func_80106BA0_modesel | 0x80106CAC | the question's text: a heap copy of "Go back to the Mushroom Village?" for 0x3115 |
| func_80107CEC_modesel | 0x80108550, 0x80108854 | mode=story exit: black fade instead of white; back to MP1 |
| MBSaveInit_0010C9A4 | 0x800F8F74 | new party: message speed Fast (GwSystem+0x14 = 0) |
| func_800FC5D8_name_81 | 0x800FC71C | Duel new party: message speed Fast |
| func_80115EE0_msetup | 0x801163E4, 0x80115F98 | turn presets 15/20/30; dial plates painted |
| func_80105C80_ovl_boot | start | collection: no logos, wipe opened on black, held, done flag (u16 0x800D530C) |
| func_801059A0_opening | start | collection: opening's first start = a process doing the title's Start |

## Natives (end of patches/syms.ld)

| Game | Addresses | Natives |
|---|---|---|
| MP1 | 0x8F00003C–0x8F000058 | recomp_collection_launch, recomp_collection_take_return, recomp_collection_return_applied, recomp_collection_cache_size, recomp_collection_cache_read, recomp_collection_mp2_records, recomp_collection_erase_saves, recomp_collection_mp3_records |
| MP2 | 0x8F000040–0x8F000058 | recomp_collection_active, recomp_collection_return, recomp_collection_mode, recomp_collection_log, recomp_collection_log_text, recomp_collection_dump, recomp_collection_test_board |
| MP3 | 0x8F000030–0x8F00003C | recomp_collection_active, recomp_collection_return, recomp_collection_mode, recomp_collection_log |
