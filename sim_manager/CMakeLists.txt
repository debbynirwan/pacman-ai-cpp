set(CMAKE_CXX_CLANG_TIDY ${PACMAN_CLANG_TIDY})

add_library(sim_manager)

target_sources(sim_manager
    PRIVATE sim_manager.cpp
)

target_include_directories(sim_manager
    PUBLIC ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(sim_manager 
    PRIVATE utilities
            display
            game
            game_config
            layout
            agent
            spdlog::spdlog
            Qt${QT_VERSION_MAJOR}::Widgets
            ${YAML_CPP_LIBRARY})
