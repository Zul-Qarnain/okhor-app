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

# Okhor tray app: system-tray (অ) control centre — layout
# menu, Bijoy toggle, Settings window with live typing
# test. Loads okhor-bridge.dll dynamically at runtime (same
# as the TIP), so it only needs the DLL beside the exe.
add_executable(okhor-tray WIN32 src/okhor_tray.cpp)
target_compile_features(okhor-tray PRIVATE cxx_std_17)
target_link_libraries(okhor-tray PRIVATE shlwapi ole32 oleaut32 uuid shell32 user32 gdi32 comctl32)
if(MSVC)
    target_compile_options(okhor-tray PRIVATE /EHsc)
endif()
add_custom_command(TARGET okhor-tray POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${OKHOR_BRIDGE_DLL}" "$<TARGET_FILE_DIR:okhor-tray>/okhor-bridge.dll")
