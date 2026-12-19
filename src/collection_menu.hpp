#pragma once
// The collection's menu (build-057): a controller-friendly window over the game, in place of RecompFrontend's settings
// opening straight away. The Star button (an NSO N64 controller's or an 8BitDo 64's in NSO mode: SDL's MISC1, the
// Switch Capture button), a controller's Back/View/Select (RecompFrontend's TOGGLE_MENU default) or Escape opens it once
// a game is running and no other menu is open; the same buttons, or B, close it. Items, Continue first:
//
//   Continue            back to the game.
//   Online Play         (build-064) upstream's online play: the game started again at its start screen, with its
//                       Online option (greyed where the game has none: MP2).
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
// build-059: the controllers' line is a window of its own at the bottom (`Status`, its own context taking no input),
// shown with the menu, its questions and Assign Controllers, hidden in Settings. The collection's logo
// (artwork\logo.png beside the launcher; none in a recomp's own build folder) sits above the menu's window and fades in
// over 250 ms whenever the menu comes up (opened, or back from Settings or Assign Controllers) and out as it goes; the
// build (BUILD.txt's first line) is in small white text in the lower left. RecompFrontend's "Assign Players" window is
// titled "Assign Controllers", and its B (or Star, Back, Escape) before Reassign goes straight back to the menu
// (RecompFrontend's first B only moved the focus to Keep players).
//
// build-062: the mouse and touch screens work the menu and its questions (pointing highlights, a click or tap picks);
// closing the window shows Quit Game's question at once (the list showed first, for the logo's fade); the filter goes
// in as the game starts, so RecompFrontend's own quit prompt is never reached; during Reassign a controller's joining
// press is its left-stick click only, so it can't also press Assign Controllers' buttons.
//
// How: an SDL event filter (SDL_SetEventFilter; RecompFrontend sets none on the desktop) sees each controller and key
// event as SDL takes it in, before RecompFrontend's handler: it swallows the menu's buttons and, while the menu is up,
// every controller and key event, and only records them; this header's thread does all of the interface's work (its
// own recompui context, which captures input so the game's is off meanwhile). Included by collection_mp1.cpp and
// collection_game.cpp, which set `restart` and `before_quit`; starts itself (`started`), like collection_controllers.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <vector>
#include <mutex>
#include <string>
#include <thread>

#include <SDL.h>

#include "recompui/recompui.h"
#include "recompui/config.h"
#include "recompinput/players.h"
#include "recompinput/input_binding.h"
#include "core/ui_context.h"
#include "elements/ui_element.h"
#include "elements/ui_label.h"
#include "elements/ui_image.h"
#include "elements/ui_clickable.h"
#include "elements/ui_modal.h"
#include "composites/ui_assign_players_modal.h"
#include "ultramodern/ultramodern.hpp"

