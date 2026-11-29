// Mario Party N64 Collection: the Save Data tab in Mario Party 1's Settings (recomp/mp1 src/game/config.cpp adds it
// with create_tab before finalize). It shows where each game keeps its ROM and its saves (collection_platform's
// game_folder: %LOCALAPPDATA%, or beside the programs in portable mode) and switches Portable Mode: after the player
// confirms (RecompFrontend's choice prompt, a controller's A and B), every game's data is copied to the other place
// (switch_portable), and Mario Party 1 starts again on its launcher screen in the new mode (the running copy ends:
// RecompFrontend picks its folder only as it starts). Outside an installed collection (a game run from its repo) the
// switch is off and says so. Header-only, compiled into Mario Party 1 only (RecompFrontend's elements).
#pragma once

#include <cstdlib>
#include <string>

#include "recompui/config.h"
#include "recompui/recompui.h"
#include "elements/ui_button.h"
#include "elements/ui_element.h"
#include "elements/ui_label.h"

#include "collection_platform.hpp"

namespace collection_settings_tab {
    namespace fs = std::filesystem;
    inline const char* id = "collection";
    // Under the switch, and in the prompt that turns it off.
    inline const char* warning =
        "Do not turn off Portable Mode if using SteamOS, WINE or you are using gaming handheld PC.";

    inline std::string game_rom(int game) {
        const char* names[3] = { "marioparty.n64.us.1.0.z64", "marioparty2.n64.us.1.0.z64", "marioparty3.n64.us.1.0.z64" };
        fs::path folder = collection_platform::game_folder(game);
        return folder.empty() ? std::string("(none)") : (folder / names[game - 1]).string();
    }

    inline std::string game_saves(int game) {
        fs::path folder = collection_platform::game_folder(game);
        return folder.empty() ? std::string("(none)") : (folder / "saves").string();
    }

    inline void restart() {
        collection_platform::start_exe(collection_platform::own_exe(), false);
        std::_Exit(0);
    }

    inline void add() {
        recompui::config::create_tab(
            "Save Data", id,
            [](recompui::ContextId context, recompui::Element* parent) {
                using namespace recompui;
                Element* body = context.create_element<Element>(parent);
                body->set_display(Display::Flex);
                body->set_flex_direction(FlexDirection::Column);
                body->set_padding(32.0f);
                body->set_gap(10.0f);

                bool installed = !collection_platform::collection_root().empty();
                bool on = collection_platform::portable();
                context.create_element<Label>(body, std::string("Portable Mode: ") + (on ? "On" : "Off"), LabelStyle::Large);
                context.create_element<Label>(
                    body,
                    on ? "ROMs, saves and settings are kept beside the programs, so this whole folder can be copied to "
                         "another computer or a handheld."
                       : "ROMs, saves and settings are kept in this user's application data, separate for each person "
                         "who signs in to this computer.",
                    LabelStyle::Small);
                for (int game = 1; game <= 3; game++) {
                    std::string name = "Mario Party " + std::to_string(game);
                    context.create_element<Label>(body, name + " ROM:  " + game_rom(game), LabelStyle::Annotation);
                    context.create_element<Label>(body, name + " saves:  " + game_saves(game), LabelStyle::Annotation);
                }
                if (!installed) {
                    context.create_element<Label>(
                        body, "Portable Mode is available when the collection is started from its own folder.",
                        LabelStyle::Small);
                    return;
                }
                Button* button = context.create_element<Button>(
                    body, on ? "Turn Portable Mode Off" : "Turn Portable Mode On", ButtonStyle::Primary,
                    ButtonSize::Medium);
                button->add_pressed_callback([on]() {
                    recompui::open_choice_prompt(
                        on ? "Turn Portable Mode Off?" : "Turn Portable Mode On?",
                        on ? "Your ROMs, saves and settings will be copied back to this user's application data, and "
                             "the collection will restart. " + std::string(warning)
                           : "Your ROMs, saves and settings will be copied beside the programs, and the collection "
                             "will restart.",
                        "Switch and Restart", "Cancel",
                        [on]() {
                            if (collection_platform::switch_portable(!on)) {
                                restart();
                            }
                        },
                        []() {});
                });
                Label* caution = context.create_element<Label>(body, warning, LabelStyle::Small);
                caution->set_color(theme::color::Danger);
            });
    }
}
