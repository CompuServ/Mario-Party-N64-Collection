// Mario Party N64 Collection: controllers as on a console, in all three games (included by each game's collection source,
// collection_mp1.cpp and collection_game.cpp; its thread starts with the program).
//
// - Players assigned by themselves, as on a console (build-060): each controller that connects takes the first free
//   player slot and keeps it. One that goes (a flat battery, its mode switched) leaves its slot empty, "Player N
//   Disconnected", and nobody moves up; back, it takes its slot again, and a new controller fills the first empty slot.
//   A fifth waits for a free slot. The order lasts while the collection runs: players.txt in the collection's folder
//   carries it from one game to the next (Mario Party 1 to 2 or 3 and back), and a fresh launch takes the controllers
//   in the order they are found. A controller is known by its serial where it has one (the same by Bluetooth and by
//   cable), so one charged on its cable keeps its slot.
// - Assign Controllers' Reassign works as a Switch's Change Grip/Order (build-061): all lights go out, each player
//   presses a button (or switches a controller on) and is lit and rumbled as they join; controllers that didn't join
//   stay out until switched off and on. Player 1's controller rumbles once as the collection starts.
// - NSO N64 controllers get their own buttons in all three games (set_n64_layouts, once per controller profile).
// - Only game controllers: SDL's joysticks without a controller mapping (flight-sim sticks, wheels) never play. A pad
//   connected both by Bluetooth and by its cable is listed twice by SDL; the wired copy (no Bluetooth in its path, the
//   same vendor and product as a connected Bluetooth pad) is left out, so it takes one slot.
// - The popup: "Player N Controller Connected" or "Player N Controller Disconnected", in a small window at the top
//   that fades in, stays 3 seconds and fades out, one at a time. It is its own RecompFrontend context (as a mod's overlay is made), which never takes input or the mouse.
// - Mappings for pads SDL knows only as joysticks (the 8BitDo 64), given to SDL before it starts (its hint), and a
//   game controller RecompFrontend still hasn't opened announced to it as connected.
// - Player lights: each controller told its slot through SDL (its player LEDs where SDL drives the pad).
// - One controller database: the three games' recompcontrollerdb.txt merged and shared as each game starts
//   (share_database).
//
// RecompFrontend has no call that puts a controller in a slot, so assignment is done through its own: assignment
// started, a button press for each controller in turn (as Assign Players reads them), then confirmed. With no
// controller connected, an empty assignment returns it to single-player mode (the keyboard and any pad play player 1).
// A controller back in its slot is set in place (put), so the players around it stay where they are.
#pragma once

#include <algorithm>
#include <atomic>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <SDL.h>
#include <SDL_hidapi.h>

#include "recompui/recompui.h"
#include "ultramodern/ultramodern.hpp"
#include "recompui/config.h"
#include "recompinput/input_state.h"
#include "recompinput/players.h"
#include "recompinput/profiles.h"
#include "librecomp/game.hpp"
#include "core/ui_context.h"
#include "elements/ui_element.h"
#include "elements/ui_label.h"

#include "collection_platform.hpp"

namespace collection_controllers {
    constexpr int players = 4;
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
        std::string key;   // its identity (players.txt between games)
        std::string path;  // its device path (Bluetooth or cable)
        std::string name;
        SDL_GameController* controller;
        bool serial = false;  // the key is its serial
    };

    // A pad's identity (build-061): its serial where SDL has one (a Switch or NSO controller's own address, the same by
    // Bluetooth and by cable, so a pad whose battery ran down and is charged on a cable is the same pad, in the same
    // slot); otherwise its device path, which for a Bluetooth pad holds its own address (four of one model stay apart)
    // and for a wired one its port; where there is no lasting path (Linux's event files), its GUID.
    inline std::string key_of(SDL_Joystick* joystick, bool* by_serial = nullptr) {
        char guid[64];
        SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(joystick), guid, sizeof(guid));
        const char* serial = SDL_JoystickGetSerial(joystick);
        if (serial != nullptr && serial[0] != 0 && std::string(serial) != "00-00-00-00-00-00") {
            if (by_serial != nullptr) {
                *by_serial = true;
            }
            char id[16];
            std::snprintf(id, sizeof(id), "%04x:%04x", SDL_JoystickGetVendor(joystick), SDL_JoystickGetProduct(joystick));
            return std::string("serial:") + id + ":" + lower(serial);
        }
