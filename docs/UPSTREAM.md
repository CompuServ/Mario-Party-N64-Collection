# Upstream merges

Each recomp (`recomp\mp1`, `mp2`, `mp3`) follows n64hub's `main` (mario-party-recomp, mario-party-2-recomp,
mario-party-3-recomp): its new commits are merged into the `collection` branch, never rebased, so every merge is a
commit to look back at. This file logs each merge, newest first, for tracking and for finding what an upstream change
broke.

## The rule: upstream wins

Where upstream and the collection touch the same thing, upstream's version is kept and the collection's work is redone
around it:

- **A hook at the same spot** (the same function and `before_vram` in `us.toml`): upstream's hook stays; the
  collection's moves to another address in the function or goes, and its job is done there or another way.
- **The same function hooked elsewhere, or upstream's hooks there changed**: both are read; the collection's is
  adjusted if upstream's change moves what it relies on (registers, the code around it).
- **Native addresses** (`patches/syms.ld`, 0x8F0000xx): upstream's keep theirs; the collection's move up after them
  (they are called by name, so only `syms.ld` changes).
- **Other conflicts** (two hooks appended at the end of `us.toml`, two lines in a source list or comment): both kept,
  upstream's first.
- **Engine and tooling pins** (`lib/mario-party-engine`, `lib/N64Recomp-browser`): upstream's commit, and the patched
  submodules (`rt64`, `RecompFrontend`, `N64ModernRuntime`) cleaned before a `full` build.

## How to merge

1. `git -C recomp\mpN fetch origin`, then `git -C recomp\mpN log --oneline collection..origin/main` for what's new.
2. `powershell -File tools\check_upstream_hooks.ps1 -Game N`: lists SAME SPOT and SAME FUNC hooks and native
   address clashes against `origin/main` before anything changes.
3. `git -C recomp\mpN merge origin/main`; resolve by the rule; `git submodule update --init lib/mario-party-engine
   lib/N64Recomp-browser`; clean `rt64`, `RecompFrontend`, `N64ModernRuntime` (`git checkout -- . && git clean -fd`).
