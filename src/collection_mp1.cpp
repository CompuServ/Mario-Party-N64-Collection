// Mario Party N64 Collection: the handoff between Mario Party 1 and the Mario Party 2 and 3 recomps (the collection's
// docs/handoff-design.md says how the three fit together; recomp/mp1's CMakeLists.txt compiles this file from the
// collection's src/). The patches
// (patches/collection.c) call these natives:
//
//   recomp_collection_launch(game, mode): the Party Mode menu's Mario Party 2 or 3 (mode 0, mode=party in the handoff),
//     or the raft's (mode 1: mode=coaster for Mario Party 2, mode=story for Mario Party 3), or the Pot o' Skills' (mode 2:
//     mode=stadium, Mario Party 2). Writes the handoff file (state=out), starts
//     that game's recomp with --boot and quits this one. 0 if it couldn't (no path for it, or it didn't start): the
//     game then carries on as Mario Party 1.
//   recomp_collection_take_return(totals): at boot. 1 when the other game has returned at the end of a party
//     (state=returned), with its human players' stars and coins written to totals[0] and totals[1] (two s32s in RDRAM);
//     2 when the player quit it from its pause menu (state=quit: back to the village, nothing added or saved); 3 for its
//     debug menu's Reset (state=reset: Mario Party 1 starts as usual, its logos and title, nothing added); 0 otherwise.
//   recomp_collection_return_applied(): once the totals are in this game's save; deletes the handoff file, so they're
//     added once.
//
// The handoff file is MarioPartyCollection/handoff.txt in the data folder (%LOCALAPPDATA% on Windows, ~/.config on
// Linux: collection_platform.hpp), key=value lines (version, session, target, state, stars, coins, mp1: this program,
// for the other game to start again). Where the other games' programs are comes from collection.ini beside this one
// (mp2=<path>, mp3=<path>), which the collection's packaging writes.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <vector>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <string>

#include "recomp.h"
#include "librecomp/helpers.hpp"
#include "ultramodern/ultramodern.hpp"

#include "collection_platform.hpp"
#include "collection_window.hpp"
#include "collection_cache.hpp"
#include "collection_roms.hpp"
#include "collection_controllers.hpp"
#include "collection_crash.hpp"
#include "collection_menu.hpp"

namespace fs = std::filesystem;

namespace {
    using Fields = std::map<std::string, std::string>;
    using collection_platform::collection_folder;
    using collection_platform::own_exe;
    using collection_platform::start_exe;

    fs::path handoff_path() {
        fs::path folder = collection_folder();
        return folder.empty() ? fs::path() : folder / "handoff.txt";
    }

    // key=value lines; anything else is skipped.
    Fields read_fields(const fs::path& path) {
        Fields fields;
        std::ifstream file(path);
        std::string line;
        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            size_t eq = line.find('=');
            if (eq != std::string::npos && line[0] != '#') {
                fields[line.substr(0, eq)] = line.substr(eq + 1);
            }
        }
        return fields;
    }

    // Written whole to a temporary file, then renamed over the old one.
    bool write_fields(const fs::path& path, const Fields& fields) {
        std::error_code ec;
        fs::create_directories(path.parent_path(), ec);
        fs::path temp = path;
        temp += ".tmp";
        {
            std::ofstream file(temp, std::ios::trunc);
            if (!file) {
                return false;
            }
            for (const auto& [key, value] : fields) {
                file << key << '=' << value << '\n';
            }
        }
        fs::rename(temp, path, ec);
        return !ec;
    }

    int32_t to_count(const Fields& fields, const char* key) {
        auto it = fields.find(key);
        if (it == fields.end()) {
            return 0;
        }
        long value = std::strtol(it->second.c_str(), nullptr, 10);
        return value < 0 ? 0 : (value > 0x7FFFFFFF ? 0x7FFFFFFF : (int32_t)value);
    }

    std::string new_session() {
        std::random_device device;
        char text[17];
        snprintf(text, sizeof(text), "%08x%08x", device(), device());
        return text;
    }
}

