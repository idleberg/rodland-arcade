cmake_minimum_required(VERSION 3.24)
# before project(): else the binary needs the build machine's macOS. 11 is
# Apple Silicon's first. FORCE only over an empty one; a -D one stays.
if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
endif()
project(rodland C CXX)

# Release unless asked otherwise (ADR 0006).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# MSVC's runtime goes in the binary: else players need its redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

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
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  add_compile_options(/W4)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  # -fno-common, as GCC and LLVM clang default to: else Apple's linker warns
  # over the alignment of big tentative arrays (mem, Musashi's jump table)
  add_compile_options(-Wall -Wextra -Wpedantic -fno-common)
endif()

# The romset loader: the port reads the romset at launch (ADR 0002), and
# the extract tool writes it out for the RE tools.
add_library(romset STATIC src/romset.c)
target_include_directories(romset PUBLIC src)
target_link_libraries(romset PUBLIC SDL3::SDL3-static PRIVATE miniz)

# The translated game, on flat memory (ADR 0003).
add_library(game STATIC src/game.c src/boot.c src/vblank.c
  src/sound.c src/soundprog.c src/soundtrack.c src/attract.c src/session.c src/round.c src/players.c src/collisions.c src/objects.c src/bosses.c src/bosses2.c src/enemies.c
  src/video.c)
target_include_directories(game PUBLIC src)

# Netplay's transport (ADR 0014). No SDL, so its test links it alone.
add_library(net STATIC src/net.c)
target_include_directories(net PUBLIC src)
if(WIN32)
  target_link_libraries(net PUBLIC ws2_32)
endif()

# The shell (ADR 0012), around the game on either host.
set(RODLAND_VERSION 0 CACHE STRING "The release's, for the macOS app and for netplay")
# What rodland and rodland_dev change in the game (ADR 0001). The tests set it for themselves.
option(RODLAND_NO_SLOWDOWN "Give the game the time it needs in each frame, so it never slows down" ON)
option(RODLAND_FAST_TRANSITION
  "Run fades, and the scenes where nobody can play, twice as fast, and let button 1 skip the EXTRA bonus's picture"
  ON)
option(RODLAND_STEADY_ENEMIES "Give enemies one speed all through a round" ON)
# Two builds that differ in them would drift apart, so what's off is in the version that netplay
# compares: "1.2 slowdown" has the slowdown. The words are short, as it has to fit in 31 characters
# with all of them (shell.c).
set(NET_VERSION "${RODLAND_VERSION}")
if(NOT RODLAND_NO_SLOWDOWN)
  string(APPEND NET_VERSION " slowdown")
endif()
if(NOT RODLAND_FAST_TRANSITION)
  string(APPEND NET_VERSION " scroll")
endif()
if(NOT RODLAND_STEADY_ENEMIES)
  string(APPEND NET_VERSION " pace")
endif()
add_library(shell STATIC src/shell.c src/config.c src/audio.c)
target_include_directories(shell PUBLIC src)
target_compile_definitions(shell PUBLIC RODLAND_VERSION="${NET_VERSION}"
  RODLAND_NO_SLOWDOWN=$<BOOL:${RODLAND_NO_SLOWDOWN}>
  RODLAND_FAST_TRANSITION=$<BOOL:${RODLAND_FAST_TRANSITION}>
  RODLAND_STEADY_ENEMIES=$<BOOL:${RODLAND_STEADY_ENEMIES}>)
target_link_libraries(shell PUBLIC game romset net PRIVATE chips)

add_executable(extract tools/extract.c)
target_link_libraries(extract PRIVATE romset)

# Musashi (ADR 0005, 0009), for the differential tests, the hybrid dev build
# and the tools; nothing that ships links it. Upstream has no tags, so it's
# pinned to a commit.
FetchContent_Declare(musashi
  URL https://github.com/kstenerud/Musashi/archive/313ebf1bd9f4d0d93341eb5ce21fd8a119e9dbdd.tar.gz
  URL_HASH SHA256=8bed9e28e7e5377256d41aff80a99c9e917a24e7392d9219e1c45c40ad4000e5)
FetchContent_MakeAvailable(musashi)
add_executable(m68kmake ${musashi_SOURCE_DIR}/m68kmake.c)
set(MUSASHI_GEN ${CMAKE_BINARY_DIR}/musashi)
file(MAKE_DIRECTORY ${MUSASHI_GEN})
add_custom_command(OUTPUT ${MUSASHI_GEN}/m68kops.c ${MUSASHI_GEN}/m68kops.h
  COMMAND m68kmake ${MUSASHI_GEN} ${musashi_SOURCE_DIR}/m68k_in.c
  DEPENDS m68kmake ${musashi_SOURCE_DIR}/m68k_in.c)
add_library(musashi STATIC ${musashi_SOURCE_DIR}/m68kcpu.c ${MUSASHI_GEN}/m68kops.c
  ${musashi_SOURCE_DIR}/m68kdasm.c ${musashi_SOURCE_DIR}/softfloat/softfloat.c)
