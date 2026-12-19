// Mario Party N64 Collection: what differs by system, for the natives the three games compile (collection_mp1.cpp,
// collection_game.cpp, collection_cache.hpp).
//
//   data_root(): the folder each recomp keeps its own under (RecompFrontend's app folder, <data_root>/<program name>):
//     %LOCALAPPDATA% on Windows, ~/.config on Linux, ~/Library/Application Support on macOS. The collection's own files
//     (handoff.txt, the graphics cache) are in <data_root>/MarioPartyCollection.
//   own_exe(): this program's path.
//   start_exe(exe, boot): another of the games started with --boot (or without, for its launcher screen), from its own folder (where its assets are); false if it
//     couldn't be. On Linux and macOS a child of its own session (it outlives this one, which quits).
//   native_path(text): a path written in collection.ini, with either kind of slash, for this system (a Windows build's
//     "MP2\MarioParty2Recompiled.exe" is "MP2/MarioParty2Recompiled" elsewhere: without the .exe if that isn't there).
//
//
// Portable mode (from build-036): an installed collection (the launcher, "Mario Party Collection.exe", with MP1\, MP2\,
// MP3\ beside it: collection_root()) can keep everything beside the programs instead, each game's data in its own
// folder (RecompFrontend's portable.txt there makes it its app folder) and the collection's own in Data\, so the whole
// install moves as one folder (a handheld, a USB drive, a synced folder). The choice is collection-settings.ini beside
// the launcher ("portable=1"); without one it is on where the Windows build runs under Wine or Proton (SteamOS, a Linux
// desktop) and on SteamOS, else off. game_folder(1-3) and collection_folder() follow it, and prepare_portable(game) at
// each start makes the game's portable.txt match it and copies into a portable folder whatever its %LOCALAPPDATA%
// copy has that it lacks (the stored ROM, settings, saves), so data left out of a copied install is found again.
// switch_portable(on) moves all three games' data the other way and records the choice.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <pwd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
#endif

namespace collection_platform {
    namespace fs = std::filesystem;

    inline fs::path data_root() {
#ifdef _WIN32
        const wchar_t* local = _wgetenv(L"LOCALAPPDATA");
        return local != nullptr ? fs::path(local) : fs::path();
#else
        const char* home = getenv("HOME");
        if (home == nullptr) {
            struct passwd* user = getpwuid(getuid());
            home = user != nullptr ? user->pw_dir : nullptr;
        }
        if (home == nullptr) {
            return {};
        }
#if defined(__APPLE__)
        return fs::path(home) / "Library" / "Application Support";
#else
        return fs::path(home) / ".config";
#endif
#endif
    }


    inline fs::path own_exe() {
#ifdef _WIN32
        wchar_t buffer[MAX_PATH * 4];
        DWORD length = GetModuleFileNameW(nullptr, buffer, (DWORD)(sizeof(buffer) / sizeof(buffer[0])));
        return length > 0 ? fs::path(std::wstring(buffer, length)) : fs::path();
#elif defined(__APPLE__)
        char buffer[4096];
        uint32_t size = sizeof(buffer);
        if (_NSGetExecutablePath(buffer, &size) != 0) {
            return {};
        }
        std::error_code ec;
        fs::path path = fs::canonical(buffer, ec);
        return ec ? fs::path(buffer) : path;
#else
        std::error_code ec;
        fs::path path = fs::read_symlink("/proc/self/exe", ec);
        return ec ? fs::path() : path;
#endif
    }

    inline fs::path native_path(std::string text) {
#ifndef _WIN32
        for (char& c : text) {
            if (c == '\\') {
                c = '/';
            }
        }
#endif
        return fs::path(std::u8string(text.begin(), text.end()));
    }

    // A program named in collection.ini, from `folder` when relative; on Linux and macOS without a Windows build's .exe
    // when that is what's there.
    inline fs::path find_exe(const fs::path& folder, const std::string& text) {
        fs::path path = native_path(text);
        if (path.is_relative()) {
            path = folder / path;
        }
#ifndef _WIN32
        std::error_code ec;
        if (!fs::exists(path, ec) && path.extension() == ".exe") {
            path.replace_extension();
        }
#endif
        return path;
    }

