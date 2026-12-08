// Mario Party N64 Collection: controllers as on a console, in all three games (included by each game's collection source,
// collection_mp1.cpp and collection_game.cpp; its thread starts with the program).
//
// - Players assigned by themselves. Every controller ever seen is kept in a ranked list, players.txt in the
//   collection's folder (beside handoff.txt), which every game and every launch shares. The players are the first four
//   of that list that are connected, in its order: a new controller joins at the list's end, so it becomes the next
//   free player (or waits, with four already playing); one that goes leaves its slot and those after it move up one;
//   back, it takes its slot again and they move down. A fifth controller and more are kept in the list too and play
//   whenever fewer than four ahead of them are connected. Players assigned by hand (Controls > Assign Players) move
//   those controllers to the list's front in their order. So nobody needs the Controls page, and the order carries from
//   Mario Party 1 to 2 or 3 and back, and to the next launch.
// - Only game controllers: SDL's joysticks without a controller mapping (flight-sim sticks, wheels) never play. A pad
//   connected both by Bluetooth and by its cable is listed twice by SDL; the wired copy (no Bluetooth in its path, the
//   same vendor and product as a connected Bluetooth pad) is left out, so it takes one slot.
// - The popup: "Player N Controller Connected", "Player N Controller Disconnected", or "Player N Controller Is Now
//   Player M" when one moves, in a small window at the top that fades in, stays 3 seconds and fades out, one at a time.
//   It is its own RecompFrontend context (as a mod's overlay is made), which never takes input or the mouse.
// - Mappings for pads SDL knows only as joysticks (the 8BitDo 64), given to SDL before it starts (its hint), and a
//   game controller RecompFrontend still hasn't opened announced to it as connected.
// - Player lights: each controller told its player number through SDL (its player LEDs where SDL drives the pad).
// - One controller database: the three games' recompcontrollerdb.txt merged and shared as each game starts
//   (share_database).
//
// RecompFrontend has no call that puts a controller in a slot, so assignment is done through its own: assignment
// started, a button press for each controller in turn (as Assign Players reads them), then confirmed. With no
// controller connected, an empty assignment returns it to single-player mode (the keyboard and any pad play player 1).
#pragma once

#include <algorithm>
#include <atomic>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <SDL.h>

#include "recompui/recompui.h"
#include "ultramodern/ultramodern.hpp"
#include "recompui/config.h"
#include "recompinput/input_state.h"
#include "recompinput/players.h"
#include "core/ui_context.h"
#include "elements/ui_element.h"
#include "elements/ui_label.h"

#include "collection_platform.hpp"

namespace collection_controllers {
    constexpr int players = 4;
    constexpr size_t list_max = 32;
    constexpr auto poll = std::chrono::milliseconds(100);
    constexpr auto fade = std::chrono::milliseconds(300);
    constexpr auto hold = std::chrono::milliseconds(3000);
    constexpr int fade_steps = 10;

    // ---- Mappings ----
    // The 8BitDo 64 (Bluetooth and its 2.4G receiver, 2dc8:3019, mode switch on D), from SDL_GameControllerDB (zlib
    // licence), its buttons laid out for the N64 defaults: B (b1) the west face button, which RecompFrontend's defaults
    // read as N64 B, as an Xbox pad's X (the database's east button is C-right there, so B did nothing as B before
    // build-055); L shoulder b6 the left shoulder (N64 L), R shoulder b7 the right trigger (N64 R), both Z buttons (b8
    // left, b9 right) the left trigger (N64 Z), the C buttons the second stick (axes 2 and 3, N64 C). SDL reads an
    // output with two inputs from whichever is pressed.
    inline const char* extra_mappings[] = {
#if defined(_WIN32)
        "03000000c82d00001930000000000000,8BitDo 64,a:b0,x:b1,back:b10,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,"
        "guide:b12,leftshoulder:b6,leftstick:b13,lefttrigger:b8,lefttrigger:b9,leftx:a0,lefty:a1,righttrigger:b7,"
        "rightx:a2,righty:a3,start:b11,platform:Windows,",
#elif defined(__linux__)
        "03000000c82d00001930000011010000,8BitDo 64,a:b0,x:b1,back:b10,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,"
        "guide:b12,leftshoulder:b6,leftstick:b13,lefttrigger:b8,lefttrigger:b9,leftx:a0,lefty:a1,righttrigger:b7,"
        "rightx:a2,righty:a3,start:b11,platform:Linux,",
        "05000000c82d00001930000001000000,8BitDo 64,a:b0,x:b1,back:b10,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,"
        "guide:b12,leftshoulder:b6,leftstick:b13,lefttrigger:b8,lefttrigger:b9,leftx:a0,lefty:a1,righttrigger:b7,"
        "rightx:a2,righty:a3,start:b11,platform:Linux,",
#endif
        nullptr,
    };

