cmake_minimum_required(VERSION 3.22)

project(isa_project)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE ISA_PROJECT_SRC
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp"
)

set(CMAKE_CONFIGURATION_TYPES "Debug;Release;DebugASan" CACHE STRING "" FORCE)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")

add_executable(isa_project_main ${ISA_PROJECT_SRC})
set_target_properties(isa_project_main PROPERTIES OUTPUT_NAME "secret")

target_compile_options(isa_project_main PRIVATE
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion
    -Wformat=2 -Wcast-align -Wnull-dereference -Wdouble-promotion -Werror=vla
)

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    message(STATUS "Configuring Release build")
    target_compile_options(isa_project_main PRIVATE -O3 -DNDEBUG)
elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
    message(STATUS "Configuring Debug build")
    target_compile_options(isa_project_main PRIVATE -O0 -g)
elseif(CMAKE_BUILD_TYPE STREQUAL "DebugASan")
    message(STATUS "Configuring Debug build with ASan/UBSan")
    target_compile_options(isa_project_main PRIVATE
            -O1 -g
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
    )
    target_link_options(isa_project_main PRIVATE -fsanitize=address,undefined)
endif()

find_package(OpenSSL REQUIRED)

target_link_libraries(isa_project_main
        OpenSSL::SSL
        OpenSSL::Crypto
)
