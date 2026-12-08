#pragma once
// Crash log (build-054): when a game crashes (an exception nothing handles, Windows only), one line is added to
// crashes\crash-log.txt in the collection's folder (collection_folder(): %LOCALAPPDATA%\MarioPartyCollection, or Data\
// in portable mode) and a small minidump (crash-<date>-<time>-<program>.dmp) is written beside it, for unattended
// long runs: the line says when, which program, the build (BUILD.txt's first line, beside the launcher), the exception
// and where (module + offset, read against that build's .pdb, kept in bin\build-NNN\pdb). The paths are worked out at
// start, so the handler itself only formats and writes. dbghelp.dll is loaded only when a crash comes. Included by
// collection_mp1.cpp and collection_game.cpp; starts itself (`started`), like collection_controllers.hpp. From build-061
// it is put back on top of the recomp's own crash report once the game is up (chain), and passes crashes on to it.

#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <string>

#include "collection_platform.hpp"

namespace collection_crash {
    namespace fs = std::filesystem;

    inline wchar_t folder[MAX_PATH];
    inline wchar_t program[64];
    inline char build[64];

    // MiniDumpWriteDump's signature (dbghelp.h's; the library is loaded only when a crash comes).
    using WriteDump = decltype(&MiniDumpWriteDump);
    constexpr MINIDUMP_TYPE dump_type =
        (MINIDUMP_TYPE)(MiniDumpWithIndirectlyReferencedMemory | MiniDumpScanMemory | MiniDumpWithThreadInfo);

    // The handler that was there when chain() put this one on top (the recomp's own crash report, build-061), called
    // after the collection's line and dump are written.
    inline LPTOP_LEVEL_EXCEPTION_FILTER previous = nullptr;

    inline LONG WINAPI on_crash(EXCEPTION_POINTERS* info) {
        static volatile LONG once = 0;
        if (InterlockedExchange(&once, 1) != 0 || folder[0] == 0) {
            return EXCEPTION_CONTINUE_SEARCH;
        }
        CreateDirectoryW(folder, nullptr);
        SYSTEMTIME t;
        GetLocalTime(&t);
        const EXCEPTION_RECORD* record = info->ExceptionRecord;
        void* address = record->ExceptionAddress;
        wchar_t module_name[MAX_PATH] = L"?";
        HMODULE module = nullptr;
        uintptr_t offset = (uintptr_t)address;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCWSTR)address, &module) && module != nullptr) {
            GetModuleFileNameW(module, module_name, MAX_PATH);
            offset -= (uintptr_t)module;
        }
        const wchar_t* short_name = wcsrchr(module_name, L'\\');
        short_name = short_name ? short_name + 1 : module_name;

        wchar_t dump_name[MAX_PATH];
        swprintf(dump_name, MAX_PATH, L"%ls\\crash-%04u%02u%02u-%02u%02u%02u-%ls.dmp", folder, t.wYear, t.wMonth, t.wDay,
                 t.wHour, t.wMinute, t.wSecond, program);
        bool dumped = false;
        if (HMODULE dbghelp = LoadLibraryW(L"dbghelp.dll")) {
            auto write = (WriteDump)GetProcAddress(dbghelp, "MiniDumpWriteDump");
            HANDLE file = CreateFileW(dump_name, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (write != nullptr && file != INVALID_HANDLE_VALUE) {
                MINIDUMP_EXCEPTION_INFORMATION e{GetCurrentThreadId(), info, FALSE};
                dumped = write(GetCurrentProcess(), GetCurrentProcessId(), file, dump_type, &e, nullptr, nullptr) != 0;
            }
            if (file != INVALID_HANDLE_VALUE) {
                CloseHandle(file);
            }
        }

        wchar_t log_name[MAX_PATH];
        swprintf(log_name, MAX_PATH, L"%ls\\crash-log.txt", folder);
        char line[1024];
        int n = snprintf(line, sizeof(line),
                         "%04u-%02u-%02u %02u:%02u:%02u  %ls  %s  exception 0x%08lX at %ls+0x%llX  %ls\r\n",
                         t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, program, build,
                         (unsigned long)record->ExceptionCode, short_name, (unsigned long long)offset,
                         dumped ? wcsrchr(dump_name, L'\\') + 1 : L"(no dump)");
        HANDLE log = CreateFileW(log_name, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                                 nullptr);
        if (log != INVALID_HANDLE_VALUE && n > 0) {
            DWORD written;
            WriteFile(log, line, (DWORD)strlen(line), &written, nullptr);
            CloseHandle(log);
        }
        return previous != nullptr ? previous(info) : EXCEPTION_CONTINUE_SEARCH;
    }

    // Upstream's recomps install their own crash report in main (from their v0.2.43-v0.2.62), which replaced this
    // handler, set as the program starts: called once the game is up (collection_controllers' thread), this one goes
    // back on top and passes each crash on to theirs.
    inline void chain() {
        LPTOP_LEVEL_EXCEPTION_FILTER was = SetUnhandledExceptionFilter(on_crash);
        if (was != on_crash) {
            previous = was;
        }
    }

    inline void start() {
        try {
            fs::path dir = collection_platform::collection_folder();
            if (dir.empty()) {
                return;
            }
            dir /= "crashes";
            wcsncpy(folder, dir.wstring().c_str(), MAX_PATH - 1);
            wchar_t exe[MAX_PATH];
            GetModuleFileNameW(nullptr, exe, MAX_PATH);
            fs::path exe_path(exe);
            wcsncpy(program, exe_path.stem().wstring().c_str(), 63);
            // BUILD.txt sits beside the launcher, one folder up from the game's.
            std::ifstream in(exe_path.parent_path().parent_path() / "BUILD.txt");
            std::string first;
            if (in && std::getline(in, first)) {
                if (first.size() >= 3 && (unsigned char)first[0] == 0xEF) {
                    first = first.substr(3);
                }
                while (!first.empty() && (first.back() == '\r' || first.back() == ' ')) {
                    first.pop_back();
                }
                strncpy(build, first.c_str(), sizeof(build) - 1);
            } else {
                strncpy(build, "build ?", sizeof(build) - 1);
            }
        } catch (...) {
            return;
        }
        SetUnhandledExceptionFilter(on_crash);
    }

    inline const bool started = (start(), true);
}
#endif
