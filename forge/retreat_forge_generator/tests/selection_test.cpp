// Selections and names. Rust tests replaced (tests/builder/names.rs, refusals.rs):
// a_name_comes_from_the_folder_or_the_request, a_name_cargo_cannot_use_is_refused_with_what_to_do,
// every_wrong_choice_is_listed_and_nothing_is_written (the listing), a_selection_missing_a_required_module_says_which.
#include "retreat_forge_generator/selection.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "fixture.hpp"
#include "retreat_forge_generator/name.hpp"

namespace {

using retreat::forge_generator::Choice;
using retreat::forge_generator::make_project_name;
using retreat::forge_generator::select;

TEST(ProjectName, comes_from_the_folder_or_the_request) {
    const auto from_folder = make_project_name(std::nullopt, "My Fox-Arena");
    ASSERT_TRUE(from_folder.has_value());
    EXPECT_EQ(from_folder->package, "my_fox_arena");
    EXPECT_EQ(from_folder->title, "My Fox Arena");
    const auto asked = make_project_name("duel", "anything");
    ASSERT_TRUE(asked.has_value());
    EXPECT_EQ(asked->package, "duel");
    EXPECT_EQ(asked->title, "Duel");
}

TEST(ProjectName, a_name_the_build_cannot_use_is_refused_with_what_to_do) {
    for (const char* bad : {"", "2fast", "caça", "a/b", "test", "bevy", "retreat_engine", "game", "modules"}) {
        const auto name = make_project_name(bad, "x");
        ASSERT_FALSE(name.has_value()) << bad;
        EXPECT_NE(name.error().message.find("another name"), std::string::npos) << bad << ": " << name.error().message;
    }
}

// The vcpkg package name is the game's name with `-` for `_` (F1 gap: `a__b` passed and broke the build).
TEST(ProjectName, a_name_that_is_no_vcpkg_name_is_refused) {
    for (const char* bad : {"a__b", "a  b", "a- b", "trailing_", "default", "com1", "lpt9"}) {
        const auto name = make_project_name(bad, "x");
        ASSERT_FALSE(name.has_value()) << bad;
        EXPECT_NE(name.error().message.find("another name"), std::string::npos) << bad;
    }
    EXPECT_TRUE(make_project_name("com10", "x").has_value());
    EXPECT_TRUE(make_project_name("a_b-c d", "x").has_value());
}

TEST(ProjectName, a_folder_without_a_name_needs_one_asked) {
    const auto name = make_project_name(std::nullopt, "");
    ASSERT_FALSE(name.has_value());
    EXPECT_NE(name.error().message.find("give the game a name"), std::string::npos);
}

TEST(Selection, takes_the_default_of_every_option_left_out) {
    const auto selection = select(retreat::forge_generator::fixture::spec(), {});
    ASSERT_TRUE(selection.has_value());
    const std::vector<Choice> expected_choices = {{"rockets", "on"}, {"items", "loot"}};
    EXPECT_EQ(selection->choices, expected_choices);
    // Modules come in the template's order, not the order of the choices.
    const std::vector<std::string> expected_modules = {"inventory", "loot", "projectile_launcher"};
    EXPECT_EQ(selection->modules, expected_modules);
}

TEST(Selection, every_wrong_choice_is_listed) {
    const auto selection = select(retreat::forge_generator::fixture::spec(),
                                  {{"weather", "rain"}, {"items", "magic"}, {"rockets", "on"}, {"rockets", "off"}});
    ASSERT_FALSE(selection.has_value());
    const std::string& message = selection.error().message;
    for (const char* part :
         {"no option `weather`; the options are: rockets, items",
          "`magic` is not a choice of `items`; choose one of: none, inventory, loot", "`rockets` is set twice"}) {
        EXPECT_NE(message.find(part), std::string::npos) << message;
    }
}

TEST(Selection, a_selection_missing_a_required_module_says_which) {
    auto spec = retreat::forge_generator::fixture::spec();
    // A template that offered loot on its own.
    spec.options[1].choices[2].modules = {"loot"};
    const auto selection = select(spec, {});
    ASSERT_FALSE(selection.has_value());
    EXPECT_NE(selection.error().message.find("`loot` needs `inventory`"), std::string::npos)
        << selection.error().message;
}

TEST(Selection, a_module_the_template_does_not_describe_is_reported) {
    auto spec = retreat::forge_generator::fixture::spec();
    spec.options[0].choices[0].modules = {"flamethrower"};
    const auto selection = select(spec, {});
    ASSERT_FALSE(selection.has_value());
    EXPECT_NE(selection.error().message.find("does not describe it in optional_modules"), std::string::npos);
}

}  // namespace
