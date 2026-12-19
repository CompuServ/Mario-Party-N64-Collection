// Mario Party N64 Collection: the Mario Party 2 / Mario Party 3 side of the handoff with Mario Party 1. Both recomps'
// builds compile this one copy (their CMakeLists.txt name ../../src/collection_game.cpp; docs/handoff-design.md says how
// the games fit together).
// Which game this is comes from the exe's name (MarioParty2Recompiled / MarioParty3Recompiled).
//
// The patches (patches/collection.c) call these natives:
//
//   recomp_collection_active(): 1 when Mario Party 1 started this game for a party (the handoff file says state=out,
//     target=this game), else 0, and the game plays as usual. Read once, at the first call.
//   recomp_collection_return(kind, stars, coins): back to Mario Party 1. kind 1: the party ended, its human players'
//     stars and coins go into Mario Party 1's save (state=returned); kind 0: the player quit, nothing is added, to the
//     village (state=quit); kind 2: the debug menu's Reset, nothing added, to Mario Party 1's title (state=reset). Writes the handoff file, starts Mario Party 1 (its exe from the file's mp1=) with --boot and quits
//     this game. 0 if it couldn't (not started by the collection, or Mario Party 1 didn't start): the game carries on.
//
// The handoff file: MarioPartyCollection/handoff.txt in the data folder (%LOCALAPPDATA% on Windows, ~/.config on Linux,
// collection_platform.hpp), key=value lines (version, session, target, mode, state, stars, coins, mp1).
//
// Settings: Mario Party 1's are the collection's one copy. The settings menu's files (general.json, graphics.json,
// sound.json, controls.json: the same options in all three recomps) live in each game's own folder
// (<data folder>/<program name>, RecompFrontend's app folder), read once at start and written when changed. Before this
// game's main runs (a static object's constructor), Mario Party 1's (<data folder>/MarioPartyRecompiled) are copied
// over this game's, so it starts with them; then a thread copies any of this game's that changes back over Mario
// Party 1's within a second, and the return to Mario Party 1 copies them once more before starting it. Saves, the
// stored ROM and mods stay each game's own.

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include "recomp.h"
#include "librecomp/helpers.hpp"
#include "ultramodern/ultramodern.hpp"

#include "collection_platform.hpp"
#include "collection_window.hpp"
#include "collection_game.hpp"
#include "recompui/recompui.h"
#include "collection_controllers.hpp"
#include "collection_crash.hpp"
#include "collection_menu.hpp"

namespace fs = std::filesystem;

namespace {
    using Fields = std::map<std::string, std::string>;

    std::string this_game();
    // Portable mode (collection_platform.hpp) settled before RecompFrontend picks this game's folder, and before the
    // shared settings below.
    struct PortableAtStart {
        PortableAtStart() {
            std::string game = this_game();
            if (!game.empty()) {
                collection_platform::prepare_portable(game == "mp2" ? 2 : 3);
            }
        }
    } portable_at_start;

    fs::path handoff_path() {
        fs::path folder = collection_platform::collection_folder();
        return folder.empty() ? fs::path() : folder / "handoff.txt";
    }

    // "mp2" or "mp3", from this exe's name.
    std::string this_game() {
        std::string name = collection_platform::own_exe().filename().string();
        if (name.find("MarioParty2") == 0) {
            return "mp2";
        }
        if (name.find("MarioParty3") == 0) {
            return "mp3";
        }
        return {};
    }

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

    // The handoff as read at the first call: active when it's addressed to this game and still out.
    bool checked = false;
    bool active = false;
    Fields handoff;

    void check() {
        if (checked) {
            return;
        }
        checked = true;
        fs::path path = handoff_path();
        std::error_code ec;
        if (path.empty() || !fs::exists(path, ec)) {
            return;
        }
        handoff = read_fields(path);
        active = handoff["version"] == "1" && handoff["state"] == "out" && handoff["target"] == this_game();
        if (active) {
            fprintf(stderr, "collection: started by Mario Party 1 (session %s)\n", handoff["session"].c_str());
        }
    }

    // ---- Shared settings ----
    const char* const shared_settings[] = { "general.json", "graphics.json", "sound.json", "controls.json" };

    fs::path local_app_data() {
        return collection_platform::data_root();
    }

    // This game's settings folder (RecompFrontend's app folder: the exe's name) and Mario Party 1's.
    // (portable or %LOCALAPPDATA%: collection_platform's game_folder).
    fs::path own_settings_folder() {
        std::string game = this_game();
        return game.empty() ? fs::path() : collection_platform::game_folder(game == "mp2" ? 2 : 3);
    }

    fs::path master_settings_folder() {
        return collection_platform::game_folder(1);
    }

    std::mutex settings_mutex;
    std::map<std::string, fs::file_time_type> settings_synced;

