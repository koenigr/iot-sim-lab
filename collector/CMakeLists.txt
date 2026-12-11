find_package(PahoMqttCpp REQUIRED)
find_package(nlohmann_json REQUIRED)

add_library(topic src/topic.cpp src/validator.cpp src/series_stats.cpp)
target_include_directories(topic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(topic PUBLIC cxx_std_20)
target_link_libraries(topic PUBLIC nlohmann_json::nlohmann_json stats)

add_executable(collector
	src/main.cpp
	src/subscriber.cpp
)
target_link_libraries(collector PRIVATE topic PahoMqttCpp::paho-mqttpp3)

add_subdirectory(tests)
