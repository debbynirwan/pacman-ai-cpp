if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

set(CMAKE_CXX_CLANG_TIDY ${PACMAN_CLANG_TIDY})

add_library(training)

target_sources(training
    PRIVATE benchmark.cpp
            training.cpp
)

target_include_directories(training
    PUBLIC ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(training
    PUBLIC agent
           game
           layout
           utilities
           Threads::Threads)

if(BUILD_TOOLS)
    add_executable(train train.cpp)
    target_link_libraries(train PRIVATE training game_config)

    add_executable(compare compare.cpp)
    target_link_libraries(compare PRIVATE training game_config)
endif()
