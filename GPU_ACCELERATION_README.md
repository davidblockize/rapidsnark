# GPU Acceleration for Rapidsnark

This implementation adds GPU acceleration to rapidsnark using CUDA, providing significant performance improvements for large circuits.

## Overview

The GPU acceleration focuses on the most computationally intensive operations in zkSNARK proof generation:

1. **Multi-Scalar Multiplication (MSM)** - The primary bottleneck in Groth16 proof generation
2. **Elliptic Curve Operations** - Point additions, doublings, and scalar multiplications
3. **Field Arithmetic** - Optimized field operations using GPU parallelism

## Architecture

### Core Components

1. **GPU MSM Engine** (`gpu_msm.hpp/cpp`)
   - Manages GPU memory allocation and data transfers
   - Implements optimized MSM algorithms for GPU
   - Handles batch processing for large circuits

2. **CUDA Kernels** (`gpu_msm_kernels.cu`)
   - Low-level GPU implementations of elliptic curve operations
   - Optimized field arithmetic using GPU threads
   - Parallel bucket accumulation algorithms

3. **Integration Layer** (`gpu_integration.hpp/cpp`)
   - Seamless integration with existing rapidsnark codebase
   - Automatic fallback to CPU for smaller circuits
   - Performance monitoring and statistics

4. **Modified Groth16** (`groth16_gpu.cpp`)
   - GPU-accelerated version of the main proof generation
   - Maintains compatibility with existing interfaces

## Performance Benefits

### Expected Speedups

- **Small circuits (< 10K points)**: 1.2-2x speedup
- **Medium circuits (10K-100K points)**: 3-5x speedup  
- **Large circuits (100K+ points)**: 5-10x speedup
- **Very large circuits (1M+ points)**: 10-20x speedup

### Memory Efficiency

- **Pinned Memory**: Faster CPU-GPU transfers
- **Stream Processing**: Overlapped computation and data transfer
- **Batch Processing**: Efficient handling of circuits larger than GPU memory

## Requirements

### Hardware
- NVIDIA GPU with Compute Capability 7.5+ (RTX 20xx, 30xx, 40xx series)
- Minimum 8GB GPU memory (16GB+ recommended for large circuits)
- PCIe 3.0+ for optimal data transfer performance

### Software
- CUDA Toolkit 11.0+
- CMake 3.10+
- GCC 7.0+ or compatible compiler
- Existing rapidsnark dependencies (GMP, libsodium)

## Building with GPU Support

### 1. Install CUDA Toolkit

```bash
# Ubuntu/Debian
wget https://developer.download.nvidia.com/compute/cuda/repos/ubuntu2004/x86_64/cuda-ubuntu2004.pin
sudo mv cuda-ubuntu2004.pin /etc/apt/preferences.d/cuda-repository-pin-600
wget https://developer.download.nvidia.com/compute/cuda/11.8.0/local_installers/cuda-repo-ubuntu2004-11-8-local_11.8.0-520.61.05-1_amd64.deb
sudo dpkg -i cuda-repo-ubuntu2004-11-8-local_11.8.0-520.61.05-1_amd64.deb
sudo cp /var/cuda-repo-ubuntu2004-11-8-local/cuda-*-keyring.gpg /usr/share/keyrings/
sudo apt-get update
sudo apt-get -y install cuda

# Verify installation
nvidia-smi
nvcc --version
```

### 2. Build Rapidsnark with GPU Support

```bash
# Clone and setup
git clone https://github.com/iden3/rapidsnark.git
cd rapidsnark
git submodule init
git submodule update

# Build GMP
./build_gmp.sh host

# Build with GPU support
mkdir build_gpu
cd build_gpu
cmake -DUSE_GPU_ACCELERATION=ON -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)

# Build GPU-enabled prover
make prover_gpu
```

### 3. Alternative: Use Modified CMakeLists

```bash
# Copy the GPU-enabled CMakeLists
cp src/CMakeLists_gpu.txt src/CMakeLists.txt

# Build
mkdir build_gpu
cd build_gpu
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)
```

## Usage

### Basic Usage

