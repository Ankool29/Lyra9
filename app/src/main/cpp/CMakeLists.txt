cmake_minimum_required(VERSION 3.22.1)
project(lyra9 CXX)

set(CMAKE_CXX_STANDARD 17)
find_package(oboe REQUIRED CONFIG)

add_library(lyra9 SHARED jni.cpp)
# -O2 fixé : sans lui, l'APK debug compile sans optimisation et le son craque.
target_compile_options(lyra9 PRIVATE -O2 -Wall)
target_link_libraries(lyra9 oboe::oboe log android)
