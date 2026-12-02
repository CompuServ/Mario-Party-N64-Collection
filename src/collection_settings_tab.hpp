// Mario Party N64 Collection: the Save Data tab in Mario Party 1's Settings (recomp/mp1 src/game/config.cpp adds it
// with create_tab before finalize). It shows where each game keeps its ROM and its saves (collection_platform's
// game_folder: %LOCALAPPDATA%, or beside the programs in portable mode) and switches Portable Mode: after the player
// confirms (RecompFrontend's choice prompt, a controller's A and B), every game's data is copied to the other place
// (switch_portable), and Mario Party 1 starts again on its launcher screen in the new mode (the running copy ends:
// RecompFrontend picks its folder only as it starts). Outside an installed collection (a game run from its repo) the
// switch is off and says so. At the bottom, View License shows the GNU GPL v3 (the LICENSE file beside the program)
// after the upstream projects' credits and this project's link, in place of the page (Back returns). Header-only,
// compiled into Mario Party 1 only (RecompFrontend's elements).
#pragma once

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
#include <string>

#include "recompui/config.h"
#include "recompui/recompui.h"
#include "elements/ui_button.h"
#include "elements/ui_element.h"
#include "elements/ui_label.h"
#include "elements/ui_scroll_container.h"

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

    // ---- View License ----
    // The GNU GPL v3 (the LICENSE file shipped beside Mario Party 1's program), after the upstream projects this
    // collection is built from, with their owners and links, and this project's own. Shown in place of the tab's own
    // page (Back returns), split into sections that Page Up and Page Down bring into view, for a controller.
    inline const char* project_link = "https://github.com/CompuServ/Mario-Party-N64-Collection";

    inline const char* credits =
        "Mario Party N64 Collection\n"
        "By CompuServ. Source code, build tools and the upstream projects below:\n"
        "https://github.com/CompuServ/Mario-Party-N64-Collection\n"
        "Released under the GNU General Public License v3 (below). You must supply your own personal copies of Mario "
        "Party, Mario Party 2 and Mario Party 3; no game data is included. This software must not be sold, neither "
        "alone nor as part of a bundle.\n"
        "\n"
        "Recompilations (n64hub)\n"
        "Mario Party: Recompiled - https://github.com/n64hub/mario-party-recomp\n"
        "Mario Party 2: Recompiled - https://github.com/n64hub/mario-party-2-recomp\n"
        "Mario Party 3: Recompiled - https://github.com/n64hub/mario-party-3-recomp\n"
        "mario-party-engine - https://github.com/n64hub/mario-party-engine\n"
        "N64Recomp-browser - https://github.com/n64hub/N64Recomp-browser\n"
        "\n"
        "Decompilations (mariopartyrd)\n"
        "marioparty - https://github.com/mariopartyrd/marioparty\n"
        "marioparty2 - https://github.com/mariopartyrd/marioparty2\n"
        "marioparty3 - https://github.com/mariopartyrd/marioparty3\n"
        "\n"
        "Recompilation and runtime (N64Recomp, by Wiseguy and contributors)\n"
        "N64Recomp - https://github.com/N64Recomp/N64Recomp\n"
        "N64ModernRuntime - https://github.com/N64Recomp/N64ModernRuntime\n"
        "RecompFrontend - https://github.com/N64Recomp/RecompFrontend\n"
        "o1heap (N64Recomp's fork) - https://github.com/N64Recomp/o1heap\n"
        "\n"
        "Renderer (RT64, by Dario and contributors)\n"
        "RT64 - https://github.com/rt64/rt64\n"
        "re-spirv - https://github.com/rt64/re-spirv\n"
        "dxc-bin - https://github.com/rt64/dxc-bin\n"
        "plume (renderbag) - https://github.com/renderbag/plume\n"
        "\n"
        "Libraries\n"
        "SDL2 (libsdl-org) - https://github.com/libsdl-org/SDL\n"
        "RmlUi (mikke89) - https://github.com/mikke89/RmlUi\n"
        "lunasvg (sammycage) - https://github.com/sammycage/lunasvg\n"
        "FreeType Windows binaries (ubawurinna) - https://github.com/ubawurinna/freetype-windows-binaries\n"
        "xxHash (Cyan4973) - https://github.com/Cyan4973/xxHash\n"
        "miniz (richgel999) - https://github.com/richgel999/miniz\n"
        "zstd (facebook) - https://github.com/facebook/zstd\n"
        "Dear ImGui (ocornut) - https://github.com/ocornut/imgui\n"
        "ImPlot (epezent) - https://github.com/epezent/implot\n"
        "im3d (john-chapman) - https://github.com/john-chapman/im3d\n"
        "hlslpp (redorav) - https://github.com/redorav/hlslpp\n"
        "ddspp (redorav) - https://github.com/redorav/ddspp\n"
        "XeSS (intel) - https://github.com/intel/xess\n"
        "SPIRV-Cross (KhronosGroup) - https://github.com/KhronosGroup/SPIRV-Cross\n"
        "stb (nothings) - https://github.com/nothings/stb\n"
        "nativefiledialog-extended (btzy) - https://github.com/btzy/nativefiledialog-extended\n"
        "mupen64plus-core (mupen64plus) - https://github.com/mupen64plus/mupen64plus-core\n"
        "\n"
        "Each of these is under its own license, found in its repository. Mario Party is a trademark of Nintendo; "
        "this project is not affiliated with or endorsed by Nintendo or Hudson Soft.\n";

    // The LICENSE file's text, from Mario Party 1's folder (or the collection's).
    inline std::string license_text() {
        fs::path dir = collection_platform::own_exe().parent_path();
        for (const fs::path& file : { dir / "LICENSE", dir.parent_path() / "LICENSE", dir / "LICENSE.txt" }) {
            std::ifstream in(file, std::ios::binary);
            if (in) {
                std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                if (!text.empty()) {
                    return text;
                }
            }
        }
        return "The GNU General Public License v3 is in the LICENSE file beside the programs, and at "
               "https://www.gnu.org/licenses/gpl-3.0.html";
    }

    // Text split into sections of about `lines` lines, at blank lines where it can.
    inline std::vector<std::string> sections(const std::string& text, size_t lines) {
        std::vector<std::string> out;
        std::string current;
        size_t count = 0;
        size_t start = 0;
        while (start <= text.size()) {
            size_t end = text.find('\n', start);
            std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            current += line + "\n";
            count++;
            if (count >= lines && line.empty()) {
                out.push_back(current);
                current.clear();
                count = 0;
            }
            if (end == std::string::npos) {
                break;
            }
            start = end + 1;
        }
        if (!current.empty()) {
            out.push_back(current);
        }
        return out;
    }

    inline void add() {
        recompui::config::create_tab(
            "Save Data", id,
            [](recompui::ContextId context, recompui::Element* parent) {
                using namespace recompui;
                Element* body = context.create_element<Element>(parent);
                body->set_display(Display::Flex);
                body->set_flex_direction(FlexDirection::Column);
                body->set_height(100.0f, Unit::Percent);

                // The tab's own page.
                Element* page = context.create_element<Element>(body);
                page->set_display(Display::Flex);
                page->set_flex_direction(FlexDirection::Column);
                page->set_padding(32.0f);
                page->set_gap(10.0f);

                // The license, hidden until View License.
                Element* license = context.create_element<Element>(body);
                license->set_display(Display::None);
                license->set_flex_direction(FlexDirection::Column);
                license->set_padding(24.0f);
                license->set_gap(10.0f);
                license->set_height(100.0f, Unit::Percent);

                Element* bar = context.create_element<Element>(license);
                bar->set_display(Display::Flex);
                bar->set_flex_direction(FlexDirection::Row);
                bar->set_gap(12.0f);
                Button* back = context.create_element<Button>(bar, "Back", ButtonStyle::Primary, ButtonSize::Medium);
                Button* up = context.create_element<Button>(bar, "Page Up", ButtonStyle::Secondary, ButtonSize::Medium);
                Button* down = context.create_element<Button>(bar, "Page Down", ButtonStyle::Secondary, ButtonSize::Medium);

                ScrollContainer* scroll = context.create_element<ScrollContainer>(license, ScrollDirection::Vertical);
                Element* text = context.create_element<Element>(scroll);
                text->set_display(Display::Flex);
                text->set_flex_direction(FlexDirection::Column);
                text->set_gap(4.0f);
                text->set_padding_right(16.0f);
                auto parts = std::make_shared<std::vector<Element*>>();
                for (const std::string& part : sections(std::string(credits) + "\n" + license_text(), 24)) {
                    Label* label = context.create_element<Label>(text, part, LabelStyle::Small);
                    label->set_white_space(WhiteSpace::Prewrap);
                    parts->push_back(label);
                }
                auto at = std::make_shared<size_t>(0);
                up->add_pressed_callback([parts, at]() {
                    if (*at > 0) {
                        (*at)--;
                    }
                    (*parts)[*at]->scroll_into_view(false);
                });
                down->add_pressed_callback([parts, at]() {
                    if (*at + 1 < parts->size()) {
                        (*at)++;
                    }
                    (*parts)[*at]->scroll_into_view(false);
                });
                back->add_pressed_callback([page, license]() {
                    license->set_display(Display::None);
                    page->set_display(Display::Flex);
                });

                bool installed = !collection_platform::collection_root().empty();
                bool on = collection_platform::portable();
                context.create_element<Label>(page, std::string("Portable Mode: ") + (on ? "On" : "Off"), LabelStyle::Large);
                context.create_element<Label>(
                    page,
                    on ? "ROMs, saves and settings are kept beside the programs, so this whole folder can be copied to "
                         "another computer or a handheld."
                       : "ROMs, saves and settings are kept in this user's application data, separate for each person "
                         "who signs in to this computer.",
                    LabelStyle::Small);
                for (int game = 1; game <= 3; game++) {
                    std::string name = "Mario Party " + std::to_string(game);
                    context.create_element<Label>(page, name + " ROM:  " + game_rom(game), LabelStyle::Annotation);
                    context.create_element<Label>(page, name + " saves:  " + game_saves(game), LabelStyle::Annotation);
                }
                if (!installed) {
                    context.create_element<Label>(
                        page, "Portable Mode is available when the collection is started from its own folder.",
                        LabelStyle::Small);
                } else {
                    Button* button = context.create_element<Button>(
                        page, on ? "Turn Portable Mode Off" : "Turn Portable Mode On", ButtonStyle::Primary,
                        ButtonSize::Medium);
                    button->add_pressed_callback([on]() {
                        recompui::open_choice_prompt(
                            on ? "Turn Portable Mode Off?" : "Turn Portable Mode On?",
                            on ? "Your ROMs, saves and settings will be copied back to this user's application data, "
                                 "and the collection will restart. " + std::string(warning)
                               : "Your ROMs, saves and settings will be copied beside the programs, and the "
                                 "collection will restart.",
                            "Switch and Restart", "Cancel",
                            [on]() {
                                if (collection_platform::switch_portable(!on)) {
                                    restart();
                                }
                            },
                            []() {});
                    });
                    Label* caution = context.create_element<Label>(page, warning, LabelStyle::Small);
                    caution->set_color(theme::color::Danger);
                }

                // At the page's bottom: the license and credits (GNU GPL v3).
                Element* spacer = context.create_element<Element>(page);
                spacer->set_height(16.0f);
                Button* view = context.create_element<Button>(page, "View License", ButtonStyle::Secondary,
                                                              ButtonSize::Medium);
                view->add_pressed_callback([page, license, parts, at]() {
                    page->set_display(Display::None);
                    license->set_display(Display::Flex);
                    *at = 0;
                    if (!parts->empty()) {
                        (*parts)[0]->scroll_into_view(false);
                    }
                });
            });
    }
}
