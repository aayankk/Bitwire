cmake_minimum_required(VERSION 3.13)
project(bitwire VERSION 0.1.0 LANGUAGES C)

add_library(bitwire INTERFACE)
target_include_directories(bitwire INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_compile_features(bitwire INTERFACE c_std_99)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    include(CTest)
    if(BUILD_TESTING)
        add_executable(test_bitwire tests/test_bitwire.c)
        target_link_libraries(test_bitwire PRIVATE bitwire)
        add_test(NAME bitwire_tests COMMAND test_bitwire)

        add_executable(sensor_packet examples/sensor_packet.c)
        target_link_libraries(sensor_packet PRIVATE bitwire)
    endif()
endif()

install(FILES include/bitwire.h DESTINATION include)