4. `tools\build_recomp.cmd N full` (the patch step's crash, 0xC0000005, passes on a retry).
5. A row here, and the build's row in `BUILDS.md`.

## Log

| Build | Date | Game | Upstream (commits, last) | Pins after | Hooks met | Conflicts and how | Since |
|---|---|---|---|---|---|---|---|
| 067 | 2026-12-19 | MP3 | 2, 80d1c33 merge (release notes) | unchanged | none (21 hooks checked) | none | release notes and `tools/release.sh` only |
| 066 | 2026-12-18 | MP3 | 4, 65942eb merge (release v0.2.109) | unchanged | none (21 hooks checked) | none | a background tile in a bank read from the bank's bytes, roulette steps |
| 064 | 2026-12-18 | MP1 | 2, c756309 merge (release v0.2.100) | unchanged | none (71 hooks checked) | none | version only |
| 063 | 2026-12-18 | MP1 | 164, 8a53ec9 merge (release v0.2.99) + 77698ee (pins) | browser v0.335.0, engine c2e9ffe | `DataRead` 0x800145B0 (Character Models), `LoadFormFile` 0x80017528 (widescreen); natives 0x8F00004C-0x8F000090 | `us.toml`: the collection's two hooks there folded into upstream's (cache IDs served first, then upstream's model swap; upstream's form note, then the collection's ready-up note); `syms.ld`: the collection's 8 natives moved to 0x8F000094-0x8F0000B0; `CMakeLists.txt` source list, `config.cpp` comment, `main.cpp` header and includes (both); the launcher menu: the collection's, with upstream's Online option (netplay) under its start option. The merge commit kept the old submodule pins (`git add -u`), set to upstream's in 77698ee | Online play (netplay), Message Box Text option, Character Models, Deep Sea Divers / Buried Treasure / Desert Dash / Tipsy Tourney widescreen, board camera in quarter pixels |
| 063 | 2026-12-18 | MP2 | 263, 8d21130 merge (release v0.2.92) + ca9ae7d (pins) | browser v0.337.0, engine c2e9ffe | natives 0x8F000048-0x8F000068 | `syms.ld`: the collection's 7 natives moved to 0x8F00006C-0x8F000084 | Message Box Text, Totem Pole Pound, Dungeon Dash, Rainbow Run, Toad in the Box, Balloon Burst, Bombs Away, Hot Rope Jump wide or fixed, board map and 3D cut together, 120 Hz pacing, Direct3D 12 depth copies |
| 063 | 2026-12-18 | MP3 | 242, 3499018 merge (release v0.2.108) + 2bb1f41 (pins) | browser v0.337.0, engine c2e9ffe | natives 0x8F000038-0x8F000058 | `us.toml` (both appended); `syms.ld`: the collection's 4 natives moved to 0x8F00005C-0x8F000068 | sixteen more minigames, Story Mode and the opening widened, Toadstool Titan, Aces High, Messy Memory, Curtain Call, Silly Screws, Millennium Star sparkles, Message Box Text, online play groundwork |
| 062 | 2026-12-11 | MP1 | 132, cb029fd merge (release v0.2.80) | browser v0.319.0, engine ef49971 | `recomp_hud_picture_sides` 0x8F000044, `recomp_hud_sprite_lower` 0x8F000048 | `us.toml` (both appended); `syms.ld`: the collection's 8 natives moved to 0x8F00004C-0x8F000068 | Bash 'n' Cash intro camera, Mushroom Shop price label, Results rows, Face Lift winner and Tipsy Tourney clouds in widescreen, Bombs Away/Shy Guy Says seas, Desert Dash finish line, Piranha's Pursuit backdrop, Memory Match intro, the ending's crash |
| 062 | 2026-12-11 | MP2 | 60, 2325db8 merge (release v0.2.57) | browser v0.322.0, engine 69f2aa4 | `recomp_bg_zoom_2d` 0x8F000044 | `syms.ld`: the collection's 7 natives moved to 0x8F000048-0x8F000060 | Reduced input lag at high refresh, Face Lift and Crazy Cutters wide, 2D Backgrounds option, board 2D backgrounds centred |
| 062 | 2026-12-11 | MP3 | 116, 147e023 merge (after release v0.2.76) | browser v0.315.0, engine 01ad3e5 | none | none | Puzzle Party clouds, Bobbing Bow-loons, Picking Panic, Cheep Cheep Chase, Dizzy Dinghies, Three Door Monty, Snowball Summit, Bounce 'n' Trounce, board title cards, title logo |
| 061 | 2026-12-07 | MP1 | 136, 310ab50 merge (release v0.2.64) | browser v0.314.0, engine 1158244 | `recomp_zoom_2d_backgrounds` at 0x8F000040 | `us.toml` (both appended); `syms.ld`: the collection's 8 natives moved to 0x8F000044-0x8F000060; `src/main/main.cpp` includes (both) | 2D backdrops fill a wide window (4:3 setting), Bowser Space events board, crash reports with the game's memory and scenes (the collection's crash handler chained over theirs) |
| 061 | 2026-12-07 | MP2 | 109, 45556aa merge (release v0.2.52) | browser v0.312.0, engine 1158244 | none | `us.toml` (both appended), `CMakeLists.txt` source list (both kept) | crash reports, Honeycomb Havoc wide, Give Me a Brake's train, sharp textures by default, Rainbow Run, Mecha-Marathon, Totem Pole Pound, Day at the Races, Bobsled Run, Sky Pilots, Abandon Ship, Coffin Congestion, Shy Guy Says, hub carpet, Filet Relay banner |
| 061 | 2026-12-07 | MP3 | 84, cfc0a53 merge (release v0.2.64) | browser v0.311.0, engine 1158244 | `recomp_bg_zoom_2d` at 0x8F000034 | `syms.ld`: the collection's 4 natives moved to 0x8F000038-0x8F000044 | 2D backgrounds widescreen, crash reports, End of the Line, Parasol Plummet at high refresh, Frigid Bridges, nearest filtering by default, View Map at 16:9 |
| 053 | 2026-12-05 | MP1 | 82, 1351bf8 (#309, release v0.2.53) | browser v0.306.0, engine b2dd7c5 | none | `us.toml` (both appended: upstream's first), `src/game/config.cpp` header comment (both lines) | Input Lag option on the Graphics tab (Reduced by default), Desert Dash's sky, Canyon cannon past 4:3, instructions' players past the left edge, Piranha's Pursuit backdrop, Limbo Dance scenery |
| 053 | 2026-12-05 | MP2 | 80, 230f396 (#210, release v0.2.41) | browser v0.306.0, engine 853de53 | none | `us.toml` (both appended); `syms.ld`: upstream's `recomp_hud_front_pictures` at 0x8F000040, the collection's 7 natives moved to 0x8F000044-0x8F00005C | Input Lag option, Lava Tile Isle and Bowl Over wide, Bobsled Run's mist and snow, title screen line, Mario Land's menu sign |
| 053 | 2026-12-05 | MP3 | 144, ed0130f (#277, release v0.2.56) | browser v0.308.0, engine 8aa60f6 | none | `us.toml` (both appended); `syms.ld`: upstream's `recomp_hud_cursor_at` at 0x8F000030, the collection's 4 natives moved to 0x8F000034-0x8F000040 | Input Lag option, Frigid Bridges and Hey, Batter, Batter!, Bobbing Bow-loons' wall, roulette wrap, Story Mode setup, Coconut Conk's sky, MP_PROGRAM_ID / MP_PROGRAM_NAME |
| 049 | 2026-12-01 | MP1 | 42, de39c81 merge | browser v0.289.0 | not checked (checker came in 053) | `syms.ld`: upstream's `recomp_hud_sprite_nudge` at 0x8F00003C, the collection's 8 natives moved to 0x8F000040-0x8F00005C | |
| 049 | 2026-12-01 | MP2 | 59, d0b6fab merge | browser v0.290.0 (its newer RT64 needed for upstream's `faded_models.cpp`) | not checked | `us.toml`, `CMakeLists.txt` source list (both kept) | |
| 049 | 2026-12-01 | MP3 | 94, d3f6447 merge | browser v0.266.0 | not checked | `us.toml` (both appended) | |
| 045 | 2026-11-29 | MP1-3 | f985e95, 89d8315, dfd170a merges | | not checked | MP1 `us.toml`, `CMakeLists.txt` (both kept) | MP1: Tipsy Tourney specks, Tug o' War sun |
