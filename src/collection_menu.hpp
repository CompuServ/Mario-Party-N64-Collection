#pragma once
// The collection's menu (build-057): a controller-friendly window over the game, in place of RecompFrontend's settings
// opening straight away. The Star button (an NSO N64 controller's or an 8BitDo 64's in NSO mode: SDL's MISC1, the
// Switch Capture button), a controller's Back/View/Select (RecompFrontend's TOGGLE_MENU default) or Escape opens it once
// a game is running and no other menu is open; the same buttons, or B, close it. Items, Continue first:
//
//   Continue            back to the game.
//   Restart             straight back to Mario Party 1's Mushroom Village (MP1: itself started again; MP2/MP3: the
//                       handoff's quit, as their own ways back), nothing added or saved. Each game gives its own
//                       (`restart`); where it has none (MP2/MP3 not started by the collection) the item is greyed.
//   Assign Controllers  RecompFrontend's Assign Players; the menu comes back when it closes.
//   Settings            RecompFrontend's settings; its B (Back) closes them (it only refocused the tabs), and the menu
//                       comes back with Settings highlighted.
//   Quit Game           the program ends (MP2/MP3 copy their settings to MP1's first, `before_quit`).
//
// Up/Down (D-pad, left stick, arrow keys, W/S) move; A (or Enter, Space) picks; B, Star, Back or Escape is Continue.
// A pick happens when its button is let go, so the press never reaches the game or the next menu.
//
// build-058: Restart and Quit Game first ask (confirm_text), Yes / No side by side, No highlighted; Left/Right or
// Up/Down switch, B (Star, Back, Escape) is No, and No goes back to the list on that item. Under the items, the
// controllers: "Player 1: Connected | Player 2: Disconnected | ...", white when connected and grey when not, from
// collection_controllers::connected_slots (players 1-4 with a controller), repainted while open when it changes.
//
// How: an SDL event filter (SDL_SetEventFilter; RecompFrontend sets none on the desktop) sees each controller and key
// event as SDL takes it in, before RecompFrontend's handler: it swallows the menu's buttons and, while the menu is up,
// every controller and key event, and only records them; this header's thread does all of the interface's work (its
// own recompui context, which captures input so the game's is off meanwhile). Included by collection_mp1.cpp and
// collection_game.cpp, which set `restart` and `before_quit`; starts itself (`started`), like collection_controllers.

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include <SDL.h>

#include "recompui/recompui.h"
#include "recompui/config.h"
#include "recompinput/players.h"
#include "core/ui_context.h"
#include "elements/ui_element.h"
#include "elements/ui_label.h"
#include "elements/ui_modal.h"
#include "composites/ui_assign_players_modal.h"
#include "ultramodern/ultramodern.hpp"

#include "collection_controllers.hpp"

namespace recompui {
    extern ContextId assign_players_modal_context;
}

namespace collection_menu {
    // Set by each game before its interface is up. restart: true if the game is on its way out (it calls quit itself);
    // can_restart: whether there is a way back to Mario Party 1 at all (read when the menu opens).
    // (Function-local statics, so a game's own static setting them can't run before they are made.)
    inline std::function<bool()>& restart() { static std::function<bool()> f; return f; }
    inline std::function<bool()>& can_restart() { static std::function<bool()> f; return f; }
    inline std::function<void()>& before_quit() { static std::function<void()> f; return f; }

    enum Item { Continue, Restart, Assign, Settings, Quit, item_count };
    inline const char* const item_names[item_count] = {"Continue", "Restart", "Assign Controllers", "Settings",
                                                        "Quit Game"};

    // What the filter records for the thread.
    enum Command { None, Toggle, Up, Down, Left, Right, Pick, Close };

    inline std::atomic<bool> shown{false};          // the menu is up (set by the thread)
    inline std::atomic<bool> others_capturing{false};  // another menu takes input (the thread's last look)
    inline std::atomic<bool> filter_on{false};
    inline std::mutex commands_lock;
    inline std::deque<Command> commands;
    // The button or key whose release picks or closes (0 none); set at its press.
    inline std::atomic<int> held_pick{0};
    inline std::atomic<int> held_close{0};
    inline std::atomic<int> stick_y{0};  // -1 up, 0 middle, 1 down: the left stick's last state
    inline std::atomic<int> stick_x{0};  // -1 left, 0 middle, 1 right