target_include_directories(musashi SYSTEM PUBLIC ${musashi_SOURCE_DIR} ${MUSASHI_GEN})
# Musashi's own warnings aren't ours to fix
if(MSVC)
  target_compile_options(m68kmake PRIVATE /w)
  target_compile_options(musashi PRIVATE /w)
else()
  target_compile_options(m68kmake PRIVATE -w)
  target_compile_options(musashi PRIVATE -w)
  target_link_libraries(musashi PUBLIC m)
endif()
# m68k_execute setjmps for bus errors on every call, and Apple's setjmp saves
# the signal mask, two syscalls per instruction: 4 times slower hybrid
if(APPLE)
  target_compile_definitions(musashi PRIVATE setjmp=_setjmp longjmp=_longjmp)
endif()

add_executable(dis tools/dis.c)
target_link_libraries(dis PRIVATE musashi)

# MAME-matched cycles (ADR 0008), the block-charge generator, the hybrid dev
# build (ADR 0009) and the parity runner. Never shipped.
add_library(timing STATIC src/timing.c)
target_include_directories(timing PUBLIC src)
target_link_libraries(timing PUBLIC musashi)
add_executable(charges tools/charges.c)
target_link_libraries(charges PRIVATE timing)
add_executable(coverage tools/coverage.c)
target_link_libraries(coverage PRIVATE timing)

# ymfm, MAME's YM2151, behind our C interface: the only C++ here. Upstream has no
# tags or build files, so it's pinned to a commit and only its OPM is built.
FetchContent_Declare(ymfm
  URL https://github.com/aaronsgiles/ymfm/archive/7c14828549bcfc0fde5347aa32518eb25386d68b.tar.gz
  URL_HASH SHA256=d7d4d005bbf0b26ee00eae20609db08b5775e9071e1f47e79e1f1d0d53e10460)
FetchContent_MakeAvailable(ymfm)
add_library(ymfm STATIC ${ymfm_SOURCE_DIR}/src/ymfm_opm.cpp)
target_include_directories(ymfm SYSTEM PUBLIC ${ymfm_SOURCE_DIR}/src)
if(MSVC)
  target_compile_options(ymfm PRIVATE /w)
else()
  target_compile_options(ymfm PRIVATE -w)
endif()
add_library(ym STATIC src/ym.cpp)
target_include_directories(ym PUBLIC src)
target_link_libraries(ym PRIVATE ymfm)
# The sound chips' audio. The OKIs are our own C, from MAME's.
add_library(chips STATIC src/chips.c src/oki.c)
target_include_directories(chips PUBLIC src)
target_link_libraries(chips PRIVATE ym)
add_library(cover STATIC src/cover.c)
target_include_directories(cover PUBLIC src)
# The two hosts (src/host.h). A program links one: the hybrid, or the release build's, which is
# all C.
add_library(hybrid STATIC src/hybrid.c src/soundcpu.c)
target_link_libraries(hybrid PUBLIC game timing romset chips PRIVATE ym cover)
add_library(release STATIC src/release.c src/soundcpu.c)
target_link_libraries(release PUBLIC game romset chips PRIVATE ym)

# The game in a window: dev play, on the hybrid, and rodland, which is what ships.
add_executable(rodland_dev src/main.c)
target_link_libraries(rodland_dev PRIVATE shell hybrid)
add_executable(rodland WIN32 MACOSX_BUNDLE src/main.c)
target_link_libraries(rodland PRIVATE shell release)