// The collection menu's Restart (collection_menu.hpp): Mario Party 1 started again, straight to the Mushroom Village
// (the handoff's state=quit, as from Mario Party 2 or 3's ways back), nothing saved; this one quits.
static bool restart_to_village() {
    fs::path exe_path = own_exe();
    fs::path handoff = handoff_path();
    if (exe_path.empty() || handoff.empty()) {
        return false;
    }
    Fields fields;
    fields["version"] = "1";
    fields["session"] = new_session();
    fields["target"] = "mp1";
    fields["state"] = "quit";
    fields["stars"] = "0";
    fields["coins"] = "0";
    std::u8string exe_utf8 = exe_path.u8string();
    fields["mp1"] = std::string(exe_utf8.begin(), exe_utf8.end());
    if (!write_fields(handoff, fields)) {
        return false;
    }
    collection_controllers::save_for_handover();
    collection_window::before_handover();
    if (!start_exe(exe_path)) {
        std::error_code ec;
        fs::remove(handoff, ec);
        return false;
    }
    ultramodern::quit();
    return true;
}

static const bool menu_hooks_set = (collection_menu::restart() = restart_to_village,
                                     collection_menu::online() = [] { return true; },  // upstream's online play
                                     true);

extern "C" void recomp_collection_launch(uint8_t* rdram, recomp_context* ctx) {
    int32_t game = (int32_t)ctx->r4;
    // 0 a party; 1 that game's one-player mode (Mario Party 2's Mini-Game Coaster, Mario Party 3's Story Mode); 2 its
    // Mini-Game Stadium (Mario Party 2's, from the Pot o' Skills).
    int32_t mode = (int32_t)ctx->r5;
    ctx->r2 = 0;
    fs::path exe_path = own_exe();
    fs::path handoff = handoff_path();
    if (exe_path.empty() || handoff.empty() || (game != 2 && game != 3)) {
        return;
    }
    Fields ini = read_fields(exe_path.parent_path() / "collection.ini");
    std::string key = game == 2 ? "mp2" : "mp3";
    if (ini.count(key) == 0) {
        fprintf(stderr, "collection: no %s= in collection.ini\n", key.c_str());
        return;
    }
    // A relative path is from this program's folder, so a build folder can be moved or renamed.
    fs::path target = collection_platform::find_exe(exe_path.parent_path(), ini[key]);
    std::error_code exists_ec;
    if (!fs::exists(target, exists_ec)) {
        fprintf(stderr, "collection: %s not found\n", ini[key].c_str());
        return;
    }

    Fields fields;
    fields["version"] = "1";
    fields["session"] = new_session();
    fields["target"] = key;
    // What the other game starts in: only Party Mode so far (other modes later, e.g. from the Mini-Game Island raft).
    fields["mode"] = mode == 2 ? "stadium" : (mode == 1 ? (game == 2 ? "coaster" : "story") : "party");
    fields["state"] = "out";
    fields["stars"] = "0";
    fields["coins"] = "0";
    std::u8string exe_utf8 = exe_path.u8string();
    fields["mp1"] = std::string(exe_utf8.begin(), exe_utf8.end());
    if (!write_fields(handoff, fields)) {
        fprintf(stderr, "collection: couldn't write %s\n", handoff.string().c_str());
        return;
    }
    // The window mode kept for the next game, and the launcher's black backdrop up (collection_window.hpp; Windows).
    collection_controllers::save_for_handover();
    collection_window::before_handover();
    if (!start_exe(target)) {
        std::error_code ec;
        fs::remove(handoff, ec);
        return;
    }
    ctx->r2 = 1;
    ultramodern::quit();
}

