cmake_minimum_required(VERSION 3.22.1)
project("evocore")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(
    evocore
    SHARED
    native-lib.cpp
    SimulationWorld.cpp
    RendererGL.cpp
)

find_library(log-lib log)
find_library(gles3-lib GLESv3)

target_link_libraries(
    evocore
    ${log-lib}
    ${gles3-lib}
)
