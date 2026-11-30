cmake_minimum_required(VERSION 3.27)
project(demo CXX)

if(NOT COMMAND engine_add_game)
    find_package(Glyphwright REQUIRED CONFIG)
endif()

engine_add_game(demo)
