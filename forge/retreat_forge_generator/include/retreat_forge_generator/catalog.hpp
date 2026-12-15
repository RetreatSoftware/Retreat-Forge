// The modules a template can build with, as the pinned Retreat-Modules and engine commits describe them, and the check
// that a selection of them fits together (port of catalog.rs). Pure: reading the checkouts is `retreat_forge_disk`.
#pragma once

#include <expected>
#include <string>
#include <vector>

#include "retreat_forge_generator/error.hpp"
#include "retreat_forge_generator/selection.hpp"
#include "retreat_forge_generator/template_spec.hpp"
#include "retreat_manifest/manifest.hpp"
#include "retreat_resolver/resolve.hpp"

namespace retreat::forge_generator {

// What the pinned module repository offers.
struct Catalog {
    // Every module's manifest, sorted by id.
    std::vector<modules_manifest::Manifest> manifests{};
    // The ids of the modules that have no C++ library yet (only a module.json): a game cannot build with them.
    std::vector<std::string> modules_without_library{};
    // The version of the engine API the template builds against (engine `retreat_engine_api/version.hpp`).
    modules_manifest::Version engine_api{};
};

// The ids of the modules in the game, in install order: the template's `modules`, then the chosen optional modules in
// the template's order. A chosen module the template does not list is for the resolver to report.
[[nodiscard]] std::vector<std::string> game_modules(const TemplateSpec& spec, const Selection& selection);

// Checks every module of the game `selection` makes with the module resolver; the plan is the install order.
[[nodiscard]] std::expected<modules_resolver::Plan, GeneratorError> check_modules(const TemplateSpec& spec,
                                                                                  const Selection& selection,
                                                                                  const Catalog& catalog);

}  // namespace retreat::forge_generator
