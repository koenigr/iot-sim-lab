cmake_minimum_required(VERSION 3.24)
project(iot_sim_lab VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_compile_options(-Wall -Wextra -Wpedantic)

option(ENABLE_CLANG_TIDY "Run clang-tidy during build" OFF)
if(ENABLE_CLANG_TIDY)
	find_program(CLANG_TIDY_EXE NAMES clang-tidy-18 REQUIRED)
	set(CMAKE_CXX_CLANG_TIDY ${CLANG_TIDY_EXE})
endif()

enable_testing()

find_package(OpenSSL REQUIRED)
include(FetchContent)
FetchContent_Declare(httplib
	GIT_REPOSITORY 	https://github.com/yhirose/cpp-httplib.git
	GIT_TAG			v0.18.3
)
set(HTTPLIB_REQUIRE_OPENSSL ON)
FetchContent_MakeAvailable(httplib)

add_subdirectory(common)
add_subdirectory(sensor-node)
add_subdirectory(collector)
add_subdirectory(stats)
