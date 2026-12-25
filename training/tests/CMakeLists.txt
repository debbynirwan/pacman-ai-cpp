add_executable(training_tests
               training_tests.cpp)

target_link_libraries(training_tests PRIVATE
                      GTest::GTest
                      training
                      Threads::Threads)

add_test(training_tests training_tests
         WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