    fs::file_time_type write_time(const fs::path& path) {
        std::error_code ec;
        fs::file_time_type time = fs::last_write_time(path, ec);
        return ec ? fs::file_time_type::min() : time;
    }

    // This game's changed settings files over Mario Party 1's.
    void settings_to_master() {
        std::lock_guard<std::mutex> lock(settings_mutex);
        fs::path own = own_settings_folder();
        fs::path master = master_settings_folder();
        if (own.empty() || master.empty() || own == master) {
            return;
        }
        for (const char* name : shared_settings) {
            fs::path from = own / name;
            fs::file_time_type time = write_time(from);
            if (time == fs::file_time_type::min() || settings_synced[name] == time) {
                continue;
            }
            std::error_code ec;
            fs::create_directories(master, ec);
            fs::copy_file(from, master / name, fs::copy_options::overwrite_existing, ec);
            if (!ec) {
                settings_synced[name] = time;
            }
        }
    }

    // At start, before main: Mario Party 1's settings over this game's (this game's seed Mario Party 1's where it has
    // none yet), then the thread that sends this game's changes back.
    struct SharedSettings {
        SharedSettings() {
            fs::path own = own_settings_folder();
            fs::path master = master_settings_folder();
            if (own.empty() || master.empty() || own == master) {
                return;
            }
            std::error_code ec;
            fs::create_directories(own, ec);
            for (const char* name : shared_settings) {
                fs::path from = master / name;
                fs::path to = own / name;
                if (fs::exists(from, ec)) {
                    fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
                } else if (fs::exists(to, ec)) {
                    fs::create_directories(master, ec);
                    fs::copy_file(to, from, fs::copy_options::overwrite_existing, ec);
                }
                settings_synced[name] = write_time(to);
            }
            std::thread([] {
                while (true) {
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    settings_to_master();
                }
            }).detach();
        }
    };
    SharedSettings shared_settings_at_start;

    using collection_platform::start_exe;
}

// recomp_collection_log(code, value): a line on stderr from the patches, for following a change by hand.
extern "C" void recomp_collection_log(uint8_t* rdram, recomp_context* ctx) {
    fprintf(stderr, "collection: step %d (%d)\n", (int)(int32_t)ctx->r4, (int)(int32_t)ctx->r5);
    fflush(stderr);
}

// recomp_collection_log_text(text, value): a string from the game's memory (up to 63 bytes) and a value, on stderr.
extern "C" void recomp_collection_log_text(uint8_t* rdram, recomp_context* ctx) {
    gpr address = ctx->r4;
    char text[64];
    int i = 0;
    for (; i < 63; i++) {
        char c = (char)MEM_B(i, address);
        if (c == 0) {
            break;
        }
        text[i] = (c >= 0x20 && c < 0x7F) ? c : '.';
    }
    text[i] = 0;
    fprintf(stderr, "collection: \"%s\" %08X\n", text, (unsigned)(uint32_t)ctx->r5);
    fflush(stderr);
}

// recomp_collection_dump(address, size, tag): game memory to %TEMP%\collection_dump_<tag>.bin, for study by hand.
extern "C" void recomp_collection_dump(uint8_t* rdram, recomp_context* ctx) {
    gpr address = ctx->r4;
    uint32_t size = (uint32_t)ctx->r5;
    char name[96];
    snprintf(name, sizeof(name), "collection_dump_%08X.bin", (unsigned)(uint32_t)ctx->r6);
    std::filesystem::path path = std::filesystem::temp_directory_path() / name;
    FILE* file = fopen(path.string().c_str(), "wb");
    if (file == nullptr) {
        return;
    }
    for (uint32_t i = 0; i < size; i++) {
        uint8_t b = (uint8_t)MEM_B(i, address);
        fwrite(&b, 1, 1, file);
    }
    fclose(file);
}

extern "C" void recomp_collection_active(uint8_t* rdram, recomp_context* ctx) {
    check();
    ctx->r2 = active ? 1 : 0;
}


// recomp_collection_test_board(): for testing only, the environment's MP_TEST_BOARD (a board's index, 0 Western Land to
// 5 Bowser Land), or -1 when it isn't set. The patches then take Rules Land's trip to its board to that board, played
// by the computers in bits 8-11 (MP_TEST_COMPUTERS, a hex mask of players 1-4, default F: all four; E keeps player 1
// human) (Mario Party 2's patches/collection.c, "Test warp").
extern "C" void recomp_collection_test_board(uint8_t* rdram, recomp_context* ctx) {
    const char* board = getenv("MP_TEST_BOARD");
    if (board == nullptr || board[0] < '0' || board[0] > '9') {
        ctx->r2 = (gpr)(int32_t)-1;
        return;
    }
    const char* computers = getenv("MP_TEST_COMPUTERS");
    int mask = computers != nullptr && computers[0] != 0 ? (int)(strtol(computers, nullptr, 16) & 0xF) : 0xF;
    ctx->r2 = (gpr)(int32_t)((atoi(board) & 0xFF) | (mask << 8));
}

