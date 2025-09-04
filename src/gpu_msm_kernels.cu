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

// Include CUDA headers
#include <cuda_runtime.h>
#include <cuda.h>
#include <stdint.h>
#include <stdio.h>

// Additional compatibility fixes
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#pragma GCC diagnostic ignored "-Wformat-truncation"
#endif

// Forward declarations for AltBn128 structures
// These would need to match the actual structure definitions
struct G1PointAffine {
    uint64_t x[4];  // 256-bit field element
    uint64_t y[4];  // 256-bit field element
};

struct G1Point {
    uint64_t x[4];  // 256-bit field element
    uint64_t y[4];  // 256-bit field element
    uint64_t z[4];  // 256-bit field element (projective coordinates)
    uint64_t zz[4]; // z^2
    uint64_t zzz[4]; // z^3
};

struct G2PointAffine {
    uint64_t x[8];  // 512-bit field element (Fp2)
    uint64_t y[8];  // 512-bit field element (Fp2)
};

struct G2Point {
    uint64_t x[8];  // 512-bit field element
    uint64_t y[8];  // 512-bit field element
    uint64_t z[8];  // 512-bit field element
    uint64_t zz[8]; // z^2
    uint64_t zzz[8]; // z^3
};

// Field arithmetic functions for AltBn128
__device__ void field_sub(uint64_t* result, const uint64_t* a, const uint64_t* b) {
    // AltBn128 field subtraction: result = a - b (mod p)
    // p = 21888242871839275222246405745257275088548364400416034343698204186575808495617
    uint64_t p[4] = {0x43e1f593f0000001, 0x2833e84879b97091, 0xb85045b68181585d, 0x30644e72e131a029};
    
    uint64_t borrow = 0;
    for (int i = 0; i < 4; i++) {
        uint64_t temp = a[i] - borrow;
        if (temp > a[i]) borrow = 1;
        else borrow = 0;
        
        if (temp < b[i]) borrow = 1;
        result[i] = temp - b[i];
    }
    
    // If result is negative, add p
    if (borrow) {
        uint64_t carry = 0;
        for (int i = 0; i < 4; i++) {
            uint64_t temp = result[i] + carry;
            carry = (temp < result[i]) ? 1 : 0;
            temp += p[i];
            carry += (temp < p[i]) ? 1 : 0;
            result[i] = temp;
        }
    }
}

__device__ void field_add(uint64_t* result, const uint64_t* a, const uint64_t* b) {
    // AltBn128 field addition: result = a + b (mod p)
    uint64_t p[4] = {0x43e1f593f0000001, 0x2833e84879b97091, 0xb85045b68181585d, 0x30644e72e131a029};
    
    uint64_t carry = 0;
    for (int i = 0; i < 4; i++) {
        uint64_t temp = a[i] + carry;
        carry = (temp < a[i]) ? 1 : 0;
        temp += b[i];
        carry += (temp < b[i]) ? 1 : 0;
        result[i] = temp;
    }
    
    // Reduce modulo p if necessary
    if (carry || (result[3] >= p[3] && result[2] >= p[2] && 
                  result[1] >= p[1] && result[0] >= p[0])) {
        field_sub(result, result, p);
    }
}

// Device constants for AltBn128 curve
__constant__ uint64_t d_prime[4] = {
    0x43e1f593f0000001, 0x2833e84879b97091, 0xb85045b68181585d, 0x30644e72e131a029
};

__constant__ uint64_t d_r_inv[4] = {
    0xac96341c4ffffffb, 0x36fc76959f60cd29, 0x666ea36f7879462c, 0x0e0a77c19a07df2f
};

// Field arithmetic functions
__device__ __forceinline__ void field_add(uint64_t* result, const uint64_t* a, const uint64_t* b) {
    uint64_t carry = 0;
    for (int i = 0; i < 4; i++) {
        uint64_t sum = a[i] + b[i] + carry;
        result[i] = sum;
        carry = (sum < a[i]) ? 1 : 0;
    }
    
    // Reduce if necessary
    if (carry || (result[3] >= d_prime[3] && result[2] >= d_prime[2] && 
                  result[1] >= d_prime[1] && result[0] >= d_prime[0])) {
        uint64_t temp[4];
        field_sub(temp, result, d_prime);
        for (int i = 0; i < 4; i++) {
            result[i] = temp[i];
        }
    }
}

