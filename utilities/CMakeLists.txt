add_subdirectory(tests)

set(CMAKE_CXX_CLANG_TIDY ${PACMAN_CLANG_TIDY})

add_library(utilities)

target_sources(utilities
    PRIVATE point.cpp
            agent.cpp
)

target_include_directories(utilities
    PUBLIC ${CMAKE_CURRENT_LIST_DIR}
)
