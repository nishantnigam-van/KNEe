cmake_minimum_required(VERSION 3.16...4.5)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

project(KNEe
    VERSION
        0.1
    DESCRIPTION
        "Teminal file-system Editor"
    LANGUAGES
        CXX
)

include(FetchContent)

FetchContent_Declare(ftxui
  GIT_REPOSITORY https://github.com/ArthurSonzogni/ftxui
  GIT_TAG v7.0.3
)
FetchContent_MakeAvailable(ftxui)
FetchContent_Declare(
    tomlplusplus
    GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
    GIT_TAG v3.5.3
)
FetchContent_MakeAvailable(tomlplusplus)

add_executable(knee)
target_sources(knee
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp


        ${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/virtual_menu.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/theme_manager.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/display_manager.cpp

        ${CMAKE_CURRENT_SOURCE_DIR}/src/backend/file_opener.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/backend/filesystem_ops.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/backend/input_manager.cpp
)
target_include_directories(knee
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/
        ${CMAKE_CURRENT_SOURCE_DIR}/src/frontend/
        ${CMAKE_CURRENT_SOURCE_DIR}/src/backend/
)
target_compile_features(knee
    PRIVATE
        cxx_std_23
)
target_compile_definitions(knee
    PRIVATE
        TOML_EXCEPTIONS=0
)
target_compile_options(knee
    PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall>
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Wextra>
        $<$<CXX_COMPILER_ID:GNU,Clang>:-Wconversion>
        $<$<CXX_COMPILER_ID:GNU,Clang>:-pedantic>
)
target_link_options(knee
    PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:-flto>
)
target_link_libraries(knee
    PRIVATE
        ftxui::ftxui
        tomlplusplus::tomlplusplus
)
