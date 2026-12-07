// Mario Party N64 Collection: the launcher ("Mario Party Collection.exe", the one program at the top of a build folder;
// Mario Party 1 is in its MP1\ folder, Mario Party 2 and 3 in MP2\ and MP3\).
// Start the collection here: it starts Mario Party 1 and stays in the background, so that when one game hands over to
// another (Mario Party 1's Party Mode menu to Mario Party 2 or 3, and back) the player sees black, not the desktop,
// between the two, windowed or fullscreen.
//
// - Its window (class "MarioPartyCollectionBackdrop") is a black, borderless, topmost popup that never takes the focus
//   or shows in the taskbar, hidden until a handover.
// - A game about to hand over (src/collection_window.hpp, before it starts the other exe) sends it WM_COPYDATA
//   ('MPCS', its process id). The launcher finds that process's window and shows the backdrop over its place (the
//   whole monitor when the game is fullscreen), before the game's window closes: the game has already faded to black.
// - It then waits for a window of another Mario Party recomp (MarioParty*Recompiled.exe) to show. A windowed game's
//   window is moved and sized to where the last one was (the games always open centred at their default size);
//   a fullscreen one goes fullscreen by itself (the outgoing game saved the mode in Mario Party 1's graphics.json,
//   which the next one reads). The backdrop stays over the new window while it starts drawing (1.5 s), then hides,
//   and the new window is brought to the front with the focus. 30 s without a new window: the backdrop hides.
// - Mario Party 1 starts with --boot (straight into the game) when RecompFrontend has stored its ROM
//   and Mario Party 2's and 3's (each game's folder: %LOCALAPPDATA%, or MP1\ MP2\ MP3\ in portable mode), else
//   without, for its first screen, where the missing ones are loaded.
// - It quits once no Mario Party recomp has been running for 5 s (the player closed the game), and a second copy just
//   quits. Windows only.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <powrprof.h>
#pragma comment(lib, "powrprof.lib")

#include "../collection_platform.hpp"
#include "../collection_window.hpp"

