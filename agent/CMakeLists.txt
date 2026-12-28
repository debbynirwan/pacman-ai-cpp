if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

set(CMAKE_CXX_CLANG_TIDY ${PACMAN_CLANG_TIDY})

add_library(agent)

target_sources(agent
    PRIVATE agent_settings.cpp
            agent_utils.cpp
            ghost_factory.cpp
            ghost_memory.cpp
            hunting_ghost_impl.cpp
            learned_ghost_impl.cpp
            nearest_food_pacman_impl.cpp
            neural_network_pacman_impl.cpp
            pacman_factory.cpp
            pacman_view.cpp
            planning_graph_pacman_impl.cpp
            q_learning_pacman_impl.cpp
            random_ghost_impl.cpp
            random_pacman_impl.cpp
            simulation_pacman_impl.cpp
            tfd_pacman_impl.cpp
            visible_world.cpp
)

target_include_directories(agent
    PUBLIC ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(agent 
    PRIVATE utilities
            game
            layout
            tfd_cpp::tfd_cpp)
