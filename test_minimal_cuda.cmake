# Minimal CUDA test to bypass the detection issue
cmake_minimum_required(VERSION 3.18)

# Set CUDA flags before any CUDA operations
set(CMAKE_CUDA_FLAGS "-Xcompiler -D_Float128=__float128")
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-error=unused-command-line-argument")
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-unused-command-line-argument")
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-error=deprecated-declarations")
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-deprecated-declarations")

project(test_cuda LANGUAGES CUDA CXX)

message("CUDA Flags: ${CMAKE_CUDA_FLAGS}")

# Test if CUDA can be enabled
enable_language(CUDA)

message("CUDA language enabled successfully")
