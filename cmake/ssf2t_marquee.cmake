# A separate entry point using the same Marquee dialog and settings as the game.
set(_marquee_sources
    src/marquee_main.cpp
    src/music/preview.cpp
    src/active_log.cpp
    src/character/character_setting_flags.cpp
    src/character/character_packages.cpp
    src/crash_report.cpp
    src/diagnostics.cpp
    src/file_picker.cpp
    src/game_files.cpp
    src/graphics_adapters.cpp
    src/imgui_gamepad.cpp
    src/launcher.cpp
    src/launcher_achievements.cpp
    src/launcher_page_icons.cpp
    src/log_filter.cpp
    src/log_path.cpp
    src/online_page.cpp
    src/online_runtime.cpp
    src/platform.cpp
    src/port_folder.cpp
    src/session_log.cpp
    src/settings.cpp
    src/stfs.cpp
    src/system_info.cpp
    src/update_config.cpp
    src/updater/ed25519.cpp
    src/updater/github_release.cpp
    src/updater/install_integrity.cpp
    src/updater/install_transaction.cpp
    src/updater/release_signature.cpp
    src/updater/update_controller.cpp
    src/updater/update_job.cpp
    src/updater/update_lock.cpp
    src/updater/update_platform.cpp
    src/updater/update_ui.cpp
    src/updater/update_zip.cpp
    src/updater/version.cpp
    src/updater/third_party/miniz/miniz.c
    src/user_data.cpp
    "${SSF2T_PAGE_ICON_SOURCE}"
    ${SSF2T_ONLINE_SOURCES}
)
if(WIN32)
    enable_language(RC)
    set(SSF2T_APP_RC "${CMAKE_CURRENT_BINARY_DIR}/marquee.rc")
    set(SSF2T_APP_MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/marquee.manifest")
    configure_file(packaging/windows/ssf2t_hd_remix.manifest "${SSF2T_APP_MANIFEST}" @ONLY)
    configure_file(packaging/windows/ssf2t_hd_remix.rc.in "${SSF2T_APP_RC}" @ONLY)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
        string(REPLACE " -Xlinker /MANIFEST:EMBED" "" CMAKE_CXX_LINK_EXECUTABLE "${CMAKE_CXX_LINK_EXECUTABLE}")
        string(REPLACE "<LINK_FLAGS>" "-Xlinker /MANIFEST:EMBED <LINK_FLAGS>" CMAKE_CXX_LINK_EXECUTABLE "${CMAKE_CXX_LINK_EXECUTABLE}")
    endif()
    add_executable(HDRemixEnhanced WIN32 ${_marquee_sources} "${SSF2T_APP_RC}")
    target_link_libraries(HDRemixEnhanced PRIVATE shcore synchronization dxgi)
    target_link_options(HDRemixEnhanced PRIVATE "LINKER:/MANIFEST:NO" "LINKER:/alternatename:__imp_itoa=__imp__itoa")
else()
    add_executable(HDRemixEnhanced ${_marquee_sources})
    set_target_properties(HDRemixEnhanced PROPERTIES BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "$ORIGIN;$ORIGIN/../lib")
endif()
target_include_directories(HDRemixEnhanced PRIVATE src "${CMAKE_CURRENT_SOURCE_DIR}" "${SSF2T_EOS_HEADER_DIR}")
target_link_libraries(HDRemixEnhanced PRIVATE rex::runtime trg::launcher ${SSF2T_ONLINE_LIBS} ${CMAKE_DL_LIBS})
target_compile_definitions(HDRemixEnhanced PRIVATE SSF2T_PORT_VERSION="${PROJECT_VERSION}"
    SSF2T_TRG_VERSION="${SSF2T_TRG_VERSION}" SSF2T_BUILD_CONFIG="$<CONFIG>"
    SSF2T_REQUIRE_TITLE_UPDATE=1 SSF2T_TITLE_UPDATE_IMAGE=1 SSF2T_STANDALONE_MARQUEE=1)
rexglue_configure_target(HDRemixEnhanced GPU_PLUGINS xenos)
add_custom_command(TARGET HDRemixEnhanced POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:rex::runtime>" "$<TARGET_FILE:rex::gpu-xenos>"
        "$<TARGET_FILE_DIR:HDRemixEnhanced>"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:HDRemixEnhanced>/assets/launcher"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/launcher/header-art.png"
        "$<TARGET_FILE_DIR:HDRemixEnhanced>/assets/launcher/header-art.png"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/config/ssf2t_hd_remix.toml"
        "$<TARGET_FILE_DIR:HDRemixEnhanced>/ssf2t_hd_remix.toml"
    VERBATIM)
