add_library(course STATIC src/codes.cpp)
target_include_directories(course PUBLIC src)

find_package(Threads REQUIRED)
add_library(qr STATIC qr/qr.cpp qr/tools.cpp vendor/qrcodegen/qrcodegen.cpp)
target_include_directories(qr PUBLIC qr)
target_include_directories(qr SYSTEM PRIVATE vendor/qrcodegen vendor/stb)
target_link_libraries(qr PUBLIC course Threads::Threads)

if(WIN32)
    target_link_libraries(qr PUBLIC bcrypt)
endif()

target_link_libraries(qr_demo PRIVATE qr)
