cmake_minimum_required(VERSION 3.20)
project(RollercoasterRevolution99 VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Include compiler flags
include(cmake/CompilerFlags.cmake)

# Find dependencies
include(cmake/FindSDL2.cmake)

# Platform specific configurations
if(EMSCRIPTEN)
    include(cmake/Emscripten.cmake)
elseif(ANDROID)
    include(cmake/Android.cmake)
elseif(APPLE AND iOS)
    include(cmake/iOS.cmake)
endif()

# Generate version header from template
set(RR99_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(RR99_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(RR99_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(RR99_VERSION_TWEAK 0)

# Get git commit hash if available
execute_process(
    COMMAND git log -1 --format=%h
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE RR99_GIT_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT RR99_GIT_COMMIT)
    set(RR99_GIT_COMMIT "unknown")
endif()

set(RR99_VERSION_STRING "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}")

configure_file(
    resources/version.h.in
    ${CMAKE_BINARY_DIR}/generated/version.h
    @ONLY
)

# Collect source files. CONFIGURE_DEPENDS re-runs the glob when files are added,
# so a fresh checkout never links against a stale file list.
file(GLOB_RECURSE LIB_SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
)
list(REMOVE_ITEM LIB_SOURCES "${CMAKE_SOURCE_DIR}/src/main.cpp")

add_library(rr99_core STATIC ${LIB_SOURCES})

target_include_directories(rr99_core PUBLIC
    src
    src/core
    src/db
    src/physics
    src/track
    src/game
    src/input
    src/audio
    src/render
    src/render/ui
    src/platform
    src/tools
    ${CMAKE_BINARY_DIR}/generated
)

target_link_libraries(rr99_core PUBLIC
    SDL2::SDL2
    SDL2::SDL2_image
    SDL2::SDL2_mixer
    SDL2::SDL2_ttf
    SQLite3::SQLite3
)

add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE rr99_core)

# Tests
option(RR99_BUILD_TESTS "Build the unit test suite" ON)

if(RR99_BUILD_TESTS)
    enable_testing()

    file(GLOB TEST_SOURCES CONFIGURE_DEPENDS
        "test/*.cpp"
    )

    add_executable(rr99_tests ${TEST_SOURCES})
    target_link_libraries(rr99_tests PRIVATE rr99_core)
    target_include_directories(rr99_tests PRIVATE test)
    target_compile_definitions(rr99_tests PRIVATE RR99_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

    add_test(NAME rr99_tests COMMAND rr99_tests)
endif()