#include <cwchar>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace {
    constexpr ULONG_PTR handover_message = 0x4D504353; // 'MPCS'
    constexpr UINT_PTR tick_timer = 1;
    constexpr UINT tick_ms = 15;
    constexpr DWORD new_window_timeout_ms = 30000;
    constexpr DWORD cover_ms = 1500;
    constexpr DWORD place_ms = 400;
    constexpr DWORD no_game_quit_ms = 5000;
    const wchar_t* backdrop_class = L"MarioPartyCollectionBackdrop";

    enum class State { Idle, WaitingForNewWindow, Covering };

    HWND backdrop = nullptr;
    State state = State::Idle;
    DWORD state_since = 0;
    DWORD old_pid = 0;
    RECT old_rect{};
    bool old_fullscreen = false;
    HWND new_window = nullptr;
    DWORD last_game_seen = 0;
    DWORD last_game_check = 0;

    bool is_game_exe(const wchar_t* name) {
        std::wstring exe(name);
        for (auto& c : exe) {
            c = (wchar_t)towlower(c);
        }
        return exe.rfind(L"marioparty", 0) == 0 && exe.size() > 18 && exe.compare(exe.size() - 14, 14, L"recompiled.exe") == 0;
    }

    std::set<DWORD> game_pids() {
        std::set<DWORD> pids;
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE) {
            return pids;
        }
        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry)) {
            if (is_game_exe(entry.szExeFile)) {
                pids.insert(entry.th32ProcessID);
            }
        }
        CloseHandle(snapshot);
        return pids;
    }

    struct WindowSearch {
        std::set<DWORD> pids;
        DWORD exclude;
        HWND found;
        DWORD found_pid;
    };

    // A visible, unowned top-level window of one of the given processes (not `exclude`).
    HWND find_game_window(const std::set<DWORD>& pids, DWORD exclude, DWORD* pid_out = nullptr) {
        WindowSearch search{ pids, exclude, nullptr, 0 };
        EnumWindows(
            [](HWND window, LPARAM data) -> BOOL {
                WindowSearch* search = reinterpret_cast<WindowSearch*>(data);
                DWORD pid = 0;
                GetWindowThreadProcessId(window, &pid);
                if (pid != search->exclude && search->pids.count(pid) && IsWindowVisible(window) &&
                    GetWindow(window, GW_OWNER) == nullptr) {
                    search->found = window;
                    search->found_pid = pid;
                    return FALSE;
                }
                return TRUE;
            },
            reinterpret_cast<LPARAM>(&search));
        if (pid_out != nullptr) {
            *pid_out = search.found_pid;
        }
        return search.found;
    }

    bool window_is_fullscreen(HWND window) {
        return (GetWindowLongW(window, GWL_STYLE) & WS_CAPTION) != WS_CAPTION;
    }

    RECT monitor_rect(const RECT& rect) {
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        GetMonitorInfoW(MonitorFromRect(&rect, MONITOR_DEFAULTTOPRIMARY), &info);
        return info.rcMonitor;
    }

    void show_backdrop(const RECT& rect) {
        SetWindowPos(backdrop, HWND_TOPMOST, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        RedrawWindow(backdrop, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE);
    }

    void hide_backdrop() {
        SetWindowPos(backdrop, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_HIDEWINDOW);
    }

    // A game is about to hand over: black over its window's place.
    void begin_handover(DWORD pid) {
        std::set<DWORD> pids{ pid };
        HWND window = find_game_window(pids, 0);
        if (window != nullptr) {
            GetWindowRect(window, &old_rect);
            old_fullscreen = window_is_fullscreen(window);
        } else if (old_rect.right == old_rect.left) {
            // No window found and none seen before: the primary monitor.
            old_rect = monitor_rect(RECT{ 0, 0, 1, 1 });
            old_fullscreen = true;
        }
        old_pid = pid;
        new_window = nullptr;
        show_backdrop(old_fullscreen ? monitor_rect(old_rect) : old_rect);
        state = State::WaitingForNewWindow;
        state_since = GetTickCount();
    }

    void place_new_window() {
        if (!old_fullscreen && !window_is_fullscreen(new_window)) {
            SetWindowPos(new_window, nullptr, old_rect.left, old_rect.top, old_rect.right - old_rect.left,
                         old_rect.bottom - old_rect.top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    void tick() {
        DWORD now = GetTickCount();

        if (state == State::WaitingForNewWindow) {
            DWORD pid = 0;
            HWND window = find_game_window(game_pids(), old_pid, &pid);
            if (window != nullptr) {
                new_window = window;
                place_new_window();
                state = State::Covering;
                state_since = now;
            } else if (now - state_since > new_window_timeout_ms) {
                hide_backdrop();
                state = State::Idle;
            }
        } else if (state == State::Covering) {
            if (!IsWindow(new_window)) {
                state = State::WaitingForNewWindow;
                state_since = now;
            } else if (now - state_since < place_ms) {
                place_new_window();
            } else if (now - state_since >= cover_ms) {
                hide_backdrop();
                SetForegroundWindow(new_window);
                BringWindowToTop(new_window);
                state = State::Idle;
            }
        }

        // Quit once no game has been running for a while (checked twice a second).
        if (now - last_game_check >= 500) {
            last_game_check = now;
            if (!game_pids().empty() || state != State::Idle) {
                last_game_seen = now;
            } else if (now - last_game_seen > no_game_quit_ms) {
                PostQuitMessage(0);
            }
        }
    }

    LRESULT CALLBACK backdrop_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
        switch (message) {
            case WM_COPYDATA: {
                const COPYDATASTRUCT* data = reinterpret_cast<const COPYDATASTRUCT*>(lparam);
                if (data != nullptr && data->dwData == handover_message && data->cbData >= sizeof(DWORD)) {
                    begin_handover(*reinterpret_cast<const DWORD*>(data->lpData));
                    return TRUE;
                }
                return FALSE;
            }
            case WM_TIMER:
                tick();
                return 0;
            case WM_MOUSEACTIVATE:
                return MA_NOACTIVATE;
            case WM_ERASEBKGND: {
                RECT rect;
                GetClientRect(window, &rect);
                FillRect(reinterpret_cast<HDC>(wparam), &rect, reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
                return 1;
            }
            case WM_DESTROY:
                PostQuitMessage(0);
                return 0;
        }
        return DefWindowProcW(window, message, wparam, lparam);
    }

    std::filesystem::path own_folder() {
        wchar_t buffer[MAX_PATH * 4];
        DWORD length = GetModuleFileNameW(nullptr, buffer, (DWORD)(sizeof(buffer) / sizeof(buffer[0])));
        return std::filesystem::path(std::wstring(buffer, length)).parent_path();
    }

    // A game launcher's program: by name, or anything from the Xbox app's package (its helper XboxPcAppFT.exe starts
    // the games added to it).
    bool is_game_launcher(const std::wstring& name, const std::wstring& path) {
        static const wchar_t* launchers[] = {
            L"steam.exe", L"xboxpcapp.exe", L"xboxpcappft.exe", L"xboxapp.exe", L"gamelaunchhelper.exe",
            L"epicgameslauncher.exe", L"galaxyclient.exe", L"eadesktop.exe", L"upc.exe", L"ubisoftconnect.exe",
            L"battle.net.exe", L"amazon games.exe", L"itch.exe", L"heroic.exe", L"playnite.desktopapp.exe",
            L"playnite.fullscreenapp.exe", L"launchbox.exe", L"bigbox.exe", L"armourycratese.exe", L"armourycrate.exe",
            L"legionspace.exe", L"pegasus-fe.exe", L"es-de.exe", L"emulationstation.exe", L"retrobat.exe",
        };
        for (const wchar_t* launcher : launchers) {
            if (_wcsicmp(name.c_str(), launcher) == 0) {
                return true;
            }
        }
        std::wstring lower = path;
        for (wchar_t& c : lower) {
            c = towlower(c);
        }
        return lower.find(L"\\windowsapps\\microsoft.gamingapp_") != std::wstring::npos;
    }

    std::wstring process_path(DWORD pid) {
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (process == nullptr) {
            return L"";
        }
        wchar_t buffer[MAX_PATH * 2];
        DWORD size = (DWORD)(sizeof(buffer) / sizeof(buffer[0]));
        std::wstring path = QueryFullProcessImageNameW(process, 0, buffer, &size) ? std::wstring(buffer, size) : L"";
        CloseHandle(process);
        return path;
    }

    // Started for a couch or handheld: under SteamOS, Wine or Proton, or by a game launcher (Steam's environment, a
    // launcher among this process's parents up to the desktop, or a launcher's window in front as it started), where
    // the game should simply open fullscreen with no menu to use. What was found is added to `log` (launcher.log in
    // the collection's folder, Data\ when portable), for a launcher that still isn't recognised.
    bool started_from_game_launcher(std::wstring& log) {
        bool found = false;
        if (collection_platform::runs_under_wine()) {
            log += L"Wine/Proton/SteamOS: yes\n";
            found = true;
        }
        for (const wchar_t* name : { L"SteamGameId", L"SteamAppId", L"SteamClientLaunch", L"SteamOverlayGameId" }) {
            if (_wgetenv(name) != nullptr) {
                log += std::wstring(L"environment: ") + name + L"\n";
                found = true;
            }
        }
        // Each process's parent and name.
        std::vector<PROCESSENTRY32W> processes;
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W entry{};
            entry.dwSize = sizeof(entry);
            if (Process32FirstW(snapshot, &entry)) {
                do {
                    processes.push_back(entry);
                } while (Process32NextW(snapshot, &entry));
            }
            CloseHandle(snapshot);
        }
        DWORD pid = GetCurrentProcessId();
        for (int depth = 0; depth < 6; depth++) {
            const PROCESSENTRY32W* self = nullptr;
            for (const PROCESSENTRY32W& p : processes) {
                if (p.th32ProcessID == pid) {
                    self = &p;
                    break;
                }
            }
            if (self == nullptr || self->th32ParentProcessID == 0) {
                break;
            }
            pid = self->th32ParentProcessID;
            const PROCESSENTRY32W* parent = nullptr;
            for (const PROCESSENTRY32W& p : processes) {
                if (p.th32ProcessID == pid) {
                    parent = &p;
                    break;
                }
            }
            if (parent == nullptr) {
                log += L"parent: (gone)\n";
                break;
            }
            std::wstring path = process_path(pid);
            log += std::wstring(L"parent: ") + parent->szExeFile + L"  " + path + L"\n";
            if (is_game_launcher(parent->szExeFile, path)) {
                found = true;
                break;
            }
            if (_wcsicmp(parent->szExeFile, L"explorer.exe") == 0) {
                break; // the desktop (or a launcher that starts games through it: the window in front says which)
            }
        }
        // The window in front as this started: the launcher's own, when it started us through the desktop's shell.
        DWORD front = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &front);
        if (front != 0) {
            std::wstring path = process_path(front);
            std::wstring name = path.substr(path.find_last_of(L'\\') + 1);
            log += L"in front: " + name + L"  " + path + L"\n";
            if (is_game_launcher(name, path)) {
                found = true;
            }
        }
        log += std::wstring(L"game launcher, SteamOS or Wine: ") + (found ? L"yes" : L"no") + L"\n";
        return found;
    }

    // A tablet (build-056): a tablet flag (the maker's platform role Slate, or a touch screen built in, what Windows'
    // "Pen and Touch" shows) and a screen rotation sensor (GetAutoRotationState without AR_NOSENSOR) both, so a desktop
    // with a touch monitor, or a laptop without a sensor, isn't one. tools\tablet_probe.c shows the same readings.
    bool is_tablet(std::wstring& log) {
        POWER_PLATFORM_ROLE role = PowerDeterminePlatformRoleEx(POWER_PLATFORM_ROLE_V2);
        bool touch = (GetSystemMetrics(SM_DIGITIZER) & NID_INTEGRATED_TOUCH) != 0;
        AR_STATE rotation = AR_ENABLED;
        bool sensor = GetAutoRotationState(&rotation) && !(rotation & AR_NOSENSOR);
        bool tablet = (role == PlatformRoleSlate || touch) && sensor;
        log += L"platform role: " + std::to_wstring((int)role) + L" (8 slate), touch screen built in: " +
               (touch ? L"yes" : L"no") + L", rotation sensor: " + (sensor ? L"yes" : L"no") + L"\ntablet: " +
               (tablet ? L"yes" : L"no") + L"\n";
        return tablet;
    }

    void write_log(const std::wstring& log) {
        std::filesystem::path folder = collection_platform::collection_folder();
        if (folder.empty()) {
            return;
        }
        std::error_code ec;
        std::filesystem::create_directories(folder, ec);
        int size = WideCharToMultiByte(CP_UTF8, 0, log.c_str(), (int)log.size(), nullptr, 0, nullptr, nullptr);
        std::string text(size, '\0');
        WideCharToMultiByte(CP_UTF8, 0, log.c_str(), (int)log.size(), text.data(), size, nullptr, nullptr);
        FILE* file = nullptr;
        if (_wfopen_s(&file, (folder / L"launcher.log").c_str(), L"wb") == 0 && file != nullptr) {
            fwrite(text.data(), 1, text.size(), file);
            fclose(file);
        }
    }

    // Fullscreen by default on a fresh configuration only (build-056): when Mario Party 1 has no graphics.json yet (its
    // first launch) and this is a tablet or was started by a game launcher, SteamOS or Wine, a graphics.json of that
    // one setting is written (every other option loads at its default, and the game fills the file in). Once the file
    // exists the player's own choice (the Graphics tab, F11, Alt+Enter) is kept, whatever starts the collection.
    void fresh_window_mode() {
        std::wstring log;
        bool launcher = started_from_game_launcher(log);
        bool tablet = is_tablet(log);
        std::filesystem::path folder = collection_platform::game_folder(1);
        std::error_code ec;
        bool fresh = !folder.empty() && !std::filesystem::exists(folder / L"graphics.json", ec);
        log += std::wstring(L"fresh configuration: ") + (fresh ? L"yes" : L"no") + L"\n";
        if (fresh && (launcher || tablet)) {
            std::filesystem::create_directories(folder, ec);
            FILE* file = nullptr;
            if (_wfopen_s(&file, (folder / L"graphics.json").c_str(), L"wb") == 0 && file != nullptr) {
                fputs("{\n    \"wm_option\": \"Fullscreen\"\n}", file);
                fclose(file);
                log += L"fullscreen: yes (written for the first launch)\n";
            }
        } else {
            log += L"fullscreen: as saved\n";
        }
        write_log(log);
    }

    bool start_mario_party_1() {
        // MP1\ beside the launcher (from build-027), or beside it (older builds).
        std::filesystem::path folder = own_folder() / L"MP1";
        std::error_code ec;
        if (!std::filesystem::exists(folder / L"MarioPartyRecompiled.exe", ec)) {
            folder = own_folder();
        }
        std::filesystem::path exe = folder / L"MarioPartyRecompiled.exe";
        if (!std::filesystem::exists(exe, ec)) {
            MessageBoxW(nullptr, L"Mario Party 1 (MP1\\MarioPartyRecompiled.exe) isn't beside the collection's launcher.",
                        L"Mario Party N64 Collection", MB_ICONERROR);
            return false;
        }
        // Its stored ROM where it keeps its data (portable or %LOCALAPPDATA%: collection_platform's game_folder).
        // Straight into the game only when all three games' ROMs are stored; else its first screen, where they are loaded.
        // In portable mode, what a game's folder lacks (a ROM, a save) is first copied back from %LOCALAPPDATA%.
        for (int game = 1; game <= 3; game++) {
            collection_platform::prepare_portable(game);
        }
        // A first launch on a tablet, or from a game launcher, SteamOS or Wine: fullscreen (Mario Party 1's window mode,
        // which 2 and 3 share); after that, as the player left it.
        fresh_window_mode();
        bool boot = std::filesystem::exists(collection_platform::game_folder(1) / L"marioparty.n64.us.1.0.z64", ec) &&
                    std::filesystem::exists(collection_platform::game_folder(2) / L"marioparty2.n64.us.1.0.z64", ec) &&
                    std::filesystem::exists(collection_platform::game_folder(3) / L"marioparty3.n64.us.1.0.z64", ec);
        std::wstring command = L"\"" + exe.wstring() + L"\"" + (boot ? L" --boot" : L"");
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &startup,
                            &process)) {
            return false;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return true;
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    // Physical pixels everywhere, so the rectangles taken from one game's window fit the next one's.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    HANDLE single = CreateMutexW(nullptr, TRUE, L"MarioPartyCollectionLauncher");
    if (single == nullptr || GetLastError() == ERROR_ALREADY_EXISTS) {
        return 0;
    }

    WNDCLASSW window_class{};
    window_class.lpfnWndProc = backdrop_proc;
    window_class.hInstance = instance;
    window_class.hCursor = nullptr;
    window_class.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    window_class.lpszClassName = backdrop_class;
    RegisterClassW(&window_class);
    backdrop = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, backdrop_class,
                               L"Mario Party N64 Collection", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance, nullptr);
    if (backdrop == nullptr) {
        return 1;
    }

    if (!start_mario_party_1()) {
        return 1;
    }
    last_game_seen = GetTickCount();
    SetTimer(backdrop, tick_timer, tick_ms, nullptr);

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}
