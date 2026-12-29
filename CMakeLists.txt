# The recompiled game images and the SDK lookup live in cmake/ssf2t_guest_images.cmake.

cmake_minimum_required(VERSION 3.25)
project(ssf2t_hd_remix VERSION 0.70.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Where tools/codegen.ps1 unpacks the pinned SDK.
if(WIN32)
    set(_default_sdk "${CMAKE_CURRENT_SOURCE_DIR}/tools/rexglue/win-amd64")
else()
    set(_default_sdk "${CMAKE_CURRENT_SOURCE_DIR}/tools/rexglue/linux-amd64")
endif()
set(SSF2T_SDK_DIR "${_default_sdk}" CACHE PATH "ReXGlue SDK prefix")
list(APPEND CMAKE_PREFIX_PATH "${SSF2T_SDK_DIR}")

add_compile_options("$<$<CONFIG:Release>:-fmacro-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=.>")

option(SSF2T_MARQUEE_ONLY "Build the desktop launcher without generated game code" OFF)
include(cmake/ssf2t_guest_images.cmake)

# TRG Launcher: the fork kept in third_party/trg-launcher (see its FORK.md and LICENSE).
set(_trg_dir "${CMAKE_CURRENT_SOURCE_DIR}/third_party/trg-launcher")
if(NOT EXISTS "${_trg_dir}/CMakeLists.txt")
    message(FATAL_ERROR "TRG Launcher not found in third_party/trg-launcher")
endif()

# The launcher draws inside the runtime's own Dear ImGui frame, so it must use the ImGui compiled into rexruntime.
add_library(ssf2t_imgui INTERFACE)
target_link_libraries(ssf2t_imgui INTERFACE rex::runtime)
set(TRG_LAUNCHER_IMGUI_TARGET ssf2t_imgui CACHE STRING "" FORCE)
set(TRG_LAUNCHER_STANDALONE OFF CACHE BOOL "" FORCE)
set(TRG_LAUNCHER_BUILD_DEMO OFF CACHE BOOL "" FORCE)
set(TRG_LAUNCHER_FETCH_DEPS OFF CACHE BOOL "" FORCE)
add_subdirectory("${_trg_dir}" trg-launcher)
# Written for C++17: in C++20 and later u8string() is a different type.
set_target_properties(trg_launcher PROPERTIES CXX_STANDARD 17)
target_compile_definitions(trg_launcher PRIVATE _CRT_SECURE_NO_WARNINGS)
get_directory_property(SSF2T_TRG_VERSION DIRECTORY "${_trg_dir}" DEFINITION PROJECT_VERSION)

set(SSF2T_NETPLAY_SOURCES
    src/netplay/determinism.cpp
    src/netplay/frame_zero.cpp
    src/netplay/lobby_mux.cpp
    src/netplay/online_game_socket.cpp
    src/netplay/packet.cpp
    src/netplay/relay_frame.cpp
    src/netplay/rollback_core.cpp
    src/netplay/session.cpp
    src/netplay/udp_transport.cpp
)

# Online play: the EOS menu client and the match signalling. No game runtime needed; the tests build it as it is.
set(SSF2T_ONLINE_SOURCES
    src/netplay/online_game_socket.cpp
    src/netplay/relay_frame.cpp
    src/netplay/udp_transport.cpp
    src/online/fight_telemetry.cpp
    src/online/net_addr.cpp
    src/online/online_service.cpp
    src/online/online_session.cpp
    src/online/protocol.cpp
    src/online/random.cpp
    src/online/secret_characters.cpp
    src/updater/json.cpp
    src/updater/sha256.cpp
    src/updater/update_paths.cpp
    src/localization/game_text.cpp
    src/localization/pt_br_game_text.cpp
    src/localization/pt_br_ui_text.cpp src/localization/fr_fr_ui_text.cpp src/localization/de_de_ui_text.cpp src/localization/it_it_ui_text.cpp src/localization/es_es_ui_text.cpp
    src/localization/ui_text.cpp
)
set(SSF2T_ONLINE_LIBS)
if(WIN32)
    list(APPEND SSF2T_ONLINE_LIBS ws2_32 bcrypt)
else()
    list(APPEND SSF2T_ONLINE_LIBS Threads::Threads)
endif()
find_package(Threads REQUIRED)

# The EOS environment this build talks to, and that environment's client configuration (ProductId, SandboxId,
# DeploymentId, ClientId, ClientSecret of a least-privilege client policy). Each channel has its own file, kept outside
# the repository; only the chosen channel's file is read, so a Dev or Beta build can never carry the Live configuration.
# Without a file the build has no built-in configuration (Dev builds may still read SSF2T_EOS_CONFIG).
set(SSF2T_EOS_CHANNEL "dev" CACHE STRING "EOS environment of this build: dev, beta or live")
set_property(CACHE SSF2T_EOS_CHANNEL PROPERTY STRINGS dev beta live)
set(SSF2T_EOS_CONFIG_DEV "" CACHE FILEPATH "EOS client JSON of the Dev sandbox (never committed)")
set(SSF2T_EOS_CONFIG_BETA "" CACHE FILEPATH "EOS client JSON of the Beta sandbox (never committed)")
set(SSF2T_EOS_CONFIG_LIVE "" CACHE FILEPATH "EOS client JSON of the Live sandbox (never committed)")
if(NOT SSF2T_EOS_CHANNEL MATCHES "^(dev|beta|live)$")
    message(FATAL_ERROR "SSF2T_EOS_CHANNEL must be dev, beta or live")
endif()
string(TOUPPER "${SSF2T_EOS_CHANNEL}" _eos_channel)
set(_eos_file "${SSF2T_EOS_CONFIG_${_eos_channel}}")
set(_eos_values "")
if(_eos_file)
    if(NOT EXISTS "${_eos_file}")
        message(FATAL_ERROR "SSF2T_EOS_CONFIG_${_eos_channel} names a missing file")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_eos_file}")
    file(READ "${_eos_file}" _eos_json)
    foreach(_field ProductId SandboxId DeploymentId ClientId ClientSecret)
        string(JSON _eos_value ERROR_VARIABLE _eos_error GET "${_eos_json}" ${_field})
        if(_eos_error OR NOT _eos_value MATCHES "^[A-Za-z0-9._+/=-]+$")
            message(FATAL_ERROR "SSF2T_EOS_CONFIG_${_eos_channel}: ${_field} is missing or invalid")
        endif()
        string(APPEND _eos_values "\"${_eos_value}\", ")
    endforeach()
endif()
set(SSF2T_EOS_HEADER_DIR "${CMAKE_BINARY_DIR}/generated-config")
set(_eos_header "#pragma once\n#define SSF2T_EOS_CHANNEL_NAME \"${SSF2T_EOS_CHANNEL}\"\n")
if(_eos_values)
    string(APPEND _eos_header "#define SSF2T_EOS_BUILT_IN_CONFIG 1\ninline constexpr const char* kBuiltInEosConfig[] = {${_eos_values}};\n")
    message(STATUS "EOS channel ${SSF2T_EOS_CHANNEL} with its built-in configuration")
else()
    message(STATUS "EOS channel ${SSF2T_EOS_CHANNEL} without a built-in configuration")
endif()
file(CONFIGURE OUTPUT "${SSF2T_EOS_HEADER_DIR}/ssf2t_eos_client.h" CONTENT "${_eos_header}")

# Release source of the updater. Empty: the build checks for no updates (the default, so a build never installs
# another project's releases). The key is the Ed25519 public key printed by tools/release/sign_release.py public.
set(SSF2T_RELEASE_REPOSITORY "BTr-RJ/HDRemixEnhanced" CACHE STRING "GitHub repository (owner/name) the updater takes releases from")
set(SSF2T_UPDATE_PUBLIC_KEY "0de00e29efd2ff93203b19c5e3f25c1384a2af2b59333d145ec2d01c272af815" CACHE STRING "Ed25519 public key (64 hex digits) that signs SHA256SUMS.txt")
set(SSF2T_UPDATE_CHANNEL "stable" CACHE STRING "Update channel of this build: stable, beta or dev")
set_property(CACHE SSF2T_UPDATE_CHANNEL PROPERTY STRINGS stable beta dev)
if(NOT SSF2T_UPDATE_CHANNEL MATCHES "^(stable|beta|dev)$")
    message(FATAL_ERROR "SSF2T_UPDATE_CHANNEL must be stable, beta or dev")
endif()
if(SSF2T_RELEASE_REPOSITORY AND NOT SSF2T_RELEASE_REPOSITORY MATCHES "^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$")
    message(FATAL_ERROR "SSF2T_RELEASE_REPOSITORY must be owner/name")
endif()
if(SSF2T_UPDATE_PUBLIC_KEY AND NOT SSF2T_UPDATE_PUBLIC_KEY MATCHES "^[0-9a-fA-F]+$")
    message(FATAL_ERROR "SSF2T_UPDATE_PUBLIC_KEY must be hex")
endif()
string(LENGTH "${SSF2T_UPDATE_PUBLIC_KEY}" _update_key_length)
if(SSF2T_UPDATE_PUBLIC_KEY AND NOT _update_key_length EQUAL 64)
    message(FATAL_ERROR "SSF2T_UPDATE_PUBLIC_KEY must be 64 hex digits")
endif()
if(SSF2T_RELEASE_REPOSITORY AND SSF2T_UPDATE_PUBLIC_KEY)
    message(STATUS "Updates from ${SSF2T_RELEASE_REPOSITORY}, channel ${SSF2T_UPDATE_CHANNEL}, signed releases")
else()
    message(STATUS "Updates off: SSF2T_RELEASE_REPOSITORY and SSF2T_UPDATE_PUBLIC_KEY are not both set")
