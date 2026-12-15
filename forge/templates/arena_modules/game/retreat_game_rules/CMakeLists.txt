# The game's own rules: the one library the app calls. It is the project's (Forge writes it once and never again).
# Sources are found by glob so that an optional module's folder (`optional/<module>/`, listed in template.json) that Forge
# leaves out of a project simply drops out of the build; `optional_glue.cpp` is Forge's.
file(GLOB rules_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/optional/*/*.cpp")
list(SORT rules_sources)
retreat_add_library(retreat_game_rules ${rules_sources})
target_link_libraries(retreat_game_rules PUBLIC retreat_engine_api retreat_engine_sandbox retreat_game_modules)
