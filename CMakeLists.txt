cmake_minimum_required(VERSION 3.16)
project(lib_joyport_u C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(sample
  src/main.c
)

target_include_directories(sample PRIVATE src)

if(MSVC)
  target_compile_options(sample PRIVATE /W4)
else()
  target_compile_options(sample PRIVATE -Wall -Wextra -Wpedantic)
endif()
