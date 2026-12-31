cmake_minimum_required(VERSION 3.20)
project(uya_arena_overhaul LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(OpenRACMod 1.20 REQUIRED)
openrac_add_mod(uya_arena_overhaul
    MANIFEST openrac-mod.json
    SOURCES src/uya_core.cpp src/plugin_main.cpp
)
target_include_directories(uya_arena_overhaul PRIVATE src)

# Release builds exclude automated test scripts, god mode and the developer menu.
option(UYA_ARENA_DEV_HARNESS "Build with the developer test harness and developer menu" OFF)
if(UYA_ARENA_DEV_HARNESS)
    target_compile_definitions(uya_arena_overhaul PRIVATE UYA_ARENA_DEV_HARNESS=1)
else()
    target_compile_definitions(uya_arena_overhaul PRIVATE UYA_ARENA_DEV_HARNESS=0)
endif()
