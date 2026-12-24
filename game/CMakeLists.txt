add_subdirectory(layout)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

set(CMAKE_CXX_CLANG_TIDY ${PACMAN_CLANG_TIDY})

add_library(game)

target_sources(game
    PRIVATE game_config.cpp
            game_rules.cpp
            agent_rules.cpp
            game_state.cpp
)

target_include_directories(game
    PUBLIC ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(game 
    PRIVATE layout
            utilities
            agent
            ${YAML_CPP_LIBRARY})
