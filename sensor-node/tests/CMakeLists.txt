include(FetchContent)
FetchContent_Declare(googletest
	URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz)
FetchContent_MakeAvailable(googletest)
include(GoogleTest)

add_executable(smoke
	test_smoke.cpp
	test_generator.cpp
	test_payload.cpp
)
target_link_libraries(smoke PRIVATE generator payload GTest::gtest_main)
gtest_discover_tests(smoke)

add_executable(opendata_tests test_open_meteo.cpp)
target_link_libraries(opendata_tests PRIVATE opendata_core GTest::gtest_main)
gtest_discover_tests(opendata_tests)

find_package(Threads REQUIRED)
add_executable(opendata_http_tests test_open_meteo_http.cpp)
target_link_libraries(opendata_http_tests PRIVATE
	opendata_http httplib::httplib Threads::Threads GTest::gtest_main)
gtest_discover_tests(opendata_http_tests)
