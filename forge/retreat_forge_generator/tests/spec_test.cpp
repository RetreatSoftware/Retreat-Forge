// template.json reading. New in C++ (the Rust template.rs relied on serde); the messages are the contract.
#include <gtest/gtest.h>

#include <string>

#include "fixture.hpp"
#include "retreat_forge_generator/template_spec.hpp"

namespace {

using retreat::forge_generator::parse_template_spec;

TEST(TemplateSpec, reads_the_fixture_template) {
    const auto spec = parse_template_spec(retreat::forge_generator::fixture::template_json, "template.json");
    ASSERT_TRUE(spec.has_value());
    EXPECT_EQ(spec->template_id, "arena");
    EXPECT_EQ(spec->modules.size(), 3U);
    EXPECT_EQ(spec->options.size(), 2U);
    EXPECT_EQ(spec->options[1].choices[2].modules.size(), 2U);
    ASSERT_EQ(spec->optional_modules.size(), 3U);
    EXPECT_EQ(spec->optional_modules[0].setup_function, "retreat::game_rules::configure_inventory");
    EXPECT_EQ(spec->optional_modules[2].setup_function, "");
    EXPECT_EQ(spec->scripts.needs_header, "# needs: ");
}

TEST(TemplateSpec, a_file_that_is_not_json_is_explained) {
    const auto spec = parse_template_spec("{ nope", "T/template.json");
    ASSERT_FALSE(spec.has_value());
    EXPECT_NE(spec.error().message.find("T/template.json is not a template description this Forge can read"),
              std::string::npos);
}

TEST(TemplateSpec, a_rust_template_is_refused_with_the_reason) {
    const auto spec = parse_template_spec(R"({"template": "arena", "leave_out_a_module": {}})", "template.json");
    ASSERT_FALSE(spec.has_value());
    EXPECT_NE(spec.error().message.find("no `modules` list"), std::string::npos) << spec.error().message;
}

TEST(TemplateSpec, a_wrong_type_names_the_key) {
    std::string text(retreat::forge_generator::fixture::template_json);
    const std::size_t at = text.find(R"("default": "on")");
    ASSERT_NE(at, std::string::npos);
    text.replace(at, std::string(R"("default": "on")").size(), R"("default": 3)");
    const auto spec = parse_template_spec(text, "template.json");
    ASSERT_FALSE(spec.has_value());
    EXPECT_NE(spec.error().message.find("options[0].default must be a string"), std::string::npos)
        << spec.error().message;
}

TEST(TemplateSpec, cpp_directory_wins_over_the_directory_another_builder_reads) {
    const auto spec = parse_template_spec(
        R"({"template": "t", "modules": [], "copy": [], "options": [],
            "optional_modules": [{"id": "loot", "directory": "src/loot", "cpp_directory": "game/loot", "requires": []}],
            "scripts": {"directory": "s", "needs_header": "n", "without_header": "w", "cpp_prefix": "cpp_"}})",
        "template.json");
    ASSERT_TRUE(spec.has_value()) << spec.error().message;
    EXPECT_EQ(spec->optional_modules.at(0).directory, "game/loot");
    EXPECT_EQ(spec->scripts.variant_prefix, "cpp_");
}

TEST(TemplateSpec, a_setup_function_needs_its_header) {
    std::string text(retreat::forge_generator::fixture::template_json);
    const std::size_t at = text.find(R"(, "setup_header": "retreat_game_rules/inventory_setup.hpp")");
    ASSERT_NE(at, std::string::npos);
    text.erase(at, std::string(R"(, "setup_header": "retreat_game_rules/inventory_setup.hpp")").size());
    const auto spec = parse_template_spec(text, "template.json");
    ASSERT_FALSE(spec.has_value());
    EXPECT_NE(spec.error().message.find("`setup` and `setup_header` together"), std::string::npos);
}

}  // namespace
