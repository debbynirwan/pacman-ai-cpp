add_executable(agent_settings_tests
               agent_settings_tests.cpp)

target_link_libraries(agent_settings_tests PRIVATE
                      GTest::GTest
                      agent
                      Threads::Threads)

add_test(agent_settings_tests agent_settings_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})


add_executable(agent_utils_tests
               agent_utils_tests.cpp)

target_link_libraries(agent_utils_tests PRIVATE
                      GTest::GTest
                      agent
                      utilities
                      Threads::Threads)

add_test(agent_utils_tests agent_utils_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})


add_executable(pacman_tests
               pacman_tests.cpp)

target_link_libraries(pacman_tests PRIVATE
                      GTest::GTest
                      agent
                      game
                      layout
                      utilities
                      Threads::Threads)

add_test(pacman_tests pacman_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})


add_executable(ghost_tests
               ghost_tests.cpp)

target_link_libraries(ghost_tests PRIVATE
                      GTest::GTest
                      agent
                      game
                      layout
                      utilities
                      Threads::Threads)

add_test(ghost_tests ghost_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})


add_executable(simulation_pacman_tests
               simulation_pacman_tests.cpp)

target_link_libraries(simulation_pacman_tests PRIVATE
                      GTest::GTest
                      agent
                      game
                      layout
                      utilities
                      Threads::Threads)

add_test(simulation_pacman_tests simulation_pacman_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})


add_executable(planning_graph_pacman_tests
               planning_graph_pacman_tests.cpp)

target_link_libraries(planning_graph_pacman_tests PRIVATE
                      GTest::GTest
                      agent
                      game
                      layout
                      utilities
                      Threads::Threads)

add_test(planning_graph_pacman_tests planning_graph_pacman_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})


add_executable(neural_network_pacman_tests
               neural_network_pacman_tests.cpp)

target_compile_definitions(neural_network_pacman_tests PRIVATE
                           CONFIG_DIRECTORY="${PROJECT_SOURCE_DIR}/configs"
                           LAYOUT_DIRECTORY="${PROJECT_SOURCE_DIR}/layout_files")

target_link_libraries(neural_network_pacman_tests PRIVATE
                      GTest::GTest
                      agent
                      game
                      layout
                      utilities
                      Threads::Threads)

add_test(neural_network_pacman_tests neural_network_pacman_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})


add_executable(visible_world_tests
               visible_world_tests.cpp)

target_link_libraries(visible_world_tests PRIVATE
                      GTest::GTest
                      agent
                      game
                      layout
                      utilities
                      Threads::Threads)

add_test(visible_world_tests visible_world_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})


add_executable(ghost_memory_tests
               ghost_memory_tests.cpp)

target_compile_definitions(ghost_memory_tests PRIVATE
                           LAYOUT_DIRECTORY="${PROJECT_SOURCE_DIR}/layout_files")

target_link_libraries(ghost_memory_tests PRIVATE
                      GTest::GTest
                      agent
                      game
                      layout
                      utilities
                      Threads::Threads)

add_test(ghost_memory_tests ghost_memory_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
