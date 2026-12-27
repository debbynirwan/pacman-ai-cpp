add_executable(pacman)

target_sources(pacman
    PRIVATE main.cpp
            imgresources.qrc
)

target_include_directories(pacman
    PUBLIC ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(pacman 
    PRIVATE sim_manager
            utilities
            display
            game
            layout
            agent
            spdlog::spdlog
            Qt${QT_VERSION_MAJOR}::Widgets)
