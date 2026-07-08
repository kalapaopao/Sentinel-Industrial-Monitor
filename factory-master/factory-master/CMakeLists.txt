cmake_minimum_required(VERSION 3.12)
project(lan-camera LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(OPENCV REQUIRED opencv4)

enable_language(CUDA)
set(CMAKE_CUDA_STANDARD 17)
set(CMAKE_CUDA_STANDARD_REQUIRED ON)
set(CMAKE_CUDA_ARCHITECTURES "72")

add_subdirectory(communication)
add_subdirectory(tools/log)
add_subdirectory(common)
add_subdirectory(tasks/Armor_Recognize)

add_executable(lan-camera
    main.cpp
    tools/Display/ImageViewer.cpp
    tools/Display/VideoRecorder.cpp
    tools/Display/StreamRecorder.cpp
    $<TARGET_OBJECTS:lancamera_obj>
)

target_include_directories(lan-camera PRIVATE
    communication
    common
    tasks/Armor_Recognize
    tools/log
    ${CMAKE_SOURCE_DIR}
    ${OPENCV_INCLUDE_DIRS}
)

target_link_libraries(lan-camera PRIVATE
    lancamera_obj
    Armors
    Logger
    common
    ${OPENCV_LIBRARIES}
    pthread
)

add_executable(test-camera
    test.cpp
)

target_include_directories(test-camera PRIVATE
    common
    tasks/Armor_Recognize
    ${OPENCV_INCLUDE_DIRS}
)

target_link_libraries(test-camera PRIVATE
    Armors
    Logger
    common
    ${OPENCV_LIBRARIES}
    pthread
)