endif()
file(CONFIGURE OUTPUT "${SSF2T_EOS_HEADER_DIR}/ssf2t_release_source.h" CONTENT "#pragma once\n\
#define SSF2T_RELEASE_REPOSITORY \"${SSF2T_RELEASE_REPOSITORY}\"\n\
#define SSF2T_UPDATE_PUBLIC_KEY \"${SSF2T_UPDATE_PUBLIC_KEY}\"\n\
#define SSF2T_UPDATE_CHANNEL \"${SSF2T_UPDATE_CHANNEL}\"\n")

set(SSF2T_SOURCES
    src/main.cpp
    src/achievement_toast.cpp
    src/achievement_ui_hook.cpp
    src/achievements_overlay.cpp
    src/active_log.cpp
    src/aspect_render.cpp
    src/character/akuma.cpp
    src/character/akuma_bug_fixes.cpp
    src/character/character_setting_flags.cpp
    src/character/akuma_select.cpp
    src/character/akuma_navigation.cpp
    src/character/select_activity.cpp
    src/character/akuma_portrait.cpp
    src/character/character_moves.cpp
    src/character/character_moves_hook.cpp
    src/character/fighter_identity.cpp
    src/character/host_rollback.cpp
    src/character/character_packages.cpp
    src/character/ultra_fighters.cpp
    src/character/ultra_gameplay_hook.cpp
    src/character/ultra_hd_palette_hook.cpp
    src/character/ultra_hud_hook.cpp
    src/character/ultra_moves_hook.cpp
    src/character/ultra_confirm_hook.cpp
    src/character/ultra_cursor_hook.cpp
    src/character/ultra_navigation.cpp
    src/character/versus_cpu_hook.cpp
    src/character/cpu_marker.cpp
    src/character/evil_ryu_actions.cpp
    src/character/evil_ryu_assets.cpp
    src/character/evil_ryu_moves.cpp
    src/character/evil_ryu_sprites.cpp
    src/character/evil_ryu_audio.cpp
    src/character/violent_ken_audio.cpp
    src/character/evil_ryu_results.cpp
    src/character/ultra_audio_hook.cpp
    src/music/playback.cpp
    src/music/preview.cpp
    src/character/ultra_results_hook.cpp
    src/character/ultra_winner_hook.cpp
    src/character/ultra_ending.cpp
    src/character/ultra_ending_hook.cpp
    src/character/evil_ryu_palette.cpp
    src/character/violent_ken_actions.cpp
    src/character/violent_ken_data.cpp
    src/character/violent_ken_moves.cpp
    src/character/ultra_palette_hook.cpp
    src/character/roster_cells_hook.cpp
    src/character/ultra_portraits.cpp
    src/crash_report.cpp
    src/diagnostics.cpp
    src/fight_area_hook.cpp
    src/file_picker.cpp
    src/frame_counter.cpp
    src/game_files.cpp
    src/gpu_fence_wait.cpp
    src/graphics_adapters.cpp
    src/imgui_gamepad.cpp
    src/guest_functions.cpp
    src/guest_image.cpp
    src/infinite_time.cpp
    src/infinite_time_ui.cpp
    src/input_summary.cpp
    src/message_box_hook.cpp
    src/message_box_ui.cpp
    src/social_ui.cpp
    src/menu_text_hook.cpp
    src/localization/arcade_quotes.cpp
    src/localization/arcade_quotes_patch.cpp
    src/localization/baked_texture.cpp
    src/localization/game_text.cpp
    src/localization/game_text_hook.cpp
    src/localization/pt_br_baked_textures.cpp
    src/localization/pt_br_game_text.cpp
    src/localization/pt_br_ui_text.cpp src/localization/fr_fr_ui_text.cpp src/localization/de_de_ui_text.cpp src/localization/it_it_ui_text.cpp src/localization/es_es_ui_text.cpp
    src/localization/ui_text.cpp
    src/launcher.cpp
    src/launcher_achievements.cpp
    src/log_filter.cpp
    src/log_path.cpp
    src/modal_dialog.cpp
    src/netplay_hook.cpp
    src/save_states/effects_hook.cpp
    src/save_states/menu_flow.cpp
    src/save_states/archive.cpp
    src/save_states/storage_worker.cpp
    src/save_states/runtime.cpp
    src/save_states/native_entry.cpp
    src/save_states/ui.cpp
    src/online_menu.cpp
    src/online_menu_hook.cpp
    src/online_page.cpp
    src/online_runtime.cpp
    src/player_match.cpp
    src/player_match_hook.cpp
    src/player_match_lobby.cpp
    src/player_match_lobby_hook.cpp
    src/player_match_net.cpp
    src/player_match_net_hook.cpp
    src/ping_display.cpp
    src/platform.cpp
    src/port_folder.cpp
    src/session_log.cpp
    src/settings.cpp
    src/skip_intro_hook.cpp
    src/stfs.cpp
    src/system_info.cpp
    src/update_config.cpp
    src/updater/ed25519.cpp
    src/updater/github_release.cpp
    src/updater/install_integrity.cpp
    src/updater/install_transaction.cpp
    src/updater/json.cpp
    src/updater/release_signature.cpp
    src/updater/sha256.cpp
    src/updater/update_controller.cpp
    src/updater/update_job.cpp
    src/updater/update_lock.cpp
    src/updater/update_paths.cpp
    src/updater/update_platform.cpp
    src/updater/update_ui.cpp
    src/updater/update_zip.cpp
    src/updater/version.cpp
    src/updater/third_party/miniz/miniz.c
    src/user_data.cpp
    src/window_host.cpp
    ${SSF2T_NETPLAY_SOURCES}
)
foreach(_online_source IN LISTS SSF2T_ONLINE_SOURCES)
    if(NOT _online_source IN_LIST SSF2T_SOURCES)
        list(APPEND SSF2T_SOURCES ${_online_source})
    endif()