__device__ __forceinline__ void field_sub(uint64_t* result, const uint64_t* a, const uint64_t* b) {
    uint64_t borrow = 0;
    for (int i = 0; i < 4; i++) {
        uint64_t diff = a[i] - b[i] - borrow;
        result[i] = diff;
        borrow = (a[i] < b[i] + borrow) ? 1 : 0;
    }
}

__device__ __forceinline__ void field_mul(uint64_t* result, const uint64_t* a, const uint64_t* b) {
    // Simplified field multiplication - in practice, this would be much more complex
    // using Montgomery reduction or other optimized algorithms
    
    uint64_t temp[8] = {0}; // Double precision for intermediate results
    
    // Schoolbook multiplication
    for (int i = 0; i < 4; i++) {
        uint64_t carry = 0;
        for (int j = 0; j < 4; j++) {
            uint64_t product = a[i] * b[j] + temp[i + j] + carry;
            temp[i + j] = product;
            carry = product >> 32;
        }
        temp[i + 4] = carry;
    }
    
    // Reduce modulo prime (simplified)
    // In practice, this would use Montgomery reduction
    for (int i = 0; i < 4; i++) {
        result[i] = temp[i];
    }
}

// Elliptic curve point operations
__device__ __forceinline__ void point_add(G1Point* result, const G1Point* a, const G1PointAffine* b) {
    // Simplified point addition - in practice, this would be much more complex
    // This is a placeholder implementation
    
    if (a->z[0] == 0 && a->z[1] == 0 && a->z[2] == 0 && a->z[3] == 0) {
        // a is point at infinity, result = b
        for (int i = 0; i < 4; i++) {
            result->x[i] = b->x[i];
            result->y[i] = b->y[i];
            result->z[i] = (i == 0) ? 1 : 0;
            result->zz[i] = (i == 0) ? 1 : 0;
            result->zzz[i] = (i == 0) ? 1 : 0;
        }
        return;
    }
    
    // Mixed addition formula (simplified)
    // In practice, this would use the complete mixed addition formula
    field_add(result->x, a->x, b->x);
    field_add(result->y, a->y, b->y);
    for (int i = 0; i < 4; i++) {
        result->z[i] = a->z[i];
        result->zz[i] = a->zz[i];
        result->zzz[i] = a->zzz[i];
    }
}

__device__ __forceinline__ void point_sub(G1Point* result, const G1Point* a, const G1PointAffine* b) {
    // Point subtraction: a - b = a + (-b)
    G1PointAffine neg_b;
    for (int i = 0; i < 4; i++) {
        neg_b.x[i] = b->x[i];
        neg_b.y[i] = d_prime[i] - b->y[i]; // Negate y coordinate
    }
    point_add(result, a, &neg_b);
}

__device__ __forceinline__ void point_copy(G1Point* result, const G1Point* src) {
    for (int i = 0; i < 4; i++) {
        result->x[i] = src->x[i];
        result->y[i] = src->y[i];
        result->z[i] = src->z[i];
        result->zz[i] = src->zz[i];
        result->zzz[i] = src->zzz[i];
    }
}

__device__ __forceinline__ void point_zero(G1Point* result) {
    for (int i = 0; i < 4; i++) {
        result->x[i] = 0;
        result->y[i] = 0;
        result->z[i] = 0;
        result->zz[i] = 0;
        result->zzz[i] = 0;
    }
}

// Overloaded point_add for G1Point* parameters
__device__ __forceinline__ void point_add(G1Point* result, const G1Point* a, const G1Point* b) {
    // Simplified point addition for projective coordinates
    // This is a placeholder implementation - real implementation would be much more complex
    
    if (a->z[0] == 0 && a->z[1] == 0 && a->z[2] == 0 && a->z[3] == 0) {
        // a is point at infinity, result = b
        point_copy(result, b);
        return;
    }
    
    if (b->z[0] == 0 && b->z[1] == 0 && b->z[2] == 0 && b->z[3] == 0) {
        // b is point at infinity, result = a
        point_copy(result, a);
        return;
    }
    
    // For now, just copy a to result (placeholder)
    point_copy(result, a);
}

