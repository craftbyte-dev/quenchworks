# A project outside quenchworks that finds the installed library and builds against it, run by CI
# to check that the installed package is complete.
cmake_minimum_required(VERSION 3.25)
project(quenchworks_consumer LANGUAGES CXX)

find_package(quenchworks REQUIRED)

add_executable(consumer consumer.cpp)
target_link_libraries(consumer PRIVATE quenchworks::quenchworks_core)
