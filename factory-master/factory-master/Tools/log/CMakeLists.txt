find_package(spdlog REQUIRED)

file(GLOB_RECURSE SRC_FILES "*.cpp")
add_library(Logger ${SRC_FILES})

target_include_directories(Logger PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(Logger PUBLIC spdlog::spdlog)
