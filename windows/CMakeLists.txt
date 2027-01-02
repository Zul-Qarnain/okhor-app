# Okhor TSF text input processor (Windows).
#
# Build (MSVC, from a Visual Studio developer shell):
#   cmake -S windows -B build-win
#   cmake --build build-win --config Release
# By default the bridge DLL is taken from ../bridge/okhor-bridge.dll
# (relative to this directory, i.e. <repo>/bridge/okhor-bridge.dll);
# override with -DOKHOR_BRIDGE_DLL=<absolute path> if it lives
# elsewhere. Do NOT pass $PWD/... from PowerShell: the runner's
# pwsh hands CMake the literal text "$PWD/bridge/okhor-bridge"
# plus a stray ".dll" argument, and the post-build copy fails.
#
# The bridge DLL is the Blood-built engine (bridge/libokhor):
#   blood build . --emit cdylib --target windows-x64 -o okhor-bridge.dll
# It is loaded dynamically by the TIP at runtime, so no import
# library is needed; it must sit next to okhor-tip.dll.
cmake_minimum_required(VERSION 3.20)
project(okhor-tip LANGUAGES CXX)

add_library(okhor-tip SHARED src/okhor_tsf.cpp)
target_compile_features(okhor-tip PRIVATE cxx_std_17)
target_link_libraries(okhor-tip PRIVATE shlwapi ole32 oleaut32 uuid)
if(MSVC)
    target_compile_options(okhor-tip PRIVATE /EHsc)
endif()

set(OKHOR_BRIDGE_DLL "" CACHE FILEPATH "Path to Blood-built okhor-bridge.dll")
if(NOT OKHOR_BRIDGE_DLL)
    # Default: <repo>/bridge/okhor-bridge.dll (this file is <repo>/windows/).
    set(OKHOR_BRIDGE_DLL "${CMAKE_CURRENT_SOURCE_DIR}/../bridge/okhor-bridge.dll")
endif()
file(TO_CMAKE_PATH "${OKHOR_BRIDGE_DLL}" OKHOR_BRIDGE_DLL)
if(NOT EXISTS "${OKHOR_BRIDGE_DLL}")
    message(FATAL_ERROR
        "okhor-bridge.dll not found at '${OKHOR_BRIDGE_DLL}'. "
        "Build it first: blood build . --emit cdylib "
        "--emit-header bridge/okhor_abi.h -o bridge/okhor-bridge.dll")
endif()
add_custom_command(TARGET okhor-tip POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${OKHOR_BRIDGE_DLL}" "$<TARGET_FILE_DIR:okhor-tip>/okhor-bridge.dll")

# NOTE (v0.6.0): the old C++ tray GUI (okhor-tray.exe) is
# REMOVED. The desktop GUI is now the Blood pkg/ui binary
# (okhor-gui.exe, built by `blood build okhorapp.gui.main`
# in CI — D3D12, no wgpu needed on Windows). This CMake
# project builds ONLY the TSF registration shim, which is
# minimal OS glue over the Blood bridge DLL; all typing
# logic stays in Blood (src/bridge.blood).
