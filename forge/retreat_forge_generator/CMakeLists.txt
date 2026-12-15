# The generator: pure rules that turn a template, a selection and a module catalog into the files of a game project. No disk,
# no processes (those are retreat_forge_disk), so it also builds and is tested for the web.
find_package(nlohmann_json CONFIG REQUIRED)

# The boilerplate files (boilerplate/) as C++ string literals: dot_ and .lf naming rules are in boilerplate.hpp.
set(boilerplate_folder "${CMAKE_CURRENT_SOURCE_DIR}/boilerplate")
file(GLOB_RECURSE boilerplate_paths CONFIGURE_DEPENDS LIST_DIRECTORIES false
     RELATIVE "${boilerplate_folder}" "${boilerplate_folder}/*")
list(SORT boilerplate_paths)
set(RETREAT_BOILERPLATE_ENTRIES "")
set(RETREAT_BOILERPLATE_COUNT 0)
foreach(relative IN LISTS boilerplate_paths)
    file(READ "${boilerplate_folder}/${relative}" content)
    string(REGEX REPLACE "(^|/)dot_" "\\1." project_path "${relative}")
    string(REGEX REPLACE "\\.lf$" "" project_path "${project_path}")
    string(APPEND RETREAT_BOILERPLATE_ENTRIES
           "        BoilerplateFile{\"${project_path}\", R\"RETREAT_EMBED(${content})RETREAT_EMBED\"},\n")
    math(EXPR RETREAT_BOILERPLATE_COUNT "${RETREAT_BOILERPLATE_COUNT} + 1")
endforeach()
configure_file(src/boilerplate_files.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/boilerplate_files.cpp" @ONLY)

retreat_add_library(retreat_forge_generator
    src/boilerplate.cpp src/catalog.cpp src/documents.cpp src/files.cpp src/generated_files.cpp src/name.cpp
    src/project_plan.cpp src/selection.cpp src/template_spec.cpp "${CMAKE_CURRENT_BINARY_DIR}/boilerplate_files.cpp")
target_link_libraries(retreat_forge_generator PUBLIC retreat_manifest retreat_resolver PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(retreat_forge_generator PRIVATE src)
retreat_add_test(retreat_forge_generator tests/fixture.cpp tests/selection_test.cpp tests/spec_test.cpp
                 tests/plan_test.cpp)
target_link_libraries(retreat_forge_generator_test PRIVATE nlohmann_json::nlohmann_json)
target_include_directories(retreat_forge_generator_test PRIVATE tests)
