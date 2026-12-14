find_package(PahoMqttCpp REQUIRED)
find_package(nlohmann_json REQUIRED)

add_library(sensor_core INTERFACE)
target_include_directories(sensor_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(generator src/generator.cpp)
target_include_directories(generator PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(payload src/payload.cpp)
target_include_directories(payload PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(payload PUBLIC generator)

add_library(publisher src/publisher.cpp)
target_link_libraries(publisher PUBLIC sensor_core PahoMqttCpp::paho-mqttpp3 PRIVATE payload)

add_library(opendata_core src/open_meteo.cpp)
target_link_libraries(opendata_core PUBLIC sensor_core nlohmann_json::nlohmann_json)

add_library(opendata_http src/open_meteo_http.cpp)
target_link_libraries(opendata_http PUBLIC opendata_core PRIVATE httplib::httplib)

add_executable(sensor-node
	src/main.cpp
)
target_link_libraries(sensor-node PRIVATE publisher generator)

add_executable(sensor-node-opendata
	src/main_opendata.cpp
)
target_link_libraries(sensor-node-opendata PRIVATE publisher opendata_http)

add_subdirectory(tests)