// recomp_collection_mode(): what Mario Party 1 started this game for: 0 a party (mode=party), 1 its one-player mode
// (mode=coaster: Mario Party 2's Mini-Game Coaster; mode=story: Mario Party 3's Story Mode), 2 Mario Party 2's Mini-Game
// Stadium (mode=stadium); -1 when not started by the
// collection.
extern "C" void recomp_collection_mode(uint8_t* rdram, recomp_context* ctx) {
    check();
    if (!active) {
        ctx->r2 = (gpr)(int32_t)-1;
        return;
    }
    const std::string& mode = handoff["mode"];
    ctx->r2 = mode == "stadium" ? 2 : ((mode == "coaster" || mode == "story") ? 1 : 0);
}

// Back to Mario Party 1 (kind as recomp_collection_return's): the handoff written, Mario Party 1 started; false if it
// couldn't be (not started by the collection, or Mario Party 1 didn't start).
static bool hand_back(int32_t kind, int32_t stars, int32_t coins, bool boot = true) {
    check();
    if (!active) {
        return false;
    }
    std::string mp1_text = handoff["mp1"];
    fs::path mp1 = fs::path(std::u8string(mp1_text.begin(), mp1_text.end()));
    std::error_code ec;
    if (mp1.empty() || !fs::exists(mp1, ec)) {
        fprintf(stderr, "collection: Mario Party 1 not found at %s\n", mp1_text.c_str());
        return false;
    }
    Fields fields = handoff;
    fields["state"] = kind == 1 ? "returned" : (kind == 2 ? "reset" : "quit");
    fields["stars"] = std::to_string(kind == 1 && stars > 0 ? stars : 0);
    fields["coins"] = std::to_string(kind == 1 && coins > 0 ? coins : 0);
    if (!write_fields(handoff_path(), fields)) {
        fprintf(stderr, "collection: couldn't write the handoff file\n");
        return false;
    }
    // Mario Party 1 reads the settings as it starts: any change made here goes back first.
    settings_to_master();
    // The window mode kept for Mario Party 1, and the launcher's black backdrop up (collection_window.hpp).
    collection_controllers::save_for_handover();
    collection_window::before_handover();
    if (!start_exe(mp1, boot)) {
        fields["state"] = "out";
        write_fields(handoff_path(), fields);
        return false;
    }
    active = false;
    return true;
}

extern "C" void recomp_collection_return(uint8_t* rdram, recomp_context* ctx) {
    int32_t kind = (int32_t)ctx->r4;
    int32_t stars = (int32_t)ctx->r5;
    int32_t coins = (int32_t)ctx->r6;
    ctx->r2 = 0;
    if (!hand_back(kind, stars, coins)) {
        return;
    }
    ctx->r2 = 1;
    ultramodern::quit();
}

// The collection menu (collection_menu.hpp): Restart is the way back to the village (kind 0) where Mario Party 1
// started this game; Quit Game copies any settings change to Mario Party 1's first.
static const bool menu_hooks_set = [] {
    collection_menu::restart() = [] {
        if (!hand_back(0, 0, 0)) {
            return false;
        }
        ultramodern::quit();
        return true;
    };
    collection_menu::can_restart() = [] { return collection_game::started_by_collection(); };
    collection_menu::before_quit() = [] { settings_to_master(); };
    // Upstream's online play: Mario Party 3 has it, Mario Party 2 not yet (build-064).
    collection_menu::online() = [] { return this_game() == "mp3"; };
    return true;
}();

// ---- From this game's launcher screen (collection_game.hpp) ----
bool collection_game::started_by_collection() {
    check();
    return active;
}

void collection_game::missing_rom_prompt(int game) {
    std::string name = game == 2 ? "MP2" : "MP3";
    recompui::open_choice_prompt(
        "Please load the " + name + " ROM",
        "Mario Party " + std::to_string(game) + " (USA) isn't loaded yet. Load it on Mario Party 1's first screen with "
        "Load Game ROMs, then pick it again.",
        "Return to MP1", "Quit",
        []() {
            // To Mario Party 1's first screen (no --boot), where the ROM can be loaded; its Start Game then goes on to
            // the village (state=quit). The launcher's screen has no game running: this program simply ends.
            if (hand_back(0, 0, 0, false)) {
                std::_Exit(0);
            }
        },
        []() {
            std::error_code ec;
            fs::remove(handoff_path(), ec);
            std::_Exit(0);
        },
        recompui::ButtonStyle::Primary, recompui::ButtonStyle::Danger, false);
}