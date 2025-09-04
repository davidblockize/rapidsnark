// Test CUDA compilation with GCC 13.3.0 + CUDA 12.8
// This file tests if the _Float128 compatibility fix works

// Fix for _Float128 compatibility issues - MUST be first
#ifndef _Float128
#define _Float128 __float128
#endif

// Disable problematic math.h features
#define _GLIBCXX_USE_FLOAT128 0
#define __STDC_NO_ATOMICS__ 1
#define __STDC_NO_COMPLEX__ 1
#define __STDC_NO_THREADS__ 1
#define __STDC_NO_VLA__ 1

#include <cuda_runtime.h>
#include <stdio.h>

__global__ void test_kernel() {
    printf("CUDA kernel test with GCC 13.3.0 + CUDA 12.8\n");
}

int main() {
    printf("Testing CUDA compilation with GCC 13.3.0 + CUDA 12.8\n");
    
    test_kernel<<<1,1>>>();
    cudaDeviceSynchronize();
    
    printf("CUDA test completed successfully!\n");
    return 0;
}
