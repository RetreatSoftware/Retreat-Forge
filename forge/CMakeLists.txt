cmake_minimum_required(VERSION 3.30...4.1)
project(retreat_forge LANGUAGES CXX)

option(RETREAT_SANITIZE "Build with AddressSanitizer and UBSan (native only)" OFF)

include(retreat_deps.cmake)

enable_testing()
find_package(GTest CONFIG REQUIRED)

# Every library folder is one `retreat_forge_<part>/` with its own CMakeLists.txt, found by glob (not a list) so that
# tasks running at once never edit the same line; targets link each other by name, so order is irrelevant.
file(GLOB retreat_library_lists CONFIGURE_DEPENDS LIST_DIRECTORIES false
    RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/retreat_forge_*/CMakeLists.txt")
list(SORT retreat_library_lists)
foreach(library_list IN LISTS retreat_library_lists)
    get_filename_component(library_folder "${library_list}" DIRECTORY)
    add_subdirectory(${library_folder})
endforeach()
