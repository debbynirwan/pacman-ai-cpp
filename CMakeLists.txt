cmake_minimum_required(VERSION 3.16.0)
project(pacman-ai-cpp VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Threads REQUIRED)
find_package(QT NAMES Qt6 Qt5 COMPONENTS Widgets REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Widgets REQUIRED)
find_package(spdlog REQUIRED)
find_package(yaml-cpp REQUIRED)

# yaml-cpp has had a namespace since version 0.8.
if(TARGET yaml-cpp::yaml-cpp)
    set(YAML_CPP_LIBRARY yaml-cpp::yaml-cpp)
else()
    set(YAML_CPP_LIBRARY yaml-cpp)
endif()

# Off by default, because new clang-tidy versions add checks that would break the build.
option(ENABLE_CLANG_TIDY "Run clang-tidy and treat its warnings as errors" OFF)
if(ENABLE_CLANG_TIDY)
    set(PACMAN_CLANG_TIDY clang-tidy;
        -checks=-*,clang-diagnostic-*,clang-analyzer-*,cppcoreguidelines-*,;
        -warnings-as-errors=*;)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(GTest REQUIRED)
endif()

add_subdirectory(game)
add_subdirectory(utilities)
add_subdirectory(agent)
add_subdirectory(sim_manager)
add_subdirectory(display)
add_subdirectory(main)
