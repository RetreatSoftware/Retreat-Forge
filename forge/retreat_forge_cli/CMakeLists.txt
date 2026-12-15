# The `retreat_forge` command line: options, create, update, build, run, package. Native only.
if(NOT EMSCRIPTEN)
    retreat_add_library(retreat_forge_cli src/arguments.cpp)
    target_link_libraries(retreat_forge_cli PUBLIC retreat_forge_disk retreat_forge_run)
    retreat_add_test(retreat_forge_cli tests/arguments_test.cpp)
    add_executable(retreat_forge src/main.cpp)
    target_link_libraries(retreat_forge PRIVATE retreat_forge_cli)
    retreat_apply_options(retreat_forge)
endif()
