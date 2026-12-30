cmake_minimum_required(VERSION 3.20)
# KAMO on GBARecomp: the statically recompiled game linked to the GBARecomp runtime.
#
# Generated inputs come from the player's own ROM and are never committed:
#   KAMO_GENERATED_DIR   output of `gbarecomp build --rom <rom>` (its generated/ folder)
# KAMO needs no BIOS: the runtime boots the cartridge directly and services BIOS calls
# natively. KAMO_WITH_BIOS=ON links a recompiled retail BIOS instead (development only):
#   KAMO_BIOS_DIR        output of `gba_recompile --bios <bios> --config bios/gba_bios.toml`
project(KAMORecomp VERSION 1.2.3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(KAMO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(KAMO_GBARECOMP_DIR "${KAMO_ROOT}/external/gbarecomp" CACHE PATH "GBARecomp checkout")
set(KAMO_GENERATED_DIR "${KAMO_ROOT}/generated/b8kp/generated" CACHE PATH "Recompiled cartridge sources")
set(KAMO_BIOS_DIR "${KAMO_ROOT}/generated/bios" CACHE PATH "Recompiled BIOS sources")
set(KAMO_RECOMP_UI_DIR "${KAMO_ROOT}/external/recomp-ui" CACHE PATH "recomp-ui checkout (launcher and online lobby)")

if(NOT EXISTS "${KAMO_GENERATED_DIR}/dispatch_table.cpp")
    message(FATAL_ERROR "No recompiled game in ${KAMO_GENERATED_DIR}. See recomp/README.md.")
endif()
option(KAMO_WITH_BIOS "Link a recompiled retail BIOS (players then need their BIOS dump)" OFF)
if(KAMO_WITH_BIOS AND NOT EXISTS "${KAMO_BIOS_DIR}/bios_recompiled.cpp")
    message(FATAL_ERROR "No recompiled BIOS in ${KAMO_BIOS_DIR}. See recomp/README.md.")
endif()

# Small KAMO changes to the vendored copies in external/, kept as patches in recomp/patches
# (gbarecomp-*.patch, recomp-ui-*.patch, recomp-net-*.patch) and applied to each checkout once,
# in order. The patches form a series: a later one may change lines next to an earlier one, so
# that earlier one no longer reverse-applies on its own. The newest patch that reverse-applies
# marks how far the series is applied; only the patches after it are applied.
find_package(Git REQUIRED)
function(kamo_apply_patches prefix checkout)
    file(GLOB patches "${CMAKE_CURRENT_SOURCE_DIR}/patches/${prefix}-*.patch")
    list(SORT patches)
    list(LENGTH patches count)
    set(first 0)
    set(index ${count})
    while(index GREATER 0)
        math(EXPR index "${index} - 1")
        list(GET patches ${index} patch)
        execute_process(COMMAND "${GIT_EXECUTABLE}" apply --reverse --check "${patch}"
            WORKING_DIRECTORY "${checkout}" RESULT_VARIABLE applied OUTPUT_QUIET ERROR_QUIET)
        if(applied EQUAL 0)
            math(EXPR first "${index} + 1")
            break()
        endif()
    endwhile()
    set(index ${first})
    while(index LESS count)
        list(GET patches ${index} patch)
        execute_process(COMMAND "${GIT_EXECUTABLE}" apply "${patch}"
            WORKING_DIRECTORY "${checkout}" RESULT_VARIABLE failed)
        if(NOT failed EQUAL 0)
            message(FATAL_ERROR "Cannot apply ${patch} to ${checkout}")
        endif()
        message(STATUS "KAMO: applied ${patch}")
        math(EXPR index "${index} + 1")
    endwhile()
endfunction()
kamo_apply_patches(gbarecomp "${KAMO_GBARECOMP_DIR}")
kamo_apply_patches(recomp-ui "${KAMO_RECOMP_UI_DIR}")
# recomp-net is vendored inside GBARecomp; its patches go to that nested copy.
kamo_apply_patches(recomp-net "${KAMO_GBARECOMP_DIR}/external/recomp-net")

if(KAMO_WITH_BIOS)
    set(GBARECOMP_GENERATED_BIOS_DIR "${KAMO_BIOS_DIR}" CACHE PATH "" FORCE)
else()
    # An empty directory: GBARecomp then links no BIOS code and boots without a BIOS.
    set(GBARECOMP_GENERATED_BIOS_DIR "${CMAKE_BINARY_DIR}/no-bios" CACHE PATH "" FORCE)
endif()
set(GBARECOMP_NETPLAY ON CACHE BOOL "" FORCE)
# Host relay over ICE: rooms connect every guest to the host through the router (STUN hole
# punching) with no port to open or map. recomp-net builds libjuice (MPL-2.0, unmodified) into
# itself; the lobby then runs every online room that way (gbarecomp-0012-ice-host-relay).
set(RNET_ENABLE_ICE ON CACHE BOOL "" FORCE)
set(RNET_ICE_BUNDLE_STATIC ON CACHE BOOL "" FORCE)
# The HQ2x/HQ3x/HQ4x image filters: GBARecomp's optional hqx library (LGPL-2.1-or-later), built
# as the separate, replaceable gbarecomp-hqx.dll.
set(GBARECOMP_ENABLE_HQ2X ON CACHE BOOL "" FORCE)
set(GBARECOMP_RUNTIME_UI_ROOT "${KAMO_RECOMP_UI_DIR}" CACHE PATH "" FORCE)
if(WIN32 AND MINGW)
    # SDL2 and the DLLs next to KAMO.exe come from the toolchain that compiles it (MSYS2's UCRT64,
    # see README.md), not from the MSYS2 folder GBARecomp names by default.
    get_filename_component(KAMO_MINGW_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    get_filename_component(KAMO_MINGW_PREFIX "${KAMO_MINGW_BIN}" DIRECTORY)
    set(GBARECOMP_MINGW_PREFIX_UNIX "${KAMO_MINGW_PREFIX}" CACHE PATH "MSYS2 environment with SDL2")
    set(GBARECOMP_MINGW_RUNTIME_BIN "${KAMO_MINGW_BIN}" CACHE PATH "Folder with the MinGW runtime DLLs")
endif()
add_subdirectory("${KAMO_GBARECOMP_DIR}" gbarecomp EXCLUDE_FROM_ALL)
if(NOT TARGET gbarecomp_hqx)
    message(FATAL_ERROR "GBARecomp did not build its HQx library (GBARECOMP_ENABLE_HQ2X needs SDL2).")
endif()
# The in-game menu offers "Back to main menu" (patch gbarecomp-0003-back-to-menu.patch).
target_compile_definitions(gbarecomp_runtime PRIVATE KAMO_BACK_TO_MENU=1)

# The recompiled cartridge, compiled once and shared by the game and its test tools.
file(GLOB KAMO_SHARDS CONFIGURE_DEPENDS "${KAMO_GENERATED_DIR}/recompiled_*.cpp")
add_library(kamo_generated STATIC ${KAMO_SHARDS} "${KAMO_GENERATED_DIR}/dispatch_table.cpp")
target_include_directories(kamo_generated PRIVATE
    "${KAMO_GENERATED_DIR}"
    $<TARGET_PROPERTY:gbarecomp_runtime,INTERFACE_INCLUDE_DIRECTORIES>
    "${KAMO_GBARECOMP_DIR}/src/armv4t")
target_compile_definitions(kamo_generated PRIVATE
    $<TARGET_PROPERTY:gbarecomp_runtime,INTERFACE_COMPILE_DEFINITIONS>)

# Almost all of KAMO.exe is this code. With GCC on Windows -Os makes KAMO.exe a quarter smaller than
# -O3 for 1-2% more time a frame alone and 4-5% with four consoles; elsewhere it is not measured.
# -DKAMO_GENERATED_OPT=<option> tries another one.
if(NOT DEFINED KAMO_GENERATED_OPT AND WIN32)
    set(KAMO_GENERATED_OPT "-Os")
endif()
if(KAMO_GENERATED_OPT)
    target_compile_options(kamo_generated PRIVATE ${KAMO_GENERATED_OPT})
endif()

set(KAMO_INCLUDES
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${KAMO_GBARECOMP_DIR}/src/armv4t"
    "${KAMO_GBARECOMP_DIR}/src/runtime"
    "${KAMO_GBARECOMP_DIR}/src/gba")

# KAMO.exe on desktop; Android loads libmain.so and its SDL_main entry instead.
if(ANDROID)
    add_library(main SHARED src/main.cpp src/kamo_game.cpp)
else()
    add_executable(KAMO src/main.cpp src/kamo_game.cpp)
endif()
set(KAMO_ANDROID_TARGET main)
if(NOT ANDROID)
    set(KAMO_ANDROID_TARGET KAMO)
endif()
target_compile_definitions(${KAMO_ANDROID_TARGET} PRIVATE KAMO_VERSION="${PROJECT_VERSION}")
target_include_directories(${KAMO_ANDROID_TARGET} PRIVATE
    "${KAMO_RECOMP_UI_DIR}/src"
    "${KAMO_RECOMP_UI_DIR}/src/third_party"
    "${KAMO_RECOMP_UI_DIR}/src/third_party/imgui"
    "${KAMO_RECOMP_UI_DIR}/src/third_party/imgui/backends")
if(WIN32)
    target_link_libraries(${KAMO_ANDROID_TARGET} PRIVATE winhttp bcrypt ws2_32 opengl32 dxgi)
    # A window application: Windows opens no console window next to the game. main() still
    # runs (MinGW's WinMain calls it); a terminal that starts KAMO still gets its messages.
    set_target_properties(${KAMO_ANDROID_TARGET} PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
target_include_directories(${KAMO_ANDROID_TARGET} PRIVATE ${KAMO_INCLUDES})
target_link_gbarecomp_runtime_stack(${KAMO_ANDROID_TARGET} kamo_generated gbarecomp_netplay)
gbarecomp_target_netplay_identity(${KAMO_ANDROID_TARGET} "${CMAKE_CURRENT_SOURCE_DIR}" "${KAMO_GENERATED_DIR}")
if(NOT ANDROID)
    gbarecomp_stage_mingw_runtime(${KAMO_ANDROID_TARGET})
endif()
# The view probe copies KAMO's compile definitions; give it at least one so the copy is not
# the "defines-NOTFOUND" placeholder.
target_compile_definitions(${KAMO_ANDROID_TARGET} PRIVATE KAMO_RECOMP=1)

if(NOT ANDROID)
    # KAMOViewProbe: runs 2-4 linked consoles headless from scripted input, optionally over
    # loopback netplay (see recomp/README.md). Built only on request.
    gbarecomp_target_netplay_view_probe(KAMO src/view_probe_adapter.cpp)
endif()
# Added after the probe copies KAMO's sources: the menu belongs to the game only.
target_sources(${KAMO_ANDROID_TARGET} PRIVATE src/kamo_frontend.cpp src/kamo_language.cpp src/kamo_language_fr.cpp
                            src/kamo_language_de.cpp src/kamo_settings.cpp src/kamo_update.cpp
                            src/kamo_controllers.cpp src/kamo_kirby.cpp src/kamo_game_menu.cpp
                            src/kamo_gpu.cpp src/kamo_graphics.cpp src/kamo_performance.cpp
                            src/kamo_recordings.cpp
                            src/kamo_widescreen.cpp)
if(ANDROID)
    target_sources(main PRIVATE src/kamo_android.cpp)
    # The performance test's program: named and placed like a library, the only files Android both
    # unpacks from an APK and lets the app run. It loads libmain.so itself.
    add_executable(kamo_performance src/kamo_performance_android.c)
    target_link_libraries(kamo_performance PRIVATE dl)
    set_target_properties(kamo_performance PROPERTIES OUTPUT_NAME libkamo_performance SUFFIX .so
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
    add_dependencies(kamo_performance main)
endif()
# HQ2x-HQ4x on desktop is the separate DLL. Android uses GBARecomp's bundled target until
# mobile HQ library packaging is separately verified.
if(NOT ANDROID)
    gbarecomp_stage_hq2x(KAMO)
    target_compile_definitions(KAMO PRIVATE "GBARECOMP_HQ2X_MODULE_NAME=\"$<TARGET_FILE_NAME:gbarecomp_hqx>\"")
endif()
if(WIN32)
    # Icon and version information (KAMO_VERSION comes from project()).
    configure_file(package/kamo.rc.in "${CMAKE_CURRENT_BINARY_DIR}/kamo.rc" @ONLY)
    target_sources(${KAMO_ANDROID_TARGET} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/kamo.rc")
endif()

# recomp-ui provides Dear ImGui, the lobby backend (rooms on the lobby server, Discord sign-in)
# and the in-game menu. KAMO draws its own menu with them (src/kamo_frontend.cpp) and does not
# show recomp-ui's launcher window.
# GBARecomp includes recomp_ui.cmake in its own directory scope; include it here as well so the
# asset tables it defines are visible to this target.
set(RECOMP_UI_ROOT "${KAMO_RECOMP_UI_DIR}")
include("${KAMO_RECOMP_UI_DIR}/recomp_ui.cmake")
if(NOT WIN32)
    # Off Windows recomp-ui links FreeType (and HarfBuzz) when it finds them, for colour emoji
    # in its launcher's chat. KAMO never shows that launcher, so its macOS and Linux builds do
    # without them.
    set(CMAKE_DISABLE_FIND_PACKAGE_Freetype TRUE)
endif()
recomp_target_launcher_ui(${KAMO_ANDROID_TARGET} CONSOLE gba)
if(NOT ANDROID)
    # The runtime's in-game menu also lives in recomp-ui, so the probe needs it too.
    recomp_target_launcher_ui(KAMOViewProbe CONSOLE gba)
endif()
# The lobby backend (gbarecomp_target_netplay_launcher() would also add an engine self-test that
# links the game executable, which CMake refuses).
recomp_target_launcher_netplay(${KAMO_ANDROID_TARGET})
# recomp-ui builds its 2-4 seat LAN room when recomp_net/lan_room.h exists (recomp-net-0002), and
# the menu then asks for those seats (gbarecomp-0008). Both check with __has_include, which records
# no dependency on a missing header: rebuild both when it appears, or an older build tree keeps a
# backend without the LAN room and online play cannot start.
set(KAMO_LAN_ROOM_H "${KAMO_GBARECOMP_DIR}/external/recomp-net/include/recomp_net/lan_room.h")
if(EXISTS "${KAMO_LAN_ROOM_H}")
    set_source_files_properties("${KAMO_RECOMP_UI_DIR}/src/netplay/recomp_netplay_host.c"
        src/kamo_frontend.cpp PROPERTIES OBJECT_DEPENDS "${KAMO_LAN_ROOM_H}")
endif()

# recomp-ui requests C++17 for its targets and its sources rely on it (u8string returning
# std::string); GBARecomp's runtime headers need C++20. Keep the game at C++20 and build
# only recomp-ui's own C++ sources as C++17.
set(KAMO_SOURCE_TARGETS ${KAMO_ANDROID_TARGET})
if(NOT ANDROID)
    list(APPEND KAMO_SOURCE_TARGETS KAMOViewProbe)
endif()
foreach(kamo_target IN LISTS KAMO_SOURCE_TARGETS)
    set_target_properties(${kamo_target} PROPERTIES CXX_STANDARD 20)
    get_target_property(kamo_sources ${kamo_target} SOURCES)
    foreach(kamo_source IN LISTS kamo_sources)
        if(kamo_source MATCHES "recomp-ui/src/.*\\.cpp$")
            set_source_files_properties(${kamo_source} TARGET_DIRECTORY ${kamo_target}
                PROPERTIES COMPILE_OPTIONS "-std=gnu++17")
        endif()
    endforeach()
endforeach()

# The menu's logo, pixel art and window icon, next to the desktop executable.
if(NOT ANDROID)
add_custom_command(TARGET KAMO POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:KAMO>/assets/kamo"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${KAMO_ROOT}/assets/logo/kamo-logo.png"
            "$<TARGET_FILE_DIR:KAMO>/assets/kamo/logo.png"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${KAMO_ROOT}/assets/icon/kamo-icon.png"
            "$<TARGET_FILE_DIR:KAMO>/assets/kamo/icon.png"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${KAMO_ROOT}/assets/menu"
            "$<TARGET_FILE_DIR:KAMO>/assets/kamo/menu")
endif()
# Last, when the other DLLs are in place: the ones they need themselves, SDL3.dll above all.
if(WIN32 AND MINGW AND NOT GBARECOMP_STATIC_RELEASE)
    add_custom_command(TARGET KAMO POST_BUILD
        COMMAND "${CMAKE_COMMAND}" "-DDEST=$<TARGET_FILE_DIR:KAMO>" "-DBIN=${GBARECOMP_MINGW_RUNTIME_BIN}"
                "-DOBJDUMP=${CMAKE_OBJDUMP}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/stage_windows_dlls.cmake"
        VERBATIM)
endif()