# What a release's archives hold (.github/workflows/release.yml). The app has the notices inside
# too, so that they travel with it.
set(NOTICES THIRD-PARTY-NOTICES.txt LICENSE.md)
if(APPLE)
  target_sources(rodland PRIVATE ${NOTICES})
  set_source_files_properties(${NOTICES} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(rodland PROPERTIES OUTPUT_NAME Rod-Land
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/src/Info.plist.in)
endif()
install(TARGETS rodland RUNTIME DESTINATION . BUNDLE DESTINATION .)
install(FILES ${NOTICES} DESTINATION .)

# miniz, for the zips the romset loader reads, and for the packed reference that
# capture writes and parity reads (ADR 0007). The release zip is the amalgamated
# miniz.c with no build files.
FetchContent_Declare(miniz
  URL https://github.com/richgel999/miniz/releases/download/3.1.2/miniz-3.1.2.zip
  URL_HASH SHA256=f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a)
FetchContent_MakeAvailable(miniz)
add_library(miniz STATIC ${miniz_SOURCE_DIR}/miniz.c)
target_include_directories(miniz SYSTEM PUBLIC ${miniz_SOURCE_DIR})
if(MSVC)
  target_compile_options(miniz PRIVATE /w)
else()
  target_compile_options(miniz PRIVATE -w)
endif()
add_library(ref STATIC tools/ref.c)
target_include_directories(ref PUBLIC tools)
target_link_libraries(ref PRIVATE miniz)
add_executable(pack tools/pack.c)
target_link_libraries(pack PRIVATE ref)
add_executable(parity tools/parity.c)
target_link_libraries(parity PRIVATE hybrid romset ref)

enable_testing()
add_executable(test_smoke tests/test_smoke.c)
add_test(NAME smoke COMMAND test_smoke)
add_executable(test_romset tests/test_romset.c)
target_link_libraries(test_romset PRIVATE romset miniz)
add_test(NAME romset COMMAND test_romset)
add_test(NAME romset_data COMMAND test_romset data)
# 77: no RODLAND_ROMSET, as in CI (ADR 0002)
set_tests_properties(romset_data PROPERTIES SKIP_RETURN_CODE 77)
add_executable(test_timing tests/test_timing.c)
target_link_libraries(test_timing PRIVATE timing)
add_test(NAME timing COMMAND test_timing)
add_executable(test_ym tests/test_ym.c)
target_link_libraries(test_ym PRIVATE ym)
add_test(NAME ym COMMAND test_ym)
add_executable(test_chips tests/test_chips.c)
target_link_libraries(test_chips PRIVATE chips)
add_test(NAME chips COMMAND test_chips)
foreach(host hybrid release)
  add_executable(test_host_${host} tests/test_host.c)
  target_link_libraries(test_host_${host} PRIVATE ${host})
  add_test(NAME ${host}_data COMMAND test_host_${host})
  set_tests_properties(${host}_data PROPERTIES SKIP_RETURN_CODE 77)
endforeach()
add_executable(frames_hybrid tests/test_release.c)
target_link_libraries(frames_hybrid PRIVATE hybrid)
add_executable(test_release tests/test_release.c)
target_link_libraries(test_release PRIVATE release)
foreach(run attract smoke freeplay episode1 episode2 game played played2)
  set(log ${CMAKE_SOURCE_DIR}/tests/fixtures/${run}.log)
  if(run MATCHES "^(game|played2?)$") # no log: one that goes on to the ending
    set(log ${run})
  endif()
  add_test(NAME release_${run} COMMAND test_release ${log} $<TARGET_FILE:frames_hybrid>)
  set_tests_properties(release_${run} PROPERTIES SKIP_RETURN_CODE 77 PROCESSORS 2)
endforeach()
add_executable(test_net tests/test_net.c)
target_link_libraries(test_net PRIVATE net)
add_test(NAME net COMMAND test_net)
add_executable(test_shell tests/test_shell.c)
target_link_libraries(test_shell PRIVATE shell release)
add_test(NAME shell COMMAND test_shell)
# a menu that never closes waits for ever
set_tests_properties(shell PROPERTIES TIMEOUT 120)
add_test(NAME shell_data COMMAND test_shell data)
set_tests_properties(shell_data PROPERTIES SKIP_RETURN_CODE 77)
# in a folder of their own, so nothing else saves its scores there
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/hiscores)
add_test(NAME hiscores_data COMMAND test_shell hiscores WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/hiscores)
set_tests_properties(hiscores_data PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
# two of them play each other, in a folder of their own for the logs
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/netplay)
add_test(NAME netplay_data COMMAND test_shell host WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/netplay)
# ...and the log is replayed, as after a desync
set_tests_properties(netplay_data PROPERTIES SKIP_RETURN_CODE 77 PROCESSORS 2 TIMEOUT 120
  FIXTURES_SETUP session)
add_test(NAME release_netplay COMMAND test_release ${CMAKE_BINARY_DIR}/netplay/net-host.log
  $<TARGET_FILE:frames_hybrid>)
set_tests_properties(release_netplay PROPERTIES SKIP_RETURN_CODE 77 PROCESSORS 2
  FIXTURES_REQUIRED session)
# the dev build: on Windows the other one has no console to write to
add_test(NAME usage COMMAND rodland_dev --host --delay 31)
set_tests_properties(usage PROPERTIES PASS_REGULAR_EXPRESSION "usage: rodland" TIMEOUT 30)
add_executable(test_ref tests/test_ref.c)
target_link_libraries(test_ref PRIVATE ref miniz)
add_test(NAME ref COMMAND test_ref $<TARGET_FILE:pack>)
add_executable(test_diff tests/test_diff.c)
target_link_libraries(test_diff PRIVATE game romset timing cover)
add_executable(test_sound tests/test_sound.c)
target_link_libraries(test_sound PRIVATE game romset timing ym cover)
add_test(NAME sound_data COMMAND test_sound)
set_tests_properties(sound_data PROPERTIES SKIP_RETURN_CODE 77)
foreach(group boot attract session round players collisions objects boss1 boss2 boss3 boss4 boss5 boss6 boss7 tank alarms robots brain orbs enemies)
  add_test(NAME diff_${group} COMMAND test_diff ${group})
  set_tests_properties(diff_${group} PROPERTIES SKIP_RETURN_CODE 77)
endforeach()
add_test(NAME parity COMMAND parity tests/fixtures/attract.log work/ref/attract
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
set_tests_properties(parity PROPERTIES SKIP_RETURN_CODE 77)
