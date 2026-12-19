cmake_minimum_required(VERSION 3.14)
project(it_hackathon_2026_nesting CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2")

find_package(Threads REQUIRED)
include_directories(${CMAKE_SOURCE_DIR}/include)

add_library(nestcore STATIC src/problem.cpp src/raster.cpp src/packer.cpp src/validator.cpp src/svg.cpp)
target_link_libraries(nestcore PUBLIC Threads::Threads)

add_executable(nester src/main.cpp)
target_link_libraries(nester nestcore)

add_executable(validate src/validate_main.cpp)
target_link_libraries(validate nestcore)
