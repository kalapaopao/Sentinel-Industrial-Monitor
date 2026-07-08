# 收集源文件
file(GLOB_RECURSE SRC_FILES "*.cpp" "*.cu")

# 启用 CUDA 编译 .cu 文件
set(CMAKE_CUDA_FLAGS_RELEASE "-O3")
set(CMAKE_CUDA_FLAGS_RELWITHDEBINFO "-O3")

find_path(CUDA_INCLUDE_DIR cuda_runtime.h
    HINTS /usr/local/cuda/include
    REQUIRED
)
find_library(CUDA_cudart cudart
    HINTS /usr/local/cuda/lib64
    REQUIRED
)

#==========依赖tensorRT==========#
find_path(TENSORRT_INCLUDE_DIR NvInfer.h
    HINTS  /usr/include/aarch64-linux-gnu/
    REQUIRED
)
find_library(TENSORRT_NVINFER nvinfer
    HINTS /usr/lib/aarch64-linux-gnu/
    REQUIRED
)
find_library(TENSORRT_NVINFER_PLUGIN nvinfer_plugin
    HINTS /usr/lib/aarch64-linux-gnu/
    REQUIRED
)
find_library(TENSORRT_NVONNX_PARSER nvonnxparser
    HINTS /usr/lib/aarch64-linux-gnu/
    REQUIRED
)
# 汇总tensorRT的头文件路径和链接库路径
set(TENSORRT_LIBS
    ${TENSORRT_NVINFER}
    ${TENSORRT_NVINFER_PLUGIN}
    ${TENSORRT_NVONNX_PARSER}
)

add_library(Armors ${SRC_FILES})
set_target_properties(Armors PROPERTIES CUDA_STANDARD 14)

target_include_directories(Armors 
PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR}/include 
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CUDA_INCLUDE_DIR}
PRIVATE
    ${TENSORRT_INCLUDE_DIR}
)

target_link_libraries(Armors
PUBLIC
    common
    Logger
    ${CUDA_cudart}
PRIVATE
    ${TENSORRT_LIBS}
)

