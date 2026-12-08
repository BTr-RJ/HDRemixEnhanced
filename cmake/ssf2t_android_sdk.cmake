set(SSF2T_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/out/rexglue-sdk-src" CACHE PATH
    "Pinned ReXGlue source used to build the Android runtime")
set(_rex_android_include "${CMAKE_CURRENT_SOURCE_DIR}/out/build/android-arm64/include")
set(_rex_android_lib "${SSF2T_SDK_DIR}/out/android-${ANDROID_ABI}")
set(_rex_vendor "${SSF2T_SDK_DIR}/thirdparty")
set(REXGLUE_SHARE_DIR "${SSF2T_SDK_DIR}/src/ui")

foreach(_lib rexruntime rexgpu-xenos)
    if(NOT EXISTS "${_rex_android_lib}/lib${_lib}.so")
        message(FATAL_ERROR "Build ${_lib} for ${ANDROID_ABI} before configuring the Android game")
    endif()
endforeach()

add_library(rex::runtime SHARED IMPORTED)
set_target_properties(rex::runtime PROPERTIES
    IMPORTED_LOCATION "${_rex_android_lib}/librexruntime.so"
    INTERFACE_COMPILE_DEFINITIONS "REX_HAS_VULKAN=1;SPDLOG_FMT_EXTERNAL;SPDLOG_COMPILED_LIB"
    INTERFACE_INCLUDE_DIRECTORIES
        "${SSF2T_SDK_DIR}/include;${_rex_android_include};${_rex_vendor}/fmt/include;${_rex_vendor}/spdlog/include;${_rex_vendor}/simde;${_rex_vendor}/tomlplusplus/include;${_rex_vendor}/sdl3/include;${_rex_vendor}/imgui;${_rex_vendor}/vulkan-headers/include;${_rex_vendor}/vulkan-memory-allocator/include;${_rex_vendor}/spirv-tools/include"
)
add_library(rex::gpu-xenos SHARED IMPORTED)
set_target_properties(rex::gpu-xenos PROPERTIES
    IMPORTED_LOCATION "${_rex_android_lib}/librexgpu-xenos.so")
include("${SSF2T_SDK_DIR}/cmake/rexglue_helpers.cmake")
