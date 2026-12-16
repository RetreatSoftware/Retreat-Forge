// The screen follows the template, the registry is complete, and failures are shown. Port of tests/window/screen.rs.
#include <gtest/gtest.h>

#include <filesystem>
#include <format>
#include <string>
#include <vector>

#include "retreat_forge_window/command.hpp"
#include "retreat_forge_window/session.hpp"
#include "scratch.hpp"

namespace retreat::forge_window {
namespace {

using forge_window_test::Scratch;
using forge_window_test::write_text;

[[nodiscard]] std::filesystem::path options_template() {
    return std::filesystem::path(RETREAT_FORGE_WINDOW_SCRIPTS) / "fixtures" / "options_template";
}

TEST(Screen, EveryRegisteredCommandParses) {
    for (const CommandSpec& command : commands()) {
        // A stand-in for each argument in the usage: `true` suits every kind.
        std::string line(command.id);
        const std::string_view arguments = command.arguments;
        for (std::size_t at = arguments.find_first_of("<["); at != std::string_view::npos;
             at = arguments.find_first_of("<[", at + 1)) {
            line += " true";
        }
        EXPECT_TRUE(parse_command(line).has_value()) << line;
    }
}

TEST(Screen, OptionsComeFromTheTemplateHoweverManyItHas) {
    const std::string choice = R"({"id": "a", "title": "The only one", "modules": []})";
    const auto option = [&choice](const std::string& id) {
        return std::format(R"({{"id": "{}", "title": "{}", "default": "a", "choices": [{}]}})", id, id, choice);
    };
    const std::string spec = std::format(
        R"({{"template": "t", "modules": ["arena"], "copy": [], "options": [{}, {}, {}], "optional_modules": [],
        "scripts": {{"directory": "", "needs_header": "", "without_header": ""}}}})",
        option("one"), option("two"), option("three"));
    const Scratch scratch;
    write_text(scratch.path() / "template.json", spec);
    for (const char* pin : {"coresdk", "engine", "modules"}) {
        write_text(scratch.path() / "game" / std::format("{}.pin", pin), "url x\ncommit x\n");
    }
    Session session(scratch.path());
    const View view = session.dispatch("view.get").view;
    ASSERT_EQ(view.options.size(), 3U) << view.problems.template_problem.value_or("");
    EXPECT_EQ(view.options[0].id, "one");
    EXPECT_EQ(view.options[2].id, "three");
    for (const OptionView& found : view.options) {
        EXPECT_TRUE(found.choices.front().selected);
    }
}

TEST(Screen, ARefusedCommandChangesNothingAndSaysWhy) {
    Session session(options_template());
    const Response answer = session.dispatch("option.set items magic");
    ASSERT_TRUE(answer.error.has_value());
    EXPECT_NE(answer.error.value_or("").find("not a choice of `items`"), std::string::npos) << *answer.error;
    EXPECT_FALSE(session.dispatch("assert.choice items loot").error.has_value());
    EXPECT_TRUE(session.dispatch("nonsense").error.has_value());
    EXPECT_EQ(session.dispatch("project.browse").pick_folder, "project.folder");
    EXPECT_EQ(session.dispatch("project.open_browse").pick_folder, "project.open");
}

TEST(Screen, AFailedCreationSaysWhyAndMayBeTriedAgain) {
    const Scratch scratch;
    const std::filesystem::path folder = scratch.path() / "fox_game";
    Session session(options_template());
    (void)session.dispatch("project.folder " + folder.string());
    (void)session.dispatch("job.hold");
    ASSERT_FALSE(session.dispatch("project.create").error.has_value());
    const auto refused = session.dispatch("option.set rockets off").error;
    ASSERT_TRUE(refused.has_value());
    EXPECT_NE(refused.value_or("").find("wait until"), std::string::npos);
    // The folder fills up between the check and the creation.
    write_text(folder / "mine.txt", "mine");
    EXPECT_FALSE(session.dispatch("project.open_browse").pick_folder.has_value());
    (void)session.dispatch("job.release");
    const View view = session.dispatch("wait.idle").view;
    ASSERT_TRUE(view.problems.create.has_value());
    EXPECT_NE(view.problems.create.value_or("").find("never overwrites"), std::string::npos) << *view.problems.create;
    EXPECT_FALSE(view.busy);
    EXPECT_FALSE(view.created.has_value());
    std::filesystem::remove(folder / "mine.txt");
    EXPECT_TRUE(session.dispatch("view.get").view.can_create);
}

TEST(Screen, ASessionThatGoesAwayEndsAHeldJob) {
    const Scratch scratch;
    Session session(options_template());
    (void)session.dispatch("project.folder " + (scratch.path() / "fox_game").string());
    (void)session.dispatch("job.hold");
    ASSERT_FALSE(session.dispatch("project.create").error.has_value());
    // The destructor must not wait for a release that never comes.
}

}  // namespace
}  // namespace retreat::forge_window
