cmake_minimum_required(VERSION 3.15)
project(jerboa_flipper)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(CANdle-SDK)

foreach(src demo measure verification_feedback verification_rotate verification_torque)
    add_executable(${src} ${src}.cpp)
    target_include_directories(${src} PRIVATE
        CANdle-SDK/candlelib/include
        CANdle-SDK/commons/logger)
    target_link_libraries(${src} PRIVATE candle pthread)
endforeach()