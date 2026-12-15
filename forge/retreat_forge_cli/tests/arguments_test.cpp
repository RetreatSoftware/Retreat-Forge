#include "retreat_forge_cli/arguments.hpp"

#include <gtest/gtest.h>

namespace retreat::forge_cli {
namespace {

std::string refusal(const std::vector<std::string>& words) {
    const auto parsed = parse_arguments(words);
    if (!parsed.has_value()) {
        return parsed.error();
    }
    const auto mode = play_mode(*parsed);
    return mode.has_value() ? std::string{} : mode.error();
}

TEST(Arguments, OptionsTakesNoNameAndNoChoice) {
    EXPECT_EQ(refusal({"options", "--name", "x"}), "`options` does not take `--name`");
    EXPECT_EQ(refusal({"options", "--set", "a=b"}), "`options` does not take `--set`");
    EXPECT_EQ(refusal({"options", "--template", "t"}), "");
}

TEST(Arguments, FlagsAreRefusedAsTheRustBuilderDid) {
    EXPECT_EQ(refusal({"build", "g", "--port", "1"}), "`build` does not take `--port`");
    EXPECT_EQ(refusal({"run", "g", "--port"}), "--port needs a value after it");
    EXPECT_EQ(refusal({"run", "g", "--lan", "--port", "0"}), "--port needs a port from 1 to 65535, not `0`");
    EXPECT_EQ(refusal({"run", "g", "--local", "--lan"}), "choose --local or --lan, not both");
    EXPECT_EQ(refusal({"run", "g", "--web-port", "8"}), "--web-port and --lan-address go with --lan");
    EXPECT_EQ(refusal({"run", "g", "--lan", "--", "a"}), "arguments after `--` go to a game played alone");
    EXPECT_EQ(refusal({"run", "g", "--port", "7"}), "--port goes with --local or --lan");
}

TEST(Arguments, WhatFollowsTwoDashesGoesToTheGame) {
    const auto parsed = parse_arguments({"run", "g", "--", "--headless", "--port"});
    ASSERT_TRUE(parsed.has_value());
    EXPECT_EQ(parsed->game, (std::vector<std::string>{"--headless", "--port"}));
}

}  // namespace
}  // namespace retreat::forge_cli
