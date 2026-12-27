add_executable(training_tests
               training_tests.cpp)

target_link_libraries(training_tests PRIVATE
                      GTest::GTest
                      training
                      Threads::Threads)

add_test(training_tests training_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})


add_executable(benchmark_tests
               benchmark_tests.cpp)

target_compile_definitions(benchmark_tests PRIVATE
                           LAYOUT_DIRECTORY="${PROJECT_SOURCE_DIR}/layout_files"
                           CONFIG_DIRECTORY="${PROJECT_SOURCE_DIR}/configs")

target_link_libraries(benchmark_tests PRIVATE
                      GTest::GTest
                      training
                      Threads::Threads)

add_test(benchmark_tests benchmark_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