    inline void push(Command c) {
        std::lock_guard lock(commands_lock);
        commands.push_back(c);
    }

    inline bool is_menu_button(Uint8 button) {
        return button == SDL_CONTROLLER_BUTTON_MISC1 || button == SDL_CONTROLLER_BUTTON_BACK;
    }

    // Keys and buttons as one number for held_pick / held_close: controller buttons 1..255, keys 0x10000 + scancode.
    inline int key_code(SDL_Scancode s) { return 0x10000 + (int)s; }
    inline int button_code(Uint8 b) { return 1 + (int)b; }

    inline int SDLCALL filter(void*, SDL_Event* event) {
        bool open = shown.load();
        switch (event->type) {
        case SDL_CONTROLLERBUTTONDOWN: {
            Uint8 b = event->cbutton.button;
            if (!open) {
                if (is_menu_button(b) && !others_capturing.load() && ultramodern::is_game_started()) {
                    held_close = 0;
                    held_pick = 0;
                    push(Toggle);
                    return 0;
                }
                return 1;
            }
            if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) {
                push(Up);
            } else if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
                push(Down);
            } else if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT) {
                push(Left);
            } else if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
                push(Right);
            } else if (b == SDL_CONTROLLER_BUTTON_A) {
                held_pick = button_code(b);
            } else if (b == SDL_CONTROLLER_BUTTON_X || b == SDL_CONTROLLER_BUTTON_B || is_menu_button(b)) {
                // X is the N64 B (west); B is the east button (also a C button), here closing as most pads' B does.
                held_close = button_code(b);
            }
            return 0;
        }
        case SDL_CONTROLLERBUTTONUP: {
            if (!open) {
                return 1;
            }
            int code = button_code(event->cbutton.button);
            if (code == held_pick) {
                held_pick = 0;
                push(Pick);
            } else if (code == held_close) {
                held_close = 0;
                push(Close);
            }
            return 0;
        }
        case SDL_CONTROLLERAXISMOTION: {
            if (!open) {
                return 1;
            }
            if (event->caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                int v = event->caxis.value;
                int now = v < -16000 ? -1 : (v > 16000 ? 1 : (std::abs(v) < 8000 ? 0 : stick_y.load()));
                if (now != stick_y.load()) {
                    stick_y = now;
                    if (now != 0) {
                        push(now < 0 ? Up : Down);
                    }
                }
            } else if (event->caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) {
                int v = event->caxis.value;
                int now = v < -16000 ? -1 : (v > 16000 ? 1 : (std::abs(v) < 8000 ? 0 : stick_x.load()));
                if (now != stick_x.load()) {
                    stick_x = now;
                    if (now != 0) {
                        push(now < 0 ? Left : Right);
                    }
                }
            }
            return 0;
        }
        case SDL_KEYDOWN: {
            SDL_Scancode s = event->key.keysym.scancode;
            if (!open) {
                if (s == SDL_SCANCODE_ESCAPE && !event->key.repeat && !others_capturing.load() &&
                    ultramodern::is_game_started()) {
                    held_close = 0;
                    held_pick = 0;
                    push(Toggle);
                    return 0;
                }
                return 1;
            }
            if (s == SDL_SCANCODE_UP || s == SDL_SCANCODE_W || s == SDL_SCANCODE_KP_8) {
                push(Up);
            } else if (s == SDL_SCANCODE_DOWN || s == SDL_SCANCODE_S || s == SDL_SCANCODE_KP_2) {
                push(Down);
            } else if (s == SDL_SCANCODE_LEFT || s == SDL_SCANCODE_A || s == SDL_SCANCODE_KP_4) {
                push(Left);
            } else if (s == SDL_SCANCODE_RIGHT || s == SDL_SCANCODE_D || s == SDL_SCANCODE_KP_6) {
                push(Right);
            } else if (event->key.repeat) {
            } else if (s == SDL_SCANCODE_RETURN || s == SDL_SCANCODE_KP_ENTER || s == SDL_SCANCODE_SPACE) {
                held_pick = key_code(s);
            } else if (s == SDL_SCANCODE_ESCAPE || s == SDL_SCANCODE_BACKSPACE || s == SDL_SCANCODE_LSHIFT) {
                held_close = key_code(s);
            }
            return 0;
        }
        case SDL_KEYUP: {
            if (!open) {
                return 1;
            }
            int code = key_code(event->key.keysym.scancode);
            if (code == held_pick) {
                held_pick = 0;
                push(Pick);
            } else if (code == held_close) {
                held_close = 0;
                push(Close);
            }
            return 0;
        }
        default:
            return 1;
        }
    }

    // The question asked before Restart and Quit Game (build-058), each a Yes/No, No highlighted first.
    inline const char* confirm_text(int item) {
        return item == Restart
                   ? "Would you like to Restart the game? You will return to the Mushroom Village and all unsaved "
                     "progress will be lost."
                   : "Would you like to Quit the game? Any unsaved progress will be lost.";
    }

    struct Menu {
        recompui::ContextId context = recompui::ContextId::null();
        recompui::Element* list = nullptr;      // the five items
        recompui::Element* rows[item_count] = {};
        recompui::Label* labels[item_count] = {};
        recompui::Element* confirm = nullptr;   // the question and its Yes / No
        recompui::Label* question = nullptr;
        recompui::Element* answer_rows[2] = {};
        recompui::Label* answer_labels[2] = {};
        recompui::Label* status[4] = {};       // Player 1-4: Connected / Disconnected
        int selected = Continue;
        int confirming = -1;  // the item being confirmed (Restart, Quit), -1 none
        int answer = 1;       // 0 Yes, 1 No
        int slots = -1;       // the status line's players, as last painted
        bool restart_available = true;

        static void style_row(recompui::Element* row) {
            using namespace recompui;
            row->set_padding_top(12.0f);
            row->set_padding_bottom(12.0f);
            row->set_padding_left(28.0f);
            row->set_padding_right(28.0f);
            row->set_border_radius(12.0f);
            row->set_border_width(2.0f);
            row->set_text_align(TextAlign::Center);
        }

        static void paint_row(recompui::Element* row, recompui::Label* label, bool on, bool dim) {
            using namespace recompui;
            row->set_background_color(on ? theme::color::PrimaryA50 : theme::color::Background1, on ? 255 : 0);
            row->set_border_color(on ? theme::color::Primary : theme::color::Background1, on ? 255 : 0);
            label->set_color(dim ? theme::color::TextInactive : (on ? theme::color::TextActive : theme::color::Text));
        }

        void make() {
            using namespace recompui;
            context = create_context();
            context.open();
            Element* root = context.get_root_element();
            // A dim layer over the whole window, the window centred on it.
            Element* shade = context.create_element<Element>(root);
            shade->set_position(Position::Absolute);
            shade->set_top(0.0f);
            shade->set_left(0.0f);
            shade->set_width(100.0f, Unit::Percent);
            shade->set_height(100.0f, Unit::Percent);
            shade->set_background_color(theme::color::ModalOverlay);
            Element* box = context.create_element<Element>(root);
            box->set_position(Position::Absolute);
            box->set_top(50.0f, Unit::Percent);
            box->set_left(50.0f, Unit::Percent);
            box->set_translate_2D(-50.0f, -50.0f, Unit::Percent);
            box->set_min_width(420.0f);
            box->set_display(Display::Flex);
            box->set_flex_direction(FlexDirection::Column);
            box->set_align_items(AlignItems::Center);
            box->set_padding(20.0f);
            box->set_gap(14.0f);
            box->set_border_radius(18.0f);
            box->set_border_width(2.0f);
            box->set_border_color(theme::color::Primary);
            box->set_background_color(theme::color::Background1, 240);

            list = context.create_element<Element>(box);
            list->set_display(Display::Flex);
            list->set_flex_direction(FlexDirection::Column);
            list->set_align_items(AlignItems::Stretch);
            list->set_gap(6.0f);
            list->set_min_width(380.0f);
            for (int i = 0; i < item_count; i++) {
                Element* row = context.create_element<Element>(list);
                style_row(row);
                rows[i] = row;
                labels[i] = context.create_element<Label>(row, item_names[i], LabelStyle::Large);
            }

            confirm = context.create_element<Element>(box);
            confirm->set_display(Display::None);
            confirm->set_flex_direction(FlexDirection::Column);
            confirm->set_align_items(AlignItems::Center);
            confirm->set_gap(18.0f);
            confirm->set_max_width(640.0f);
            confirm->set_padding_top(8.0f);
            question = context.create_element<Label>(confirm, "", LabelStyle::Normal);
            question->set_text_align(TextAlign::Center);
            question->set_white_space(WhiteSpace::Normal);
            Element* answers = context.create_element<Element>(confirm);
            answers->set_display(Display::Flex);
            answers->set_flex_direction(FlexDirection::Row);
            answers->set_gap(24.0f);
            const char* answer_names[2] = {"Yes", "No"};
            for (int i = 0; i < 2; i++) {
                Element* row = context.create_element<Element>(answers);
                style_row(row);
                row->set_min_width(140.0f);
                answer_rows[i] = row;
                answer_labels[i] = context.create_element<Label>(row, answer_names[i], LabelStyle::Large);
            }

            // The controllers: "Player 1: Connected | Player 2: Disconnected | ...", grey while disconnected.
            Element* line = context.create_element<Element>(box);
            line->set_display(Display::Flex);
            line->set_flex_direction(FlexDirection::Row);
            line->set_align_items(AlignItems::Center);
            line->set_gap(10.0f);
            for (int p = 0; p < 4; p++) {
                if (p > 0) {
                    Label* bar = context.create_element<Label>(line, "|", LabelStyle::Small);
                    bar->set_color(theme::color::TextDim);
                }
                status[p] = context.create_element<Label>(line, "", LabelStyle::Small);
            }
            paint();
            context.close();
            context.set_captures_input(true);
            context.set_captures_mouse(false);
        }

        // Everything as it stands now. Context open.
        void paint() {
            using namespace recompui;
            bool asking = confirming >= 0;
            list->set_display(asking ? Display::None : Display::Flex);
            confirm->set_display(asking ? Display::Flex : Display::None);
            if (asking) {
                question->set_text(confirm_text(confirming));
                for (int i = 0; i < 2; i++) {
                    paint_row(answer_rows[i], answer_labels[i], i == answer, false);
                }
            } else {
                for (int i = 0; i < item_count; i++) {
                    paint_row(rows[i], labels[i], i == selected, i == Restart && !restart_available);
                }
            }
            int now = collection_controllers::connected_slots.load();
            if (now != slots) {
                slots = now;
                for (int p = 0; p < 4; p++) {
                    bool on = (now >> p) & 1;
                    status[p]->set_text("Player " + std::to_string(p + 1) + (on ? ": Connected" : ": Disconnected"));
                    status[p]->set_color(on ? theme::color::Text : theme::color::TextInactive);
                }
            }
        }

        void repaint() {
            context.open();
            paint();
            context.close();
        }

        void select(int i) {
            selected = i;
            repaint();
        }

        void ask(int item) {
            confirming = item;
            answer = 1;
            repaint();
        }

        // Back from the question to the list, on its item.
        void unask() {
            int item = confirming;
            confirming = -1;
            select(item);
        }

        void show(int item) {
            restart_available = restart() && (!can_restart() || can_restart()());
            held_pick = 0;
            held_close = 0;
            stick_y = 0;
            stick_x = 0;
            confirming = -1;
            select(item);
            recompui::show_context(context, "");
            shown = true;
        }

        void hide() {
            shown = false;
            recompui::hide_context(context);
        }
    };

    inline void close_settings_on_back() {
        try {
            recompui::ContextId config = recompui::config::get_config_context_id();
            config.open();
            recompui::config::get_config_modal()->set_menu_action_callback(
                recompui::MenuAction::Back, []() { recompui::config::close(); }, "Back");
            config.close();
        } catch (...) {
        }
    }

    inline void open_settings() {
        recompui::ContextId config = recompui::config::get_config_context_id();
        config.open();
        recompui::config::open();
        config.close();
    }

    inline void run() {
        using namespace std::chrono_literals;
        while (!collection_controllers::interface_ready()) {
            std::this_thread::sleep_for(100ms);
        }
        std::this_thread::sleep_for(200ms);
        Menu menu;
        menu.make();
        close_settings_on_back();
        SDL_SetEventFilter(filter, nullptr);
        SDL_EventFilter check = nullptr;
        void* check_data = nullptr;
        SDL_GetEventFilter(&check, &check_data);
        fprintf(stderr, "collection menu: ready (filter %s, restart %d)\n", check == filter ? "ours" : "other",
                (int)(bool)restart());
        fflush(stderr);

        // While Settings or Assign Players (opened from the menu) is up: the item the menu comes back on.
        int away_from = -1;
        while (true) {
            std::this_thread::sleep_for(10ms);
            bool config_shown = recompui::is_context_shown(recompui::config::get_config_context_id());
            bool assign_shown = recompui::is_context_shown(recompui::assign_players_modal_context);
            if (!shown.load()) {
                others_capturing = recompui::is_context_capturing_input();
            }
            if (away_from >= 0) {
                if (!config_shown && !assign_shown && !recompinput::playerassignment::is_active()) {
                    int item = away_from;
                    away_from = -1;
                    menu.show(item);
                }
                std::lock_guard lock(commands_lock);
                commands.clear();
                continue;
            }

            std::deque<Command> now;
            {
                std::lock_guard lock(commands_lock);
                now.swap(commands);
            }
            for (Command c : now) {
                if (!shown.load()) {
                    if (c == Toggle) {
                        menu.show(Continue);
                    }
                    continue;
                }
                if (menu.confirming >= 0) {
                    // The question: Left/Right (or Up/Down) between Yes and No; B, Star, Back or Escape is No.
                    switch (c) {
                    case Up:
                    case Down:
                    case Left:
                    case Right:
                        menu.answer = 1 - menu.answer;
                        menu.repaint();
                        break;
                    case Close:
                    case Toggle:
                        menu.unask();
                        break;
                    case Pick:
                        if (menu.answer == 1) {
                            menu.unask();
                        } else if (menu.confirming == Restart) {
                            menu.hide();
                            if (!restart()()) {
                                menu.show(Restart);
                            }
                        } else {
                            menu.hide();
                            if (before_quit()) {
                                before_quit()();
                            }
                            ultramodern::quit();
                        }
                        break;
                    default:
                        break;
                    }
                    continue;
                }
                switch (c) {
                case Up:
                    menu.select((menu.selected + item_count - 1) % item_count);
                    break;
                case Down:
                    menu.select((menu.selected + 1) % item_count);
                    break;
                case Close:
                case Toggle:
                    menu.hide();
                    break;
                case Pick:
                    switch (menu.selected) {
                    case Continue:
                        menu.hide();
                        break;
                    case Restart:
                        if (menu.restart_available) {
                            menu.ask(Restart);
                        }
                        break;
                    case Assign:
                        menu.hide();
                        away_from = Assign;
                        recompui::AssignPlayersModal::open();
                        break;
                    case Settings:
                        menu.hide();
                        away_from = Settings;
                        open_settings();
                        break;
                    case Quit:
                        menu.ask(Quit);
                        break;
                    }
                    break;
                default:
                    break;
                }
                if (away_from >= 0) {
                    break;
                }
            }
            // A controller connected or disconnected while the menu is up: its status line follows.
            if (shown.load() && collection_controllers::connected_slots.load() != menu.slots) {
                menu.repaint();
            }
        }
    }

    inline void start() {
        static std::once_flag once;
        std::call_once(once, []() { std::thread(run).detach(); });
    }

    inline const bool started = (start(), true);
}
