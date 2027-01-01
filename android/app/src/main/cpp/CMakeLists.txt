cmake_minimum_required(VERSION 3.22.1)
project(okhor_jni LANGUAGES CXX)

add_library(okhor_jni SHARED okhor_jni.cpp)
target_compile_features(okhor_jni PRIVATE cxx_std_17)

find_library(log-lib log)
find_library(dl-lib dl)
target_link_libraries(okhor_jni ${log-lib} ${dl-lib})
