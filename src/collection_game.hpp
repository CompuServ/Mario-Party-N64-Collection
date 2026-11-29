// Mario Party N64 Collection: what Mario Party 2's and 3's own main.cpp asks of the collection (collection_game.cpp).
//
//   started_by_collection(): Mario Party 1 started this game for a party or its one-player mode.
//   missing_rom_prompt(game): this game was started by Mario Party 1 but its ROM isn't stored (the player didn't load it
//     on Mario Party 1's first screen): RecompFrontend's choice prompt, for a controller's A and B, "Please load the
//     MP2 ROM" (MP3), Return to MP1 (back to its village, nothing added) or Quit (the collection ends).
#pragma once

namespace collection_game {
    bool started_by_collection();
    void missing_rom_prompt(int game);
}
