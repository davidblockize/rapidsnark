#include "gpu_integration.hpp"
#include "alt_bn128.hpp"
#include <iostream>
#include <string>
#include <functional>

namespace GPU_Integration {

// Global GPU MSM instances
std::unique_ptr<GPUEnabledG1MSM> g_gpuG1MSM = nullptr;
std::unique_ptr<GPUEnabledG2MSM> g_gpuG2MSM = nullptr;

void initializeGPUAcceleration() {
    try {
        std::cerr << "Initializing GPU acceleration..." << std::endl;
        
        // Initialize G1 MSM
        g_gpuG1MSM = std::unique_ptr<GPUEnabledG1MSM>(new GPUEnabledG1MSM(AltBn128::Engine::engine.g1));
        
        // Initialize G2 MSM
        g_gpuG2MSM = std::unique_ptr<GPUEnabledG2MSM>(new GPUEnabledG2MSM(AltBn128::Engine::engine.g2));
        
        std::cerr << "GPU acceleration initialized successfully" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Failed to initialize GPU acceleration: " << e.what() << std::endl;
        g_gpuG1MSM = nullptr;
        g_gpuG2MSM = nullptr;
    }
}

void cleanupGPUAcceleration() {
    if (g_gpuG1MSM) {
        g_gpuG1MSM->printPerformanceStatistics();
        g_gpuG1MSM = nullptr;
    }
    
    if (g_gpuG2MSM) {
        g_gpuG2MSM->printPerformanceStatistics();
        g_gpuG2MSM = nullptr;
    }
    
    std::cerr << "GPU acceleration cleaned up" << std::endl;
}

bool isGPUAccelerationAvailable() {
    return (g_gpuG1MSM && g_gpuG1MSM->isGPUAvailable()) || 
           (g_gpuG2MSM && g_gpuG2MSM->isGPUAvailable());
}

void printGPUPerformanceStats() {
    if (g_gpuG1MSM) {
        g_gpuG1MSM->printPerformanceStatistics();
    }
    if (g_gpuG2MSM) {
        g_gpuG2MSM->printPerformanceStatistics();
    }
}

// Explicit template instantiations for the linker
template class GPU_Integration::GPUEnabledMSM<AltBn128::Engine::G1, AltBn128::Engine::F1>;
template class GPU_Integration::GPUEnabledMSM<AltBn128::Engine::G2, AltBn128::Engine::F2>;

} // namespace GPU_Integration
