cmake_minimum_required(VERSION 3.20)
project(kh1coop C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Static CRT so the DLL needs no VC++ redistributable on the friend's PC.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# MinHook (BSD-2-Clause, github.com/TsudaKageyu/minhook): inline function hooks.
include(FetchContent)
FetchContent_Declare(minhook
    GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
    GIT_TAG v1.3.4)
FetchContent_GetProperties(minhook)
if(NOT minhook_POPULATED)
    FetchContent_Populate(minhook)
endif()
add_library(minhook_lib STATIC
    ${minhook_SOURCE_DIR}/src/buffer.c
    ${minhook_SOURCE_DIR}/src/hook.c
    ${minhook_SOURCE_DIR}/src/trampoline.c
    ${minhook_SOURCE_DIR}/src/hde/hde64.c)
target_include_directories(minhook_lib PUBLIC ${minhook_SOURCE_DIR}/include)

# src/dll holds what came from the KH2 mod (join-code check, Steam connection): copies of our own, changed here only.
add_library(kh1coop SHARED src/kh1/kh1_main.cpp src/kh1/kh1_link.cpp src/kh1/kh1_partner.cpp src/kh1/kh1_riku.cpp
    src/kh1/kh1_roam.cpp src/kh1/kh1_save.cpp src/kh1/kh1_pause.cpp src/kh1/kh1_story.cpp src/kh1/kh1_fight.cpp src/kh1/kh1_cast.cpp src/kh1/kh1_limit.cpp src/kh1/kh1_summon.cpp src/kh1/kh1_drops.cpp src/kh1/kh1_shop.cpp src/kh1/kh1_config.cpp src/kh1/kh1_title.cpp src/kh1/kh1_over.cpp src/kh1/kh1_down.cpp src/kh1/kh1_float.cpp src/kh1/kh1_grab.cpp src/kh1/kh1_prey.cpp src/kh1/kh1_tag.cpp src/kh1/kh1_menu.cpp src/kh1/kh1_sound.cpp src/kh1/kh1_voice.cpp src/kh1/kh1_gummi.cpp src/kh1/kh1_blade.cpp src/kh1/kh1_gear.cpp src/kh1/kh1_target.cpp src/kh1/kh1_gauge.cpp src/kh1/kh1_face.cpp src/kh1/kh1_steam.cpp src/kh1/kh1_diag.cpp
    src/kh1/kh1_watch.cpp src/kh1/kh1_screen.cpp src/kh1/kh1_background.cpp src/dll/steam_link.cpp)
target_link_libraries(kh1coop PRIVATE ws2_32 bcrypt minhook_lib)
target_compile_definitions(kh1coop PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE
    KH2COOP_STEAM_STATUS="KH1 Co-op: hosting" KH2COOP_STEAM_CONNECT="+kh1coop")
target_compile_options(kh1coop PRIVATE /W4 /permissive- /Zi)
target_link_options(kh1coop PRIVATE /DEBUG /OPT:REF /OPT:ICF /PDBALTPATH:kh1coop.pdb)
# No game needed, exit 0 = PASS: the join code and session key; what the two games tell each other.
add_executable(link_key_test tests/link_key_test.cpp)
target_compile_options(link_key_test PRIVATE /W4 /permissive-)
target_compile_definitions(link_key_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(link_key_test PRIVATE bcrypt)
add_executable(kh1_proto_test tests/kh1_proto_test.cpp)
target_compile_options(kh1_proto_test PRIVATE /W4 /permissive-)
add_executable(kh1_story_test tests/kh1_story_test.cpp)
add_executable(kh1_gear_test tests/kh1_gear_test.cpp)
target_compile_options(kh1_gear_test PRIVATE /W4 /permissive-)
add_executable(kh1_fight_test tests/kh1_fight_test.cpp)
add_executable(kh1_drops_test tests/kh1_drops_test.cpp)
add_executable(kh1_face_test tests/kh1_face_test.cpp)
target_compile_options(kh1_face_test PRIVATE /W4 /permissive-)
target_compile_definitions(kh1_face_test PRIVATE NOMINMAX)
add_executable(kh1_riku_test tests/kh1_riku_test.cpp)
target_compile_options(kh1_riku_test PRIVATE /W4 /permissive-)
target_compile_definitions(kh1_riku_test PRIVATE NOMINMAX)
add_executable(kh1_title_test tests/kh1_title_test.cpp)
target_compile_options(kh1_title_test PRIVATE /W4 /permissive-)
target_compile_definitions(kh1_title_test PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
add_executable(kh1_steam_test tests/kh1_steam_test.cpp src/kh1/kh1_steam.cpp)
target_compile_options(kh1_steam_test PRIVATE /W4 /permissive-)
target_compile_definitions(kh1_steam_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
add_executable(kh1_screen_test tests/kh1_screen_test.cpp)
target_compile_definitions(kh1_screen_test PRIVATE NOMINMAX UNICODE)
target_link_libraries(kh1_screen_test PRIVATE gdi32 user32)
# A friend who isn't there, for a real game on this PC.
add_executable(kh1_friend tests/kh1_friend.cpp)
target_compile_definitions(kh1_friend PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_libraries(kh1_friend PRIVATE ws2_32 bcrypt)
# kh1coop.dll against KH1's real code, without starting the game (needs the player's own exe and extracted files).
add_executable(kh1_harness tests/kh1_harness.cpp)
target_compile_options(kh1_harness PRIVATE /W4 /permissive-)
target_compile_definitions(kh1_harness PRIVATE NOMINMAX)
# The shared drops and chests on KH1's real code: one program that is both players in turn, no network.
add_executable(kh1_drops_game tests/kh1_drops_game.cpp src/kh1/kh1_drops.cpp src/kh1/kh1_shop.cpp src/kh1/kh1_config.cpp src/kh1/kh1_title.cpp src/kh1/kh1_over.cpp)
target_compile_definitions(kh1_drops_game PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(kh1_drops_game PRIVATE minhook_lib)
