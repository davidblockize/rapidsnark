#!/bin/bash

# Test CUDA compatibility fix
echo "Testing CUDA compatibility fix..."

# Set CUDA flags
export CMAKE_CUDA_FLAGS="-Xcompiler -D_Float128=__float128 -Xcompiler -Wno-error=unused-command-line-argument -Xcompiler -Wno-unused-command-line-argument -Xcompiler -Wno-error=deprecated-declarations -Xcompiler -Wno-deprecated-declarations"

echo "CUDA Flags: $CMAKE_CUDA_FLAGS"

# Test CUDA compiler detection
echo "Testing CUDA compiler detection..."
nvcc --version

# Test simple CUDA compilation
echo "Testing simple CUDA compilation..."
cat > test_cuda.cu << 'EOF'
#include <cuda_runtime.h>
#include <stdio.h>

__global__ void test_kernel() {
    printf("CUDA kernel test\n");
}

int main() {
    test_kernel<<<1,1>>>();
    cudaDeviceSynchronize();
    return 0;
}
EOF

echo "Compiling test CUDA program..."
nvcc $CMAKE_CUDA_FLAGS test_cuda.cu -o test_cuda

if [ $? -eq 0 ]; then
    echo "✅ CUDA compilation successful!"
    rm -f test_cuda test_cuda.cu
else
    echo "❌ CUDA compilation failed!"
    rm -f test_cuda.cu
    exit 1
fi

echo "✅ CUDA compatibility test passed!"
