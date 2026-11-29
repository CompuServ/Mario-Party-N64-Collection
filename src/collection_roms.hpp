// Mario Party N64 Collection: Mario Party 2's and 3's ROMs stored from Mario Party 1's launcher, so a new player gives
// all three ROMs on the first screen and the other games never stop at their own launcher (a couch or handheld setup
// started full screen would otherwise drop to a file dialog the first time Mario Party 2 or 3 opens).
//
// Each recomp keeps its ROM as <game id>.z64 in its own data folder (<data folder>/<program name>, collection_platform's
// data_root), checked by its XXH3 hash every time it starts (librecomp's check_stored_rom): stored here the same way,
// after the same byte-order fix (.v64/.n64 to .z64) and the same hash check (librecomp's select_rom), so Mario Party 2
// and 3 find it as if their own Load ROM had stored it. The hashes and IDs are those games' (their src/main/main.cpp
// supported_games).
//
// Implemented in collection_mp1.cpp; Mario Party 1's main.cpp adds the launcher options.
#pragma once

#include <filesystem>

namespace collection_roms {
    // 2: Mario Party 2, 3: Mario Party 3.
    enum class Result { Good, FailedToOpen, NotARom, IncorrectRom, IncorrectVersion, FailedToWrite };

    // Whether that game's ROM is stored and good (as its own start checks it).
    bool stored(int game);

    // A ROM file picked by the player stored for that game.
    Result store(int game, const std::filesystem::path& path);

    // The message for a result that isn't Good.
    const char* message(Result result, int game);
}
