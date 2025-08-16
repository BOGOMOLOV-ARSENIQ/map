cmake_minimum_required(VERSION 3.10)

add_executable(kv_storage main.cpp)

add_custom_target(run COMMAND ./kv_storage)