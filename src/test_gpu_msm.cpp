#include <iostream>
#include <chrono>
#include <vector>
#include <random>
#include "gpu_integration.hpp"
#include "alt_bn128.hpp"

int main() {
    std::cout << "Testing GPU-accelerated MSM performance..." << std::endl;
    
    try {
        // Initialize GPU acceleration
        GPU_Integration::initializeGPUAcceleration();
        
        if (!GPU_Integration::isGPUAccelerationAvailable()) {
            std::cerr << "GPU acceleration not available. Exiting." << std::endl;
            return 1;
        }
        
        std::cout << "GPU acceleration initialized successfully!" << std::endl;
        
        // Test different circuit sizes
        std::vector<uint64_t> testSizes = {1000, 10000, 100000, 1000000};
        
        for (uint64_t nPoints : testSizes) {
            std::cout << "\n=== Testing with " << nPoints << " points ===" << std::endl;
            
            // Generate random test data
            std::vector<AltBn128::G1PointAffine> bases(nPoints);
            std::vector<uint8_t> scalars(nPoints * 32); // 32-byte scalars
            
            std::random_device rd;
            std::mt19937 gen(rd());
            std::uniform_int_distribution<uint64_t> dis(0, UINT64_MAX);
            
            // Fill with random data
            for (uint64_t i = 0; i < nPoints; i++) {
                // Generate random base point (simplified)
                for (int j = 0; j < 4; j++) {
                    bases[i].x[j] = dis(gen);
                    bases[i].y[j] = dis(gen);
                }
                
                // Generate random scalar
                for (int j = 0; j < 32; j++) {
                    scalars[i * 32 + j] = dis(gen) & 0xFF;
                }
            }
            
            // Test GPU MSM
            AltBn128::G1Point result;
            
            auto start = std::chrono::high_resolution_clock::now();
            
            if (GPU_Integration::g_gpuG1MSM) {
                GPU_Integration::g_gpuG1MSM->run(
                    result,
                    bases.data(),
                    scalars.data(),
                    32, // scalar size
                    nPoints
                );
            }
            
            auto end = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
            
            std::cout << "GPU MSM completed in " << duration.count() << " ms" << std::endl;
            std::cout << "Throughput: " << (nPoints / (duration.count() / 1000.0)) << " points/sec" << std::endl;
        }
        
        // Print final performance statistics
        std::cout << "\n=== Final Performance Statistics ===" << std::endl;
        GPU_Integration::printGPUPerformanceStats();
        
        // Cleanup
        GPU_Integration::cleanupGPUAcceleration();
        
        std::cout << "\nGPU acceleration test completed successfully!" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
