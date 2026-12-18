find_package(nlohmann_json REQUIRED)

add_library(payload src/payload.cpp)
target_include_directories(payload PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(payload PRIVATE nlohmann_json::nlohmann_json)

add_library(iot_transport INTERFACE)
target_include_directories(iot_transport INTERFACE include)

add_subdirectory(tests)
