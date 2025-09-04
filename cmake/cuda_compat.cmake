# CUDA Compatibility Fixes
# This file sets CUDA compiler flags to fix _Float128 compatibility issues

# Set CUDA compiler flags to fix _Float128 compatibility issues
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -D_Float128=__float128")
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-error=unused-command-line-argument")
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-unused-command-line-argument")
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-error=deprecated-declarations")
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-deprecated-declarations")

# Additional compatibility flags for newer GCC versions
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-error=format-truncation")
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -Xcompiler -Wno-format-truncation")

# Set CUDA architecture properties
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY CUDA_ARCHITECTURES 75 80 86)

message(STATUS "CUDA compatibility flags set: ${CMAKE_CUDA_FLAGS}")
