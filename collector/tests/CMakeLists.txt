include(FetchContent)
FetchContent_Declare(googletest
	URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz)
FetchContent_MakeAvailable(googletest)

add_executable(collector_tests
	test_batch_writer.cpp
	test_line_protocol.cpp
	test_series_stats.cpp
	test_topic.cpp
	test_validator.cpp
)

target_link_libraries(collector_tests PRIVATE
	topic
	influx_core
	GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(collector_tests)
