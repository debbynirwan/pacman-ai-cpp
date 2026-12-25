[![CI](https://github.com/debbynirwan/pacman-ai-cpp/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/debbynirwan/pacman-ai-cpp/actions/workflows/ci.yml)
# pacman-ai-cpp
Pac-man AI Framework written in c++17.

This framework can be used to evaluate AI Planning algorithms. All you need to do is write your pac-man implementation and provide a layout file.

More importantly, this framework can be used to learn AI Planning algorithms by writing their implementation in C++.

![pacman-ai-cpp](main/resources/pacman_screenshot.png)

## Related project
This project is inspired by [The Pac-Man Projects](https://web.archive.org/web/2023/http://ai.berkeley.edu/project_overview.html) of UC Berkeley.

# How to build and run the application
## Dependencies
To build the project you need to install the following dependencies:
* Compiler that supports C++17
* CMake 3.16 or newer
* clang-tidy (optional, for linter)
* Qt6 or Qt5 (for display)
* GTest (for building unit tests)
* spdlog (for logging)
* yaml-cpp (for configs)
* [tfd_cpp](https://github.com/debbynirwan/tfd_cpp) (for the `tfd` Pac-man). CMake downloads it if it is not installed, which requires git.

## Use docker container
The easiest way for you is to use the docker container to build and run the pacman-ai-cpp application.
After installing docker on your system, you can run the following command to build the docker image:

    docker build --tag pacman-ai-cpp:latest --file Dockerfile . 

### Starting container
To build the software, start your container at the root of the project by executing ```./setup.sh```.
It supports both Linux and Mac OS.

#### Using Docker container on Mac OS
If you are using the docker container on Mac OS, you must install [xquartz](https://www.xquartz.org/) before executing ```./setup.sh```. It is required to run GUI applications on containers. In the settings of XQuartz, under Security, turn on "Allow connections from network clients" and restart it.

In the container shell, you can then build and run the application as described below.

If you modify config or layout files, you have to execute ```cmake ..``` to copy them to the build directory.


## Build
To build the application, from the root directory, execute:

     mkdir build && cd build
     cmake ..
     make

To run the unit tests, execute ```ctest``` in the same directory.

To also run clang-tidy and treat its warnings as errors, execute ```cmake -DENABLE_CLANG_TIDY=ON ..``` instead.

# Examples
This framework comes with three Pac-men:
* `random`, see [random_pacman_impl.cpp](agent/random_pacman_impl.cpp). It simply checks the state of the world, get possible actions (not blocked by walls) and randomly chooses one.
* `nearest_food`, see [nearest_food_pacman_impl.cpp](agent/nearest_food_pacman_impl.cpp). It searches for the nearest food and keeps away from ghosts.
* `tfd`, see [tfd_pacman_impl.cpp](agent/tfd_pacman_impl.cpp). It plans its next moves with the hierarchical planner [tfd_cpp](https://github.com/debbynirwan/tfd_cpp).

In simulated games on [medium_5_ghosts.lay](layout_files/medium_5_ghosts.lay), `tfd` won 86% and `nearest_food` 74% of 4,000 games. `random` won none of 2,000.

## How the `tfd` Pac-man works
The planner breaks a task down into smaller ones until only moves are left. It tries the ways to do a task in this order:

| Task | Ways to do it |
|---|---|
| play | stop at the end of the plan; go to a capsule if a ghost is near, then play; go to the nearest food in one of the directions, then play; escape, then play |
| go to | stop at the target; move one step closer, then go to the target |

A move fails if it makes it too likely that a ghost catches Pac-man, and then the planner goes back and tries something else. To estimate this, Pac-man assumes that ghosts move randomly. Because nobody knows what they really do, Pac-man only does the first move and then makes a new plan. You can change how careful it is and how far it plans ahead with `TfdPacmanSettings` in [tfd_pacman_impl.h](agent/tfd_pacman_impl.h).

To execute an example after building it, you can simply execute this in the build directory:

    ./main/pacman -l ./layout_files/medium_5_ghosts.lay -p random

random is your pac-man algorithm's name. Execute `./main/pacman --help` to see all options.

## Write your own Pac-man Implementation
1. Implement `GetAction` of [AgentImpl](agent/agent_impl.h). It receives the state of the world and returns what Pac-man does next.
2. Add your source files to [agent/CMakeLists.txt](agent/CMakeLists.txt).
3. Give it a name at the beginning of [main.cpp](main/main.cpp), so that you can choose it with `-p`:

       RegisterPacman("my_pacman", [] { return std::make_unique<MyPacman>(true); });

To look ahead, use `NextState` of [game_rules.h](game/game_rules.h). It tells you what the world looks like after some actions, without changing the running game:

    // Pac-man has id 0. Agents without an action stay where they are.
    WorldState next = NextState(worldState, { { 0, Direction::WEST }, { 1, Direction::EAST } });

    if (next.gameState.Lost())
        // better do something else

You can call it again on the result to look further ahead.

## Write your own layout
A layout is a text file in which all rows have the same length. It must be surrounded by walls and have exactly one Pac-man:

| Character | Meaning |
|---|---|
| `%` | wall |
| `.` | food |
| `o` | capsule, which makes ghosts scared |
| `P` | Pac-man |
| `G`, `1` to `9` | ghost |

## Rules
You can change the speed and the scores in [configs.yaml](configs/configs.yaml), or use another file with `-c`. A ghost that has been eaten goes back to where it started and is no longer scared.

# Documentation
If you're interested in understanding the details you can read the blog post [here](https://medium.com/better-programming/pac-man-ai-cpp-a-software-framework-c44b2e2d293).

# Issues
Please report issues if you found bugs or raise a Pull Request.