#if defined(_WIN32)
        const char* path = SDL_JoystickPath(joystick);
        if (path != nullptr && path[0] != 0) {
            return lower(path);
        }
#endif
        return std::string(guid);
    }

    // (Windows paths: Bluetooth LE HID {00001812-...}, classic Bluetooth HID {00001124-...}, as the NSO and Switch
    // controllers are (build-062: missed before), or a "bth" device.)
    inline bool bluetooth(const std::string& path) {
        return path.find("{00001812-") != std::string::npos || path.find("{00001124-") != std::string::npos ||
               path.find("bth") != std::string::npos;
    }

    // An NSO Nintendo 64 controller (057e:2019).
    inline bool is_nso_n64(SDL_GameController* controller) {
        return controller != nullptr && SDL_GameControllerGetVendor(controller) == 0x057e &&
               SDL_GameControllerGetProduct(controller) == 0x2019;
    }

    inline bool is_nso_n64(SDL_JoystickID which) {
        return is_nso_n64(SDL_GameControllerFromInstanceID(which));
    }

    // The game controllers RecompFrontend has opened, a cabled copy of a Bluetooth pad left out: by serial where both
    // have one, else (no serial) a wired pad of the same model as a connected Bluetooth one without a serial. (Before
    // build-061 any wired pad of a Bluetooth pad's model was left out: one of four NSO controllers charged on its cable
    // vanished.)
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
            const char* path = SDL_JoystickPath(joystick);
            Pad pad{};
            pad.key = key_of(joystick, &pad.serial);
            pad.path = path != nullptr ? lower(path) : std::string();
            pad.name = SDL_JoystickName(joystick) ? SDL_JoystickName(joystick) : "";
            pad.controller = controller;
            std::pair<Uint16, Uint16> id{ SDL_JoystickGetVendor(joystick), SDL_JoystickGetProduct(joystick) };
            if (bluetooth(pad.path)) {
                if (!pad.serial) {
                    wireless.push_back(id);
                }
                pads.push_back(pad);
            } else {
                wired.push_back({ pad, id });
            }
        }
        for (auto& [pad, id] : wired) {
            bool copy = false;
            for (const Pad& other : pads) {
                copy = copy || (pad.serial && other.key == pad.key);
            }
            copy = copy || (!pad.serial && std::find(wireless.begin(), wireless.end(), id) != wireless.end());
            if (!copy) {
                pads.push_back(pad);
            }
        }
        return pads;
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
            if (controller == nullptr) {
                // An empty slot between players: the keyboard holds it (assignment takes the keyboard once).
                press.type = SDL_KEYDOWN;
                press.key.keysym.scancode = SDL_SCANCODE_F13;
                press.key.state = SDL_PRESSED;
                playerassignment::process_sdl_event(&press);
                continue;
            }
            press.type = SDL_CONTROLLERBUTTONDOWN;
            press.cbutton.which = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller));
            press.cbutton.button = SDL_CONTROLLER_BUTTON_A;
            press.cbutton.state = SDL_PRESSED;
            playerassignment::process_sdl_event(&press);
        }
        playerassignment::commit_player_assignment();
    }

    // A player's controller set in place (build-060), the others untouched: a slot's controller back while a slot
    // before or after it is still empty, which a fresh assignment can't keep (it packs the players together). RecompFrontend
    // hands out its players read-only, but they are its own plain array; its reconnect does the same from its event
    // thread. Where RecompFrontend's reconnect gave this controller to another player of the same model, the two swap.
    inline void put(int index, SDL_GameController* controller) {
        namespace rp = recompinput::players;
        recompinput::Player& player = const_cast<recompinput::Player&>(rp::get_player(index));
        for (int p = 0; p < players; p++) {
            if (p != index && rp::get_player_is_assigned(p) && rp::get_player(p).controller == controller) {
                const_cast<recompinput::Player&>(rp::get_player(p)).controller = player.controller;
            }
        }
        player.controller = controller;
        player.keyboard_enabled = false;
        int profile = recompinput::profiles::get_controller_profile_index_from_sdl_controller(controller);
        if (profile >= 0) {
            recompinput::profiles::set_input_profile_for_player(index, profile, recompinput::InputDevice::Controller);
        }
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
            root->set_pointer_events(PointerEvents::None);  // build-062: the mouse passes through to the menu below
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

    // ---- The NSO Nintendo 64 controller's buttons, the same in all three games (build-061) ----
    // SDL reads the NSO N64 controller as a Switch Pro controller by its labels: A and B are A and B, but C-left is X
    // (the west button), C-up Y, C-right Minus (SDL's Back), C-down ZR (the right trigger), Z is ZL (the left trigger)
    // and its ZR button the left stick's click (the Linux driver's table agrees). RecompFrontend's defaults are an Xbox
    // pad's (N64 B on the west button, C on the right stick, Back opening its menu), so on an NSO N64 controller C-left
    // was B, B was C-right and C-right opened the menu. Every NSO N64 controller's profile is set once to its own
    // buttons; controller-layouts.txt in the collection's folder lists the profiles done (shared by the three games, as
    // controls.json is copied between them), so a change made afterwards in Settings stays.
    inline void set_n64_layout(int profile) {
        using namespace recompinput;
        namespace pr = recompinput::profiles;
        auto put2 = [profile](GameInput input, InputField first, InputField second = InputField{ InputType::None, 0 }) {
            pr::set_input_binding(profile, input, 0, first);
            pr::set_input_binding(profile, input, 1, second);
        };
        put2(GameInput::A, InputField::controller_digital(SDL_CONTROLLER_BUTTON_A));
        put2(GameInput::B, InputField::controller_digital(SDL_CONTROLLER_BUTTON_B));
        put2(GameInput::Z, InputField::controller_analog(SDL_CONTROLLER_AXIS_TRIGGERLEFT, true),
             InputField::controller_digital(SDL_CONTROLLER_BUTTON_LEFTSTICK));
        put2(GameInput::L, InputField::controller_digital(SDL_CONTROLLER_BUTTON_LEFTSHOULDER));
        put2(GameInput::R, InputField::controller_digital(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER));
        put2(GameInput::START, InputField::controller_digital(SDL_CONTROLLER_BUTTON_START));
        put2(GameInput::C_UP, InputField::controller_digital(SDL_CONTROLLER_BUTTON_Y));
        put2(GameInput::C_DOWN, InputField::controller_analog(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, true));
        put2(GameInput::C_LEFT, InputField::controller_digital(SDL_CONTROLLER_BUTTON_X));
        put2(GameInput::C_RIGHT, InputField::controller_digital(SDL_CONTROLLER_BUTTON_BACK));
        put2(GameInput::DPAD_UP, InputField::controller_digital(SDL_CONTROLLER_BUTTON_DPAD_UP));
        put2(GameInput::DPAD_DOWN, InputField::controller_digital(SDL_CONTROLLER_BUTTON_DPAD_DOWN));
        put2(GameInput::DPAD_LEFT, InputField::controller_digital(SDL_CONTROLLER_BUTTON_DPAD_LEFT));
        put2(GameInput::DPAD_RIGHT, InputField::controller_digital(SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
        put2(GameInput::X_AXIS_NEG, InputField::controller_analog(SDL_CONTROLLER_AXIS_LEFTX, false));
        put2(GameInput::X_AXIS_POS, InputField::controller_analog(SDL_CONTROLLER_AXIS_LEFTX, true));
        put2(GameInput::Y_AXIS_POS, InputField::controller_analog(SDL_CONTROLLER_AXIS_LEFTY, false));
        put2(GameInput::Y_AXIS_NEG, InputField::controller_analog(SDL_CONTROLLER_AXIS_LEFTY, true));
        // The menus: A accepts; Back (RecompFrontend's west, which the collection menu's filter makes each pad's own
        // B) as before; the Capture button (SDL's Misc1) opens the menu, not Minus (C-right).
        put2(GameInput::TOGGLE_MENU, InputField::controller_digital(SDL_CONTROLLER_BUTTON_MISC1));
        put2(GameInput::ACCEPT_MENU, InputField::controller_digital(SDL_CONTROLLER_BUTTON_A));
        put2(GameInput::BACK_MENU, InputField::controller_digital(SDL_CONTROLLER_BUTTON_X));
        put2(GameInput::APPLY_MENU, InputField::controller_digital(SDL_CONTROLLER_BUTTON_START));
        put2(GameInput::TAB_LEFT_MENU, InputField::controller_digital(SDL_CONTROLLER_BUTTON_LEFTSHOULDER));
        put2(GameInput::TAB_RIGHT_MENU, InputField::controller_digital(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER));
    }

    inline std::filesystem::path layouts_path() {
        std::filesystem::path folder = collection_platform::collection_folder();
        return folder.empty() ? std::filesystem::path() : folder / "controller-layouts.txt";
    }

    // Each connected NSO N64 controller's profile not yet given its buttons: given them, and controls.json saved.
    inline void set_n64_layouts(const std::vector<Pad>& pads) {
        static std::vector<std::string> done;
        static bool loaded = false;
        std::filesystem::path path = layouts_path();
        if (path.empty()) {
            return;
        }
        if (!loaded) {
            loaded = true;
            std::ifstream in(path);
            std::string line;
            while (std::getline(in, line)) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (!line.empty() && line[0] != '#') {
                    done.push_back(line);
                }
            }
        }
        // The connected NSO N64 controllers' profiles, and every stored profile made for one (its key holds the
        // controller's vendor and product, 1406 and 8217).
        std::vector<int> profiles;
        for (const Pad& pad : pads) {
            if (is_nso_n64(pad.controller)) {
                profiles.push_back(recompinput::profiles::get_controller_profile_index_from_sdl_controller(pad.controller));
            }
        }
        for (int i = 0; i < recompinput::profiles::get_input_profile_count(); i++) {
            if (recompinput::profiles::get_input_profile_device(i) == recompinput::InputDevice::Controller &&
                recompinput::profiles::get_input_profile_key(i).find("_VID_1406_PID_8217_") != std::string::npos) {
                profiles.push_back(i);
            }
        }
        bool changed = false;
        for (int profile : profiles) {
            if (profile < 0) {
                continue;
            }
            std::string key = "n64:" + recompinput::profiles::get_input_profile_key(profile);
            if (std::find(done.begin(), done.end(), key) != done.end()) {
                continue;
            }
            set_n64_layout(profile);
            done.push_back(key);
            changed = true;
            log_line("NSO N64 controller buttons set: " + key.substr(4));
        }
        if (!changed) {
            return;
        }
        recompinput::profiles::save_controls_config(recomp::get_config_path() / "controls.json");
        std::ofstream out(path, std::ios::trunc);
        out << "# Mario Party N64 Collection: controller profiles given the collection's button layout once.\n";
        for (const std::string& key : done) {
            out << key << '\n';
        }
    }

    // A short rumble (build-061): player 1 as the game starts, each player as Assign Controllers takes them.
    inline void pulse(SDL_GameController* controller, Uint32 ms) {
        if (controller == nullptr) {
            return;
        }
        int result = SDL_GameControllerRumble(controller, 0xC000, 0xC000, ms);
        const char* name = SDL_GameControllerName(controller);
        log_line(std::string("rumble ") + (name ? name : "?") + (result == 0 ? "" : std::string(" not taken: ") + SDL_GetError()));
    }

    // A controller's Bluetooth address from its serial, where SDL's serial is that address (Switch and NSO
    // controllers, PlayStation's: "e4-17-d8-b0-4f-a1"); 0 where it isn't one.
    inline unsigned long long bluetooth_address(SDL_Joystick* joystick) {
        const char* serial = SDL_JoystickGetSerial(joystick);
        if (serial == nullptr) {
            return 0;
        }
        unsigned long long address = 0;
        int digits = 0;
        for (const char* c = serial; *c != 0; c++) {
            if (std::isxdigit((unsigned char)*c)) {
                int v = std::isdigit((unsigned char)*c) ? *c - '0' : (std::tolower((unsigned char)*c) - 'a' + 10);
                address = (address << 4) | (unsigned long long)v;
                digits++;
            } else if (*c != '-' && *c != ':') {
                return 0;
            }
        }
        return digits == 12 && address != 0 ? address : 0;
    }

    // A controller on Bluetooth switched off, as a Switch's Change Grip/Order does (build-062): the link dropped, the
    // pairing kept, so it connects again at a press of its buttons (and its lights go out meanwhile). On Windows the
    // Bluetooth stack is asked to disconnect it (IOCTL_BTH_DISCONNECT_DEVICE on the radio, bthprops loaded at need);
    // elsewhere a Nintendo pad is sent the Switch's "set HCI state: disconnect" (subcommand 0x06, 0x00), which the NSO
    // N64 controllers were found to ignore. Over a cable, or with no address, it isn't sent (false): lights cleared only.
    inline bool switch_off(const Pad& pad) {
        SDL_Joystick* joystick = SDL_GameControllerGetJoystick(pad.controller);
        if (joystick == nullptr) {
            return false;
        }
        unsigned long long address = bluetooth_address(joystick);
        if (!bluetooth(pad.path) || address == 0) {
            log_line("reassign: " + pad.name + " not on Bluetooth, lights cleared only");
            return false;
        }
#ifdef _WIN32
        struct FindParams {
            DWORD size;
        };
        using FindFirstRadio = HANDLE(WINAPI*)(FindParams*, HANDLE*);
        using FindRadioClose = BOOL(WINAPI*)(HANDLE);
        static HMODULE bthprops = LoadLibraryW(L"bthprops.cpl");
        auto find_first = bthprops ? (FindFirstRadio)(void*)GetProcAddress(bthprops, "BluetoothFindFirstRadio") : nullptr;
        auto find_close = bthprops ? (FindRadioClose)(void*)GetProcAddress(bthprops, "BluetoothFindRadioClose") : nullptr;
        if (find_first == nullptr || find_close == nullptr) {
            log_line("reassign: " + pad.name + " not switched off (no Bluetooth library)");
            return false;
        }
        FindParams params{sizeof(FindParams)};
        HANDLE radio = nullptr;
        HANDLE find = find_first(&params, &radio);
        if (find == nullptr) {
            log_line("reassign: " + pad.name + " not switched off (no Bluetooth radio)");
            return false;
        }
        find_close(find);
        constexpr DWORD ioctl_bth_disconnect_device = 0x41000C;
        DWORD returned = 0;
        BOOL ok = DeviceIoControl(radio, ioctl_bth_disconnect_device, &address, sizeof(address), nullptr, 0, &returned,
                                  nullptr);
        DWORD error = GetLastError();
        CloseHandle(radio);
        log_line("reassign: " + pad.name + (ok ? " switched off" : " not switched off (error " + std::to_string(error) + ")"));
        return ok != FALSE;
#else
        if (SDL_JoystickGetVendor(joystick) != 0x057e) {
            return false;
        }
        const char* path = SDL_JoystickPath(joystick);
        SDL_hid_device* device = path != nullptr ? SDL_hid_open_path(path, SDL_FALSE) : nullptr;
        if (device == nullptr) {
            log_line("reassign: " + pad.name + " not switched off");
            return false;
        }
        // Output report 0x01: packet number, the rumble's neutral 8 bytes, the subcommand and its argument; 49 bytes
        // on Bluetooth, as SDL's own driver writes.
        Uint8 packet[49] = {};
        packet[0] = 0x01;
        const Uint8 neutral[8] = {0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40};
        std::copy(std::begin(neutral), std::end(neutral), packet + 2);
        packet[10] = 0x06;
        packet[11] = 0x00;
        int written = SDL_hid_write(device, packet, sizeof(packet));
        SDL_hid_close(device);
        log_line("reassign: " + pad.name + (written > 0 ? " switched off" : " not switched off (write failed)"));
        return written > 0;
#endif
    }

    // ---- The players' slots (build-060) ----
    // As on a console: each controller that connects takes the first free player slot (the first never used, or one
    // whose controller has gone), and keeps it. A controller that goes leaves its slot empty ("Player N: Disconnected");
    // nobody moves up, and the same controller back takes its slot again (unless another took it meanwhile). The slots
    // live only in this program; players.txt carries them to the next game for a switch between games (written at the
    // handover, read by the next game within two minutes, then deleted), so a fresh launch starts again from the order
    // the controllers are found in. Before build-060 players.txt ranked every controller ever seen and the players were
    // re-sorted by it on every change: a controller going moved those after it up a slot.
    inline std::mutex slots_lock;
    inline std::vector<std::string> slot_keys;            // slot i's controller (its key), up to four
    inline std::array<std::string, players> slot_names;  // the controller's name per slot, "" when empty
    inline std::atomic<int> connected_slots{0};          // which of players 1-4 have a controller (bit 0 = player 1)
    inline bool handed_over = false;                     // started by another game of the collection (its slots)

    inline std::string slot_name(int p) {
        std::lock_guard guard(slots_lock);
        return p >= 0 && p < players ? slot_names[p] : std::string();
    }

    inline std::filesystem::path handover_path() {
        std::filesystem::path folder = collection_platform::collection_folder();
        return folder.empty() ? std::filesystem::path() : folder / "players.txt";
    }

    // Called by each game just before it starts another (collection_mp1.cpp, collection_game.cpp).
    inline void save_for_handover() {
        std::filesystem::path path = handover_path();
        if (path.empty()) {
            return;
        }
        std::lock_guard guard(slots_lock);
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        std::ofstream out(path, std::ios::trunc);
        out << "# Mario Party N64 Collection: the players' controllers, handed to the next game (one a line: its"
               " device, a tab, its name; - empty).\n";
        out << "time=" << (long long)std::time(nullptr) << '\n';
        for (size_t i = 0; i < slot_keys.size(); i++) {
            out << (slot_keys[i].empty() ? std::string("-") : slot_keys[i]) << '\t' << slot_names[i] << '\n';
        }
    }

    inline void load_from_handover() {
        std::filesystem::path path = handover_path();
        if (path.empty()) {
            return;
        }
        std::ifstream in(path);
        std::string line;
        long long time = 0;
        std::vector<std::string> keys;
        std::vector<std::string> names;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (line.rfind("time=", 0) == 0) {
                time = std::atoll(line.c_str() + 5);
            } else if (!line.empty() && line[0] != '#' && keys.size() < players) {
                size_t tab = line.find('\t');
                std::string key = line.substr(0, tab);
                keys.push_back(key == "-" ? std::string() : key);
                names.push_back(tab == std::string::npos ? std::string() : line.substr(tab + 1));
            }
        }
        in.close();
        std::error_code error;
        std::filesystem::remove(path, error);
        long long age = (long long)std::time(nullptr) - time;
        if (time > 0 && age >= 0 && age < 120) {
            std::lock_guard guard(slots_lock);
            slot_keys = keys;
            handed_over = true;
            for (size_t i = 0; i < names.size(); i++) {
                slot_names[i] = names[i];
            }
            log_line("players from the last game: " + std::to_string(keys.size()));
        }
    }

    // ---- Each tenth of a second ----
    struct State {
        bool assigning = false;  // Assign Controllers was reassigning at the last look
        std::vector<SDL_GameController*> applied;
        bool first = true;
        int live = 0;            // connected_slots at the last look
        int waited = 0;          // steps waited at the start for the last game's controllers
        bool pulsed = false;     // player 1's rumble at the start done
        std::vector<std::string> seen;                // Reassign: the controllers there (a new one joins)
        std::vector<SDL_GameController*> joined;      // Reassign: each player's controller so far
        std::vector<std::string> benched;             // controllers left out by Reassign, until switched off and on
        std::deque<std::string> messages;
        std::vector<std::pair<SDL_GameController*, int>> lights;  // each pad's player number at the last change
        int light_ticks = -1;  // steps since the lights changed (-1: all sent)
    };

    inline std::string player_text(int p) {
        return "Player " + std::to_string(p + 1) + " Controller";
    }

    // Assign Controllers' Reassign, as a Switch's Change Grip/Order (build-061): every controller's lights go out, then
    // each player in turn presses a button (or switches a controller on, which joins it at once) and their controller
    // lights up as that player and gives a short rumble, there and then.
    inline void reassigning(State& state, const std::vector<Pad>& pads) {
        namespace rp = recompinput::players;
        if (!state.assigning) {
            state.assigning = true;
            state.seen.clear();
            // Lights cleared, then each controller on Bluetooth switched off (build-062: clearing the lights alone
            // left them lit); each one goes from the list as it drops, so switched on again it joins.
            for (const Pad& pad : pads) {
                state.seen.push_back(pad.key);
                SDL_GameControllerSetPlayerIndex(pad.controller, -1);
            }
            for (const Pad& pad : pads) {
                switch_off(pad);
            }
            state.joined.assign(players, nullptr);
            state.light_ticks = -1;
            log_line("reassign: all controllers off; each player switches theirs on or presses a button");
        }
        // A controller gone is forgotten, so switched on again it joins.
        state.seen.erase(std::remove_if(state.seen.begin(), state.seen.end(),
                                        [&](const std::string& key) {
                                            return std::none_of(pads.begin(), pads.end(),
                                                                [&](const Pad& pad) { return pad.key == key; });
                                        }),
                         state.seen.end());
        // A controller switched on: a press of its left stick (a button no menu uses) joins it.
        for (const Pad& pad : pads) {
            if (std::find(state.seen.begin(), state.seen.end(), pad.key) != state.seen.end()) {
                continue;
            }
            state.seen.push_back(pad.key);
            SDL_Event press{};
            press.type = SDL_CONTROLLERBUTTONDOWN;
            press.cbutton.which = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad.controller));
            press.cbutton.button = SDL_CONTROLLER_BUTTON_LEFTSTICK;
            press.cbutton.state = SDL_PRESSED;
            SDL_PushEvent(&press);
            press.type = SDL_CONTROLLERBUTTONUP;
            press.cbutton.state = SDL_RELEASED;
            SDL_PushEvent(&press);
            log_line("reassign: " + pad.name + " switched on, joining");
        }
        // Each player as they join: lit and a rumble.
        for (int i = 0; i < players; i++) {
            SDL_GameController* controller = rp::get_player_is_assigned(i, true) ? rp::get_player(i, true).controller : nullptr;
            if (controller == state.joined[i]) {
                continue;
            }
            state.joined[i] = controller;
            if (controller != nullptr) {
                SDL_GameControllerSetPlayerIndex(controller, -1);
                SDL_GameControllerSetPlayerIndex(controller, i);
                pulse(controller, 200);
                const char* name = SDL_GameControllerName(controller);
                log_line("reassign: player " + std::to_string(i + 1) + " " + (name ? name : "?"));
            }
        }
        // The menu's controllers window meanwhile (build-062): only the players joined so far are connected.
        {
            std::lock_guard guard(slots_lock);
            int live = 0;
            for (int i = 0; i < players; i++) {
                if (state.joined[i] != nullptr) {
                    live |= 1 << i;
                    const char* name = SDL_GameControllerName(state.joined[i]);
                    slot_names[i] = name ? name : "";
                }
            }
            connected_slots = live;
        }
        // The lights as they stand, so none is sent again once the players are confirmed.
        state.lights.clear();
        for (const Pad& pad : pads) {
            int index = -1;
            for (int i = 0; i < players; i++) {
                if (state.joined[i] == pad.controller) {
                    index = i;
                }
            }
            state.lights.push_back({pad.controller, index});
        }
    }

    inline void step(State& state) {
        std::vector<Pad> pads = connected();
        set_n64_layouts(pads);
        if (recompinput::playerassignment::is_active()) {
            reassigning(state, pads);
            return;
        }
        std::vector<SDL_GameController*> now = current_players();
        std::unique_lock guard(slots_lock);

        // Players assigned by hand (Reassign confirmed, or given up): the slots become theirs, and a controller that
        // didn't join stays out (as a Switch's) until it is switched off and on again or Reassign is used again.
        bool by_hand = state.assigning;
        state.assigning = false;
        if (by_hand) {
            slot_keys.clear();
            for (SDL_GameController* controller : now) {
                std::string key;
                for (const Pad& pad : pads) {
                    if (pad.controller == controller) {
                        key = pad.key;
                    }
                }
                slot_keys.push_back(key);
            }
            state.benched.clear();
            for (const Pad& pad : pads) {
                if (std::find(now.begin(), now.end(), pad.controller) == now.end()) {
                    state.benched.push_back(pad.key);
                }
            }
            state.applied = now;
            log_line("reassign: " + std::to_string(now.size()) + " players, " + std::to_string(state.benched.size()) +
                     " controllers left out");
        }
        state.benched.erase(std::remove_if(state.benched.begin(), state.benched.end(),
                                           [&](const std::string& key) {
                                               return std::none_of(pads.begin(), pads.end(),
                                                                   [&](const Pad& pad) { return pad.key == key; });
                                           }),
                            state.benched.end());

        // Each slot's controller, if connected; then the controllers in no slot, each to the first free one.
        std::vector<int> slot_pad(slot_keys.size(), -1);
        std::vector<bool> placed(pads.size(), false);
        for (size_t i = 0; i < slot_keys.size(); i++) {
            for (size_t j = 0; j < pads.size(); j++) {
                if (!placed[j] && !slot_keys[i].empty() && pads[j].key == slot_keys[i]) {
                    slot_pad[i] = int(j);
                    placed[j] = true;
                    break;
                }
            }
        }
        // Started by another game: its controllers are given up to 3 s to show up again before anything is assigned.
        bool missing = false;
        for (size_t i = 0; i < slot_keys.size(); i++) {
            missing = missing || (!slot_keys[i].empty() && slot_pad[i] < 0);
        }
        if (state.first && missing && state.waited < 30) {
            state.waited++;
            return;
        }
        for (size_t j = 0; j < pads.size(); j++) {
            if (placed[j] || std::find(state.benched.begin(), state.benched.end(), pads[j].key) != state.benched.end()) {
                continue;
            }
            size_t free_slot = slot_keys.size();
            for (size_t i = 0; i < slot_keys.size(); i++) {
                if (slot_pad[i] < 0) {
                    free_slot = i;
                    break;
                }
            }
            if (free_slot < slot_keys.size()) {
                slot_keys[free_slot] = pads[j].key;
                slot_pad[free_slot] = int(j);
            } else if (slot_keys.size() < players) {
                slot_keys.push_back(pads[j].key);
                slot_pad.push_back(int(j));
            } else {
                continue;  // a fifth controller waits for a free slot
            }
            placed[j] = true;
        }

        // RecompFrontend's players follow only where a slot's connected controller isn't its player's (a controller
        // gone changes nothing there: its player keeps it, reads no input until it is back, and nobody moves).
        std::vector<SDL_GameController*> want(slot_keys.size(), nullptr);
        for (size_t i = 0; i < slot_keys.size(); i++) {
            if (slot_pad[i] >= 0) {
                want[i] = pads[slot_pad[i]].controller;
            }
        }
        while (!want.empty() && want.back() == nullptr) {
            want.pop_back();
        }
        if (want.size() > now.size()) {
            // A player more: assigned afresh (an empty slot between, only from the last game's slots, held by the
            // keyboard until its controller is back).
            log_line("players: " + std::to_string(pads.size()) + " connected, assigning " +
                     std::to_string(want.size()) + " slots");
            assign(want);
        } else {
            for (size_t i = 0; i < want.size(); i++) {
                if (want[i] != nullptr && now[i] != want[i]) {
                    log_line("players: player " + std::to_string(i + 1) + "'s controller back");
                    put(int(i), want[i]);
                }
            }
        }
        state.applied = current_players();
        // Player 1's controller rumbles once as the game starts (not when another game of the collection started this
        // one): whoever holds it has the Mushroom Village's menus.
        if (!state.pulsed && !state.applied.empty() && state.applied[0] != nullptr) {
            state.pulsed = true;
            if (!handed_over) {
                pulse(state.applied[0], 400);
            }
        }

        // Status and names (the collection menu's controllers window).
        int live = 0;
        for (int i = 0; i < players; i++) {
            bool on = i < (int)slot_pad.size() && slot_pad[i] >= 0;
            if (on) {
                live |= 1 << i;
            }
            if (on) {
                slot_names[i] = pads[slot_pad[i]].name;
            } else if (i >= (int)slot_keys.size() || slot_keys[i].empty()) {
                slot_names[i].clear();  // a slot never filled; one whose controller went keeps its name
            }
        }
        connected_slots = live;
        guard.unlock();

        // Player lights: each controller told its slot (0-3, -1 for one in none) through SDL, which lights a pad's
        // player LEDs (Switch Pro and NSO controllers, PS5's) or its light bar (PS4) where SDL drives the pad itself
        // (its HIDAPI drivers); a pad SDL only reads as a plain joystick takes no command. SDL skips a number a pad
        // already holds in its own table (and so never writes it to the pad), so every pad is first cleared to -1 and
        // then given its number, at a change and again 0.5 s and 2 s later (build-059), and logged in controllers.log.
        std::vector<std::pair<SDL_GameController*, int>> lights;
        for (size_t j = 0; j < pads.size(); j++) {
            int index = -1;
            for (size_t i = 0; i < slot_pad.size(); i++) {
                if (slot_pad[i] == int(j)) {
                    index = int(i);
                }
            }
            lights.push_back({pads[j].controller, index});
        }
        if (lights != state.lights) {
            state.lights = lights;
            state.light_ticks = 0;
        }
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

        // What changed, by slot (none on the first look).
        if (!state.first) {
            for (int i = 0; i < players; i++) {
                bool was = (state.live >> i) & 1;
                bool is = (live >> i) & 1;
                if (was != is) {
                    state.messages.push_back(player_text(i) + (is ? " Connected" : " Disconnected"));
                }
            }
        }
        state.live = live;
        state.first = false;
    }

    inline void run() {
        // Until the interface is up (and SDL with it).
        while (!interface_ready()) {
            std::this_thread::sleep_for(poll);
        }
        add_mappings();
        announce_unopened();
        std::this_thread::sleep_for(std::chrono::seconds(1));
        load_from_handover();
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