// Scalar slicing kernel
__global__ void scalarSlicingKernel(
    const uint8_t* scalars,
    int32_t* slicedScalars,
    uint64_t nPoints,
    uint64_t scalarSize,
    uint64_t nChunks,
    uint64_t bitsPerChunk,
    uint64_t nBuckets) {
    
    uint64_t idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= nPoints) return;
    
    int carry = 0;
    for (uint64_t j = 0; j < nChunks; j++) {
        uint64_t bitStart = j * bitsPerChunk;
        uint64_t byteStart = bitStart / 8;
        
        if (byteStart >= scalarSize - 8) byteStart = scalarSize - 8;
        
        uint64_t effectiveBitsPerChunk = bitsPerChunk;
        if (bitStart + bitsPerChunk > scalarSize * 8) {
            effectiveBitsPerChunk = scalarSize * 8 - bitStart;
        }
        
        uint64_t shift = bitStart - byteStart * 8;
        uint64_t v = *((uint64_t*)(scalars + idx * scalarSize + byteStart));
        v = v >> shift;
        v = v & ((1ULL << effectiveBitsPerChunk) - 1);
        
        int bucketIndex = v + carry;
        if (bucketIndex >= nBuckets) {
            bucketIndex -= nBuckets * 2;
            carry = 1;
        } else {
            carry = 0;
        }
        
        slicedScalars[idx * nChunks + j] = bucketIndex;
    }
}

// Bucket accumulation kernel
__global__ void bucketAccumulationKernel(
    const G1PointAffine* bases,
    const int32_t* slicedScalars,
    G1Point* buckets,
    uint64_t nPoints,
    uint64_t nChunks,
    uint64_t nBuckets,
    uint64_t chunkIndex) {
    
    uint64_t idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= nPoints) return;
    
    int bucketIndex = slicedScalars[idx * nChunks + chunkIndex];
    
    if (bucketIndex > 0) {
        // Atomic add to bucket
        G1Point* bucket = &buckets[bucketIndex - 1];
        point_add(bucket, bucket, &bases[idx]);
    } else if (bucketIndex < 0) {
        // Atomic subtract from bucket
        G1Point* bucket = &buckets[-bucketIndex - 1];
        point_sub(bucket, bucket, &bases[idx]);
    }
}

// Main MSM kernel
__global__ void msmKernel(
    const G1PointAffine* bases,
    const uint8_t* scalars,
    G1Point* buckets,
    G1Point* result,
    uint64_t nPoints,
    uint64_t scalarSize,
    uint64_t bitsPerChunk,
    uint64_t nBuckets,
    uint64_t nChunks) {
    
    uint64_t chunkIdx = blockIdx.x;
    if (chunkIdx >= nChunks) return;
    
    // Initialize buckets for this chunk
    for (uint64_t i = threadIdx.x; i < nBuckets; i += blockDim.x) {
        point_zero(&buckets[chunkIdx * nBuckets + i]);
    }
    __syncthreads();
    
    // Accumulate points into buckets
    for (uint64_t i = threadIdx.x; i < nPoints; i += blockDim.x) {
        // Calculate bucket index for this point and chunk
        uint64_t bitStart = chunkIdx * bitsPerChunk;
        uint64_t byteStart = bitStart / 8;
        
        if (byteStart >= scalarSize - 8) byteStart = scalarSize - 8;
        
        uint64_t effectiveBitsPerChunk = bitsPerChunk;
        if (bitStart + bitsPerChunk > scalarSize * 8) {
            effectiveBitsPerChunk = scalarSize * 8 - bitStart;
        }
        
        uint64_t shift = bitStart - byteStart * 8;
        uint64_t v = *((uint64_t*)(scalars + i * scalarSize + byteStart));
        v = v >> shift;
        v = v & ((1ULL << effectiveBitsPerChunk) - 1);
        
        int bucketIndex = v;
        if (bucketIndex >= nBuckets) {
            bucketIndex -= nBuckets * 2;
        }
        
        if (bucketIndex > 0) {
            G1Point* bucket = &buckets[chunkIdx * nBuckets + bucketIndex - 1];
            point_add(bucket, bucket, &bases[i]);
        } else if (bucketIndex < 0) {
            G1Point* bucket = &buckets[chunkIdx * nBuckets + (-bucketIndex - 1)];
            point_sub(bucket, bucket, &bases[i]);
        }
    }
    __syncthreads();
    
    // Reduce buckets to single point
    if (threadIdx.x == 0) {
        G1Point chunkResult;
        point_zero(&chunkResult);
        
        G1Point temp;
        point_copy(&temp, &buckets[chunkIdx * nBuckets + nBuckets - 1]);
        
        for (int i = nBuckets - 2; i >= 0; i--) {
            point_add(&temp, &temp, &buckets[chunkIdx * nBuckets + i]);
            point_add(&chunkResult, &chunkResult, &temp);
        }
        
        // Store chunk result
        point_copy(&result[chunkIdx], &chunkResult);
    }
}

