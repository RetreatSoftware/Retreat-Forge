# The `retreat_forge` command line: options, create, update. Native only.
if(NOT EMSCRIPTEN)
    add_executable(retreat_forge src/main.cpp)
    target_link_libraries(retreat_forge PRIVATE retreat_forge_disk)
    retreat_apply_options(retreat_forge)
endif()
