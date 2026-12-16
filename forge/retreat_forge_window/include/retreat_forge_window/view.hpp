// What the screen shows, and the JSON the page gets (port of view.rs; same fields in the same order, so the page's
// `view.ts` matches unchanged). The page draws exactly this and decides nothing.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "retreat_forge_window/output.hpp"

namespace retreat::forge_window {

struct ChoiceView {
    std::string id{};
    std::string title{};
    bool selected = false;
};

struct OptionView {
    std::string id{};
    std::string title{};
    std::vector<ChoiceView> choices{};
};

// What is wrong, by the part of the screen that shows it.
struct Problems {
    std::optional<std::string> template_problem{};
    std::optional<std::string> options{};
    std::optional<std::string> folder{};
    std::optional<std::string> name{};
    // Why the last creation failed.
    std::optional<std::string> create{};
    // Why the last game could not be opened.
    std::optional<std::string> open{};

    // Those that keep Create from being pressed. A failed creation may be tried again.
    [[nodiscard]] std::vector<std::string> blocking() const;
    // The problem of a field named as in `assert.problem`; null: there is no such field.
    [[nodiscard]] const std::optional<std::string>* field(std::string_view field_name) const;
};

// The current game.
struct ProjectView {
    std::string folder{};
    std::string title{};
    // The titles of the choices it was created with, as far as the template still knows them.
    std::vector<std::string> choices{};
};

// A way to play, shown as a button.
struct PlayView {
    std::string id{};
    std::string title{};
    std::string description{};
    bool can_start = false;
};

// A finished package for players.
struct PackageView {
    std::string folder{};
    // What players download, as the packaging script says it.
    std::optional<std::string> sizes{};
};

enum class TaskStatus : std::uint8_t {
    Running,
    Succeeded,
    Failed,
    Stopped,
};

[[nodiscard]] std::string_view status_name(TaskStatus status);

// The running or last build or game.
struct TaskView {
    TaskStatus status = TaskStatus::Running;
    std::string message{};
    // What to do or expect next.
    std::optional<std::string> hint{};
    // Set while compiling.
    std::optional<Progress> progress{};
    // Where browsers find the running server.
    std::vector<std::string> addresses{};
    std::optional<std::string> problem{};
    // Set once a package is finished.
    std::optional<PackageView> package{};
    std::vector<std::string> log{};
};

struct View {  // NOLINT(clang-analyzer-optin.performance.Padding): the fields are in the order the page reads them
    std::vector<OptionView> options{};
    std::string folder{};
    std::string name{};
    // The title the game would get, when the name or folder gives a usable one.
    std::optional<std::string> game_name{};
    Problems problems{};
    bool can_create = false;
    // Why Create cannot be pressed, when no field says so itself.
    std::optional<std::string> create_hint{};
    // Something is running.
    bool busy = false;
    // A game is being created: its options, folder and name cannot be changed.
    bool creating = false;
    // The folder of the game just created.
    std::optional<std::string> created{};
    bool can_open = false;
    // The game that Build and Play act on.
    std::optional<ProjectView> project{};
    bool can_build = false;
    std::vector<PlayView> play{};
    bool can_package = false;
    // Beside the Package button: what it makes, or why it cannot here.
    std::string package_note{};
    // What the stop button says, when there is something to stop.
    std::optional<std::string> stop{};
    std::optional<TaskView> task{};
};

// The answer to a command.
struct Response {
    View view{};
    // Why the command was refused or an assertion failed.
    std::optional<std::string> error{};
    // The host should ask for a folder and send it as the argument of this command.
    std::optional<std::string> pick_folder{};
};

[[nodiscard]] std::string view_json(const View& view);
[[nodiscard]] std::string response_json(const Response& response);

}  // namespace retreat::forge_window