endforeach()
# The sidebar's page icons (assets/launcher/icons/*.svg) as a table of byte arrays, launcher_page_icons.cpp.
file(GLOB SSF2T_PAGE_ICONS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/launcher/icons/*.svg")
list(SORT SSF2T_PAGE_ICONS)
set(SSF2T_PAGE_ICON_LIST "${CMAKE_BINARY_DIR}/generated/page_icons.txt")
file(CONFIGURE OUTPUT "${SSF2T_PAGE_ICON_LIST}" CONTENT "${SSF2T_PAGE_ICONS}")
set(SSF2T_PAGE_ICON_SOURCE "${CMAKE_BINARY_DIR}/generated/page_icon_data.cpp")
add_custom_command(OUTPUT "${SSF2T_PAGE_ICON_SOURCE}"
    COMMAND "${CMAKE_COMMAND}" -DINPUT_LIST=${SSF2T_PAGE_ICON_LIST} -DOUTPUT=${SSF2T_PAGE_ICON_SOURCE} -DSYMBOL=kPageIconFiles
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_files.cmake"
    DEPENDS "${SSF2T_PAGE_ICON_LIST}" ${SSF2T_PAGE_ICONS} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_files.cmake"
    COMMENT "Embedding the page icons")
list(APPEND SSF2T_SOURCES src/launcher_page_icons.cpp "${SSF2T_PAGE_ICON_SOURCE}")
set_source_files_properties(src/updater/third_party/miniz/miniz.c PROPERTIES COMPILE_OPTIONS "-w")
set_property(SOURCE src/update_config.cpp src/updater/github_release.cpp src/updater/json.cpp src/updater/sha256.cpp
    src/updater/update_controller.cpp src/updater/update_job.cpp src/updater/update_paths.cpp
    src/updater/update_platform.cpp src/updater/update_ui.cpp src/updater/update_zip.cpp src/updater/version.cpp
    src/updater/ed25519.cpp src/updater/release_signature.cpp src/updater/update_lock.cpp
    src/updater/install_transaction.cpp src/updater/install_integrity.cpp
    APPEND PROPERTY COMPILE_OPTIONS -Wall -Wextra)
if(SSF2T_MARQUEE_ONLY)
    include(cmake/ssf2t_marquee.cmake)
    return()
endif()
if(WIN32)
    # Resource 1 is the first icon in the executable: Explorer, and SDL's window class, use it.
    enable_language(RC)
    set(SSF2T_APP_RC "${CMAKE_CURRENT_BINARY_DIR}/ssf2t_hd_remix.rc")
    set(SSF2T_APP_MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/ssf2t_hd_remix.manifest")
    configure_file(packaging/windows/ssf2t_hd_remix.manifest "${SSF2T_APP_MANIFEST}" @ONLY)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/ssf2t_hd_remix.rc.in" "${SSF2T_APP_RC}" @ONLY)
    set_source_files_properties("${SSF2T_APP_RC}" PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/app-icon.ico;${SSF2T_APP_MANIFEST}")
    list(APPEND SSF2T_SOURCES "${SSF2T_APP_RC}")
    add_executable(ssf2t_hd_remix WIN32 ${SSF2T_SOURCES})
    # RC embeds the authored XML verbatim. lld's manifest merger qualifies the UAC attributes,
    # which Windows rejects. Put Clang's default before target options so this target can override it.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
        if(CMAKE_CXX_LINK_EXECUTABLE MATCHES "-Xlinker /MANIFEST:EMBED")
            string(REPLACE " -Xlinker /MANIFEST:EMBED" "" CMAKE_CXX_LINK_EXECUTABLE "${CMAKE_CXX_LINK_EXECUTABLE}")
            string(REPLACE "<LINK_FLAGS>" "-Xlinker /MANIFEST:EMBED <LINK_FLAGS>" CMAKE_CXX_LINK_EXECUTABLE "${CMAKE_CXX_LINK_EXECUTABLE}")
        endif()
    endif()
    target_link_options(ssf2t_hd_remix PRIVATE "LINKER:/MANIFEST:NO")
else()
    add_executable(ssf2t_hd_remix ${SSF2T_SOURCES})
endif()

target_include_directories(ssf2t_hd_remix PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src
    "${SSF2T_EOS_HEADER_DIR}")
target_link_libraries(ssf2t_hd_remix PRIVATE rex::runtime ${SSF2T_GUEST_IMAGES})
ssf2t_check_guest_images(ssf2t_hd_remix)
rexglue_configure_target(ssf2t_hd_remix GPU_PLUGINS xenos)
target_link_libraries(ssf2t_hd_remix PRIVATE trg::launcher ${SSF2T_ONLINE_LIBS} ${CMAKE_DL_LIBS})
option(SSF2T_GGPO_SYNCTEST "Enable the GGPO-Next fight driver and its offline SyncTest" OFF)
if(SSF2T_GGPO_SYNCTEST)
    find_package(GGPO 1.1.0 EXACT CONFIG REQUIRED COMPONENTS static)
    target_link_libraries(ssf2t_hd_remix PRIVATE GGPO::static)
    target_compile_definitions(ssf2t_hd_remix PRIVATE SSF2T_GGPO_SYNCTEST=1)
endif()
if(WIN32)
    target_link_libraries(ssf2t_hd_remix PRIVATE shcore synchronization dxgi ws2_32)
    # The pinned SDK's SDL may import the legacy CRT spelling; the Windows UCRT exports _itoa.
    target_link_options(ssf2t_hd_remix PRIVATE "LINKER:/alternatename:__imp_itoa=__imp__itoa")
    foreach(_sdk_dll rexruntime rexruntimed rexruntimerd rexgpu-xenos rexgpu-xenosd rexgpu-xenosrd)
        if(EXISTS "${SSF2T_SDK_DIR}/bin/${_sdk_dll}.dll")
            set_property(TARGET ssf2t_hd_remix APPEND PROPERTY LINK_DEPENDS "${SSF2T_SDK_DIR}/bin/${_sdk_dll}.dll")
        endif()
    endforeach()
else()
    add_custom_command(TARGET ssf2t_hd_remix POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:rex::runtime>" "$<TARGET_FILE_DIR:ssf2t_hd_remix>"
        VERBATIM
    )
    foreach(_sdk_lib rexruntime rexruntimed rexruntimerd rexgpu-xenos rexgpu-xenosd rexgpu-xenosrd)
        if(EXISTS "${SSF2T_SDK_DIR}/lib/lib${_sdk_lib}.so")
            set_property(TARGET ssf2t_hd_remix APPEND PROPERTY LINK_DEPENDS "${SSF2T_SDK_DIR}/lib/lib${_sdk_lib}.so")
        endif()
    endforeach()
endif()

# Every build checks that tools/rexglue holds the runtime and GPU plugin built from this branch's patches, and that
# the copies next to the program are those; tools/build.ps1 rebuilds them when they are not.
if(WIN32)
    find_program(SSF2T_WINDOWS_POWERSHELL NAMES powershell REQUIRED)
    option(SSF2T_USE_RECORDED_RUNTIME_COMPILER "Verify a prebuilt ReXGlue runtime against its recorded compiler" OFF)
    option(SSF2T_RELEASE_KIT "Use the Windows SDK subset containing only Release binaries" OFF)
    if(SSF2T_RELEASE_KIT)
        if(CMAKE_CONFIGURATION_TYPES OR NOT CMAKE_BUILD_TYPE STREQUAL "Release")
            message(FATAL_ERROR "The distributed SDK requires a single-config Release build.")
        endif()
        set(_rexglue_release_kit -ReleaseKit)
    endif()
    if(SSF2T_USE_RECORDED_RUNTIME_COMPILER)
        set(_rexglue_recorded_compiler -UseRecordedCompiler)
    endif()
    set(SSF2T_REXGLUE_CHECK "${CMAKE_COMMAND}" -E env --unset=PSModulePath
        "${SSF2T_WINDOWS_POWERSHELL}" -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-patched-rexruntime.ps1" -Check -Config $<CONFIG> ${_rexglue_recorded_compiler} ${_rexglue_release_kit})
    set(SSF2T_REXGLUE_STAGED -Staged)
else()
    find_program(SSF2T_BASH bash REQUIRED)
    if(EXISTS "${SSF2T_SDK_DIR}/release-only")
        set(SSF2T_REXGLUE_CHECK "${SSF2T_BASH}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/check-release-rexruntime.sh"
            "${SSF2T_SDK_DIR}" --config $<CONFIG>)
    else()
        set(SSF2T_REXGLUE_CHECK "${SSF2T_BASH}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-patched-rexruntime.sh"
            --check "${SSF2T_SDK_DIR}" --config $<CONFIG>)
    endif()
    set(SSF2T_REXGLUE_STAGED --staged)
endif()
get_property(_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT _multi_config AND NOT CMAKE_BUILD_TYPE MATCHES "^(Debug|RelWithDebInfo|Release)$")
    message(FATAL_ERROR "Set CMAKE_BUILD_TYPE to Debug, RelWithDebInfo or Release (tools/build.ps1 does)")
endif()
add_custom_target(ssf2t_rexglue_check COMMAND ${SSF2T_REXGLUE_CHECK} VERBATIM)
add_dependencies(ssf2t_hd_remix ssf2t_rexglue_check)
add_custom_target(ssf2t_rexglue_staging ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:rex::runtime>" "$<TARGET_FILE:rex::gpu-xenos>"
        "$<TARGET_FILE_DIR:ssf2t_hd_remix>"
    COMMAND ${SSF2T_REXGLUE_CHECK} ${SSF2T_REXGLUE_STAGED} "$<TARGET_FILE_DIR:ssf2t_hd_remix>"
    VERBATIM
)
add_dependencies(ssf2t_rexglue_staging ssf2t_hd_remix)

# ThinLTO in Release and RelWithDebInfo; Debug compiles at -O0, where LTO would optimize nothing.
function(ssf2t_enable_thinlto target)
    set(_lto "$<CONFIG:Release,RelWithDebInfo>")
    if(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
        # lld-link queries free space using a narrow path. Keep the cache in the
        # linker working directory even when the build root contains Unicode.
        set(_link -flto=thin "$<$<CONFIG:Release>:-Wl,/opt:lldlto=3>"
            "-Wl,/lldltocache:lto-cache")
    elseif(UNIX AND NOT APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        set(_link -flto=thin -fuse-ld=lld "-Wl,--thinlto-cache-dir=${CMAKE_BINARY_DIR}/lto-cache")
    else()
        return()
    endif()
    target_compile_options(${target} PRIVATE "$<$<AND:${_lto},$<COMPILE_LANGUAGE:CXX>>:-flto=thin>")
    target_link_options(${target} PRIVATE "$<${_lto}:${_link}>")
endfunction()
ssf2t_enable_thinlto(ssf2t_hd_remix)

# tools/test.sh: every production source of the program, compiled and linked without the recompiled game images (their
# symbols stay unresolved). Nothing runs it; it exists so the compile, the glibc versions and the library dependencies
# of the real sources can be checked without a full build.
if(UNIX AND NOT APPLE)
    add_executable(ssf2t_linux_production_check EXCLUDE_FROM_ALL ${SSF2T_SOURCES})
    target_include_directories(ssf2t_linux_production_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(ssf2t_linux_production_check PRIVATE
        SSF2T_PORT_VERSION="${PROJECT_VERSION}"
        SSF2T_TRG_VERSION="${SSF2T_TRG_VERSION}"
        SSF2T_BUILD_CONFIG="$<CONFIG>")
    target_link_libraries(ssf2t_linux_production_check PRIVATE rex::runtime trg::launcher ${SSF2T_ONLINE_LIBS})
    target_link_options(ssf2t_linux_production_check PRIVATE -Wl,--unresolved-symbols=ignore-all)
    set_target_properties(ssf2t_linux_production_check PROPERTIES INSTALL_RPATH "$ORIGIN" BUILD_WITH_INSTALL_RPATH ON)
    add_custom_command(TARGET ssf2t_linux_production_check POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:rex::runtime>" "$<TARGET_FILE_DIR:ssf2t_linux_production_check>"
        VERBATIM
    )
endif()

# The update helper runs from the temporary update workspace, away from the installation, so it keeps its runtime
# inside the executable. Release packages ship the MSYS2 CLANG64 build of these sources (tools/build-updater.ps1).
if(WIN32)
    add_executable(trg-updater WIN32
        src/updater/helper_main.cpp
        src/updater/install_transaction.cpp
        src/updater/sha256.cpp
        src/updater/update_job.cpp
        src/updater/update_lock.cpp
        src/updater/update_paths.cpp
        src/updater/update_platform.cpp
    )
    target_include_directories(trg-updater PRIVATE src)
    target_link_libraries(trg-updater PRIVATE shell32)
    target_link_options(trg-updater PRIVATE -static)
    set_property(TARGET trg-updater PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_options(trg-updater PRIVATE -Wall -Wextra)
    add_dependencies(ssf2t_hd_remix trg-updater)
endif()
option(SSF2T_REQUIRE_TITLE_UPDATE "Play only with Title Update #1 (0.0.2.3) installed (HD Remix Enhanced)" ON)
target_compile_definitions(ssf2t_hd_remix PRIVATE
    SSF2T_REQUIRE_TITLE_UPDATE=$<BOOL:${SSF2T_REQUIRE_TITLE_UPDATE}>
    SSF2T_PORT_VERSION="${PROJECT_VERSION}"
    SSF2T_TRG_VERSION="${SSF2T_TRG_VERSION}"
    SSF2T_BUILD_CONFIG="$<CONFIG>")

# Headless regression tests of the patched runtime, not part of the default build (tools/test.ps1):
#   cmake --build <dir> --target ssf2t_runtime_tests
enable_testing()
add_custom_target(ssf2t_runtime_tests)
add_executable(ssf2t_save_state_gamepad_tests EXCLUDE_FROM_ALL tests/save_state_gamepad_tests.cpp)
target_include_directories(ssf2t_save_state_gamepad_tests PRIVATE src)
target_link_libraries(ssf2t_save_state_gamepad_tests PRIVATE rex::runtime)
target_compile_options(ssf2t_save_state_gamepad_tests PRIVATE -UNDEBUG)
if(WIN32)
    set_property(TARGET ssf2t_save_state_gamepad_tests PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
    target_link_options(ssf2t_save_state_gamepad_tests PRIVATE "LINKER:/alternatename:__imp_itoa=__imp__itoa")
endif()
add_dependencies(ssf2t_runtime_tests ssf2t_save_state_gamepad_tests)
foreach(_test physical_heap_stress title_thread_shutdown_tests)
    set(_name ssf2t_${_test})
    add_executable(${_name} EXCLUDE_FROM_ALL tests/${_test}.cpp)
    target_link_libraries(${_name} PRIVATE rex::runtime)
    add_custom_command(TARGET ${_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:rex::runtime>" "$<TARGET_FILE_DIR:${_name}>"
        VERBATIM
    )
    if(NOT WIN32)
        set_target_properties(${_name} PROPERTIES BUILD_RPATH "$ORIGIN")
    endif()
    add_dependencies(ssf2t_runtime_tests ${_name})
endforeach()

add_executable(ssf2t_tournament_tests EXCLUDE_FROM_ALL tests/tournament_tests.cpp src/updater/json.cpp)
target_include_directories(ssf2t_tournament_tests PRIVATE src)
target_compile_features(ssf2t_tournament_tests PRIVATE cxx_std_20)
add_test(NAME ssf2t_tournament_tests COMMAND ssf2t_tournament_tests)

set(SSF2T_TOURNAMENT_TEST_EOS_INCLUDE "" CACHE PATH "EOS SDK include directory for the offline Tournament coordinator test")
if(SSF2T_TOURNAMENT_TEST_EOS_INCLUDE)
    add_executable(ssf2t_tournament_eos_sim EXCLUDE_FROM_ALL tests/tournament_eos_sim.cpp src/updater/json.cpp)
    target_compile_features(ssf2t_tournament_eos_sim PRIVATE cxx_std_20)
    target_compile_definitions(ssf2t_tournament_eos_sim PRIVATE EOS_MONOLITHIC=1)
    target_include_directories(ssf2t_tournament_eos_sim PRIVATE src tools)
    target_include_directories(ssf2t_tournament_eos_sim SYSTEM PRIVATE "${SSF2T_TOURNAMENT_TEST_EOS_INCLUDE}")
    add_test(NAME ssf2t_tournament_eos_sim COMMAND ssf2t_tournament_eos_sim "${CMAKE_CURRENT_BINARY_DIR}/tournament-eos-sim")
    add_test(NAME ssf2t_native_late_rotation COMMAND ssf2t_tournament_eos_sim --native-rotation)
endif()

if(SSF2T_GGPO_SYNCTEST)
    add_executable(ssf2t_ggpo_confirmed_inputs_tests EXCLUDE_FROM_ALL tests/ggpo_confirmed_inputs_tests.cpp)
    target_compile_features(ssf2t_ggpo_confirmed_inputs_tests PRIVATE cxx_std_20)
    target_link_libraries(ssf2t_ggpo_confirmed_inputs_tests PRIVATE GGPO::static)
    add_test(NAME ssf2t_ggpo_confirmed_inputs_tests COMMAND ssf2t_ggpo_confirmed_inputs_tests 54582 tap)
    set_tests_properties(ssf2t_ggpo_confirmed_inputs_tests PROPERTIES RUN_SERIAL TRUE TIMEOUT 20)
endif()

add_executable(ssf2t_casual_room_tests EXCLUDE_FROM_ALL tests/casual_room_tests.cpp src/online/secret_characters.cpp src/updater/sha256.cpp src/updater/update_paths.cpp)
target_include_directories(ssf2t_casual_room_tests PRIVATE src)
target_compile_features(ssf2t_casual_room_tests PRIVATE cxx_std_20)
add_dependencies(ssf2t_runtime_tests ssf2t_casual_room_tests)
add_test(NAME ssf2t_casual_room_tests COMMAND ssf2t_casual_room_tests)

add_executable(ssf2t_spectator_replay_tests EXCLUDE_FROM_ALL tests/spectator_replay_tests.cpp src/netplay/determinism.cpp)
target_include_directories(ssf2t_spectator_replay_tests PRIVATE src)
target_compile_features(ssf2t_spectator_replay_tests PRIVATE cxx_std_23)
add_dependencies(ssf2t_runtime_tests ssf2t_spectator_replay_tests)
add_test(NAME ssf2t_spectator_replay_tests COMMAND ssf2t_spectator_replay_tests)

add_executable(ssf2t_window_placement_tests EXCLUDE_FROM_ALL tests/window_placement_tests.cpp)
target_include_directories(ssf2t_window_placement_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_window_placement_tests)

add_executable(ssf2t_offline_palette_tests EXCLUDE_FROM_ALL tests/offline_palette_tests.cpp)
target_include_directories(ssf2t_offline_palette_tests PRIVATE src)
target_compile_options(ssf2t_offline_palette_tests PRIVATE -UNDEBUG)
add_dependencies(ssf2t_runtime_tests ssf2t_offline_palette_tests)
add_test(NAME ssf2t_offline_palette_tests COMMAND ssf2t_offline_palette_tests)
add_executable(ssf2t_cpu_fight_palette_tests EXCLUDE_FROM_ALL tests/cpu_fight_palette_tests.cpp)
target_include_directories(ssf2t_cpu_fight_palette_tests PRIVATE tests/palette_stubs src)
target_compile_options(ssf2t_cpu_fight_palette_tests PRIVATE -UNDEBUG)
add_dependencies(ssf2t_runtime_tests ssf2t_cpu_fight_palette_tests)
add_test(NAME ssf2t_cpu_fight_palette_tests COMMAND ssf2t_cpu_fight_palette_tests)

add_executable(ssf2t_save_state_effects_tests EXCLUDE_FROM_ALL tests/save_state_effects_tests.cpp)
add_executable(ssf2t_save_state_menu_flow_tests EXCLUDE_FROM_ALL tests/save_state_menu_flow_tests.cpp src/save_states/menu_flow.cpp)
target_include_directories(ssf2t_save_state_menu_flow_tests PRIVATE src)
target_compile_options(ssf2t_save_state_menu_flow_tests PRIVATE -UNDEBUG)
add_dependencies(ssf2t_runtime_tests ssf2t_save_state_menu_flow_tests)
add_test(NAME ssf2t_save_state_menu_flow_tests COMMAND ssf2t_save_state_menu_flow_tests)
target_include_directories(ssf2t_save_state_effects_tests PRIVATE src)
target_compile_features(ssf2t_save_state_effects_tests PRIVATE cxx_std_20)
target_compile_options(ssf2t_save_state_effects_tests PRIVATE -UNDEBUG)
target_link_libraries(ssf2t_save_state_effects_tests PRIVATE Threads::Threads)
add_dependencies(ssf2t_runtime_tests ssf2t_save_state_effects_tests)
add_test(NAME ssf2t_save_state_effects_tests COMMAND ssf2t_save_state_effects_tests)

add_executable(ssf2t_save_state_archive_tests EXCLUDE_FROM_ALL tests/save_state_archive_tests.cpp
    src/save_states/archive.cpp src/updater/sha256.cpp src/updater/update_paths.cpp)
target_include_directories(ssf2t_save_state_archive_tests PRIVATE src)
target_compile_options(ssf2t_save_state_archive_tests PRIVATE -UNDEBUG)
add_dependencies(ssf2t_runtime_tests ssf2t_save_state_archive_tests)
add_test(NAME ssf2t_save_state_archive_tests COMMAND ssf2t_save_state_archive_tests)

add_executable(ssf2t_save_state_input_tests EXCLUDE_FROM_ALL tests/save_state_input_tests.cpp)
target_include_directories(ssf2t_save_state_input_tests PRIVATE src)
target_compile_options(ssf2t_save_state_input_tests PRIVATE -UNDEBUG)
add_dependencies(ssf2t_runtime_tests ssf2t_save_state_input_tests)
add_test(NAME ssf2t_save_state_input_tests COMMAND ssf2t_save_state_input_tests)

add_executable(ssf2t_save_state_guest_input_tests EXCLUDE_FROM_ALL tests/save_state_guest_input_tests.cpp)
target_include_directories(ssf2t_save_state_guest_input_tests PRIVATE src)
target_compile_options(ssf2t_save_state_guest_input_tests PRIVATE -UNDEBUG)
add_dependencies(ssf2t_runtime_tests ssf2t_save_state_guest_input_tests)
add_test(NAME ssf2t_save_state_guest_input_tests COMMAND ssf2t_save_state_guest_input_tests)

add_executable(ssf2t_save_state_reconstruction_tests EXCLUDE_FROM_ALL tests/save_state_reconstruction_tests.cpp
    src/save_states/archive.cpp src/updater/sha256.cpp src/updater/update_paths.cpp)
target_include_directories(ssf2t_save_state_reconstruction_tests PRIVATE src)
target_compile_options(ssf2t_save_state_reconstruction_tests PRIVATE -UNDEBUG)
add_dependencies(ssf2t_runtime_tests ssf2t_save_state_reconstruction_tests)
add_test(NAME ssf2t_save_state_reconstruction_tests COMMAND ssf2t_save_state_reconstruction_tests)

add_executable(ssf2t_save_state_storage_worker_tests EXCLUDE_FROM_ALL tests/save_state_storage_worker_tests.cpp
    src/save_states/storage_worker.cpp src/save_states/archive.cpp src/updater/sha256.cpp src/updater/update_paths.cpp)
target_include_directories(ssf2t_save_state_storage_worker_tests PRIVATE src)
target_compile_options(ssf2t_save_state_storage_worker_tests PRIVATE -UNDEBUG)
target_link_libraries(ssf2t_save_state_storage_worker_tests PRIVATE Threads::Threads)
add_dependencies(ssf2t_runtime_tests ssf2t_save_state_storage_worker_tests)
add_test(NAME ssf2t_save_state_storage_worker_tests COMMAND ssf2t_save_state_storage_worker_tests)

add_executable(ssf2t_akuma_setting_tests EXCLUDE_FROM_ALL tests/akuma_setting_tests.cpp
    src/character/akuma_select.cpp src/character/akuma_portrait.cpp src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_akuma_setting_tests PRIVATE src "${SSF2T_SDK_DIR}/include" "${_trg_dir}/include")
add_dependencies(ssf2t_runtime_tests ssf2t_akuma_setting_tests)

add_executable(ssf2t_akuma_bug_fixes_tests EXCLUDE_FROM_ALL tests/akuma_bug_fixes_tests.cpp)
target_include_directories(ssf2t_akuma_bug_fixes_tests PRIVATE src)
target_compile_definitions(ssf2t_akuma_bug_fixes_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_akuma_bug_fixes_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_akuma_bug_fixes_tests)

add_executable(ssf2t_ultra_portraits_tests EXCLUDE_FROM_ALL tests/ultra_portraits_tests.cpp
    src/character/ultra_portraits.cpp src/character/akuma_portrait.cpp src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_ultra_portraits_tests PRIVATE src "${SSF2T_SDK_DIR}/include" "${_trg_dir}/include")
add_dependencies(ssf2t_runtime_tests ssf2t_ultra_portraits_tests)

add_executable(ssf2t_fighter_identity_tests EXCLUDE_FROM_ALL tests/fighter_identity_tests.cpp
    src/character/fighter_identity.cpp)
target_include_directories(ssf2t_fighter_identity_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_fighter_identity_tests)

add_executable(ssf2t_ultra_navigation_tests EXCLUDE_FROM_ALL tests/ultra_navigation_tests.cpp
    src/character/ultra_navigation.cpp src/character/fighter_identity.cpp)
target_include_directories(ssf2t_ultra_navigation_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_ultra_navigation_tests)

add_executable(ssf2t_local_join_select_tests EXCLUDE_FROM_ALL tests/local_join_select_tests.cpp
    src/character/ultra_navigation.cpp src/character/fighter_identity.cpp)
target_include_directories(ssf2t_local_join_select_tests PRIVATE src)
target_compile_definitions(ssf2t_local_join_select_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_local_join_select_tests)

add_executable(ssf2t_violent_ken_tests EXCLUDE_FROM_ALL tests/violent_ken_tests.cpp
    src/character/ultra_navigation.cpp src/character/fighter_identity.cpp src/character/evil_ryu_moves.cpp
    src/character/evil_ryu_actions.cpp src/character/evil_ryu_sprites.cpp src/character/evil_ryu_palette.cpp
    src/character/violent_ken_actions.cpp src/character/violent_ken_data.cpp src/character/violent_ken_moves.cpp
    src/online/secret_characters.cpp)
target_include_directories(ssf2t_violent_ken_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_violent_ken_tests)

# Secret characters online: the negotiation rule, the Character Select gating, the rollback-saved host selection and
# the validation of a selection. Headless.
add_executable(ssf2t_secret_select_tests EXCLUDE_FROM_ALL tests/secret_select_tests.cpp
    src/character/ultra_navigation.cpp src/character/fighter_identity.cpp src/character/evil_ryu_moves.cpp
    src/online/secret_characters.cpp)
target_include_directories(ssf2t_secret_select_tests PRIVATE src)
target_compile_options(ssf2t_secret_select_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_secret_select_tests)

add_executable(ssf2t_evil_ryu_assets_tests EXCLUDE_FROM_ALL tests/evil_ryu_assets_tests.cpp
    src/character/evil_ryu_assets.cpp)
target_include_directories(ssf2t_evil_ryu_assets_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_evil_ryu_assets_tests)

add_executable(ssf2t_evil_ryu_palette_tests EXCLUDE_FROM_ALL tests/evil_ryu_palette_tests.cpp
    src/character/evil_ryu_palette.cpp)
target_include_directories(ssf2t_evil_ryu_palette_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_evil_ryu_palette_tests)

add_executable(ssf2t_evil_ryu_actions_tests EXCLUDE_FROM_ALL tests/evil_ryu_actions_tests.cpp
    src/character/evil_ryu_actions.cpp src/character/evil_ryu_sprites.cpp)
target_include_directories(ssf2t_evil_ryu_actions_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_evil_ryu_actions_tests)

add_executable(ssf2t_evil_ryu_moves_tests EXCLUDE_FROM_ALL tests/evil_ryu_moves_tests.cpp
    src/character/evil_ryu_moves.cpp)
target_include_directories(ssf2t_evil_ryu_moves_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_evil_ryu_moves_tests)

add_executable(ssf2t_evil_ryu_hud_tests EXCLUDE_FROM_ALL tests/evil_ryu_hud_tests.cpp
    src/character/evil_ryu_sprites.cpp src/character/fighter_identity.cpp)
target_include_directories(ssf2t_evil_ryu_hud_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_evil_ryu_hud_tests)

add_executable(ssf2t_debug_hotkeys_removed_tests EXCLUDE_FROM_ALL tests/debug_hotkeys_removed_tests.cpp)
target_include_directories(ssf2t_debug_hotkeys_removed_tests PRIVATE src)
target_compile_definitions(ssf2t_debug_hotkeys_removed_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_debug_hotkeys_removed_tests)

add_executable(ssf2t_console_removed_tests EXCLUDE_FROM_ALL tests/console_removed_tests.cpp)
target_include_directories(ssf2t_console_removed_tests PRIVATE src)
target_compile_definitions(ssf2t_console_removed_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_console_removed_tests)

add_executable(ssf2t_skip_intro_tests EXCLUDE_FROM_ALL tests/skip_intro_tests.cpp
    src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_skip_intro_tests PRIVATE src)
target_compile_definitions(ssf2t_skip_intro_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_skip_intro_tests)

add_executable(ssf2t_versus_cpu_tests EXCLUDE_FROM_ALL tests/versus_cpu_tests.cpp
    src/character/cpu_marker.cpp src/character/akuma_portrait.cpp src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_versus_cpu_tests PRIVATE src)
target_compile_definitions(ssf2t_versus_cpu_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_versus_cpu_tests)

add_executable(ssf2t_character_moves_tests EXCLUDE_FROM_ALL tests/character_moves_tests.cpp
    src/character/character_moves.cpp src/character/ultra_ending.cpp src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_character_moves_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_character_moves_tests)

add_executable(ssf2t_character_packages_tests EXCLUDE_FROM_ALL tests/character_packages_tests.cpp
    src/character/character_packages.cpp src/updater/sha256.cpp src/updater/update_paths.cpp
    src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_character_packages_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_character_packages_tests)

add_executable(ssf2t_character_recovery_tests EXCLUDE_FROM_ALL tests/character_recovery_tests.cpp
    src/character/character_packages.cpp src/character/evil_ryu_palette.cpp src/character/evil_ryu_sprites.cpp
    src/character/violent_ken_data.cpp src/character/ultra_portraits.cpp src/online/secret_characters.cpp
    src/updater/sha256.cpp src/updater/update_paths.cpp src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_character_recovery_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_character_recovery_tests)

add_executable(ssf2t_ultra_ending_tests EXCLUDE_FROM_ALL tests/ultra_ending_tests.cpp
    src/character/character_moves.cpp src/character/ultra_ending.cpp src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_ultra_ending_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_ultra_ending_tests)

add_executable(ssf2t_roster_cells_tests EXCLUDE_FROM_ALL tests/roster_cells_tests.cpp)
target_include_directories(ssf2t_roster_cells_tests PRIVATE src)
target_compile_definitions(ssf2t_roster_cells_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_roster_cells_tests)

add_executable(ssf2t_cursor_presentation_tests EXCLUDE_FROM_ALL tests/cursor_presentation_tests.cpp)
target_include_directories(ssf2t_cursor_presentation_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_cursor_presentation_tests)
add_test(NAME ssf2t_cursor_presentation_tests COMMAND ssf2t_cursor_presentation_tests)

add_executable(ssf2t_ultra_select_presentation_tests EXCLUDE_FROM_ALL tests/ultra_select_presentation_tests.cpp
    src/character/ultra_navigation.cpp src/character/fighter_identity.cpp)
target_include_directories(ssf2t_ultra_select_presentation_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_ultra_select_presentation_tests)

add_executable(ssf2t_evil_ryu_audio_tests EXCLUDE_FROM_ALL tests/evil_ryu_audio_tests.cpp
    src/character/evil_ryu_audio.cpp)
target_include_directories(ssf2t_evil_ryu_audio_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_evil_ryu_audio_tests)

add_executable(ssf2t_violent_ken_audio_tests EXCLUDE_FROM_ALL tests/violent_ken_audio_tests.cpp
    src/character/evil_ryu_audio.cpp src/character/violent_ken_audio.cpp)
target_include_directories(ssf2t_violent_ken_audio_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_violent_ken_audio_tests)

add_executable(ssf2t_evil_ryu_results_tests EXCLUDE_FROM_ALL tests/evil_ryu_results_tests.cpp
    src/character/evil_ryu_results.cpp src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_evil_ryu_results_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_evil_ryu_results_tests)

add_executable(ssf2t_evil_ryu_fingerprint_tests EXCLUDE_FROM_ALL tests/evil_ryu_fingerprint_tests.cpp)
target_include_directories(ssf2t_evil_ryu_fingerprint_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_evil_ryu_fingerprint_tests)

# Launcher and window behaviour that needs no window: keyboard remapping, Escape not quitting, per-monitor DPI
# helpers, the input-aware cursor and the window title.
foreach(_test keyboard launcher_quit launcher_gamepad dpi window_host player_name)
    set(_name ssf2t_${_test}_tests)
    add_executable(${_name} EXCLUDE_FROM_ALL tests/${_test}_tests.cpp)
    target_include_directories(${_name} PRIVATE src)
    target_include_directories(${_name} SYSTEM PRIVATE "${SSF2T_SDK_DIR}/include" "${_trg_dir}/include")
    target_compile_definitions(${_name} PRIVATE SSF2T_SRC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src")
    add_dependencies(ssf2t_runtime_tests ${_name})
endforeach()
target_sources(ssf2t_keyboard_tests PRIVATE
    src/localization/game_text.cpp src/localization/pt_br_game_text.cpp src/localization/pt_br_ui_text.cpp src/localization/fr_fr_ui_text.cpp src/localization/de_de_ui_text.cpp src/localization/it_it_ui_text.cpp src/localization/es_es_ui_text.cpp src/localization/ui_text.cpp)

add_executable(ssf2t_menu_text_tests EXCLUDE_FROM_ALL tests/menu_text_tests.cpp)
target_include_directories(ssf2t_menu_text_tests PRIVATE src)
target_compile_definitions(ssf2t_menu_text_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_menu_text_tests)

# pt-BR localization: registration, the translated tables against the real game string tables and fonts. Headless.
add_executable(ssf2t_localization_tests EXCLUDE_FROM_ALL tests/localization_tests.cpp
    src/localization/arcade_quotes.cpp src/localization/arcade_quotes_patch.cpp
    src/localization/baked_texture.cpp src/localization/pt_br_baked_textures.cpp
    src/localization/game_text.cpp src/localization/pt_br_game_text.cpp
    src/localization/ui_text.cpp src/localization/pt_br_ui_text.cpp src/localization/fr_fr_ui_text.cpp src/localization/de_de_ui_text.cpp src/localization/it_it_ui_text.cpp src/localization/es_es_ui_text.cpp
    src/updater/third_party/miniz/miniz.c)
target_include_directories(ssf2t_localization_tests PRIVATE src)
target_compile_definitions(ssf2t_localization_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_localization_tests)

add_executable(ssf2t_launcher_settings_tests EXCLUDE_FROM_ALL tests/launcher_settings_tests.cpp)
target_include_directories(ssf2t_launcher_settings_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_launcher_settings_tests)

# Launcher visual contracts: page order and icons, sidebar fit, layout constants of the patched TRG Launcher. Headless.
add_executable(ssf2t_launcher_visual_tests EXCLUDE_FROM_ALL tests/launcher_visual_tests.cpp
    src/launcher_page_icons.cpp "${SSF2T_PAGE_ICON_SOURCE}")
target_include_directories(ssf2t_launcher_visual_tests PRIVATE src "${CMAKE_CURRENT_SOURCE_DIR}" "${_trg_dir}/include")
target_compile_definitions(ssf2t_launcher_visual_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    SSF2T_TRG_DIR="${_trg_dir}")
add_dependencies(ssf2t_runtime_tests ssf2t_launcher_visual_tests)

add_executable(ssf2t_fight_area_tests EXCLUDE_FROM_ALL tests/fight_area_tests.cpp)
target_include_directories(ssf2t_fight_area_tests PRIVATE src)
target_compile_definitions(ssf2t_fight_area_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_fight_area_tests)

# Graphics card setting: values, persistence, registration and, on Windows, the DXGI adapter order. Headless.
add_executable(ssf2t_graphics_adapter_tests EXCLUDE_FROM_ALL tests/graphics_adapter_tests.cpp src/graphics_adapters.cpp)
target_include_directories(ssf2t_graphics_adapter_tests PRIVATE src)
target_include_directories(ssf2t_graphics_adapter_tests SYSTEM PRIVATE "${SSF2T_SDK_DIR}/include" "${_trg_dir}/include")
target_link_libraries(ssf2t_graphics_adapter_tests PRIVATE trg::launcher)
if(WIN32)
    target_link_libraries(ssf2t_graphics_adapter_tests PRIVATE dxgi d3d12)
else()
    target_link_libraries(ssf2t_graphics_adapter_tests PRIVATE ${CMAKE_DL_LIBS})
    add_library(ssf2t_fake_vulkan SHARED EXCLUDE_FROM_ALL tests/fake_vulkan_driver.cpp)
    target_include_directories(ssf2t_fake_vulkan SYSTEM PRIVATE "${SSF2T_SDK_DIR}/include")
    add_dependencies(ssf2t_graphics_adapter_tests ssf2t_fake_vulkan)
    target_compile_definitions(ssf2t_graphics_adapter_tests PRIVATE SSF2T_FAKE_VULKAN_LIBRARY="$<TARGET_FILE:ssf2t_fake_vulkan>")
endif()
target_compile_definitions(ssf2t_graphics_adapter_tests PRIVATE SSF2T_SRC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src")
add_dependencies(ssf2t_runtime_tests ssf2t_graphics_adapter_tests)

# Infinite Time: the setting, the F10 toggle, the notice and the timer hook decision. Headless.
add_executable(ssf2t_infinite_time_tests EXCLUDE_FROM_ALL tests/infinite_time_tests.cpp
    src/updater/sha256.cpp src/updater/update_paths.cpp)
target_include_directories(ssf2t_infinite_time_tests PRIVATE src)
target_link_libraries(ssf2t_infinite_time_tests PRIVATE trg::launcher)
target_compile_definitions(ssf2t_infinite_time_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_infinite_time_tests)

# The Netplay Determinism Test setting: default, launcher wiring and persisted value. Headless.
add_executable(ssf2t_netplay_setting_tests EXCLUDE_FROM_ALL tests/netplay_setting_tests.cpp)
target_include_directories(ssf2t_netplay_setting_tests PRIVATE src)
target_link_libraries(ssf2t_netplay_setting_tests PRIVATE trg::launcher)
target_compile_definitions(ssf2t_netplay_setting_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_netplay_setting_tests)

# Netplay foundation: packets, rollback core, session, UDP loopback and the guest bindings. Headless; the UDP test
# binds 127.0.0.1 only.
foreach(_test packet rollback session guest input state online_game_socket)
    set(_name ssf2t_netplay_${_test}_tests)
    add_executable(${_name} EXCLUDE_FROM_ALL tests/netplay_${_test}_tests.cpp ${SSF2T_NETPLAY_SOURCES})
    target_include_directories(${_name} PRIVATE src tests)
    target_compile_definitions(${_name} PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(${_name} PRIVATE -Wall -Wextra)
    if(WIN32)
        target_link_libraries(${_name} PRIVATE ws2_32)
    endif()
    add_dependencies(ssf2t_runtime_tests ${_name})
endforeach()

# Online play: protocol and the service state machine over a scripted channel. Headless; nothing opens a window.
foreach(_test protocol service session)
    set(_name ssf2t_online_${_test}_tests)
    add_executable(${_name} EXCLUDE_FROM_ALL tests/online_${_test}_tests.cpp ${SSF2T_ONLINE_SOURCES})
    target_include_directories(${_name} PRIVATE src tests)
    target_compile_options(${_name} PRIVATE -Wall -Wextra)
    target_link_libraries(${_name} PRIVATE ${SSF2T_ONLINE_LIBS})
    add_dependencies(ssf2t_runtime_tests ${_name})
endforeach()

# Epic social layer: the model and its wire (online/social.h), the mailbox client and the invitation hand-off. Headless.
add_executable(ssf2t_social_tests EXCLUDE_FROM_ALL tests/social_tests.cpp ${SSF2T_ONLINE_SOURCES})
target_include_directories(ssf2t_social_tests PRIVATE src tests)
target_compile_options(ssf2t_social_tests PRIVATE -Wall -Wextra)
target_link_libraries(ssf2t_social_tests PRIVATE ${SSF2T_ONLINE_LIBS})
add_dependencies(ssf2t_runtime_tests ssf2t_social_tests)

# Online fight telemetry: the reporter, the guest reads on both images, the service queue and the wire message. Headless.
add_executable(ssf2t_fight_telemetry_tests EXCLUDE_FROM_ALL tests/fight_telemetry_tests.cpp ${SSF2T_ONLINE_SOURCES})
target_include_directories(ssf2t_fight_telemetry_tests PRIVATE src tests)
target_compile_definitions(ssf2t_fight_telemetry_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_fight_telemetry_tests PRIVATE -Wall -Wextra)
target_link_libraries(ssf2t_fight_telemetry_tests PRIVATE ${SSF2T_ONLINE_LIBS})
add_dependencies(ssf2t_runtime_tests ssf2t_fight_telemetry_tests)

add_executable(ssf2t_online_ranked_tests EXCLUDE_FROM_ALL tests/online_ranked_tests.cpp)
target_include_directories(ssf2t_online_ranked_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_online_ranked_tests)

add_executable(ssf2t_online_setting_tests EXCLUDE_FROM_ALL tests/online_setting_tests.cpp)
target_include_directories(ssf2t_online_setting_tests PRIVATE src)
target_link_libraries(ssf2t_online_setting_tests PRIVATE trg::launcher)
target_compile_definitions(ssf2t_online_setting_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_online_setting_tests)

add_executable(ssf2t_player_match_tests EXCLUDE_FROM_ALL tests/player_match_tests.cpp src/player_match.cpp
    src/player_match_net.cpp src/online/protocol.cpp src/updater/json.cpp)
target_include_directories(ssf2t_player_match_tests PRIVATE src)
target_compile_options(ssf2t_player_match_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_player_match_tests)

add_executable(ssf2t_guest_ui_tests EXCLUDE_FROM_ALL tests/guest_ui_tests.cpp)
target_include_directories(ssf2t_guest_ui_tests PRIVATE src)
target_compile_definitions(ssf2t_guest_ui_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_guest_ui_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_guest_ui_tests)

add_executable(ssf2t_player_match_lobby_tests EXCLUDE_FROM_ALL tests/player_match_lobby_tests.cpp
    src/player_match_lobby.cpp)
target_include_directories(ssf2t_player_match_lobby_tests PRIVATE src)
target_compile_definitions(ssf2t_player_match_lobby_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_player_match_lobby_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_player_match_lobby_tests)

add_executable(ssf2t_online_menu_tests EXCLUDE_FROM_ALL tests/online_menu_tests.cpp src/online_menu.cpp
    src/player_match.cpp src/player_match_net.cpp src/online/protocol.cpp src/updater/json.cpp)
target_include_directories(ssf2t_online_menu_tests PRIVATE src)
target_compile_definitions(ssf2t_online_menu_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_online_menu_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_online_menu_tests)

add_executable(ssf2t_player_match_net_tests EXCLUDE_FROM_ALL tests/player_match_net_tests.cpp src/player_match.cpp
    src/player_match_net.cpp src/netplay/lobby_mux.cpp src/netplay/udp_transport.cpp src/online/protocol.cpp
    src/updater/json.cpp)
target_include_directories(ssf2t_player_match_net_tests PRIVATE src)
target_compile_definitions(ssf2t_player_match_net_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_player_match_net_tests PRIVATE -Wall -Wextra)
if(WIN32)
    target_link_libraries(ssf2t_player_match_net_tests PRIVATE ws2_32)
endif()
add_dependencies(ssf2t_runtime_tests ssf2t_player_match_net_tests)

add_executable(ssf2t_achievement_tests EXCLUDE_FROM_ALL tests/achievement_tests.cpp)
target_include_directories(ssf2t_achievement_tests PRIVATE src "${SSF2T_SDK_DIR}/include")
target_compile_definitions(ssf2t_achievement_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_achievement_tests)

add_executable(ssf2t_game_files_tests EXCLUDE_FROM_ALL tests/game_files_tests.cpp src/game_files.cpp src/stfs.cpp
    src/updater/sha256.cpp src/updater/update_paths.cpp
    src/localization/game_text.cpp src/localization/pt_br_game_text.cpp src/localization/pt_br_ui_text.cpp src/localization/fr_fr_ui_text.cpp src/localization/de_de_ui_text.cpp src/localization/it_it_ui_text.cpp src/localization/es_es_ui_text.cpp src/localization/ui_text.cpp)
target_include_directories(ssf2t_game_files_tests PRIVATE src)
target_compile_definitions(ssf2t_game_files_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_game_files_tests)

# Reads the game's achievements through a runtime without graphics; skips without game\extracted.
add_executable(ssf2t_achievement_metadata_tests EXCLUDE_FROM_ALL tests/achievement_metadata_tests.cpp src/launcher_achievements.cpp)
target_include_directories(ssf2t_achievement_metadata_tests PRIVATE src)
target_compile_definitions(ssf2t_achievement_metadata_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(ssf2t_achievement_metadata_tests PRIVATE rex::runtime)
add_custom_command(TARGET ssf2t_achievement_metadata_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:rex::runtime>" "$<TARGET_FILE_DIR:ssf2t_achievement_metadata_tests>"
    VERBATIM
)
if(NOT WIN32)
    set_target_properties(ssf2t_achievement_metadata_tests PROPERTIES BUILD_RPATH "$ORIGIN")
endif()
add_dependencies(ssf2t_runtime_tests ssf2t_achievement_metadata_tests)

# Runtime patch tests: the patched logic modeled in isolation, and the patch text checked for the changes it must make.
find_package(Threads REQUIRED)
foreach(_test guest_clock d3d12_transfer_short_circuit d3d12_sampler_memo shared_memory_fast_path
        gpu_draw_state_memo d3d12_async_submission gpu_register_wake gpu_fence_wait)
    set(_name ssf2t_${_test}_tests)
    add_executable(${_name} EXCLUDE_FROM_ALL tests/${_test}_tests.cpp)
    target_include_directories(${_name} PRIVATE src)
    target_compile_definitions(${_name} PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(${_name} PRIVATE Threads::Threads)
    ssf2t_enable_thinlto(${_name})
    add_dependencies(ssf2t_runtime_tests ${_name})
endforeach()
if(WIN32)
    target_link_libraries(ssf2t_gpu_fence_wait_tests PRIVATE synchronization)
endif()

# ssf2t-setup: installs the player's game package and Title Update #1 without the launcher window (RecompLauncher's
# setup step, recomplauncher.json "prepare").
add_executable(ssf2t-setup src/setup_main.cpp src/game_files.cpp src/stfs.cpp src/localization/game_text.cpp
    src/character/character_packages.cpp src/updater/third_party/miniz/miniz.c
    src/updater/sha256.cpp src/updater/update_paths.cpp
    src/localization/pt_br_game_text.cpp src/localization/pt_br_ui_text.cpp src/localization/fr_fr_ui_text.cpp src/localization/de_de_ui_text.cpp src/localization/it_it_ui_text.cpp src/localization/es_es_ui_text.cpp src/localization/ui_text.cpp)
target_include_directories(ssf2t-setup PRIVATE src)
target_compile_definitions(ssf2t-setup PRIVATE SSF2T_REQUIRE_TITLE_UPDATE=$<BOOL:${SSF2T_REQUIRE_TITLE_UPDATE}>)
target_compile_options(ssf2t-setup PRIVATE -Wall -Wextra)
if(WIN32)
    target_link_libraries(ssf2t-setup PRIVATE shell32)
    target_link_options(ssf2t-setup PRIVATE -static)
    set_property(TARGET ssf2t-setup PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
elseif(UNIX AND NOT APPLE)
    # RecompLauncher runs the extracted helper directly, outside AppRun's library setup.
    set_target_properties(ssf2t-setup PROPERTIES BUILD_RPATH "$ORIGIN/../lib")
endif()
add_dependencies(ssf2t_hd_remix ssf2t-setup)

# Updater logic without the runtime: versions, release JSON, SHA-256, ZIP safety, staging, jobs and rollback.
add_executable(ssf2t_update_tests EXCLUDE_FROM_ALL
    tests/update_tests.cpp
    src/updater/github_release.cpp
    src/updater/install_integrity.cpp
    src/updater/install_transaction.cpp
    src/updater/json.cpp
    src/updater/sha256.cpp
    src/updater/update_job.cpp
    src/updater/update_lock.cpp
    src/updater/update_paths.cpp
    src/updater/update_platform.cpp
    src/updater/update_zip.cpp
    src/updater/version.cpp
    src/updater/third_party/miniz/miniz.c
)
target_include_directories(ssf2t_update_tests PRIVATE src)
target_compile_definitions(ssf2t_update_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_update_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_update_tests)

# Signed release manifests: SHA-512, Ed25519 (RFC 8032 vectors and a key of tools/release/sign_release.py),
# SHA256SUMS.txt parsing.
add_executable(ssf2t_release_signature_tests EXCLUDE_FROM_ALL tests/release_signature_tests.cpp
    src/updater/ed25519.cpp src/updater/release_signature.cpp)
target_include_directories(ssf2t_release_signature_tests PRIVATE src)
target_compile_options(ssf2t_release_signature_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_release_signature_tests)
if(WIN32)
    target_link_libraries(ssf2t_update_tests PRIVATE shell32)

    add_executable(ssf2t_update_restart_marker WIN32 EXCLUDE_FROM_ALL tests/update_restart_marker.cpp)
    target_link_options(ssf2t_update_restart_marker PRIVATE -static)
    target_compile_options(ssf2t_update_restart_marker PRIVATE -Wall -Wextra)

    add_executable(ssf2t_update_helper_tests EXCLUDE_FROM_ALL tests/update_helper_tests.cpp)
    target_link_libraries(ssf2t_update_helper_tests PRIVATE shell32)
    target_compile_options(ssf2t_update_helper_tests PRIVATE -Wall -Wextra)
    target_compile_definitions(ssf2t_update_helper_tests PRIVATE
        SSF2T_UPDATER_EXE="$<TARGET_FILE:trg-updater>"
        SSF2T_RESTART_MARKER_EXE="$<TARGET_FILE:ssf2t_update_restart_marker>")
    add_dependencies(ssf2t_update_helper_tests trg-updater ssf2t_update_restart_marker)
    add_dependencies(ssf2t_runtime_tests ssf2t_update_helper_tests)
endif()

# The runtime reads its cvars from <exe dir>/ssf2t_hd_remix.toml.
add_custom_command(TARGET ssf2t_hd_remix POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/config/ssf2t_hd_remix.toml"
        "$<TARGET_FILE_DIR:ssf2t_hd_remix>"
    VERBATIM
)

add_custom_command(TARGET ssf2t_hd_remix POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:ssf2t_hd_remix>/assets/launcher"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/launcher/header-art.png"
        "$<TARGET_FILE_DIR:ssf2t_hd_remix>/assets/launcher/header-art.png"
    VERBATIM
)

# Runs on every build, so the runtime folder always holds exactly the packages this source names.
add_custom_target(ssf2t_character_packages ALL
    COMMAND ${CMAKE_COMMAND}
        "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/assets/characters"
        "-DDEST=$<TARGET_FILE_DIR:ssf2t_hd_remix>/assets/characters"
        "-DTABLE=${CMAKE_CURRENT_SOURCE_DIR}/src/character/character_packages.h"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/stage_character_packages.cmake"
    VERBATIM
)

# Logging, crash report and diagnostics tests, not part of the default build (tools/test.ps1):
#   cmake --build <dir> --target ssf2t_runtime_tests
add_executable(ssf2t_relaunch_tests EXCLUDE_FROM_ALL tests/relaunch_tests.cpp)
target_include_directories(ssf2t_relaunch_tests PRIVATE src)
target_compile_definitions(ssf2t_relaunch_tests PRIVATE SSF2T_SRC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src")
add_dependencies(ssf2t_runtime_tests ssf2t_relaunch_tests)

add_executable(ssf2t_user_data_tests EXCLUDE_FROM_ALL tests/user_data_tests.cpp src/user_data.cpp)
target_include_directories(ssf2t_user_data_tests PRIVATE src)
target_compile_definitions(ssf2t_user_data_tests PRIVATE SSF2T_SRC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src")
add_dependencies(ssf2t_runtime_tests ssf2t_user_data_tests)

add_executable(ssf2t_file_dialog_tests EXCLUDE_FROM_ALL tests/file_dialog_tests.cpp "${_trg_dir}/src/file_dialog.cpp")
target_include_directories(ssf2t_file_dialog_tests PRIVATE "${_trg_dir}/include")
add_dependencies(ssf2t_runtime_tests ssf2t_file_dialog_tests)

add_executable(ssf2t_log_path_tests EXCLUDE_FROM_ALL tests/log_path_tests.cpp src/log_path.cpp)
target_include_directories(ssf2t_log_path_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_log_path_tests)

add_executable(ssf2t_lifecycle_tests EXCLUDE_FROM_ALL tests/lifecycle_tests.cpp)
target_include_directories(ssf2t_lifecycle_tests PRIVATE src)
target_compile_definitions(ssf2t_lifecycle_tests PRIVATE SSF2T_SRC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src")
add_dependencies(ssf2t_runtime_tests ssf2t_lifecycle_tests)

add_executable(ssf2t_diagnostics_tests EXCLUDE_FROM_ALL tests/diagnostics_tests.cpp src/diagnostics.cpp)
target_include_directories(ssf2t_diagnostics_tests PRIVATE src)
add_dependencies(ssf2t_runtime_tests ssf2t_diagnostics_tests)

add_executable(ssf2t_crash_report_tests EXCLUDE_FROM_ALL tests/crash_report_tests.cpp src/crash_report.cpp)
target_include_directories(ssf2t_crash_report_tests PRIVATE src)
target_compile_definitions(ssf2t_crash_report_tests PRIVATE
    SSF2T_PORT_VERSION="${PROJECT_VERSION}"
    SSF2T_BUILD_CONFIG="RelWithDebInfo")
if(WIN32)
    target_link_libraries(ssf2t_crash_report_tests PRIVATE shell32)
else()
    target_link_libraries(ssf2t_crash_report_tests PRIVATE ${CMAKE_DL_LIBS})
endif()
add_dependencies(ssf2t_runtime_tests ssf2t_crash_report_tests)

add_executable(ssf2t_active_log_tests EXCLUDE_FROM_ALL tests/active_log_tests.cpp src/active_log.cpp src/log_filter.cpp)
target_include_directories(ssf2t_active_log_tests PRIVATE src)
target_include_directories(ssf2t_active_log_tests SYSTEM PRIVATE "${SSF2T_SDK_DIR}/include")
target_link_libraries(ssf2t_active_log_tests PRIVATE rex::runtime)
add_custom_command(TARGET ssf2t_active_log_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:rex::runtime>" "$<TARGET_FILE_DIR:ssf2t_active_log_tests>"
    VERBATIM
)
if(NOT WIN32)
    set_target_properties(ssf2t_active_log_tests PROPERTIES BUILD_RPATH "$ORIGIN")
endif()
add_dependencies(ssf2t_runtime_tests ssf2t_active_log_tests)

# Detailed logging, the Minimal log filter and the session log handoff.
add_executable(ssf2t_log_filter_tests EXCLUDE_FROM_ALL
    tests/log_filter_tests.cpp
    src/active_log.cpp
    src/crash_report.cpp
    src/log_filter.cpp
    src/session_log.cpp
)
target_include_directories(ssf2t_log_filter_tests PRIVATE src)
target_include_directories(ssf2t_log_filter_tests SYSTEM PRIVATE "${SSF2T_SDK_DIR}/include")
target_compile_definitions(ssf2t_log_filter_tests PRIVATE
    SSF2T_SRC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src"
    SSF2T_PORT_VERSION="${PROJECT_VERSION}"
    SSF2T_BUILD_CONFIG="RelWithDebInfo")
target_link_libraries(ssf2t_log_filter_tests PRIVATE rex::runtime)
if(WIN32)
    target_link_libraries(ssf2t_log_filter_tests PRIVATE shell32)
else()
    target_link_libraries(ssf2t_log_filter_tests PRIVATE ${CMAKE_DL_LIBS})
endif()
add_custom_command(TARGET ssf2t_log_filter_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:rex::runtime>" "$<TARGET_FILE_DIR:ssf2t_log_filter_tests>"
    VERBATIM
)
if(NOT WIN32)
    set_target_properties(ssf2t_log_filter_tests PROPERTIES BUILD_RPATH "$ORIGIN")
endif()
add_dependencies(ssf2t_runtime_tests ssf2t_log_filter_tests)

# Both recompiled game images are in the one executable and the build keeps them current. Static, headless.
add_executable(ssf2t_guest_build_tests EXCLUDE_FROM_ALL tests/guest_build_tests.cpp)
target_compile_definitions(ssf2t_guest_build_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_guest_build_tests)

# Both game images have the same features: every per-build table and hook has its counterpart, and against the real
# images in gamenalysis every address pair names the same code or data and every fingerprint matches its own image.
add_executable(ssf2t_guest_parity_tests EXCLUDE_FROM_ALL tests/guest_parity_tests.cpp src/updater/sha256.cpp
    src/updater/update_paths.cpp)
target_include_directories(ssf2t_guest_parity_tests PRIVATE src)
target_compile_definitions(ssf2t_guest_parity_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_guest_parity_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_guest_parity_tests)

# Every wire format is byte-identical on every platform: tests/wire-vectors.txt.
set(_wire_sources ${SSF2T_NETPLAY_SOURCES})
foreach(_online_source IN LISTS SSF2T_ONLINE_SOURCES)
    if(NOT _online_source IN_LIST _wire_sources)
        list(APPEND _wire_sources ${_online_source})
    endif()
endforeach()
add_executable(ssf2t_wire_parity_tests EXCLUDE_FROM_ALL tests/wire_parity_tests.cpp ${_wire_sources})
target_include_directories(ssf2t_wire_parity_tests PRIVATE src)
target_compile_definitions(ssf2t_wire_parity_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_wire_parity_tests PRIVATE -Wall -Wextra)
target_link_libraries(ssf2t_wire_parity_tests PRIVATE ${SSF2T_ONLINE_LIBS})
add_dependencies(ssf2t_runtime_tests ssf2t_wire_parity_tests)

# Windows and Linux offer the same features: platform pairs, build lists, packaging and version. Static.
add_executable(ssf2t_platform_parity_tests EXCLUDE_FROM_ALL tests/platform_parity_tests.cpp)
target_compile_definitions(ssf2t_platform_parity_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_platform_parity_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_platform_parity_tests)

# Every supported game build and platform exposes the same features (src/feature_parity.h). Static, headless.
add_executable(ssf2t_global_feature_parity_tests EXCLUDE_FROM_ALL tests/global_feature_parity_tests.cpp)
target_include_directories(ssf2t_global_feature_parity_tests PRIVATE src tests)
target_compile_definitions(ssf2t_global_feature_parity_tests PRIVATE SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ssf2t_global_feature_parity_tests PRIVATE -Wall -Wextra)
add_dependencies(ssf2t_runtime_tests ssf2t_global_feature_parity_tests)

# A development build without the Title Update image: the base game alone is ready, a Title Update never is.
add_executable(ssf2t_game_files_base_only_tests EXCLUDE_FROM_ALL tests/game_files_base_only_tests.cpp src/game_files.cpp src/stfs.cpp
    src/updater/sha256.cpp src/updater/update_paths.cpp
    src/localization/game_text.cpp src/localization/pt_br_game_text.cpp src/localization/pt_br_ui_text.cpp src/localization/fr_fr_ui_text.cpp src/localization/de_de_ui_text.cpp src/localization/it_it_ui_text.cpp src/localization/es_es_ui_text.cpp src/localization/ui_text.cpp)
target_include_directories(ssf2t_game_files_base_only_tests PRIVATE src)
target_compile_definitions(ssf2t_game_files_base_only_tests PRIVATE SSF2T_TITLE_UPDATE_IMAGE=0
    SSF2T_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
add_dependencies(ssf2t_runtime_tests ssf2t_game_files_base_only_tests)

# AppImage paths and the Linux self-updater, run against real folders. Headless: the "restarted" program is a script.
if(UNIX AND NOT APPLE)
    add_executable(ssf2t_linux_appimage_tests EXCLUDE_FROM_ALL tests/linux_appimage_tests.cpp
        src/log_path.cpp src/port_folder.cpp src/user_data.cpp
        src/updater/sha256.cpp src/updater/update_paths.cpp src/updater/update_platform.cpp)
    target_include_directories(ssf2t_linux_appimage_tests PRIVATE src)
    target_include_directories(ssf2t_linux_appimage_tests SYSTEM PRIVATE "${SSF2T_SDK_DIR}/include" "${_trg_dir}/include")
    target_compile_definitions(ssf2t_linux_appimage_tests PRIVATE
        SSF2T_PORT_VERSION="${PROJECT_VERSION}"
        SSF2T_BUILD_CONFIG="RelWithDebInfo")
    target_link_libraries(ssf2t_linux_appimage_tests PRIVATE rex::runtime trg::launcher Threads::Threads ${CMAKE_DL_LIBS})
    add_custom_command(TARGET ssf2t_linux_appimage_tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:rex::runtime>" "$<TARGET_FILE_DIR:ssf2t_linux_appimage_tests>"
        VERBATIM
    )
    set_target_properties(ssf2t_linux_appimage_tests PROPERTIES BUILD_RPATH "$ORIGIN")
    add_dependencies(ssf2t_runtime_tests ssf2t_linux_appimage_tests)
endif()

# Suites that link program sources which show text through Tr().
foreach(_localized_test ssf2t_online_menu_tests
        ssf2t_player_match_net_tests ssf2t_player_match_tests ssf2t_keyboard_tests
        ssf2t_online_protocol_tests ssf2t_online_service_tests)
    if(TARGET ${_localized_test})
        target_sources(${_localized_test} PRIVATE
            src/localization/game_text.cpp src/localization/pt_br_game_text.cpp src/localization/pt_br_ui_text.cpp src/localization/fr_fr_ui_text.cpp src/localization/de_de_ui_text.cpp src/localization/it_it_ui_text.cpp src/localization/es_es_ui_text.cpp src/localization/ui_text.cpp)
    endif()
endforeach()