extern "C" void recomp_collection_take_return(uint8_t* rdram, recomp_context* ctx) {
    gpr totals = ctx->r4;
    ctx->r2 = 0;
    fs::path handoff = handoff_path();
    std::error_code ec;
    if (handoff.empty() || !fs::exists(handoff, ec)) {
        return;
    }
    Fields fields = read_fields(handoff);
    if (fields["version"] != "1") {
        return;
    }
    if (fields["state"] == "reset") {
        MEM_W(0, totals) = 0;
        MEM_W(4, totals) = 0;
        ctx->r2 = 3;
        return;
    }
    if (fields["state"] == "quit") {
        MEM_W(0, totals) = 0;
        MEM_W(4, totals) = 0;
        ctx->r2 = 2;
        return;
    }
    if (fields["state"] != "returned") {
        return;
    }
    MEM_W(0, totals) = to_count(fields, "stars");
    MEM_W(4, totals) = to_count(fields, "coins");
    ctx->r2 = 1;
}

extern "C" void recomp_collection_return_applied(uint8_t* rdram, recomp_context* ctx) {
    fs::path handoff = handoff_path();
    std::error_code ec;
    if (!handoff.empty()) {
        fs::remove(handoff, ec);
    }
}

// ---- The graphics cache (collection_cache.hpp) ----------------------------------------------------------------------
// Made or refreshed as Mario Party 1 starts, before its game does.
namespace {
    // Portable mode (collection_platform.hpp) settled before RecompFrontend picks this game's folder, and before the cache;
    // Mario Party 2's and 3's folders too, so their ROMs' status on the first screen is right.
    struct PortableAtStart {
        PortableAtStart() {
            for (int game = 1; game <= 3; game++) {
                collection_platform::prepare_portable(game);
            }
        }
    } portable_at_start;

    struct CacheAtStart {
        CacheAtStart() { collection_cache::build(); }
    } cache_at_start;

    // A cached file asked for by the patches as a file ID of their own: the game's number in the top byte (2 Mario Party
    // 2), the file's own ID (directory << 16 | file) below it. patches/collection.c's hook at DataRead serves these.
    std::vector<uint8_t> cached_file(uint32_t id) {
        uint32_t game = id >> 24;
        if (game == 2) {
            return collection_cache::load("mp2", id & 0xFFFFFF);
        }
        return {};
    }
}

// recomp_collection_cache_size(id): the cached file's size, 0 if it isn't cached.
extern "C" void recomp_collection_cache_size(uint8_t* rdram, recomp_context* ctx) {
    ctx->r2 = (gpr)(int32_t)cached_file((uint32_t)ctx->r4).size();
}

// recomp_collection_cache_read(id, dest): the cached file's bytes written to dest in RDRAM; 1 when it was there.
extern "C" void recomp_collection_cache_read(uint8_t* rdram, recomp_context* ctx) {
    std::vector<uint8_t> data = cached_file((uint32_t)ctx->r4);
    gpr dest = ctx->r5;
    for (size_t i = 0; i < data.size(); i++) {
        MEM_B((int32_t)i, dest) = data[i];
    }
    ctx->r2 = data.empty() ? 0 : 1;
}

// ---- Online play's label in the village (build-065) ----------------------------------------------------------------
// recomp_collection_test_boo(): COLLECTION_TEST_BOO's number (0 without it), for testing Boo (patches/collection.c): with
// 1 the board's debug menu's Add 20 Coins to P1 also sends the current player to Boo, with 2 to Bowser (overlay 0x45,
// the same way, to compare). Never set by the collection.
extern "C" void recomp_collection_test_boo(uint8_t* rdram, recomp_context* ctx) {
    static const int on = [] {
        const char* v = std::getenv("COLLECTION_TEST_BOO");
        return (v != nullptr) ? std::atoi(v) : 0;
    }();
    ctx->r2 = on;
}