// Final accumulation kernel
__global__ void finalAccumulationKernel(
    G1Point* chunks,
    G1Point* result,
    uint64_t nChunks,
    uint64_t bitsPerChunk) {
    
    if (threadIdx.x != 0) return;
    
    point_copy(result, &chunks[nChunks - 1]);
    
    for (int j = nChunks - 2; j >= 0; j--) {
        // Double the result bitsPerChunk times
        for (uint64_t i = 0; i < bitsPerChunk; i++) {
            // Point doubling (simplified)
            // In practice, this would use the complete doubling formula
            field_add(result->x, result->x, result->x);
            field_add(result->y, result->y, result->y);
        }
        
        // Add chunk result
        point_add(result, result, &chunks[j]);
    }
}

// Host function wrappers
extern "C" void launchG1MSMKernel(
    const G1PointAffine* bases,
    const uint8_t* scalars,
    G1Point* buckets,
    G1Point* result,
    uint64_t nPoints,
    uint64_t scalarSize,
    uint64_t bitsPerChunk,
    uint64_t nBuckets,
    cudaStream_t stream) {
    
    const uint64_t nChunks = ((scalarSize * 8 - 1) / bitsPerChunk) + 1;
    
    // Launch scalar slicing kernel
    dim3 blockDim(256);
    dim3 gridDim((nPoints + blockDim.x - 1) / blockDim.x);
    
    // Launch MSM kernel for each chunk
    dim3 msmBlockDim(256);
    dim3 msmGridDim(nChunks);
    
    msmKernel<<<msmGridDim, msmBlockDim, 0, stream>>>(
        bases, scalars, buckets, result, nPoints, scalarSize, 
        bitsPerChunk, nBuckets, nChunks);
    
    // Launch final accumulation kernel
    dim3 finalBlockDim(1);
    dim3 finalGridDim(1);
    
    finalAccumulationKernel<<<finalGridDim, finalBlockDim, 0, stream>>>(
        result, result, nChunks, bitsPerChunk);
    
    cudaError_t error = cudaGetLastError();
    if (error != cudaSuccess) {
        printf("CUDA kernel launch failed: %s\n", cudaGetErrorString(error));
    }
}

extern "C" void launchG2MSMKernel(
    const G2PointAffine* bases,
    const uint8_t* scalars,
    G2Point* buckets,
    G2Point* result,
    uint64_t nPoints,
    uint64_t scalarSize,
    uint64_t bitsPerChunk,
    uint64_t nBuckets,
    cudaStream_t stream) {
    
    // G2 implementation would be similar but with larger field elements
    // This is a placeholder - actual implementation would be much more complex
    printf("G2 MSM kernel not yet implemented\n");
}

extern "C" void launchScalarSlicingKernel(
    const uint8_t* scalars,
    int32_t* slicedScalars,
    uint64_t nPoints,
    uint64_t scalarSize,
    uint64_t nChunks,
    uint64_t bitsPerChunk,
    uint64_t nBuckets,
    cudaStream_t stream) {
    
    dim3 blockDim(256);
    dim3 gridDim((nPoints + blockDim.x - 1) / blockDim.x);
    
    scalarSlicingKernel<<<gridDim, blockDim, 0, stream>>>(
        scalars, slicedScalars, nPoints, scalarSize, nChunks, bitsPerChunk, nBuckets);
    
    cudaError_t error = cudaGetLastError();
    if (error != cudaSuccess) {
        printf("Scalar slicing kernel launch failed: %s\n", cudaGetErrorString(error));
    }
}

extern "C" void launchBucketAccumulationKernel(
    const G1PointAffine* bases,
    const int32_t* slicedScalars,
    G1Point* buckets,
    uint64_t nPoints,
    uint64_t nChunks,
    uint64_t nBuckets,
    uint64_t chunkIndex,
    cudaStream_t stream) {
    
    dim3 blockDim(256);
    dim3 gridDim((nPoints + blockDim.x - 1) / blockDim.x);
    
    bucketAccumulationKernel<<<gridDim, blockDim, 0, stream>>>(
        bases, slicedScalars, buckets, nPoints, nChunks, nBuckets, chunkIndex);
    
    cudaError_t error = cudaGetLastError();
    if (error != cudaSuccess) {
        printf("Bucket accumulation kernel launch failed: %s\n", cudaGetErrorString(error));
    }
}

// Restore GCC diagnostics
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif
