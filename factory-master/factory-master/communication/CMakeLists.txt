cmake_minimum_required(VERSION 3.12)

add_library(lancamera_obj OBJECT
    onvif_camera.cpp
)

target_include_directories(lancamera_obj PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(lancamera_obj PUBLIC
    curl
    crypto
    ssl
    pthread
)
