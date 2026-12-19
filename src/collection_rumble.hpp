// Mario Party N64 Collection: rumble sent to the controllers in steps, not every frame (build-067).
//
// RecompFrontend's update_rumble (each game's VI callback, 60 a second) works each port's rumble out as a ramp (on: up
// 0.17 a frame; off: x 0.92 - 0.01) and hands SDL every new strength, so a pad was given a new rumble each frame while
// it ramped up or died away. Four Bluetooth controllers rumbling together (a board event shaking every player) were
// each sent output reports at SDL's limit, on top of their input reports, and dropped off. Here the same ramp is kept,
// but a pad is sent its strength only in eighths, at most every 100 ms, a stop at once: a rumble is a few reports.
//
// Each game's main.cpp (MP1, MP2, MP3) gives ultramodern collection_rumble::set as its set_rumble and
// collection_rumble::vi as its VI callback, in place of RecompFrontend's (set still tells RecompFrontend, which keeps
// its own state). The controller of a port: an assigned player's, else (pads in order, RECOMPINPUT_PADS_IN_ORDER) the
// pad that plays that port.
#pragma once

#include <array>
#include <atomic>
#include <cmath>

#include <SDL.h>

#include "recompinput/input_state.h"
#include "recompinput/players.h"
#include "recompui/config.h"

namespace collection_rumble {
    constexpr int ports = 4;
    constexpr int steps = 8;
    constexpr Uint32 gap_ms = 100;

    inline std::array<std::atomic<bool>, ports> active{};
    inline float level[ports]{};
    inline int sent_step[ports] = { -1, -1, -1, -1 };
    inline Uint32 sent_at[ports]{};
    inline SDL_GameController* sent_to[ports]{};
    inline SDL_GameController* failed[ports]{};

    inline void set(int port, bool on) {
        recompinput::set_rumble(port, on);
        if (port >= 0 && port < ports) {
            active[port] = on;
        }
    }

    inline SDL_GameController* controller_of(int port) {
        namespace rp = recompinput::players;
        if (!rp::is_single_player_mode()) {
            if (rp::get_player_is_assigned(port)) {
                return rp::get_player(port).controller;
            }
            return nullptr;
        }
        for (int i = 0; i < SDL_NumJoysticks(); i++) {
            if (!SDL_IsGameController(i)) {
                continue;
            }
            SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
            SDL_GameController* controller = recompinput::get_controller_from_joystick_id(id);
            if (controller != nullptr && recompinput::get_controller_state(id).port == port) {
                return controller;
            }
        }
        return nullptr;
    }

    inline void vi() {
        if (!recompui::config::general::has_rumble_strength_option()) {
            return;
        }
        double strength = recompui::config::general::get_rumble_strength();
        Uint32 now = SDL_GetTicks();
        for (int port = 0; port < ports; port++) {
            // RecompFrontend's ramp (input_state.cpp, update_rumble), unchanged.
            if (active[port]) {
                level[port] = std::min(level[port] + 0.17f, 1.0f);
            } else {
                level[port] = std::max(level[port] * 0.92f - 0.01f, 0.0f);
            }
            float t = level[port];
            float smooth = (t * t) * (3.0f - 2.0f * t);
            int step = (int)std::lround(smooth * steps);

            SDL_GameController* controller = controller_of(port);
            if (controller != sent_to[port]) {
                sent_to[port] = controller;
                sent_step[port] = -1;
            }
            if (controller == nullptr || controller == failed[port]) {
                continue;
            }
            if (step == sent_step[port]) {
                continue;
            }
            if (step != 0 && sent_step[port] >= 0 && now - sent_at[port] < gap_ms) {
                continue;
            }
            Uint16 value = (Uint16)(step * (strength * 0xFFFF / 100.0) / steps);
            // As RecompFrontend sends it: the high-frequency motor, a long time (the game stops it itself).
            if (SDL_JoystickRumble(SDL_GameControllerGetJoystick(controller), 0, value, step != 0 ? 1000000 : 0) != 0) {
                failed[port] = controller;
                continue;
            }
            sent_step[port] = step;
            sent_at[port] = now;
        }
    }
}
