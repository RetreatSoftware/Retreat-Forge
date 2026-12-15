// A small template and module catalog in memory, shaped like Retreat-Arena's (options with choices, a required optional
// module, scripts with `# needs:` headers). Every generator test builds on it; nothing here touches the disk.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "retreat_forge_generator/catalog.hpp"
#include "retreat_forge_generator/project_plan.hpp"
#include "retreat_forge_generator/selection.hpp"
#include "retreat_forge_generator/template_spec.hpp"

namespace retreat::forge_generator::fixture {

// Same options as Retreat-Arena's template.json: rockets (on/off) and items (none/inventory/loot).
inline constexpr std::string_view template_json = R"({
  "template": "arena",
  "modules": ["arena", "health", "rifle"],
  "copy": ["game/retreat_game_rules", "assets", "scripts/verify"],
  "options": [
    {
      "id": "rockets",
      "title": "Rockets",
      "default": "on",
      "choices": [
        { "id": "on", "title": "A rocket launcher beside the rifle", "modules": ["projectile_launcher"] },
        { "id": "off", "title": "The rifle only", "modules": [] }
      ]
    },
    {
      "id": "items",
      "title": "Items",
      "default": "loot",
      "choices": [
        { "id": "none", "title": "Nothing is carried; ammunition has no end", "modules": [] },
        { "id": "inventory", "title": "Limited reserve ammunition and health kits", "modules": ["inventory"] },
        { "id": "loot", "title": "Inventory, with pickups on the map and drops from the dead", "modules": ["inventory", "loot"] }
      ]
    }
  ],
  "optional_modules": [
    { "id": "inventory", "directory": "game/retreat_game_rules/optional/inventory", "requires": [],
      "setup": "retreat::game_rules::configure_inventory", "setup_header": "retreat_game_rules/inventory_setup.hpp" },
    { "id": "loot", "directory": "game/retreat_game_rules/optional/loot", "requires": ["inventory"] },
    { "id": "projectile_launcher", "directory": "game/retreat_game_rules/optional/launcher", "requires": [] }
  ],
  "scripts": { "directory": "scripts/verify", "needs_header": "# needs: ", "without_header": "# without: " }
})";

[[nodiscard]] TemplateSpec spec();

// A manifest for `id` that requires `capabilities` and `engine_api` (a requirement text).
[[nodiscard]] modules_manifest::Manifest manifest(std::string_view id, const std::vector<std::string>& commands = {},
                                                  std::string_view engine_api = "0.1");

// Manifests for every module of the fixture template.
[[nodiscard]] Catalog catalog();

// The three pins of the fixture's template, and a commit text of one hex digit repeated 40 times.
[[nodiscard]] std::string pin_text(char digit);

// What the disk layer would hand `plan_project` for the fixture template and `choices`: the template's files (the
// game's rules with the code of each optional module, verify scripts with `# needs:` headers, pins), the checkout
// files, the resolver's plan. Fails the test (returns an empty plan) when the choices are refused.
[[nodiscard]] PlanInput plan_input(const std::vector<Choice>& choices = {}, std::string_view name = "my_game");

}  // namespace retreat::forge_generator::fixture
