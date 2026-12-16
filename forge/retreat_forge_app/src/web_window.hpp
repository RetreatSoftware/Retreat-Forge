// The window: one Win32 window that shows the Forge page in Microsoft Edge WebView2 and carries its messages to the
// program (decided 2026-12-15, task F2: vcpkg `webview2` plus this small host; the zserge `webview` port is broken for
// 0.12 and an overlay port of webview/webview would need the user-data-folder and close patches this host has
// natively).
//
// The page and the program talk with one message each way, the same as in the Rust window (Tauri `dispatch`):
//   page -> program  `{id, line}`          a command line (the page calls `window.__forgeHost.dispatch(line)`)
//   program -> page  `{id, response}`      the JSON text of `Response` (view, error, pick_folder), parsed
// Windows only.
#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace retreat::forge_app {

struct AppError {
    std::string message{};
};

// Asks for a folder with the system's dialog; no value: the dialog was closed without choosing. Safe to call from the
// thread that runs a command (not the window's thread).
using FolderPicker = std::function<std::optional<std::filesystem::path>(const std::string& title)>;

// Runs one command line and returns the JSON text of its answer. Called on a thread of its own, never on the window's
// thread, because `wait.idle` and the folder dialog wait.
using CommandHandler = std::function<std::string(const std::string& line, const FolderPicker& pick_folder)>;

struct WindowSettings {
    std::string title{};
    int width = 0;
    int height = 0;
    int min_width = 0;
    int min_height = 0;
    // The folder holding index.html, style.css and main.js: shown as https://forge.ui/.
    std::filesystem::path ui_folder{};
};

// Shows the window and runs until it is closed, then calls `on_close` (which must end whatever the commands started, so
// that a command thread still waiting returns). When this returns every command thread has ended and the web view's
// browser processes are gone (or the wait for them timed out after 10 s). The error is why the window could not start.
[[nodiscard]] std::expected<void, AppError> run_window(const WindowSettings& settings, const CommandHandler& handler,
                                                       const std::function<void()>& on_close);

}  // namespace retreat::forge_app
