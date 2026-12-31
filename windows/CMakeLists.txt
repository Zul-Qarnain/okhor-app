# Okhor TSF text input processor (Windows).
#
# Build (MSVC, from a Visual Studio developer shell):
#   cmake -S windows -B build-win -DOKHOR_BRIDGE_DLL=<path to okhor-bridge.dll>
#   cmake --build build-win --config Release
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
if(OKHOR_BRIDGE_DLL)
    add_custom_command(TARGET okhor-tip POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${OKHOR_BRIDGE_DLL}" "$<TARGET_FILE_DIR:okhor-tip>/okhor-bridge.dll")
endif()
