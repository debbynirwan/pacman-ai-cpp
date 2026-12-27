add_subdirectory(layout)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

set(CMAKE_CXX_CLANG_TIDY ${PACMAN_CLANG_TIDY})

add_library(game)

target_sources(game
    PRIVATE game_rules.cpp
            agent_rules.cpp
            game_state.cpp
)

target_include_directories(game
    PUBLIC ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(game 
    PRIVATE layout
            utilities
            agent)

# Reads the rules of the game from a file.
if(BUILD_TOOLS)
    add_library(game_config)

    target_sources(game_config
        PRIVATE game_config.cpp
    )

    target_include_directories(game_config
        PUBLIC ${CMAKE_CURRENT_LIST_DIR}
    )

    target_link_libraries(game_config
        PRIVATE ${YAML_CPP_LIBRARY})
endif()
