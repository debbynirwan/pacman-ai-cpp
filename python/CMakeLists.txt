# The macros of pybind11 do not pass clang-tidy, so it does not check this module.
find_package(Python 3.10 COMPONENTS Interpreter Development.Module REQUIRED)
find_package(pybind11 CONFIG REQUIRED)

pybind11_add_module(_core game.cpp game_batch.cpp module.cpp)

target_link_libraries(_core PRIVATE training)

install(TARGETS _core DESTINATION pacman_ai)
install(DIRECTORY ${PROJECT_SOURCE_DIR}/layout_files DESTINATION pacman_ai)
install(FILES ${PROJECT_SOURCE_DIR}/configs/ghost_weights.txt
              ${PROJECT_SOURCE_DIR}/configs/memory_network.bin
              ${PROJECT_SOURCE_DIR}/configs/neural_network.bin
              ${PROJECT_SOURCE_DIR}/configs/q_learning_weights.txt
        DESTINATION pacman_ai)
