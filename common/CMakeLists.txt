find_package(nlohmann_json REQUIRED)
find_package(PahoMqttCpp REQUIRED)

add_library(payload src/payload.cpp)
target_include_directories(payload PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(payload PRIVATE nlohmann_json::nlohmann_json)

add_library(iot_transport INTERFACE)
target_include_directories(iot_transport INTERFACE include)

add_library(iot_mqtt_transport src/mqtt_transport.cpp)
target_include_directories(iot_mqtt_transport PUBLIC include)
target_link_libraries(iot_mqtt_transport PUBLIC iot_transport
                      PRIVATE PahoMqttCpp::paho-mqttpp3)

add_subdirectory(tests)
