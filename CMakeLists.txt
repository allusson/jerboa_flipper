cmake_minimum_required(VERSION 3.15)
project(jerboa_flipper)

add_subdirectory(CANdle-SDK)

foreach(src torque_measurement torque_testing)
    add_executable(${src} ${src}.cpp)
    target_include_directories(${src} PRIVATE
        CANdle-SDK/candlelib/include
        CANdle-SDK/commons/logger)
    target_link_libraries(${src} PRIVATE candle pthread)
endforeach()