cmake_minimum_required(VERSION 3.16)
project(jp-translator VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Core)

set(SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/apikeymanager.cpp
    src/jsonpreprocessor.cpp
    src/translationengine.cpp
    src/translationmemory.cpp
    src/propernounmanager.cpp
    src/propernoundialog.cpp
    src/translationmodemanager.cpp
)

set(HEADERS
    src/mainwindow.h
    src/apikeymanager.h
    src/jsonpreprocessor.h
    src/translationengine.h
    src/translationmemory.h
    src/propernounmanager.h
    src/propernoundialog.h
    src/translationmodemanager.h
)

add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Widgets
    Qt6::Network
    Qt6::Core
)

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
