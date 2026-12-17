// Test stand-in for a game (process_test.cpp): it starts a copy of itself as a child, and each holds a named mutex, so
// a test can see whether the whole tree was ended (a named kernel object is gone once no running process holds it). A
// small native program instead of Node: it starts in a few milliseconds, so the tests stay within 0.1 s.
//
// Usage: retreat_forge_run_tree <token> [exit|child]
//   (no mode): holds `<token>_parent`, starts the child, prints its lines once the child holds its mutex (the last is
//              `tree: ready`), then waits for ever.
//   exit:      the same, then ends at once with code 3, leaving the child running.
//   child:     holds `<token>_child`, signals the event `<token>_ready`, then waits for ever.
#include <windows.h>

#include <cstdio>
#include <string>

namespace {

[[nodiscard]] std::wstring object_name(const std::wstring& token, const wchar_t* part) {
    return std::wstring(L"Local\\") + token + L"_" + part;
}

[[nodiscard]] int run_child(const std::wstring& token) {
    const HANDLE held = CreateMutexW(nullptr, FALSE, object_name(token, L"child").c_str());
    const HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, object_name(token, L"ready").c_str());
    if (held == nullptr || ready == nullptr) {
        return 2;
    }
    SetEvent(ready);
    Sleep(INFINITE);
    return 0;
}

[[nodiscard]] int run_parent(const std::wstring& token, bool exit_at_once) {
    const HANDLE held = CreateMutexW(nullptr, FALSE, object_name(token, L"parent").c_str());
    const HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, object_name(token, L"ready").c_str());
    if (held == nullptr || ready == nullptr) {
        return 2;
    }
    std::wstring self(MAX_PATH, L'\0');
    self.resize(GetModuleFileNameW(nullptr, self.data(), static_cast<DWORD>(self.size())));
    std::wstring command_line = L"\"" + self + L"\" " + token + L" child";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION started{};
    // No inherited handles: the child does not hold the parent's output pipes.
    if (CreateProcessW(nullptr, command_line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                       &startup, &started) == FALSE) {
        return 2;
    }
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    if (WaitForSingleObject(ready, 10000) != WAIT_OBJECT_0) {
        return 2;
    }
    std::fputs("tree: started\n", stdout);
    std::fputs("tree: an error line\n", stderr);
    std::fputs("tree: ready\n", stdout);
    std::fflush(stdout);
    std::fflush(stderr);
    if (exit_at_once) {
        return 3;
    }
    Sleep(INFINITE);
    return 0;
}

}  // namespace

int wmain(int count, wchar_t** arguments) {
    if (count < 2) {
        std::fputs("usage: retreat_forge_run_tree <token> [exit|child]\n", stderr);
        return 2;
    }
    const std::wstring token = arguments[1];
    const std::wstring mode = count > 2 ? arguments[2] : L"";
    if (mode == L"child") {
        return run_child(token);
    }
    return run_parent(token, mode == L"exit");
}
