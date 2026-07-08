find_package(yaml-cpp REQUIRED)

add_library(common
    config.cpp
)

target_include_directories(common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/tools/log
    ${OPENCV_INCLUDE_DIRS}
)

target_link_libraries(common PUBLIC
    yaml-cpp
    Logger
    ${OPENCV_LIBRARIES}
)
