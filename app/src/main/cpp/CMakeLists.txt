cmake_minimum_required(VERSION 3.22.1)
project(tactical3d)
add_library(tactical3d SHARED main.cpp)
target_link_libraries(tactical3d android log EGL GLESv3)