    // Before SDL starts (as the program starts): SDL reads extra mappings from this hint as its controllers start, so
    // a pad on at launch is a game controller from the first, and RecompFrontend opens it with the others. Added after
    // SDL was up, RecompFrontend never opened a pad that was already on: in a new program (each game, each switch
    // between them) only the pads with a mapping of their own played.
    inline void set_mapping_hint() {
        std::string all;
        for (const char** mapping = extra_mappings; *mapping != nullptr; mapping++) {
            all += *mapping;
            all += "\n";
        }
        const char* earlier = SDL_GetHint(SDL_HINT_GAMECONTROLLERCONFIG);
        if (earlier != nullptr) {
            all += earlier;
        }
        SDL_SetHint(SDL_HINT_GAMECONTROLLERCONFIG, all.c_str());
    }

    // A game controller RecompFrontend hasn't opened (a mapping added after SDL started) is announced to it as newly
    // connected, which is when it opens one.
    inline void announce_unopened() {
        for (int i = 0; i < SDL_NumJoysticks(); i++) {
            if (SDL_IsGameController(i) &&
                recompinput::get_controller_from_joystick_id(SDL_JoystickGetDeviceInstanceID(i)) == nullptr) {
                SDL_Event added{};
                added.type = SDL_CONTROLLERDEVICEADDED;
                added.cdevice.which = i;
                SDL_PushEvent(&added);
                fprintf(stderr, "collection: joystick %d \"%s\" announced to RecompFrontend\n", i,
                        SDL_JoystickNameForIndex(i));
            }
        }
    }

    inline void add_mappings() {
        for (const char** mapping = extra_mappings; *mapping != nullptr; mapping++) {
            if (SDL_GameControllerAddMapping(*mapping) < 0) {
                fprintf(stderr, "collection: controller mapping not added: %s\n", SDL_GetError());
            }
        }
        for (int i = 0; i < SDL_NumJoysticks(); i++) {
            fprintf(stderr, "collection: joystick %d \"%s\" %s\n", i, SDL_JoystickNameForIndex(i),
                    SDL_IsGameController(i) ? "is a game controller" : "has no controller mapping");
        }
    }

    inline std::string lower(std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        return text;
    }

    // ---- One controller database for the three games (build-055) ----
    // Each game loads recompcontrollerdb.txt (SDL_GameControllerDB's mappings) from its own folder as it starts, and
    // each recomp ships its own copy. As a game starts (before SDL or the game reads it), the three copies of an
    // installed collection (MP1\, MP2\, MP3\ beside the launcher) are merged into one and written to every folder whose
    // copy differs: a mapping (one a line, by its GUID and platform) from the copy changed last wins, then MP1's, then
    // the others', so a controller added to any game's copy reaches the other two the next time any game starts (only
    // one game runs at a time, and each writes before it reads). Nothing happens outside an install (a game run from
    // its repo).
    inline std::string mapping_key(const std::string& line) {
        size_t comma = line.find(',');
        if (line.empty() || line[0] == '#' || comma == std::string::npos) {
            return {};
        }
        size_t platform = line.find("platform:");
        std::string where = platform == std::string::npos ? std::string()
                                                          : line.substr(platform, line.find(',', platform) - platform);
        return lower(line.substr(0, comma)) + "|" + where;
    }

