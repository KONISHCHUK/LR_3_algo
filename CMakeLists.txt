cmake_minimum_required(VERSION 3.20)
project(SprintPlanner CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    # Исходник в UTF-8: без этого флага Visual Studio испортит русские строки
    add_compile_options(/utf-8 /W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

add_executable(sprint_planner main.cpp)
