# Building and starting a project's game: what to run (invocation.cpp), the project's record, and running a program with
# everything it starts as one unit (a Windows job object). Native only; Forge is a Windows program.
if(NOT EMSCRIPTEN)
    find_package(nlohmann_json CONFIG REQUIRED)
    retreat_add_library(retreat_forge_run src/invocation.cpp src/process_windows.cpp src/project_record.cpp)
    target_link_libraries(retreat_forge_run PUBLIC retreat_forge_generator PRIVATE nlohmann_json::nlohmann_json)
    retreat_add_test(retreat_forge_run tests/invocation_test.cpp tests/process_test.cpp)
    # The stand-in for a game the process tests run (tests/fixtures/tree.cpp): native, so it starts in milliseconds.
    add_executable(retreat_forge_run_tree tests/fixtures/tree.cpp)
    retreat_apply_options(retreat_forge_run_tree)
    add_dependencies(retreat_forge_run_test retreat_forge_run_tree)
    target_compile_definitions(retreat_forge_run_test PRIVATE
        RETREAT_FORGE_RUN_TREE="$<TARGET_FILE:retreat_forge_run_tree>")
endif()