    inline void share_database() {
        namespace fs = std::filesystem;
        fs::path root = collection_platform::collection_root();
        if (root.empty()) {
            return;
        }
        struct Copy {
            fs::path path;
            std::vector<std::string> lines;
            fs::file_time_type changed;
            std::string text;
        };
        std::vector<Copy> copies;
        for (const char* game : { "MP1", "MP2", "MP3" }) {
            Copy copy{ root / game / "recompcontrollerdb.txt" };
            std::error_code error;
            if (!fs::is_regular_file(copy.path, error)) {
                continue;
            }
            copy.changed = fs::last_write_time(copy.path, error);
            std::ifstream in(copy.path, std::ios::binary);
            std::string line;
            while (std::getline(in, line)) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                copy.lines.push_back(line);
                copy.text += line + "\n";
            }
            copies.push_back(std::move(copy));
        }
        if (copies.size() < 2) {
            return;
        }
        // The order mappings are taken in: the copy changed last, then MP1's, then the others'.
        std::vector<size_t> order;
        size_t newest = 0;
        for (size_t i = 1; i < copies.size(); i++) {
            if (copies[i].changed > copies[newest].changed) {
                newest = i;
            }
        }
        order.push_back(newest);
        for (size_t i = 0; i < copies.size(); i++) {
            if (i != newest) {
                order.push_back(i);
            }
        }
        std::string merged;
        std::vector<std::string> seen;
        // The copy taken first as it is (its comments and blank lines kept in place), then the others' mappings it
        // lacks; every mapping once.
        for (size_t index : order) {
            for (const std::string& line : copies[index].lines) {
                std::string key = mapping_key(line);
                if (key.empty()) {
                    if (index == order[0]) {
                        merged += line + "\n";
                    }
                    continue;
                }
                if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
                    continue;
                }
                seen.push_back(key);
                merged += line + "\n";
            }
        }
        for (const Copy& copy : copies) {
            if (copy.text == merged) {
                continue;
            }
            fs::path temp = copy.path;
            temp += ".new";
            {
                std::ofstream out(temp, std::ios::binary | std::ios::trunc);
                out << merged;
                if (!out) {
                    continue;
                }
            }
            std::error_code error;
            fs::rename(temp, copy.path, error);
            if (error) {
                fs::remove(temp, error);
                fprintf(stderr, "collection: controller database not shared to %s\n", copy.path.string().c_str());
            }
        }
    }

    // ---- The controllers connected ----
    struct Pad {
        std::string key;   // its identity in players.txt
        std::string name;
        SDL_GameController* controller;
    };

    // A pad's identity: its device path, which for a Bluetooth pad holds its own address (four of one model stay
    // apart), and for a wired one its port; where there is no lasting path (Linux's event files), its GUID and serial.
    inline std::string key_of(SDL_Joystick* joystick) {
        char guid[64];
        SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(joystick), guid, sizeof(guid));
#if defined(_WIN32)
        const char* path = SDL_JoystickPath(joystick);
        if (path != nullptr && path[0] != 0) {
            return lower(path);
        }