// recomp_collection_online(): 1 while a match of upstream's online play is on (its session made and not ended), for
// the "ONLINE" label patches/collection.c shows in Mushroom Village. COLLECTION_ONLINE_LABEL=1 shows it without a match
// (testing the label alone).
#ifndef __EMSCRIPTEN__
#include "../recomp/mp1/lib/mario-party-engine/src/netplay/netplay.h"
#include "../recomp/mp1/lib/mario-party-engine/src/netplay/engine_native.h"
#endif

extern "C" void recomp_collection_online(uint8_t* rdram, recomp_context* ctx) {
    static const bool forced = [] {
        const char* v = std::getenv("COLLECTION_ONLINE_LABEL");
        return v != nullptr && strcmp(v, "1") == 0;
    }();
    bool on = forced;
#ifndef __EMSCRIPTEN__
    if (!on) {
        netplay::Session* session = mp_netplay::session();
        on = session != nullptr && session->error().empty();
    }
#endif
    ctx->r2 = on ? 1 : 0;
}

// ---- Mario Party 2's records, for Mario Party 1's Records page --------------------------------------------------------
// recomp_collection_mp2_records(out): read from Mario Party 2's own save each time (<data folder>/MarioParty2Recompiled/
// saves/marioparty2.n64.us.1.0.bin, its 4 Kbit EEPROM, big-endian: "HUDSON" at 0, its save block from 8 with version 5 at
// 8, the records as u16s from 0x0A (record i at 0x0A + 2i), and at 0x1F8 the low 16 bits of the sum of bytes 8-0x1F7).
// Writes Bobsled Run (1), Handcar Havoc (2), Sky Pilots (3) (frames at 60 a second), Mecha-Marathon (4: whole metres in
// the high byte, hundredths in the low; 0 never played, which Mario Party 2 shows as 20.00) and Slot Car Derby 1-3
// (5-7, frames at 30 a second) to out as (value, ticks a second) pairs, -1 ticks for a distance. Returns the row count
// (7), or 0 when there is no valid save.
// recomp_collection_erase_saves(): the Option House's "Erase all my Saved Data." for the whole collection: Mario Party
// 2's and 3's saves deleted (their saves\ folders' files), in %LOCALAPPDATA% and beside the programs both, so Portable
// Mode's copy-back finds nothing to restore. Each game starts with no save as on its first run; Mario Party 3, started
// from the village, makes file 1 "Mario" as it goes in (its patches/collection.c, collection_title_goto). Mario Party 1
// erases its own.
extern "C" void recomp_collection_erase_saves(uint8_t* rdram, recomp_context* ctx) {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (int game = 2; game <= 3; game++) {
        fs::path folders[2] = {
            collection_platform::data_root().empty() ? fs::path()
                                                     : collection_platform::data_root() / collection_platform::game_program(game) / "saves",
            collection_platform::collection_root().empty() ? fs::path()
                                                           : collection_platform::collection_root() / (game == 2 ? "MP2" : "MP3") / "saves",
        };
        for (const fs::path& folder : folders) {
            if (folder.empty() || !fs::is_directory(folder, ec)) {
                continue;
            }
            std::vector<fs::path> files;
            for (const fs::directory_entry& entry : fs::directory_iterator(folder, ec)) {
                if (entry.is_regular_file(ec)) {
                    files.push_back(entry.path());
                }
            }
            for (const fs::path& file : files) {
                fs::remove(file, ec);
                fprintf(stderr, "collection: erased %s\n", file.string().c_str());
            }
        }
    }
}

