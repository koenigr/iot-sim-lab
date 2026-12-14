find_package(PahoMqttCpp REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(Threads REQUIRED)

include(FetchContent)
FetchContent_Declare(httplib
	GIT_REPOSITORY 	https://github.com/yhirose/cpp-httplib.git
	GIT_TAG			v0.18.3
)
FetchContent_MakeAvailable(httplib)

#
# topic
#

add_library(topic src/topic.cpp src/validator.cpp src/series_stats.cpp)
target_include_directories(topic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(topic PUBLIC cxx_std_20)
target_link_libraries(topic PUBLIC nlohmann_json::nlohmann_json stats)

#
# influx_core
#

# no network dependency, unit-testable
add_library(influx_core
	src/influx/line_protocol.cpp
	src/influx/batch_writer.cpp
)
target_include_directories(influx_core PUBLIC src/influx)
target_compile_features(influx_core PUBLIC cxx_std_20)
target_link_libraries(influx_core PUBLIC Threads::Threads)

#
# influx_http
#

# the only target that needs httplib
add_library(influx_http
	src/influx/http_sender.cpp
)
target_link_libraries(influx_http PUBLIC influx_core PRIVATE httplib::httplib)

#
# metrics_http
#

add_library(metrics_http
	src/metrics_server.cpp
)
target_include_directories(metrics_http PUBLIC src)
target_compile_features(metrics_http PUBLIC cxx_std_20)
target_link_libraries(metrics_http PUBLIC Threads::Threads PRIVATE httplib::httplib)

#
# collector
#

add_executable(collector
	src/main.cpp
	src/subscriber.cpp
)
target_link_libraries(collector PRIVATE topic influx_core influx_http metrics_http PahoMqttCpp::paho-mqttpp3)

add_subdirectory(tests)