#include "collection_controllers.hpp"
#include "collection_crash.hpp"
#include "collection_platform.hpp"
#include "collection_window.hpp"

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
    // online: whether this game has upstream's online play (MP1, MP3; MP2 has none yet): Online Play greyed if not.
    inline std::function<bool()>& online() { static std::function<bool()> f; return f; }

    enum Item { Continue, Online, Restart, Assign, Settings, Quit, item_count };
    inline const char* const item_names[item_count] = {"Continue", "Online Play", "Restart", "Assign Controllers",
                                                        "Settings", "Quit Game"};

    // Upstream's online play (build-064). Its Online page (lib/mario-party-engine's src/netplay/menu.h) is a page of
    // the game's start screen, shown only with MPNET_ONLINE=1 (upstream's switch while it is tested), and a match
    // starts the game itself, so it can't open over a game that is running: Online Play starts this game again at its
    // start screen (no --boot), where Online is the option under Start Game. MPNET_ONLINE is set as the program starts,
    // so every start screen of MP1 and MP3 has Online (one the player set to something else is left as it is).
    inline const bool online_switched_on = [] {
        if (std::getenv("MPNET_ONLINE") == nullptr) {
#ifdef _WIN32
            _putenv_s("MPNET_ONLINE", "1");
#else
            setenv("MPNET_ONLINE", "1", 0);
#endif
        }
        return true;
    }();

    // This game started again at its start screen (it inherits MPNET_ONLINE); true if it is on its way out.
    inline bool start_online() {
        std::filesystem::path exe = collection_platform::own_exe();
        if (exe.empty()) {
            return false;
        }
        if (before_quit()) {
            before_quit()();
        }
        collection_controllers::save_for_handover();
        collection_window::before_handover();
        // In the folder this one works in when assets/ is there (a development build runs from its repo's root).
        std::error_code ec;
        std::filesystem::path here = std::filesystem::current_path(ec);
        if (ec || !std::filesystem::is_directory(here / "assets", ec)) {
            here.clear();
        }
        if (!collection_platform::start_exe(exe, false, here)) {
            return false;
        }
        ultramodern::quit();
        return true;
    }

    // What the filter records for the thread.
    enum Command { None, Toggle, Up, Down, Left, Right, Pick, Close, CloseAssign, AskQuit };
    // The mouse or a touch (build-062), with the item or answer's number added: pointed at (it is highlighted) and
    // clicked or tapped (it is picked).
    constexpr int HoverItem = 100, ClickItem = 200, HoverAnswer = 300, ClickAnswer = 400;

    inline std::atomic<bool> shown{false};          // the menu is up (set by the thread)
    inline std::atomic<bool> others_capturing{false};  // another menu takes input (the thread's last look)
    // Assign Controllers is open and not yet reassigning (the thread's last look): its B goes back to the menu.
    inline std::atomic<bool> assign_waiting{false};
    inline std::atomic<int> held_assign_close{0};
    inline std::mutex commands_lock;
    inline std::deque<int> commands;
    // The button or key whose release picks or closes (0 none); set at its press.
    inline std::atomic<int> held_pick{0};
    inline std::atomic<int> held_close{0};

    inline void push(int c) {
        std::lock_guard lock(commands_lock);
        commands.push_back(c);
    }

    // The menu's buttons on a pad: Star/Capture (SDL's Misc1), and Back/View/Select, except on an NSO N64 controller,
    // whose Back is its C-right button (build-061).
    inline bool is_menu_button(Uint8 button, SDL_JoystickID which) {
        return button == SDL_CONTROLLER_BUTTON_MISC1 ||
               (button == SDL_CONTROLLER_BUTTON_BACK && !collection_controllers::is_nso_n64(which));
    }

    // Keys and buttons as one number for held_pick / held_close: controller buttons 1..255, keys 0x10000 + scancode.
    inline int key_code(SDL_Scancode s) { return 0x10000 + (int)s; }
    inline int button_code(Uint8 b) { return 1 + (int)b; }

    // Each pad's own B (build-060): the east button (an Xbox pad's B, a PlayStation pad's circle, an NSO N64
    // controller's B), but the 8BitDo 64's west one (its B, collection_controllers' mapping). Before, any pad's west or
    // east button closed the menus: on an NSO N64 controller the west is a C button, a phantom B.
    inline Uint8 b_button(SDL_JoystickID which) {
        SDL_GameController* controller = SDL_GameControllerFromInstanceID(which);
        if (controller != nullptr && SDL_GameControllerGetVendor(controller) == 0x2dc8 &&
            SDL_GameControllerGetProduct(controller) == 0x3019) {
            return SDL_CONTROLLER_BUTTON_X;
        }
        return SDL_CONTROLLER_BUTTON_B;
    }

    // Each pad's left stick, as -1 / 0 / 1 per axis (build-060). One state shared by all the pads let an idle pad's
    // small stick movements reset it while another's stick was held, and each reset gave another move: the phantom
    // stick inputs. Kept for every pad all the time, so it is right whenever a menu opens.
    struct Stick {
        int x = 0;
        int y = 0;
    };
    inline std::mutex sticks_lock;
    inline std::map<SDL_JoystickID, Stick> sticks;

    // The axis's new state from its value: pushed past 17000 (just over RecompFrontend's half), back under 4000 (under
    // its 0.15); between, it stays as it was.
    inline int stick_state(int value, int was) {
        if (value < -17000) {
            return -1;
        }
        if (value > 17000) {
            return 1;
        }
        return std::abs(value) < 4000 ? 0 : was;
    }

    // Set at a window close that is asking first, so the SDL_QUIT SDL sends after it is held back too.
    inline std::atomic<bool> closing{false};

    // Reassign (build-062): a controller that hasn't joined yet joins with whatever it presses, and that press would
    // also work Assign Controllers' buttons once one player has joined (a second player joining with A confirmed the
    // first alone, with B cancelled it). Its presses are made its left-stick click, which joins it and no menu reads,
    // and its stick is kept from the menu until it has joined.
    inline bool has_joined(SDL_JoystickID which) {
        namespace rp = recompinput::players;
        SDL_GameController* controller = SDL_GameControllerFromInstanceID(which);
        for (int i = 0; i < 4; i++) {
            if (rp::get_player_is_assigned(i, true) && rp::get_player(i, true).controller == controller) {
                return true;
            }
        }
        return false;
    }
    inline std::vector<std::pair<SDL_JoystickID, Uint8>> joining_presses;  // (under sticks_lock)

    // When the mouse (or a finger) last moved or pressed: pointing highlights a row only just after that, so a cursor
    // left where a row comes up doesn't move a controller's highlight as the menu opens.
    inline std::atomic<Uint32> last_pointer{0};
    inline bool pointer_recent() {
        return SDL_GetTicks() - last_pointer.load() < 500;
    }

    inline int SDLCALL filter(void*, SDL_Event* event) {
        bool open = shown.load();
        // RecompFrontend's own menus are up (Settings, the launcher screen) and nothing is being bound or assigned:
        // its sticks and B are made clean there (below).
        bool their_menu = !open && others_capturing.load() && !assign_waiting.load() &&
                          !recompinput::binding::is_binding() && !recompinput::playerassignment::is_active();
        switch (event->type) {
        case SDL_MOUSEMOTION:
        case SDL_MOUSEBUTTONDOWN:
        case SDL_FINGERDOWN:
        case SDL_FINGERMOTION:
            last_pointer = SDL_GetTicks();
            return 1;
        case SDL_WINDOWEVENT:
            // The window's close button, Alt+F4, the taskbar's Close window: the collection menu's Quit Game question
            // (build-060), as the menu's own Quit Game asks. Before the game has started, closing just quits.
            if (event->window.event == SDL_WINDOWEVENT_CLOSE && ultramodern::is_game_started()) {
                closing = true;
                push(AskQuit);
                return 0;
            }
            return 1;
        case SDL_QUIT:
            // SDL quits once the last window closes; that one waits for the answer. A quit from elsewhere (the system
            // shutting down, SIGTERM) still quits.
            return closing.exchange(false) ? 0 : 1;
        case SDL_CONTROLLERBUTTONDOWN: {
            Uint8 b = event->cbutton.button;
            Uint8 own_b = b_button(event->cbutton.which);
            if (!open && recompinput::playerassignment::is_active() && !has_joined(event->cbutton.which)) {
                std::lock_guard lock(sticks_lock);
                joining_presses.push_back({event->cbutton.which, b});
                event->cbutton.button = SDL_CONTROLLER_BUTTON_LEFTSTICK;
                return 1;
            }
            if (!open && assign_waiting.load() && (b == own_b || is_menu_button(b, event->cbutton.which))) {
                held_assign_close = button_code(b);
                return 0;
            }
            if (!open) {
                if (is_menu_button(b, event->cbutton.which) && !others_capturing.load() && ultramodern::is_game_started()) {
                    held_close = 0;
                    held_pick = 0;
                    push(Toggle);
                    return 0;
                }
                if (their_menu) {
                    // RecompFrontend's menus read Back from the west button (an Xbox pad's X), for every pad: each
                    // pad's own B is made that, and a west button that isn't a pad's B (an NSO N64 controller's C)
                    // does nothing there.
                    if (b == own_b) {
                        event->cbutton.button = SDL_CONTROLLER_BUTTON_X;
                    } else if (b == SDL_CONTROLLER_BUTTON_X ||
                               (b == SDL_CONTROLLER_BUTTON_BACK && collection_controllers::is_nso_n64(event->cbutton.which))) {
                        return 0;  // (an NSO N64 controller's C-right: not RecompFrontend's menu toggle)
                    }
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
            } else if (b == own_b || is_menu_button(b, event->cbutton.which)) {
                held_close = button_code(b);
            }
            return 0;
        }
        case SDL_CONTROLLERBUTTONUP: {
            Uint8 b = event->cbutton.button;
            {
                std::lock_guard lock(sticks_lock);
                auto press = std::find(joining_presses.begin(), joining_presses.end(),
                                       std::pair<SDL_JoystickID, Uint8>{event->cbutton.which, b});
                if (press != joining_presses.end()) {
                    joining_presses.erase(press);
                    event->cbutton.button = SDL_CONTROLLER_BUTTON_LEFTSTICK;
                    return 1;  // the joining press's release, as its press went
                }
            }
            if (!open && held_assign_close.load() == button_code(b)) {
                held_assign_close = 0;
                push(CloseAssign);
                return 0;
            }
            if (!open) {
                if (their_menu) {
                    Uint8 own_b = b_button(event->cbutton.which);
                    if (b == own_b) {
                        event->cbutton.button = SDL_CONTROLLER_BUTTON_X;
                    } else if (b == SDL_CONTROLLER_BUTTON_X ||
                               (b == SDL_CONTROLLER_BUTTON_BACK && collection_controllers::is_nso_n64(event->cbutton.which))) {
                        return 0;
                    }
                }
                return 1;
            }
            int code = button_code(b);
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
            Uint8 axis = event->caxis.axis;
            if (!open && recompinput::playerassignment::is_active() && !has_joined(event->caxis.which)) {
                return 0;  // not joined yet: its stick moves nothing in Assign Controllers
            }
            if (axis != SDL_CONTROLLER_AXIS_LEFTX && axis != SDL_CONTROLLER_AXIS_LEFTY) {
                return open ? 0 : 1;
            }
            int was;
            int now;
            {
                std::lock_guard lock(sticks_lock);
                int& state = axis == SDL_CONTROLLER_AXIS_LEFTY ? sticks[event->caxis.which].y
                                                                : sticks[event->caxis.which].x;
                was = state;
                now = stick_state(event->caxis.value, was);
                if (!open && now != 0 && was != 0 && now != was) {
                    now = 0;  // straight across: let go first (below), the next event goes out the other way
                }
                state = now;
            }
            if (open) {
                if (now != was && now != 0) {
                    if (axis == SDL_CONTROLLER_AXIS_LEFTY) {
                        push(now < 0 ? Up : Down);
                    } else {
                        push(now < 0 ? Left : Right);
                    }
                }
                return 0;
            }
            if (their_menu) {
                // Only a pad's own stick going out or coming back reaches RecompFrontend's menus (its one stick state
                // for all pads had the same phantom moves), and back is a clean middle.
                if (now == was) {
                    return 0;
                }
                if (now == 0) {
                    // Let go, on the side it was pushed (build-061): RecompFrontend stops its held key's repeat only
                    // when the value it lets go at names the same direction, and 0 counts as down/right, so a stick let
                    // go from up or left kept repeating (build-060 sent 0: the phantom moves in Settings).
                    event->caxis.value = was < 0 ? -1 : 1;
                }
            }
            return 1;
        }
        case SDL_KEYDOWN: {
            SDL_Scancode s = event->key.keysym.scancode;
            if (!open && assign_waiting.load() && !event->key.repeat &&
                (s == SDL_SCANCODE_ESCAPE || s == SDL_SCANCODE_F15 || s == SDL_SCANCODE_BACKSPACE)) {
                held_assign_close = key_code(s);
                return 0;
            }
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
            if (!open && held_assign_close.load() == key_code(event->key.keysym.scancode)) {
                held_assign_close = 0;
                push(CloseAssign);
                return 0;
            }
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

    // The question asked before Online Play, Restart and Quit Game (build-058), each a Yes/No, No highlighted first.
    // RULE (build-065): a question over 50 characters is shown as two rows of equal length (two_rows, below), so
    // any new or changed wording, or a translation, is split there by itself; keep each question one plain sentence
    // or two, no line breaks of its own.
    inline const char* confirm_text(int item) {
        if (item == Online) {
            return "Would you like to enable Online Play? Any unsaved progress will be lost.";
        }
        return item == Restart
                   ? "Would you like to Restart the game? You will return to the Mushroom Village and all unsaved "
                     "progress will be lost."
                   : "Would you like to Quit the game? Any unsaved progress will be lost.";
    }

    // Over 50 characters: the text with its space nearest the middle (by characters, UTF-8 continuation bytes not
    // counted) made a line break, for two rows of equal length (shown with white-space: pre-line).
    inline std::string two_rows(const std::string& text) {
        auto chars = [](const std::string& s, size_t from, size_t to) {
            size_t n = 0;
            for (size_t i = from; i < to; i++) {
                if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) {
                    n++;
                }
            }
            return n;
        };
        size_t total = chars(text, 0, text.size());
        if (total <= 50) {
            return text;
        }
        size_t best = std::string::npos;
        size_t best_gap = total;
        for (size_t i = 0; i < text.size(); i++) {
            if (text[i] != ' ') {
                continue;
            }
            size_t left = chars(text, 0, i);
            size_t right = total - left - 1;
            size_t gap = left > right ? left - right : right - left;
            if (gap < best_gap) {
                best_gap = gap;
                best = i;
            }
        }
        if (best == std::string::npos) {
            return text;
        }
        std::string rows = text;
        rows[best] = '\n';
        return rows;
    }

    // The collection's folder (the launcher's, one up from this game's): BUILD.txt's first line and artwork\logo.png.
    inline std::filesystem::path collection_dir() {
        return collection_platform::own_exe().parent_path().parent_path();
    }

    inline std::string build_name() {
        std::ifstream in(collection_dir() / "BUILD.txt");
        std::string first;
        if (!in || !std::getline(in, first)) {
            return "";
        }
        if (first.size() >= 3 && (unsigned char)first[0] == 0xEF) {
            first = first.substr(3);
        }
        while (!first.empty() && (first.back() == '\r' || first.back() == ' ')) {
            first.pop_back();
        }
        return first;
    }

    constexpr const char* logo_src = "?/collection/logo";

    // The logo's picture handed to the interface (once); false where there is none (a recomp's own build folder).
    inline bool load_logo() {
        std::ifstream in(collection_dir() / "artwork" / "logo.png", std::ios::binary);
        if (!in) {
            return false;
        }
        std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (bytes.empty()) {
            return false;
        }
        recompui::queue_image_from_bytes_file(logo_src, bytes);
        return true;
    }

    // "Assign Players" → "Assign Controllers" in RecompFrontend's window (build-059), found by its text in the window's
    // document, as nothing else reaches that label; tried while the window is up, as the label gets its text only when
    // first drawn.
    inline bool rename_in(Rml::Element* element) {
        if (element->GetInnerRML() == "Assign Players") {
            element->SetInnerRML("Assign Controllers");
            return true;
        }
        for (int i = 0; i < element->GetNumChildren(); i++) {
            if (rename_in(element->GetChild(i))) {
                return true;
            }
        }
        return false;
    }

    inline void rename_assign_title() {
        static bool done = false;
        if (done || recompui::assign_players_modal_context == recompui::ContextId::null()) {
            return;
        }
        recompui::assign_players_modal_context.open();
        if (Rml::ElementDocument* doc = recompui::assign_players_modal_context.get_document()) {
            done = rename_in(doc);
        }
        recompui::assign_players_modal_context.close();
    }

    // The controllers' line (build-059: a window of its own at the bottom, shown with the menu, its questions and
    // Assign Controllers, not with Settings): "Player 1: Connected | Player 2: Disconnected | ...", white or grey, and
    // under each (build-060) its controller's name as the controller gives it ("Xbox Series X Controller", "PS5
    // Controller"), the last one's for a slot whose controller has gone, "No Controller" for one never filled.
    struct Status {
        recompui::ContextId context = recompui::ContextId::null();
        recompui::Label* labels[4] = {};
        recompui::Label* names[4] = {};
        int slots = -1;
        std::string shown_names[4];
        bool visible = false;

        void make() {
            using namespace recompui;
            context = create_context();
            context.open();
            Element* root = context.get_root_element();
            root->set_pointer_events(PointerEvents::None);  // build-062: the mouse passes through to the menu below
            Element* box = context.create_element<Element>(root);
            box->set_position(Position::Absolute);
            box->set_bottom(28.0f);
            box->set_left(50.0f, Unit::Percent);
            box->set_translate_2D(-50.0f, 0.0f, Unit::Percent);
            box->set_display(Display::Flex);
            box->set_flex_direction(FlexDirection::Row);
            box->set_align_items(AlignItems::Center);
            box->set_gap(10.0f);
            box->set_padding_left(24.0f);
            box->set_padding_right(24.0f);
            box->set_padding_top(10.0f);
            box->set_padding_bottom(10.0f);
            box->set_border_radius(14.0f);
            box->set_border_width(2.0f);
            box->set_border_color(theme::color::Primary);
            box->set_background_color(theme::color::Background1, 240);
            for (int p = 0; p < 4; p++) {
                if (p > 0) {
                    Label* bar = context.create_element<Label>(box, "|", LabelStyle::Small);
                    bar->set_color(theme::color::TextDim);
                }
                Element* player = context.create_element<Element>(box);
                player->set_display(Display::Flex);
                player->set_flex_direction(FlexDirection::Column);
                player->set_align_items(AlignItems::Center);
                player->set_min_width(200.0f);
                labels[p] = context.create_element<Label>(player, "", LabelStyle::Small);
                names[p] = context.create_element<Label>(player, "", LabelStyle::Annotation);
            }
            paint();
            context.close();
            context.set_captures_input(false);
            context.set_captures_mouse(false);
        }

        bool stale() const {
            if (collection_controllers::connected_slots.load() != slots) {
                return true;
            }
            for (int p = 0; p < 4; p++) {
                if (collection_controllers::slot_name(p) != shown_names[p]) {
                    return true;
                }
            }
            return false;
        }

        void paint() {
            using namespace recompui;
            if (!stale()) {
                return;
            }
            int now = collection_controllers::connected_slots.load();
            slots = now;
            for (int p = 0; p < 4; p++) {
                bool on = (now >> p) & 1;
                shown_names[p] = collection_controllers::slot_name(p);
                labels[p]->set_text("Player " + std::to_string(p + 1) + (on ? ": Connected" : ": Disconnected"));
                labels[p]->set_color(on ? theme::color::Text : theme::color::TextInactive);
                names[p]->set_text(shown_names[p].empty() ? std::string("No Controller") : shown_names[p]);
                names[p]->set_color(on ? theme::color::TextDim : theme::color::TextInactive);
            }
        }

        // Back over the menu: a click or tap brings the document clicked (the menu's, with its dimming layer) to the
        // front (build-062).
        void raise() {
            if (!visible) {
                return;
            }
            context.open();
            if (Rml::ElementDocument* doc = context.get_document()) {
                doc->PullToFront();
            }
            context.close();
        }

        // Shown or hidden as asked, repainted when a controller comes or goes.
        void update(bool want) {
            if (want != visible) {
                visible = want;
                if (want) {
                    recompui::show_context(context, "");
                } else {
                    recompui::hide_context(context);
                }
            }
            if (visible && stale()) {
                context.open();
                paint();
                context.close();
            }
        }
    };

    // A row the mouse or a touch works (build-062): pointing at it highlights it, a click or tap picks it (as A would
    // on it). Touches come as the mouse's (SDL's default). RecompFrontend's interface thread calls process_event; it
    // only leaves a command for the menu's thread.
    class PointRow : public recompui::Clickable {
        int hover;
        int click;

    protected:
        void process_event(const recompui::Event& e) override {
            recompui::Clickable::process_event(e);
            if (e.type == recompui::EventType::Hover && std::get<recompui::EventHover>(e.variant).active) {
                push(hover);
            } else if (e.type == recompui::EventType::Click) {
                push(click);
            }
        }

    public:
        PointRow(recompui::ResourceId rid, recompui::Element* parent, int hover, int click)
            : recompui::Clickable(rid, parent), hover(hover), click(click) {}
    };

    constexpr auto fade_time = std::chrono::milliseconds(250);
    constexpr int fade_steps = 10;

    struct Menu {
        recompui::ContextId context = recompui::ContextId::null();
        recompui::Element* logo = nullptr;      // the collection's logo above the window, faded in and out
        recompui::Element* box = nullptr;
        recompui::Element* list = nullptr;      // the five items
        recompui::Element* rows[item_count] = {};
        recompui::Label* labels[item_count] = {};
        recompui::Element* confirm = nullptr;   // the question and its Yes / No
        recompui::Label* question = nullptr;
        recompui::Element* answer_rows[2] = {};
        recompui::Label* answer_labels[2] = {};
        int selected = Continue;
        int confirming = -1;  // the item being confirmed (Restart, Quit), -1 none
        int answer = 1;       // 0 Yes, 1 No
        bool from_close = false;  // the question came from closing the window: No goes straight back to the game
        bool restart_available = true;
        bool online_available = false;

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
            bool have_logo = load_logo();
            std::string build = build_name();
            context = create_context();
            context.open();
            Element* root = context.get_root_element();
            // A dim layer over the whole window; on it, the logo and the menu's window in a centred column.
            Element* shade = context.create_element<Element>(root);
            shade->set_position(Position::Absolute);
            shade->set_top(0.0f);
            shade->set_left(0.0f);
            shade->set_width(100.0f, Unit::Percent);
            shade->set_height(100.0f, Unit::Percent);
            shade->set_background_color(theme::color::ModalOverlay);
            Element* column = context.create_element<Element>(root);
            column->set_position(Position::Absolute);
            column->set_top(0.0f);
            column->set_left(0.0f);
            column->set_width(100.0f, Unit::Percent);
            column->set_height(100.0f, Unit::Percent);
            column->set_display(Display::Flex);
            column->set_flex_direction(FlexDirection::Column);
            column->set_align_items(AlignItems::Center);
            column->set_justify_content(JustifyContent::Center);
            column->set_gap(16.0f);
            column->set_padding_bottom(70.0f);  // room for the controllers' window below
            if (have_logo) {
                logo = context.create_element<Image>(column, logo_src);
                logo->set_width(400.0f);
                logo->set_height(160.0f);
                logo->set_opacity(0.0f);
            }

            box = context.create_element<Element>(column);
            box->set_min_width(420.0f);
            box->set_max_width(1400.0f);  // a question's two rows never wrap (build-065); the list sets its own width
            box->set_display(Display::Flex);
            box->set_flex_direction(FlexDirection::Column);
            box->set_align_items(AlignItems::Center);
            box->set_padding(20.0f);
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
                Element* row = context.create_element<PointRow>(list, HoverItem + i, ClickItem + i);
                style_row(row);
                rows[i] = row;
                labels[i] = context.create_element<Label>(row, item_names[i], LabelStyle::Large);
            }

            confirm = context.create_element<Element>(box);
            confirm->set_display(Display::None);
            confirm->set_flex_direction(FlexDirection::Column);
            confirm->set_align_items(AlignItems::Center);
            confirm->set_gap(18.0f);
            confirm->set_padding_top(8.0f);
            question = context.create_element<Label>(confirm, "", LabelStyle::Normal);
            question->set_text_align(TextAlign::Center);
            question->set_white_space(WhiteSpace::Pre);  // two_rows' line break, and no other
            Element* answers = context.create_element<Element>(confirm);
            answers->set_display(Display::Flex);
            answers->set_flex_direction(FlexDirection::Row);
            answers->set_gap(24.0f);
            const char* answer_names[2] = {"Yes", "No"};
            for (int i = 0; i < 2; i++) {
                Element* row = context.create_element<PointRow>(answers, HoverAnswer + i, ClickAnswer + i);
                style_row(row);
                row->set_min_width(140.0f);
                // build-065: its text centred in the highlight (in the row of answers it sat low, past its bottom).
                row->set_display(Display::Flex);
                row->set_flex_direction(FlexDirection::Column);
                row->set_align_items(AlignItems::Center);
                row->set_justify_content(JustifyContent::Center);
                answer_rows[i] = row;
                answer_labels[i] = context.create_element<Label>(row, answer_names[i], LabelStyle::Large);
            }

            // The build, small and white in the lower left (for testers).
            if (!build.empty()) {
                Label* version = context.create_element<Label>(root, build, LabelStyle::Small);
                version->set_position(Position::Absolute);
                version->set_left(16.0f);
                version->set_bottom(12.0f);
                version->set_color(theme::color::Text);
            }
            paint();
            context.close();
            context.set_captures_input(true);
            context.set_captures_mouse(true);  // build-062: the mouse and touch screens too
        }

        // Everything as it stands now. Context open.
        void paint() {
            using namespace recompui;
            bool asking = confirming >= 0;
            list->set_display(asking ? Display::None : Display::Flex);
            confirm->set_display(asking ? Display::Flex : Display::None);
            if (asking) {
                question->set_text(two_rows(confirm_text(confirming)));
                for (int i = 0; i < 2; i++) {
                    paint_row(answer_rows[i], answer_labels[i], i == answer, false);
                }
            } else {
                for (int i = 0; i < item_count; i++) {
                    paint_row(rows[i], labels[i], i == selected,
                              (i == Restart && !restart_available) || (i == Online && !online_available));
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

        // The logo's opacity from one value to another over fade_time.
        void fade_logo(float from, float to) {
            if (logo == nullptr) {
                return;
            }
            for (int i = 1; i <= fade_steps; i++) {
                context.open();
                logo->set_opacity(from + (to - from) * float(i) / fade_steps);
                context.close();
                std::this_thread::sleep_for(fade_time / fade_steps);
            }
        }

        // Up on an item, or straight on an item's question (`asking`; build-062: closing the window showed the list
        // for the logo's fade before the question).
        void show(int item, int asking = -1) {
            restart_available = restart() && (!can_restart() || can_restart()());
            online_available = online() && online()();
            held_pick = 0;
            held_close = 0;
            confirming = asking;
            answer = 1;
            from_close = false;
            selected = item;
            context.open();
            paint();
            box->set_opacity(1.0f);
            if (logo != nullptr) {
                logo->set_opacity(0.0f);
            }
            context.close();
            recompui::show_context(context, "");
            shown = true;
            fade_logo(0.0f, 1.0f);
        }

        // The window goes at once, the logo fades out, then the layer is taken away.
        void hide() {
            context.open();
            box->set_opacity(0.0f);
            context.close();
            fade_logo(1.0f, 0.0f);
            shown = false;
            recompui::hide_context(context);
        }
    };

    // Assign Controllers closed as its own Back does; RecompFrontend closes it at the next SDL event it reads, so one
    // is sent at once: an event type of the collection's own (build-060; SDL_USEREVENT, used before, is RecompFrontend's
    // "wait for the stick to come back" when its code is 0, the left stick's X, so the stick's next move left or right
    // in its menus could go unread).
    inline void close_assign() {
        static const Uint32 nudge_type = SDL_RegisterEvents(1);
        recompinput::playerassignment::stop_and_close_modal();
        SDL_Event nudge{};
        nudge.type = nudge_type != (Uint32)-1 ? nudge_type : SDL_USEREVENT + 1;
        SDL_PushEvent(&nudge);
    }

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

    inline void close_settings() {
        recompui::ContextId config = recompui::config::get_config_context_id();
        config.open();
        recompui::config::close();
        config.close();
    }

    inline void open_settings() {
        recompui::ContextId config = recompui::config::get_config_context_id();
        config.open();
        recompui::config::open();
        config.close();
    }

    inline void run() {
        using namespace std::chrono_literals;
        // The filter goes in as soon as the game starts (build-062): until then (the interface's first moments and
        // the menu being made) the window's close button and Alt+F4 reached RecompFrontend's own "Are you sure you
        // want to quit?". What it records meanwhile waits for the menu.
        while (!collection_controllers::interface_ready() && !ultramodern::is_game_started()) {
            std::this_thread::sleep_for(10ms);
        }
        SDL_SetEventFilter(filter, nullptr);
        while (!collection_controllers::interface_ready()) {
            std::this_thread::sleep_for(100ms);
        }
        std::this_thread::sleep_for(200ms);
        Menu menu;
        menu.make();
        Status status;
        status.make();
#ifdef _WIN32
        collection_crash::chain();  // over the recomp's own crash report, installed in its main
#endif
        close_settings_on_back();
        rename_assign_title();
        fprintf(stderr, "collection menu: ready (restart %d)\n", (int)(bool)restart());
        fflush(stderr);

        // While Settings or Assign Controllers (opened from the menu) is up: the item the menu comes back on.
        int away_from = -1;
        while (true) {
            std::this_thread::sleep_for(10ms);
            bool config_shown = recompui::is_context_shown(recompui::config::get_config_context_id());
            bool assign_shown = recompui::is_context_shown(recompui::assign_players_modal_context);
            assign_waiting = assign_shown && !recompinput::playerassignment::is_active();
            if (!shown.load()) {
                others_capturing = recompui::is_context_capturing_input();
            }
            status.update((shown.load() || assign_shown) && !config_shown);
            if (assign_shown) {
                rename_assign_title();  // its text is there only once the window has been drawn
            }

            std::deque<int> now;
            {
                std::lock_guard lock(commands_lock);
                now.swap(commands);
            }
            // The window closed (its close button, Alt+F4): Settings or Assign Controllers closed, then the menu up on
            // Quit Game's question.
            auto ask_on_close = [&]() {
                if (config_shown) {
                    close_settings();
                }
                if (assign_shown) {
                    close_assign();
                }
                away_from = -1;
                if (!shown.load()) {
                    menu.show(Quit, Quit);
                    menu.from_close = true;
                } else {
                    menu.ask(Quit);
                }
            };
            if (away_from >= 0) {
                for (int c : now) {
                    // B in Assign Controllers (before Reassign): back to the menu.
                    if (c == CloseAssign && assign_waiting.load()) {
                        close_assign();
                    }
                    if (c == AskQuit) {
                        ask_on_close();
                        break;
                    }
                }
                if (away_from < 0) {
                    continue;
                }
                if (!config_shown && !assign_shown && !recompinput::playerassignment::is_active()) {
                    int item = away_from;
                    away_from = -1;
                    menu.show(item);
                }
                continue;
            }
            for (int c : now) {
                if (c == AskQuit) {
                    if (!(menu.confirming == Quit && shown.load())) {
                        ask_on_close();
                    }
                    continue;
                }
                if (c == CloseAssign) {
                    // Assign Controllers opened some other way (the Controls tab): B closes it.
                    if (assign_waiting.load()) {
                        close_assign();
                    }
                    continue;
                }
                if (!shown.load()) {
                    if (c == Toggle) {
                        menu.show(Continue);
                    }
                    continue;
                }
                if (c >= HoverItem) {
                    // The mouse or a touch: the row pointed at is highlighted; a click or tap picks it.
                    int kind = c / 100 * 100;
                    int index = c % 100;
                    bool on_answer = kind == HoverAnswer || kind == ClickAnswer;
                    if (on_answer != (menu.confirming >= 0)) {
                        continue;  // from the list or question no longer shown
                    }
                    if ((kind == HoverItem || kind == HoverAnswer) && !pointer_recent()) {
                        continue;  // the cursor only was there as the rows came up
                    }
                    if (on_answer && menu.answer != index) {
                        menu.answer = index;
                        menu.repaint();
                    } else if (!on_answer && menu.selected != index) {
                        menu.select(index);
                    }
                    if (kind == HoverItem || kind == HoverAnswer) {
                        continue;
                    }
                    status.raise();
                    c = Pick;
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
                        if (menu.from_close) {
                            menu.hide();
                        } else {
                            menu.unask();
                        }
                        break;
                    case Pick:
                        if (menu.answer == 1 && menu.from_close) {
                            menu.hide();  // closing the window answered No: straight back to the game
                        } else if (menu.answer == 1) {
                            menu.unask();
                        } else if (menu.confirming == Restart) {
                            menu.hide();
                            if (!restart()()) {
                                menu.show(Restart);
                            }
                        } else if (menu.confirming == Online) {
                            menu.hide();
                            if (!start_online()) {
                                menu.show(Online);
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
                    case Online:
                        if (menu.online_available) {
                            menu.ask(Online);
                        }
                        break;
                    case Restart:
                        if (menu.restart_available) {
                            menu.ask(Restart);
                        }
                        break;
                    case Assign:
                        menu.hide();
                        away_from = Assign;
                        rename_assign_title();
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
                if (away_from >= 0 || !shown.load()) {
                    break;  // anything pressed meanwhile is dropped
                }
            }
        }
    }

    inline void start() {
        static std::once_flag once;
        std::call_once(once, []() { std::thread(run).detach(); });
    }

    inline const bool started = (start(), true);
}
