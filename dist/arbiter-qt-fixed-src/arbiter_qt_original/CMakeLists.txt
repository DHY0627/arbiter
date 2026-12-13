cmake_minimum_required(VERSION 3.10)
project(arbiter_local_qt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 COMPONENTS Core Gui Widgets PrintSupport Network REQUIRED)

add_executable(arbiter_local
    src/main.cpp
    src/core.cpp
    src/setupinfo.cpp
    src/ftp.cpp
    src/stat.cpp
    src/report.cpp
    src/thread.cpp
    src/mainwindow.cpp
    src/dialogs.cpp
)

target_link_libraries(arbiter_local
    Qt5::Core Qt5::Gui Qt5::Widgets Qt5::PrintSupport Qt5::Network
)

# 单独的 filter 工具
add_executable(filter_tool tools/filter.cpp)