extern "C" void recomp_collection_mp2_records(uint8_t* rdram, recomp_context* ctx) {
    gpr out = ctx->r4;
    ctx->r2 = 0;
    fs::path path = collection_platform::game_folder(2) / "saves" / "marioparty2.n64.us.1.0.bin";
    std::ifstream file(path, std::ios::binary);
    std::vector<uint8_t> save((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (save.size() < 0x200 || memcmp(save.data(), "HUDSON", 6) != 0 || save[8] != 5) {
        return;
    }
    uint32_t sum = 0;
    for (size_t i = 8; i < 0x1F8; i++) {
        sum += save[i];
    }
    if ((sum & 0xFFFF) != (uint32_t)((save[0x1F8] << 8) | save[0x1F9])) {
        return;
    }
    static const int indices[7] = { 1, 2, 3, 4, 5, 6, 7 };
    static const int rates[7] = { 60, 60, 60, -1, 30, 30, 30 };
    for (int row = 0; row < 7; row++) {
        size_t at = 0x0A + 2 * indices[row];
        int32_t value = (save[at] << 8) | save[at + 1];
        if (rates[row] == -1 && value == 0) {
            value = 20 << 8;
        }
        MEM_W(row * 8, out) = value;
        MEM_W(row * 8 + 4, out) = rates[row];
    }
    ctx->r2 = 7;
}

// recomp_collection_mp3_records(out): Mario Party 3's minigame records, read from its save each time the village's
// Start pages open, as (value, kind) pairs in the page's order: kind 60 a time in 1/60 s, -2 tenths of a metre, -3
// points. Its save (EEPROM, "HUDSON" first) keeps GwCommon's mgRecord[10] (u16s; GWMgRecordSet) from byte 0x3F, the
// whole structure 3 bits along (a value's top 3 bits in the byte before it): 0 Pump, Pump & Away (points, more is
// better), 1 Cosmic Coaster, 2 Water Whirled, 5-7 Dizzy Dinghies' three courses (times; the minigame overlay's shared
// record, func_800E5EA0_minigame, by overlay 0x10, 0x23, 0x46 + course), 3 Rockin' Raceway (a time), 4 Bowser Toss (its distance, more is better), 8 Mario's
// Puzzle Party Pro (points), 9 Stardust Battle (a time). A new save's: 100, 3600, 3600, 1800, 1000, 3600 x 3, 0, 5400.
// Returns the row count (10), or 0 without a save.
extern "C" void recomp_collection_mp3_records(uint8_t* rdram, recomp_context* ctx) {
    gpr out = ctx->r4;
    ctx->r2 = 0;
    fs::path path = collection_platform::game_folder(3) / "saves" / "marioparty3.n64.us.1.0.bin";
    std::ifstream file(path, std::ios::binary);
    std::vector<uint8_t> save((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (save.size() < 0x60 || memcmp(save.data(), "HUDSON", 6) != 0) {
        return;
    }
    static const int indices[10] = { 0, 1, 2, 4, 3, 9, 8, 5, 6, 7 };
    static const int kinds[10] = { -3, 60, 60, -2, 60, 60, -3, 60, 60, 60 };
    for (int row = 0; row < 10; row++) {
        size_t at = 0x3F + 2 * indices[row];
        int32_t value = (((save[at] << 8) | save[at + 1]) >> 3) | ((save[at - 1] & 7) << 13);
        MEM_W(row * 8, out) = value;
        MEM_W(row * 8 + 4, out) = kinds[row];
    }
    ctx->r2 = 10;
}

// ---- Mario Party 2's and 3's ROMs from Mario Party 1's launcher (collection_roms.hpp) -------------------------------
// XXH3 as librecomp hashes ROMs (its thirdparty xxHash, inlined here).
#define XXH_INLINE_ALL
#include "../recomp/mp1/lib/N64ModernRuntime/thirdparty/xxHash/xxhash.h"

namespace {
    struct OtherGame {
        const char* program;      // its data folder's name
        const char* game_id;      // its stored ROM's name, without ".z64"
        const char* internal_name;
        uint64_t rom_hash;
    };

    const OtherGame* other_game(int game) {
        static const OtherGame games[2] = {
            { "MarioParty2Recompiled", "marioparty2.n64.us.1.0", "MarioParty2", 0xd2dbfb3b4d7a5e81ULL },
            { "MarioParty3Recompiled", "marioparty3.n64.us.1.0", "MarioParty3", 0x39f865d6ec68e629ULL },
        };
        return (game == 2 || game == 3) ? &games[game - 2] : nullptr;
    }

    fs::path stored_path(const OtherGame& g) {
        return collection_platform::game_folder(g.program[10] == '2' ? 2 : 3) / (std::string(g.game_id) + ".z64");
    }

    std::vector<uint8_t> read_all(const fs::path& path) {
        std::ifstream file(path, std::ios::binary);
        return std::vector<uint8_t>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    }
}

bool collection_roms::stored(int game) {
    const OtherGame* g = other_game(game);
    if (g == nullptr) {
        return false;
    }
    std::vector<uint8_t> rom = read_all(stored_path(*g));
    return !rom.empty() && XXH3_64bits(rom.data(), rom.size()) == g->rom_hash;
}

collection_roms::Result collection_roms::store(int game, const fs::path& path) {
    const OtherGame* g = other_game(game);
    if (g == nullptr) {
        return Result::IncorrectRom;
    }
    std::vector<uint8_t> rom = read_all(path);
    if (rom.size() < 0x40) {
        return Result::FailedToOpen;
    }
    // As librecomp's select_rom: padded to 4 bytes, then the byte order from the first word (0x80371240).
    rom.resize((rom.size() + 3) & ~size_t(3));
    size_t swap;
    if (rom[0] == 0x80 && rom[1] == 0x37 && rom[2] == 0x12 && rom[3] == 0x40) {
        swap = 0;
    } else if (rom[0] == 0x40 && rom[1] == 0x12 && rom[2] == 0x37 && rom[3] == 0x80) {
        swap = 3;
    } else if (rom[0] == 0x37 && rom[1] == 0x80 && rom[2] == 0x40 && rom[3] == 0x12) {
        swap = 1;
    } else {
        return Result::NotARom;
    }
    if (swap != 0) {
        for (size_t at = 0; at < rom.size(); at += 4) {
            uint8_t word[4] = { rom[at], rom[at + 1], rom[at + 2], rom[at + 3] };
            for (size_t i = 0; i < 4; i++) {
                rom[at + (i ^ swap)] = word[i];
            }
        }
    }
    if (XXH3_64bits(rom.data(), rom.size()) != g->rom_hash) {
        std::string_view name(reinterpret_cast<const char*>(rom.data()) + 0x20, strlen(g->internal_name));
        return name == g->internal_name ? Result::IncorrectVersion : Result::IncorrectRom;
    }
    // Written beside it and renamed over it whole, so the game never finds half a ROM.
    fs::path target = stored_path(*g);
    std::error_code ec;
    fs::create_directories(target.parent_path(), ec);
    fs::path temp = target;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(rom.data()), (std::streamsize)rom.size());
        if (!out.good()) {
            return Result::FailedToWrite;
        }
    }
    fs::rename(temp, target, ec);
    if (ec) {
        return Result::FailedToWrite;
    }
    // Mario Party 2's pictures in the graphics cache come from its ROM: made now rather than at the next start.
    if (game == 2) {
        collection_cache::build();
    }
    return Result::Good;
}

const char* collection_roms::message(Result result, int game) {
    switch (result) {
        case Result::FailedToOpen:
            return "Failed to open ROM file.";
        case Result::NotARom:
            return "This is not a valid ROM file.";
        case Result::IncorrectVersion:
            return game == 2 ? "This is Mario Party 2, but the wrong version.\nThe collection needs the NTSC-U (USA) N64 version."
                             : "This is Mario Party 3, but the wrong version.\nThe collection needs the NTSC-U (USA) N64 version.";
        case Result::IncorrectRom:
            return game == 2 ? "This ROM is not Mario Party 2." : "This ROM is not Mario Party 3.";
        case Result::FailedToWrite:
            return "The ROM couldn't be saved.";
        default:
            return "";
    }
}