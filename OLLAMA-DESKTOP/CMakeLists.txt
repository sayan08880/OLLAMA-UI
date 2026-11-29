cmake_minimum_required(VERSION 3.16)

project(OLLAMA-DESKTOP VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

add_executable(OLLAMA-DESKTOP
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/ollamaclient.cpp
    src/ollamaclient.h
    src/chatmessage.cpp
    src/chatmessage.h
    resources/resources.qrc
)

target_link_libraries(OLLAMA-DESKTOP
    PRIVATE
    Qt6::Widgets
    Qt6::Network
)

install(TARGETS OLLAMA-DESKTOP DESTINATION bin)
