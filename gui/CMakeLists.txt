# Okhor GUI — Qt6 Widgets desktop app (system tray + settings).
#
#   cmake -S gui -B build-gui
#   cmake --build build-gui
#
# Needs Qt6 (Core/Gui/Widgets) and the libokhor bridge at
# RUNTIME (loaded with dlopen; build it first with Blood:
#   blood build . --emit cdylib --emit-header bridge/okhor_abi.h -o bridge/libokhor.so
# and either run from the repo root, set OKHOR_BRIDGE, or use
# the packaged installers which place libokhor.so next to
# this binary). No link-time bridge dependency.
cmake_minimum_required(VERSION 3.16)
project(okhor-gui VERSION 0.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

add_executable(okhor-gui
    src/main.cpp
    src/main_window.cpp
    src/engine_client.cpp)
target_link_libraries(okhor-gui PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets ${CMAKE_DL_LIBS})

install(TARGETS okhor-gui RUNTIME DESTINATION bin)
install(FILES okhor-gui.desktop DESTINATION share/applications)
install(FILES okhor-gui.svg DESTINATION share/icons/hicolor/scalable/apps)
