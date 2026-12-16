// The Forge window (port of retreat_forge_app/src/main.rs): a web view of ui/ and one call into it, which runs a
// command line on the session and answers with the screen. The only thing added here is the system's folder dialog.
// clang-format off
#include <windows.h>

#include <exception>
#include <format>
#include <string>
#include <vector>

#include "retreat_forge_window/session.hpp"
#include "web_window.hpp"

namespace {

using retreat::forge_app::FolderPicker;
using retreat::forge_window::Response;
using retreat::forge_window::Session;

void show_problem(const std::string& message) {
    MessageBoxA(nullptr, message.c_str(), "Retreat Forge", MB_OK | MB_ICONERROR);
}

[[nodiscard]] std::filesystem::path program_folder() {
    std::vector<wchar_t> path(32768);
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    return std::filesystem::path(std::wstring(path.data(), length)).parent_path();
}

[[nodiscard]] Response answer(Session& session, const std::string& line, const FolderPicker& pick_folder) {
    Response response = session.dispatch(line);
    if (!response.pick_folder.has_value()) {
        return response;
    }
    const std::string command = *response.pick_folder;
    const std::string title =
        command == "project.open" ? "The folder of the game to open" : "Folder for the new game (new or empty)";
    const auto picked = pick_folder(title);
    if (!picked.has_value()) {
        return session.dispatch("view.get");  // closed without choosing
    }
    const std::u8string folder = picked->u8string();
    return session.dispatch(std::format("{} {}", command, std::string(folder.begin(), folder.end())));
}

int show_window() {
    Session session;
    const retreat::forge_app::WindowSettings settings{.title = "Retreat Forge",
                                                      .width = 880,
                                                      .height = 800,
                                                      .min_width = 520,
                                                      .min_height = 480,
                                                      .ui_folder = program_folder() / "ui"};
    const auto ran = retreat::forge_app::run_window(
        settings,
        [&session](const std::string& line, const FolderPicker& pick_folder) {
            return retreat::forge_window::response_json(answer(session, line, pick_folder));
        },
        // Closing the window ends the build or game it started.
        [&session] { session.shutdown(); });
    if (!ran.has_value()) {
        show_problem(ran.error().message);
        return 1;
    }
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE /*instance*/, HINSTANCE /*previous*/, PWSTR /*command_line*/, int /*show*/) {
    try {
        return show_window();
    } catch (const std::exception& problem) {
        show_problem(std::string("Retreat Forge stopped: ") + problem.what());
        return 70;
    }
}
