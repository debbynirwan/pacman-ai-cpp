if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

set(CMAKE_CXX_CLANG_TIDY ${PACMAN_CLANG_TIDY})

add_library(layout)

target_sources(layout
    PRIVATE layout.cpp
)

target_include_directories(layout
    PUBLIC ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(layout 
    PRIVATE utilities)
