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
foreach(name core stream_buffer network_input rtp_receiver sdp aes67 stream_protection impairments chain_status chain_publisher chain_meters limits_and_faults sync)
  add_executable(test_${name} test_${name}.cpp)
  add_test(NAME ${name} COMMAND test_${name})
endforeach()

# The whole chain, with a real UDP socket on the loopback: needs BSD sockets.
if(UNIX)
  find_package(Threads REQUIRED)
  add_executable(test_audio_chain test_audio_chain.cpp)
  target_link_libraries(test_audio_chain Threads::Threads)
  target_compile_definitions(test_audio_chain PRIVATE AUDIO_INPUT_CONF="${CMAKE_CURRENT_SOURCE_DIR}/../config/audio_input.conf")
  add_test(NAME audio_chain COMMAND test_audio_chain)

  # The chain runner for a computer, tried by tests/test_chain_run.py.
  add_executable(mpx_chain ../tools/mpx_chain.cpp)
  target_link_libraries(mpx_chain Threads::Threads)

  # The readings of the chain over the MQTT link of the common base, on a double of the client.
  add_executable(test_link_app test_link_app.cpp)
  target_include_directories(test_link_app PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
  target_link_libraries(test_link_app Threads::Threads)
  add_test(NAME link_app COMMAND test_link_app)

  # The order rds.apply through that link into the modulator, and the time the modulator is given.
  add_executable(test_rds_link test_rds_link.cpp)
  target_include_directories(test_rds_link PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core")
  target_link_libraries(test_rds_link Threads::Threads)
  add_test(NAME rds_link COMMAND test_rds_link)
endif()

# The common base (copied from NEXUSWAVE-FIRMWARE, see firmware_base.lock) on a simulated node.
add_executable(test_basics test_basics.cpp)
target_include_directories(test_basics PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core/base")
add_test(NAME basics COMMAND test_basics)
