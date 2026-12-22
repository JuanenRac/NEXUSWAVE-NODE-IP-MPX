# NEXUSWAVE-NODE-IP-MPX host tests: the hardware-independent core, built with any C++17 compiler.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
cmake_minimum_required(VERSION 3.16)
project(nexuswave_node_ip_mpx_host_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall -Wextra -Wpedantic -Werror)

enable_testing()
foreach(name core stream_buffer network_input rtp_receiver chain_status chain_publisher limits_and_faults)
  add_executable(test_${name} test_${name}.cpp)
  add_test(NAME ${name} COMMAND test_${name})
endforeach()