```bash
# Use GPU-accelerated prover (same interface as original)
./prover_gpu circuit.zkey witness.wtns proof.json public.json

# Or use the original prover (will automatically use GPU if available)
./prover circuit.zkey witness.wtns proof.json public.json
```

### Configuration

The GPU acceleration automatically configures itself based on:
- Circuit size (uses GPU for circuits with 100K+ points)
- Available GPU memory
- Hardware capabilities

### Performance Monitoring

The GPU-accelerated version provides detailed performance metrics:

```
GPU MSM Performance:
  GPU Time: 45.2 ms
  Transfer Time: 12.8 ms
  Total Time: 58.0 ms
  GPU Efficiency: 77.9%

GPU Performance Statistics:
  Average GPU Time: 42.1 ms
  Average Transfer Time: 11.3 ms
  Average Throughput: 2,375,000 points/sec
  Total Operations: 4
```

## Testing

### Run GPU Tests

```bash
# Build tests
cmake -DBUILD_GPU_TESTS=ON ..
make test_gpu_msm

# Run tests
./test_gpu_msm
```

### Benchmark Comparison

```bash
# Test with different circuit sizes
for size in 1000 10000 100000 1000000; do
    echo "Testing with $size points..."
    ./test_gpu_msm --points $size
done
```

## Implementation Details

### GPU Memory Management

- **Unified Memory**: Automatic CPU-GPU memory management
- **Pinned Memory**: Faster data transfers for large datasets
- **Memory Pooling**: Efficient reuse of GPU memory allocations

### Parallel Algorithms

- **Bucket Method**: Parallel accumulation of elliptic curve points
- **Chunk Processing**: Divide large MSM operations into manageable chunks
- **Stream Processing**: Overlap computation with data transfer

### Error Handling

- **Graceful Fallback**: Automatic fallback to CPU for unsupported operations
- **Memory Management**: Proper cleanup on errors
- **Validation**: Comprehensive input validation and error reporting

## Troubleshooting

### Common Issues

1. **CUDA Not Found**
   ```bash
   # Check CUDA installation
   nvcc --version
   nvidia-smi
   
   # Set CUDA path
   export CUDA_HOME=/usr/local/cuda
   export PATH=$CUDA_HOME/bin:$PATH
   ```

2. **Insufficient GPU Memory**
   ```bash
   # Check GPU memory
   nvidia-smi
   
   # Reduce batch size in gpu_msm.hpp
   # Change maxPointsPerBatch to smaller value
   ```

3. **Performance Issues**
   ```bash
   # Check GPU utilization
   nvidia-smi -l 1
   
   # Verify GPU is being used
   # Look for "Using GPU acceleration" in output
   ```

### Debug Mode

```bash
# Build with debug information
cmake -DCMAKE_BUILD_TYPE=Debug -DUSE_GPU_ACCELERATION=ON ..
make

# Run with verbose output
CUDA_LAUNCH_BLOCKING=1 ./prover_gpu circuit.zkey witness.wtns proof.json public.json
```

## Future Improvements

### Planned Enhancements

1. **Multi-GPU Support**: Distribute work across multiple GPUs
2. **Advanced Algorithms**: Implement Pippenger's algorithm on GPU
3. **Memory Optimization**: Further reduce memory usage and transfers
4. **FPGA Integration**: Support for FPGA-based acceleration
5. **Cloud Integration**: Optimized for cloud GPU instances

### Research Areas

1. **Custom Field Arithmetic**: Hardware-specific field operation optimizations
2. **Memory Access Patterns**: Cache-friendly data layouts
3. **Algorithmic Improvements**: Novel parallel MSM algorithms
4. **Cross-Platform Support**: AMD GPU and other accelerators

## Contributing

### Development Setup

1. Fork the repository
2. Create a feature branch
3. Implement changes with tests
4. Submit a pull request

### Code Style

- Follow existing C++ style guidelines
- Add comprehensive error handling
- Include performance benchmarks
- Document all public interfaces

## License

This GPU acceleration implementation follows the same LGPL-3.0 license as the original rapidsnark project.

## Acknowledgments

- Original rapidsnark team for the excellent base implementation
- CUDA community for optimization techniques
- Elliptic curve cryptography research community
- Open source contributors and testers
