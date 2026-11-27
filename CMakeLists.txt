cmake_minimum_required(VERSION 3.27)
project(project)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(project
        src/main.cpp
        include/Crc32.h
        include/ControlPacket.h
        include/FrameParser.h
        include/LockFreeRingBuffer.h
        include/DualLinkArbiter.h
)

target_include_directories(project PRIVATE include)