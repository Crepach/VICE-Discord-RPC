#include "shared_gameplay.h"

#include <cwchar>

namespace {
using namespace vodka_rpc;

HMODULE self;
SRWLOCK mapping_lock = SRWLOCK_INIT;
SharedGameplay* mapping{};

DWORD WINAPI start_helper(void*) noexcept {
    wchar_t exe[32768]{};
    const auto length = GetModuleFileNameW(self, exe, ARRAYSIZE(exe));
    if (!length || length >= ARRAYSIZE(exe))
        return 0;
    const auto separator = wcsrchr(exe, L'\\');
    if (!separator || wcscpy_s(separator + 1, ARRAYSIZE(exe) - (separator + 1 - exe),
                              L"VodkaDiscordRPC.exe") != 0)
        return 0;
    if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) {
        OutputDebugStringW(L"VodkaDiscordRPC: place VodkaDiscordRPC.exe next to the DLL.\n");
        return 0;
    }

    const auto pid = GetCurrentProcessId();
    const auto created = process_creation(GetCurrentProcess());
    if (!created)
        return 0;
    wchar_t map_name[96]{};
    mapping_name(map_name, pid, created);
    const auto handle = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                          sizeof(SharedGameplay), map_name);
    if (!handle)
        return 0;
    auto* view = static_cast<SharedGameplay*>(MapViewOfFile(handle, FILE_MAP_WRITE, 0, 0, sizeof(SharedGameplay)));
    if (!view) {
        CloseHandle(handle);
        return 0;
    }

    wchar_t command[32768]{};
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION process{};
    if (swprintf_s(command, L"\"%s\" %lu %llu", exe, pid, created) < 0 ||
        !CreateProcessW(exe, command, nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &process)) {
        UnmapViewOfFile(view);
        CloseHandle(handle);
        OutputDebugStringW(L"VodkaDiscordRPC: could not start the Discord helper.\n");
        return 0;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    // VODKA keeps this module loaded for the life of the game.
    // Windows releases the mapping and its handle on exit.
    AcquireSRWLockExclusive(&mapping_lock);
    mapping = view;
    ReleaseSRWLockExclusive(&mapping_lock);
    return 0;
}
}

extern "C" __declspec(dllexport) void __cdecl
VodkaDiscordRPC_PublishV2(const vodka_rpc::Gameplay* state) noexcept {
    // A VISE tick should never wait for transport or even for this short lock.
    if (TryAcquireSRWLockExclusive(&mapping_lock)) {
        if (mapping)
            write_gameplay(*mapping, state);
        ReleaseSRWLockExclusive(&mapping_lock);
    }
}

extern "C" __declspec(dllexport) void __cdecl
VodkaDiscordRPC_PublishV1(const vodka_rpc::GameplayV1* state) noexcept {
    if (state) {
        const vodka_rpc::Gameplay current{*state};
        VodkaDiscordRPC_PublishV2(&current);
    } else {
        VodkaDiscordRPC_PublishV2(nullptr);
    }
}

BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = dll;
        if (const auto thread = CreateThread(nullptr, 0, &start_helper, nullptr, 0, nullptr))
            CloseHandle(thread);
    }
    return TRUE;
}
