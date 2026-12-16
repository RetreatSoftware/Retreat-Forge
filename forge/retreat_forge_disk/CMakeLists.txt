# The disk side of the generator: reads a template folder, fetches the pinned checkouts with git and writes the project.
# Native only (processes, the file system): the web build has the rules library alone.
if(NOT EMSCRIPTEN)
    find_package(nlohmann_json CONFIG REQUIRED)
    retreat_add_library(retreat_forge_disk
        src/checkouts.cpp src/create.cpp src/native_process.cpp src/template_folder.cpp src/write_project.cpp)
    target_include_directories(retreat_forge_disk PRIVATE src)
    target_compile_definitions(retreat_forge_disk PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(retreat_forge_disk PUBLIC retreat_forge_generator PRIVATE retreat_forge_run nlohmann_json::nlohmann_json)
    retreat_add_test(retreat_forge_disk tests/disk_test.cpp tests/create_test.cpp)
    target_include_directories(retreat_forge_disk_test PRIVATE src)
    target_link_libraries(retreat_forge_disk_test PRIVATE nlohmann_json::nlohmann_json)
endif()
