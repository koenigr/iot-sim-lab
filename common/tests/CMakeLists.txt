include(GoogleTest)

add_executable(payload_tests test_payload.cpp)
target_link_libraries(payload_tests PRIVATE payload GTest::gtest_main)
gtest_discover_tests(payload_tests)