#endif
        const char* serial = SDL_JoystickGetSerial(joystick);
        return std::string(guid) + (serial != nullptr ? std::string(":") + serial : std::string());
    }

    inline bool bluetooth(const std::string& key) {
        return key.find("{00001812-") != std::string::npos || key.find("bth") != std::string::npos;
    }

    // The game controllers RecompFrontend has opened, a cabled copy of a Bluetooth pad left out.
    inline std::vector<Pad> connected() {
        std::vector<Pad> pads;
        std::vector<std::pair<Uint16, Uint16>> wireless;
        std::vector<std::pair<Pad, std::pair<Uint16, Uint16>>> wired;
        for (int i = 0; i < SDL_NumJoysticks(); i++) {
            if (!SDL_IsGameController(i)) {
                continue;
            }
            SDL_GameController* controller =
                recompinput::get_controller_from_joystick_id(SDL_JoystickGetDeviceInstanceID(i));
            if (controller == nullptr || SDL_GameControllerGetAttached(controller) != SDL_TRUE) {
                continue;
            }
            SDL_Joystick* joystick = SDL_GameControllerGetJoystick(controller);
            Pad pad{ key_of(joystick), SDL_JoystickName(joystick) ? SDL_JoystickName(joystick) : "", controller };
            std::pair<Uint16, Uint16> id{ SDL_JoystickGetVendor(joystick), SDL_JoystickGetProduct(joystick) };
            if (bluetooth(pad.key)) {
                wireless.push_back(id);
                pads.push_back(pad);
            } else {
                wired.push_back({ pad, id });
            }
        }
        for (auto& [pad, id] : wired) {
            if (std::find(wireless.begin(), wireless.end(), id) == wireless.end()) {
                pads.push_back(pad);
            }
        }
        return pads;
    }

    // ---- players.txt: every controller seen, best first ----
    inline std::vector<std::string> ranked;

    inline std::filesystem::path list_path() {
        std::filesystem::path folder = collection_platform::collection_folder();
        return folder.empty() ? std::filesystem::path() : folder / "players.txt";
    }

    inline void load_list() {
        ranked.clear();
        std::ifstream in(list_path());
        std::string line;
        while (std::getline(in, line)) {
            size_t tab = line.find('\t');
            std::string key = line.substr(0, tab);
            if (!key.empty() && key[0] != '#' && ranked.size() < list_max) {
                ranked.push_back(key);
            }
        }
    }

    inline void save_list(const std::vector<Pad>& pads) {
        std::filesystem::path path = list_path();
        if (path.empty()) {
            return;
        }
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        std::ofstream out(path, std::ios::trunc);
        out << "# Mario Party N64 Collection: controllers in player order, the first four connected play (one a line:"
               " its device, a tab, its name).\n";
        for (const std::string& key : ranked) {
            std::string name;
            for (const Pad& pad : pads) {
                if (pad.key == key) {
                    name = pad.name;
                }
            }
            out << key << '\t' << name << '\n';
        }
    }

    inline int rank_of(const std::string& key) {
        auto it = std::find(ranked.begin(), ranked.end(), key);
        return it == ranked.end() ? -1 : int(it - ranked.begin());
    }

    // ---- RecompFrontend's players ----
    inline std::vector<SDL_GameController*> current_players() {
        std::vector<SDL_GameController*> out;
        if (recompinput::players::is_single_player_mode()) {
            return out;
        }
        for (int p = 0; p < players; p++) {
            if (recompinput::players::get_player_is_assigned(p)) {
                out.push_back(recompinput::players::get_player(p).controller);
            }
        }
        return out;
    }

    // Assignment through RecompFrontend's own: started, a button press for each controller in turn, confirmed.
    inline void assign(const std::vector<SDL_GameController*>& order) {
        using namespace recompinput;
        SDL_Event none{};
        playerassignment::process_sdl_event(&none);
        playerassignment::start();
        for (SDL_GameController* controller : order) {
            SDL_Event press{};
            press.type = SDL_CONTROLLERBUTTONDOWN;
            press.cbutton.which = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller));
            press.cbutton.button = SDL_CONTROLLER_BUTTON_A;
            press.cbutton.state = SDL_PRESSED;
            playerassignment::process_sdl_event(&press);
        }
        playerassignment::commit_player_assignment();
    }

    // ---- The popup ----
    // The interface is up: a menu shown (the launcher screen), or, started with --boot (where none is shown before the
    // game runs), the game started and RecompFrontend's settings made.
    inline bool interface_ready() {
        if (recompui::is_any_context_shown()) {
            return true;
        }
        if (!ultramodern::is_game_started()) {
            return false;
        }
        try {
            recompui::config::get_config_context_id();
            return true;
        } catch (...) {
            return false;
        }
    }

    struct Popup {
        recompui::ContextId context = recompui::ContextId::null();
        recompui::Element* box = nullptr;
        recompui::Label* label = nullptr;

        void make() {
            using namespace recompui;
            context = create_context();
            context.open();
            Element* root = context.get_root_element();
            box = context.create_element<Element>(root);
            box->set_position(Position::Absolute);
            box->set_top(24.0f);
            box->set_left(50.0f, Unit::Percent);
            box->set_translate_2D(-50.0f, 0.0f, Unit::Percent);
            box->set_padding_left(28.0f);
            box->set_padding_right(28.0f);
            box->set_padding_top(14.0f);
            box->set_padding_bottom(14.0f);
            box->set_border_radius(16.0f);
            box->set_border_width(2.0f);
            box->set_border_color(theme::color::Primary);
            box->set_background_color(theme::color::Background1, 230);
            box->set_opacity(0.0f);
            label = context.create_element<Label>(box, "", LabelStyle::Normal);
            context.close();
            context.set_captures_input(false);
            context.set_captures_mouse(false);
        }

        void set(const std::string& text, float opacity) {
            context.open();
            if (!text.empty()) {
                label->set_text(text);
            }
            box->set_opacity(opacity);
            context.close();
        }
    };

    // controllers.log in the collection's folder (build-059): what each game sent to the controllers' player lights,
    // for testers to send with a report; all three games add to it (each line has the program's name), started afresh
    // once it passes 256 KB.
    inline void log_line(const std::string& text) {
        static std::mutex lock;
        static bool started = false;
        std::lock_guard guard(lock);
        std::filesystem::path folder = collection_platform::collection_folder();
        if (folder.empty()) {
            return;
        }
        std::error_code error;
        std::filesystem::create_directories(folder, error);
        std::filesystem::path program = collection_platform::own_exe().stem();
        std::filesystem::path path = folder / "controllers.log";
        bool big = !started && std::filesystem::exists(path, error) && std::filesystem::file_size(path, error) > 262144;
        std::ofstream out(path, big ? std::ios::trunc : std::ios::app);
        started = true;
        auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        char stamp[32];
        std::strftime(stamp, sizeof(stamp), "%H:%M:%S", std::localtime(&now));
        out << stamp << ' ' << program.string() << ": " << text << '\n';
        fprintf(stderr, "collection: %s\n", text.c_str());
    }

    // ---- Each tenth of a second ----
    struct State {
        bool assigning = false;  // Assign Players was open at the last look
        std::vector<Pad> last_pads;
        std::vector<SDL_GameController*> applied;
        bool first = true;
        std::deque<std::string> messages;
        std::vector<std::pair<SDL_GameController*, int>> lights;  // each pad's player number at the last change
        int light_ticks = -1;  // steps since the lights changed (-1: all sent)
    };

    // Which of players 1-4 have a controller (bit 0 = player 1), for the collection menu's status line.
    inline std::atomic<int> connected_slots{0};

    inline std::string player_text(int p) {
        return "Player " + std::to_string(p + 1) + " Controller";
    }

    inline void step(State& state) {
        if (recompinput::playerassignment::is_active()) {
            state.assigning = true;
            return;  // Assign Players is open: the player's choice, read once it is confirmed.
        }
        std::vector<Pad> pads = connected();
        std::vector<SDL_GameController*> now = current_players();
        bool changed = false;

        // Players assigned by hand (Assign Players was open and is closed now): those controllers to the list's front,
        // in their order. Any other difference from what was applied (RecompFrontend giving a returning pad of the same
        // model the first free slot of that model, a pad opened late) is not the player's choice and is put back to the
        // list's order below, without touching the list (build-055: a game could swap players 1 and 2 that way and
        // rewrite players.txt with the swap).
        bool by_hand = state.assigning;
        state.assigning = false;
        if (!state.first && by_hand && now != state.applied) {
            std::vector<std::string> front;
            for (SDL_GameController* controller : now) {
                for (const Pad& pad : pads) {
                    if (pad.controller == controller) {
                        front.push_back(pad.key);
                    }
                }
            }
            for (auto it = front.rbegin(); it != front.rend(); ++it) {
                ranked.erase(std::remove(ranked.begin(), ranked.end(), *it), ranked.end());
                ranked.insert(ranked.begin(), *it);
            }
            changed = true;
            state.applied = now;
        }

        // Controllers never seen: to the list's end.
        for (const Pad& pad : pads) {
            if (rank_of(pad.key) < 0) {
                ranked.push_back(pad.key);
                changed = true;
            }
        }
        while (ranked.size() > list_max) {
            ranked.pop_back();
        }

        // The players: the first four connected, by rank.
        std::vector<Pad> order = pads;
        std::sort(order.begin(), order.end(), [](const Pad& a, const Pad& b) { return rank_of(a.key) < rank_of(b.key); });
        if (order.size() > players) {
            order.resize(players);
        }
        std::vector<SDL_GameController*> want;
        for (const Pad& pad : order) {
            want.push_back(pad.controller);
        }
        if (want != now) {
            fprintf(stderr, "collection: players %zu connected, %zu playing, assigning %zu\n", pads.size(), now.size(),
                    want.size());
            assign(want);
            fprintf(stderr, "collection: now %zu playing\n", current_players().size());
            state.applied = want;
        } else {
            state.applied = now;
        }

        // Player lights (build-056, build-058): each controller told its player number (0-3, -1 for one not playing)
        // through SDL, which lights a pad's player LEDs (Switch Pro and NSO controllers, PS5's) or its light bar (PS4)
        // where SDL drives the pad itself (its HIDAPI drivers); a pad SDL only reads as a plain joystick takes no
        // command. build-056 sent a number only where SDL's own record differed, and a pad moved up a slot (player 2
        // gone, player 3 now player 2) could keep its old lights; now, whenever any pad's number changes or a pad comes
        // or goes, every pad is sent its number, not-playing pads first and then players 1-4 in order (SDL moves a pad
        // holding a number to a free one when that number is given to another), and the same again 0.5 s and 2 s later,
        // for a pad that has only just connected and drops what it is sent at first.
        std::vector<std::pair<SDL_GameController*, int>> lights;
        for (const Pad& pad : pads) {
            int index = -1;
            for (size_t i = 0; i < order.size(); i++) {
                if (order[i].controller == pad.controller) {
                    index = int(i);
                }
            }
            lights.push_back({pad.controller, index});
        }
        if (lights != state.lights) {
            state.lights = lights;
            state.light_ticks = 0;
        }
        // build-059: SDL skips a number a pad already holds in its own table (and so never writes it to the pad), so
        // every pad is first cleared to -1 and then given its number: each send really reaches the pad's driver.
        if (state.light_ticks == 0 || state.light_ticks == 5 || state.light_ticks == 20) {
            for (const auto& [controller, index] : lights) {
                SDL_GameControllerSetPlayerIndex(controller, -1);
            }
            for (int p = 0; p < players; p++) {
                for (const auto& [controller, index] : lights) {
                    if (index == p) {
                        SDL_GameControllerSetPlayerIndex(controller, p);
                    }
                }
            }
            std::string line = "lights (" + std::to_string(state.light_ticks / 10.0).substr(0, 3) + " s):";
            for (const auto& [controller, index] : lights) {
                const char* name = SDL_GameControllerName(controller);
                line += std::string(" [") + (name ? name : "?") + " -> " +
                        (index < 0 ? std::string("none") : "P" + std::to_string(index + 1)) + ", SDL says " +
                        std::to_string(SDL_GameControllerGetPlayerIndex(controller) + 1) + "]";
            }
            log_line(line);
        }
        if (state.light_ticks >= 0) {
            state.light_ticks = state.light_ticks >= 20 ? -1 : state.light_ticks + 1;
        }
        int slots = 0;
        for (size_t i = 0; i < order.size() && i < players; i++) {
            slots |= 1 << i;
        }
        connected_slots = slots;

        // What changed for whom, by controller (none on the first look).
        if (!state.first) {
            auto slot_in = [](const std::vector<Pad>& list, const std::string& key) {
                for (size_t i = 0; i < list.size() && i < players; i++) {
                    if (list[i].key == key) {
                        return int(i);
                    }
                }
                return -1;
            };
            for (size_t i = 0; i < state.last_pads.size() && i < players; i++) {
                if (slot_in(order, state.last_pads[i].key) < 0) {
                    state.messages.push_back(player_text(int(i)) + " Disconnected");
                }
            }
            for (size_t i = 0; i < order.size(); i++) {
                int was = slot_in(state.last_pads, order[i].key);
                if (was < 0) {
                    state.messages.push_back(player_text(int(i)) + " Connected");
                } else if (was != int(i)) {
                    state.messages.push_back(player_text(was) + " Is Now Player " + std::to_string(i + 1));
                }
            }
        }
        state.last_pads = order;
        state.first = false;
        if (changed) {
            save_list(pads);
        }
    }

    inline void run() {
        // Until the interface is up (and SDL with it).
        while (!interface_ready()) {
            std::this_thread::sleep_for(poll);
        }
        add_mappings();
        announce_unopened();
        std::this_thread::sleep_for(std::chrono::seconds(1));
        load_list();
        Popup popup;
        popup.make();
        State state;
        while (true) {
            step(state);
            if (state.messages.empty()) {
                std::this_thread::sleep_for(poll);
                continue;
            }
            std::string text = state.messages.front();
            state.messages.pop_front();
            recompui::show_context(popup.context, "");
            for (int i = 1; i <= fade_steps; i++) {
                popup.set(i == 1 ? text : std::string(), float(i) / fade_steps);
                std::this_thread::sleep_for(fade / fade_steps);
            }
            // Held; changes meanwhile are assigned at once and their messages shown next.
            for (auto held = std::chrono::milliseconds(0); held < hold; held += poll) {
                std::this_thread::sleep_for(poll);
                step(state);
            }
            for (int i = fade_steps - 1; i >= 0; i--) {
                popup.set(std::string(), float(i) / fade_steps);
                std::this_thread::sleep_for(fade / fade_steps);
            }
            recompui::hide_context(popup.context);
        }
    }

    // Started once as the program starts (a detached thread, ending with the program), waiting for the interface.
    inline void start() {
        static std::once_flag once;
        std::call_once(once, []() {
            share_database();
            set_mapping_hint();
            std::thread(run).detach();
        });
    }

    inline const bool started = (start(), true);
}
