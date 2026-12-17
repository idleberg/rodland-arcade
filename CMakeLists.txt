cmake_minimum_required(VERSION 3.24)
# before project(): else the binary needs the build machine's macOS. 11 is
# Apple Silicon's first. FORCE only over an empty one; a -D one stays.
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
endif()
project(rodland C)

# Release unless asked otherwise (ADR 0006).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# SDL3, static, for the playable executable only. Fetched before our C
# standard and warning flags: SDL's warnings aren't ours to fix.
include(FetchContent)
FetchContent_Declare(SDL3
  URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-3.4.18.tar.gz
  URL_HASH SHA256=c4b08b950bd29d83caae0ab8d884298d27046a9d30700fb42841c50992665c90)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(SDL3)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(MSVC)
  add_compile_options(/W4)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# The romset loader: the port reads the romset at launch (ADR 0002), and
# the extract tool writes it out for the RE tools.
add_library(romset STATIC src/romset.c)
target_include_directories(romset PUBLIC src)
target_link_libraries(romset PUBLIC SDL3::SDL3-static)

add_executable(rodland src/main.c)
target_link_libraries(rodland PRIVATE SDL3::SDL3-static)

add_executable(extract tools/extract.c)
target_link_libraries(extract PRIVATE romset)

enable_testing()
add_executable(test_smoke tests/test_smoke.c)
add_test(NAME smoke COMMAND test_smoke)
add_executable(test_romset tests/test_romset.c)
target_link_libraries(test_romset PRIVATE romset)
add_test(NAME romset COMMAND test_romset)
add_test(NAME romset_data COMMAND test_romset data)
# 77: no RODLAND_ROMSET, as in CI (ADR 0002)
set_tests_properties(romset_data PROPERTIES SKIP_RETURN_CODE 77)
