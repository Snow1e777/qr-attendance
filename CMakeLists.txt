cmake_minimum_required(VERSION 3.20)
project(QRClass LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
endif()

add_executable(qr_demo qr_demo.cpp)

include(qr/qr.cmake)

enable_testing()
add_subdirectory(backend)