    // in: the folder it starts in (empty: the program's own).
    inline bool start_exe(const fs::path& exe, bool boot = true, const fs::path& in = {}) {
#ifdef _WIN32
        std::wstring command = L"\"" + exe.wstring() + L"\"" + (boot ? L" --boot" : L"");
        std::wstring folder = (in.empty() ? exe.parent_path() : in).wstring();
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &startup,
                            &process)) {
            fprintf(stderr, "collection: couldn't start %ls (error %lu)\n", exe.c_str(), GetLastError());
            return false;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return true;
#else
        std::string program = exe.string();
        std::string folder = (in.empty() ? exe.parent_path() : in).string();
        if (access(program.c_str(), X_OK) != 0) {
            fprintf(stderr, "collection: %s isn't there or can't be run\n", program.c_str());
            return false;
        }
        // Twice forked, so the game is no child of this one (which quits) and nothing waits on it.
        pid_t child = fork();
        if (child < 0) {
            fprintf(stderr, "collection: couldn't start %s\n", program.c_str());
            return false;
        }
        if (child == 0) {
            setsid();
            if (fork() != 0) {
                _exit(0);
            }
            if (chdir(folder.c_str()) != 0) {
                _exit(127);
            }
            if (boot) {
                execl(program.c_str(), program.c_str(), "--boot", (char*)nullptr);
            } else {
                execl(program.c_str(), program.c_str(), (char*)nullptr);
            }
            _exit(127);
        }
        int status = 0;
        waitpid(child, &status, 0);
        return true;
#endif
    }

    // ---- Portable mode ----
    inline const char* game_program(int game) {
        return game == 2 ? "MarioParty2Recompiled" : (game == 3 ? "MarioParty3Recompiled" : "MarioPartyRecompiled");
    }

    // The install's top folder (MP1\, MP2\ and MP3\ in it), from this program's place; empty outside one (a game run
    // from its repo).
    inline fs::path collection_root() {
        static fs::path cached;
        static bool done = false;
        if (done) {
            return cached;
        }
        done = true;
        fs::path dir = own_exe().parent_path();
        std::error_code ec;
        if (fs::is_directory(dir / "MP1", ec) && fs::is_directory(dir / "MP2", ec)) {
            cached = dir;
        } else if (fs::is_directory(dir.parent_path() / "MP1", ec) && fs::is_directory(dir.parent_path() / "MP2", ec)) {
            cached = dir.parent_path();
        }
        return cached;
    }

    inline bool runs_under_wine() {
#ifdef _WIN32
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (ntdll != nullptr && GetProcAddress(ntdll, "wine_get_version") != nullptr) {
            return true;
        }
        return _wgetenv(L"STEAM_COMPAT_DATA_PATH") != nullptr;
#else
        const char* steamos = getenv("SteamOS");
        const char* deck = getenv("SteamDeck");
        return (steamos != nullptr && steamos[0] == '1') || (deck != nullptr && deck[0] == '1');
#endif
    }

    inline fs::path portable_choice_file() {
        fs::path root = collection_root();
        return root.empty() ? fs::path() : root / "collection-settings.ini";
    }

    inline void write_portable_choice(bool on) {
        fs::path file = portable_choice_file();
        if (file.empty()) {
            return;
        }
        FILE* f = nullptr;
#ifdef _WIN32
        _wfopen_s(&f, file.c_str(), L"wb");
#else
        f = fopen(file.c_str(), "wb");
#endif
        if (f != nullptr) {
            fputs(on ? "portable=1\n" : "portable=0\n", f);
            fclose(f);
        }
    }

    // On or off, read once (the default written the first time).
    inline bool portable() {
        static int cached = -1;
        if (cached >= 0) {
            return cached == 1;
        }
        fs::path file = portable_choice_file();
        if (file.empty()) {
            cached = 0;
            return false;
        }
        FILE* f = nullptr;
#ifdef _WIN32
        _wfopen_s(&f, file.c_str(), L"rb");
#else
        f = fopen(file.c_str(), "rb");
#endif
        if (f != nullptr) {
            char line[64] = {};
            cached = 0;
            while (fgets(line, sizeof(line), f) != nullptr) {
                if (strncmp(line, "portable=", 9) == 0) {
                    cached = line[9] == '1' ? 1 : 0;
                }
            }
            fclose(f);
        } else {
            cached = runs_under_wine() ? 1 : 0;
            write_portable_choice(cached == 1);
        }
        return cached == 1;
    }

    // Where a game (1-3) keeps its ROM, saves and settings.
    inline fs::path game_folder(int game) {
        if (portable()) {
            return collection_root() / (game == 2 ? "MP2" : (game == 3 ? "MP3" : "MP1"));
        }
        fs::path root = data_root();
        return root.empty() ? fs::path() : root / game_program(game);
    }

    // The collection's own files (handoff.txt, the graphics cache).
    inline fs::path collection_folder() {
        if (portable()) {
            return collection_root() / "Data";
        }
        fs::path root = data_root();
        return root.empty() ? fs::path() : root / "MarioPartyCollection";
    }

    // A game's data the collection carries: its stored ROM (*.z64) and settings (*.json) at the top, and saves\.
    inline bool carried(const fs::path& relative) {
        std::string first = relative.begin()->string();
        if (first == "saves") {
            return true;
        }
        std::string ext = relative.extension().string();
        return relative.has_parent_path() == false && (ext == ".z64" || ext == ".json");
    }

    // from's carried files into to: all of them (overwrite), or only those to lacks.
    inline void copy_game_data(const fs::path& from, const fs::path& to, bool overwrite) {
        std::error_code ec;
        if (from.empty() || to.empty() || !fs::is_directory(from, ec)) {
            return;
        }
        for (auto it = fs::recursive_directory_iterator(from, ec); !ec && it != fs::recursive_directory_iterator();
             it.increment(ec)) {
            if (!it->is_regular_file(ec)) {
                continue;
            }
            fs::path relative = fs::relative(it->path(), from, ec);
            if (ec || relative.empty() || !carried(relative)) {
                ec.clear();
                continue;
            }
            fs::path target = to / relative;
            if (!overwrite && fs::exists(target, ec)) {
                continue;
            }
            fs::create_directories(target.parent_path(), ec);
            fs::copy_file(it->path(), target, fs::copy_options::overwrite_existing, ec);
            ec.clear();
        }
    }

    // Before RecompFrontend picks its folder (each game at its start for itself, Mario Party 1 for all three, so its
    // ROM status is right): the game's portable.txt as the choice says, and in portable mode what its %LOCALAPPDATA%
    // copy has that the portable folder lacks.
    inline void prepare_portable(int game) {
        fs::path root = collection_root();
        if (root.empty()) {
            return;
        }
        fs::path folder = game_folder(game);
        fs::path marker = root / (game == 2 ? "MP2" : (game == 3 ? "MP3" : "MP1")) / "portable.txt";
        std::error_code ec;
        if (portable()) {
            if (!fs::exists(marker, ec)) {
                FILE* f = nullptr;
#ifdef _WIN32
                _wfopen_s(&f, marker.c_str(), L"wb");
#else
                f = fopen(marker.c_str(), "wb");
#endif
                if (f != nullptr) {
                    fclose(f);
                }
            }
            fs::path local = data_root();
            if (!local.empty()) {
                copy_game_data(local / game_program(game), folder, false);
            }
        } else {
            fs::remove(marker, ec);
        }
    }

    // Portable mode turned on or off: every game's data copied to the other place (overwriting: it is the newest), the
    // games' portable.txt made to match and the choice recorded. Takes effect as the games next start.
    inline bool switch_portable(bool on) {
        fs::path root = collection_root();
        fs::path local = data_root();
        if (root.empty() || local.empty()) {
            return false;
        }
        std::error_code ec;
        for (int game = 1; game <= 3; game++) {
            fs::path here = root / (game == 2 ? "MP2" : (game == 3 ? "MP3" : "MP1"));
            fs::path there = local / game_program(game);
            if (on) {
                copy_game_data(there, here, true);
                FILE* f = nullptr;
#ifdef _WIN32
                _wfopen_s(&f, (here / "portable.txt").c_str(), L"wb");
#else
                f = fopen((here / "portable.txt").c_str(), "wb");
#endif
                if (f != nullptr) {
                    fclose(f);
                }
            } else {
                copy_game_data(here, there, true);
                fs::remove(here / "portable.txt", ec);
            }
        }
        write_portable_choice(on);
        return true;
    }
}