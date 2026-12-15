// Which choice each option takes and which optional modules that means. Pure (port of selection.rs).
#pragma once

#include <expected>
#include <string>
#include <utility>
#include <vector>

#include "retreat_forge_generator/error.hpp"
#include "retreat_forge_generator/template_spec.hpp"

namespace retreat::forge_generator {

// `(option, choice)`.
using Choice = std::pair<std::string, std::string>;

// A complete, valid selection.
struct Selection {
    // `(option, choice)` for every option, in the template's order.
    std::vector<Choice> choices{};
    // The optional modules in the game, in the order the template lists them.
    std::vector<std::string> modules{};

    [[nodiscard]] bool has(std::string_view module) const;
    bool operator==(const Selection&) const = default;
};

// The selection that `asked` means; an option left out takes its default. Every problem is listed, one per line.
[[nodiscard]] std::expected<Selection, GeneratorError> select(const TemplateSpec& spec,
                                                              const std::vector<Choice>& asked);

}  // namespace retreat::forge_generator
