// Mario Party N64 Collection: "Player N Controller Connected" / "Player N Controller Disconnected", a small window at
// the top of the screen that fades in, stays 3 seconds and fades out, in all three games (included by each game's
// collection source, collection_mp1.cpp and collection_game.cpp; the thread starts with the program).
//
// A thread of its own looks at the controllers every tenth of a second, once RecompFrontend's interface is up (a
// context shown: the launcher or the game). Players with a controller assigned (Controls' player assignment) are
// numbered by their slot; before players are assigned (single-player mode, where every controller plays player 1)
// the controllers are numbered in the order SDL lists them. The first look only notes what is there; each change
// after it is announced, one at a time. A keyboard player is never announced.
//
// The window is its own RecompFrontend context (as a mod's overlay is made, recompui's api/ui_api.cpp), which never
// takes input or the mouse, so the game and the menus play on under it.
#pragma once

#include <array>
#include <cstdio>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

#include <SDL.h>

#include "recompui/recompui.h"
#include "recompinput/players.h"
#include "core/ui_context.h"
#include "elements/ui_element.h"
#include "elements/ui_label.h"

namespace collection_controllers {
    constexpr int players = 4;
    constexpr auto poll = std::chrono::milliseconds(100);
    constexpr auto fade = std::chrono::milliseconds(300);
    constexpr auto hold = std::chrono::milliseconds(3000);
    constexpr int fade_steps = 10;

    // Which players have a controller now.
    inline std::array<bool, players> connected_now() {
        std::array<bool, players> on{};
        if (recompinput::players::is_single_player_mode()) {
            int n = 0;
            for (int i = 0; i < SDL_NumJoysticks() && n < players; i++) {
                if (SDL_IsGameController(i)) {
                    on[n++] = true;
                }
            }
            return on;
        }
        for (int p = 0; p < players; p++) {
            if (!recompinput::players::get_player_is_assigned(p) ||
                recompinput::players::get_player_input_device(p) != recompinput::InputDevice::Controller) {
                continue;
            }
            SDL_GameController* controller = recompinput::players::get_player(p).controller;
            on[p] = controller != nullptr && SDL_GameControllerGetAttached(controller) == SDL_TRUE;
        }
        return on;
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

    // Controllers SDL lists only as joysticks (no game controller mapping in recompcontrollerdb.txt), which
    // RecompFrontend therefore never opens. The 8BitDo 64 (Bluetooth and its 2.4G receiver, 2dc8:3019, mode switch on
    // D), from SDL_GameControllerDB (zlib licence), its buttons laid out for the N64 defaults: L shoulder b6 the left
    // shoulder (N64 L), R shoulder b7 the right trigger (N64 R), the left Z b8 the left trigger (N64 Z), the right Z b9
    // the right shoulder (free to bind), the C buttons the second stick (axes 2 and 3, N64 C).
    inline const char* extra_mappings[] = {
#if defined(_WIN32)
        "03000000c82d00001930000000000000,8BitDo 64,a:b0,b:b1,back:b10,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,"
        "guide:b12,leftshoulder:b6,leftstick:b13,lefttrigger:b8,leftx:a0,lefty:a1,rightshoulder:b9,righttrigger:b7,"
        "rightx:a2,righty:a3,start:b11,platform:Windows,",
#elif defined(__linux__)
        "03000000c82d00001930000011010000,8BitDo 64,a:b0,b:b1,back:b10,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,"
        "guide:b12,leftshoulder:b6,leftstick:b13,lefttrigger:b8,leftx:a0,lefty:a1,rightshoulder:b9,righttrigger:b7,"
        "rightx:a2,righty:a3,start:b11,platform:Linux,",
        "05000000c82d00001930000001000000,8BitDo 64,a:b0,b:b1,back:b10,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,"
        "guide:b12,leftshoulder:b6,leftstick:b13,lefttrigger:b8,leftx:a0,lefty:a1,rightshoulder:b9,righttrigger:b7,"
        "rightx:a2,righty:a3,start:b11,platform:Linux,",
#endif
        nullptr,
    };

    // Added once SDL is up: SDL then reports a pad already attached as a newly added game controller, which
    // RecompFrontend opens as any other.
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

    inline void run() {
        // Until the interface is up.
        while (!recompui::is_any_context_shown()) {
            std::this_thread::sleep_for(poll);
        }
        add_mappings();
        std::this_thread::sleep_for(std::chrono::seconds(1));
        Popup popup;
        popup.make();
        std::array<bool, players> was = connected_now();
        std::deque<std::string> queue;
        while (true) {
            std::array<bool, players> now = connected_now();
            for (int p = 0; p < players; p++) {
                if (now[p] != was[p]) {
                    queue.push_back("Player " + std::to_string(p + 1) + " Controller " +
                                    (now[p] ? "Connected" : "Disconnected"));
                }
            }
            was = now;
            if (queue.empty()) {
                std::this_thread::sleep_for(poll);
                continue;
            }
            std::string text = queue.front();
            queue.pop_front();
            recompui::show_context(popup.context, "");
            for (int i = 1; i <= fade_steps; i++) {
                popup.set(i == 1 ? text : std::string(), float(i) / fade_steps);
                std::this_thread::sleep_for(fade / fade_steps);
            }
            // Held; a change meanwhile is queued and shown next.
            for (auto held = std::chrono::milliseconds(0); held < hold; held += poll) {
                std::this_thread::sleep_for(poll);
                std::array<bool, players> later = connected_now();
                for (int p = 0; p < players; p++) {
                    if (later[p] != was[p]) {
                        queue.push_back("Player " + std::to_string(p + 1) + " Controller " +
                                        (later[p] ? "Connected" : "Disconnected"));
                    }
                }
                was = later;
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
        std::call_once(once, []() { std::thread(run).detach(); });
    }

    inline const bool started = (start(), true);
}
