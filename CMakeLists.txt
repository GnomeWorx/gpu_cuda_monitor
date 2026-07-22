cmake_minimum_required(VERSION 3.20)
project(gpu_cuda_monitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Core)

add_executable(gpu_cuda_monitor
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/gpureader.cpp
    src/gpureader.h
    src/blinkenlights.cpp
    src/blinkenlights.h
)

target_link_libraries(gpu_cuda_monitor PRIVATE Qt6::Widgets Qt6::Core)
