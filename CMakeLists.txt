cmake_minimum_required(VERSION 3.16.0)
project(pacman-ai-cpp VERSION 0.1.0)

# Without optimization, agents that simulate many moves are too slow for the game.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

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

# Uses tfd_cpp if it is installed and downloads it otherwise. To use your own copy without
# installing it, set FETCHCONTENT_SOURCE_DIR_TFD_CPP to its directory.
find_package(tfd_cpp 0.2 QUIET)
if(NOT tfd_cpp_FOUND)
    include(FetchContent)
    FetchContent_Declare(tfd_cpp
        GIT_REPOSITORY https://github.com/debbynirwan/tfd_cpp.git
        GIT_TAG        59813e9d724822f19d3629c4e9398133f244c216)   # version 0.2.0
    FetchContent_MakeAvailable(tfd_cpp)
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
add_subdirectory(training)
add_subdirectory(display)
add_subdirectory(main)
