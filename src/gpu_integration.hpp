#ifndef GPU_INTEGRATION_HPP
#define GPU_INTEGRATION_HPP

#include "gpu_msm.hpp"
#include "../depends/ffiasm/c/msm.hpp"
#include "alt_bn128.hpp"
#include <memory>
#include <chrono>
#include <string>
#include <functional>

namespace GPU_Integration {

// GPU-enabled MSM wrapper
template <typename Curve, typename BaseField>
class GPUEnabledMSM {
private:
    Curve& g;
    std::unique_ptr<GPU_MSM::GPUMSM<Curve>> gpuMSM;
    GPU_MSM::GPUMSMConfig gpuConfig;
    bool gpuAvailable;
    
public:
    GPUEnabledMSM(Curve &_g) : g(_g), gpuAvailable(false) {
        // Initialize GPU MSM
        gpuMSM = std::unique_ptr<GPU_MSM::GPUMSM<Curve>>(new GPU_MSM::GPUMSM<Curve>(gpuConfig));
        gpuAvailable = gpuMSM->initialize();
        
        if (gpuAvailable) {
            std::cerr << "GPU acceleration enabled for MSM operations" << std::endl;
        } else {
            std::cerr << "GPU acceleration not available, falling back to CPU" << std::endl;
        }
    }
    
    ~GPUEnabledMSM() {
        if (gpuMSM) {
            gpuMSM->cleanup();
        }
    }
    
    // Main MSM function with GPU acceleration
    void run(typename Curve::Point &r,
             typename Curve::PointAffine *_bases,
             uint8_t* _scalars,
             uint64_t _scalarSize,
             uint64_t _n,
             uint64_t _nThreads = 0) {
        
        auto totalStart = std::chrono::high_resolution_clock::now();
        
        // Check if we should use GPU
        if (gpuAvailable && gpuMSM->shouldUseGPU(_n)) {
            std::cerr << "Using GPU acceleration for MSM with " << _n << " points" << std::endl;
            
            auto gpuResult = gpuMSM->computeMSM(r, _bases, _scalars, _scalarSize, _n);
            
            if (gpuResult.success) {
                auto totalEnd = std::chrono::high_resolution_clock::now();
                auto totalDuration = std::chrono::duration_cast<std::chrono::microseconds>(totalEnd - totalStart);
                
                std::cerr << "GPU MSM completed in " << totalDuration.count() << " μs" << std::endl;
                gpuMSM->printPerformanceStats(gpuResult);
                
                // Performance check: if GPU is significantly slower than expected, fall back to CPU
                if (gpuResult.transferTime > gpuResult.gpuTime * 10) {
                    std::cerr << "GPU transfer overhead too high, falling back to CPU for better performance" << std::endl;
                } else {
                    return; // GPU was successful and efficient
                }
            } else {
                std::cerr << "GPU MSM failed: " << gpuResult.errorMessage << std::endl;
                std::cerr << "Falling back to CPU implementation" << std::endl;
            }
        }
        
        // Fall back to CPU implementation
        std::cerr << "Using CPU implementation for MSM with " << _n << " points" << std::endl;
        g.multiMulByScalarMSM(r, _bases, _scalars, _scalarSize, _n, _nThreads);
    }
    
    // Configuration methods
    void setGPUConfig(const GPU_MSM::GPUMSMConfig& config) {
        gpuConfig = config;
        if (gpuMSM) {
            gpuMSM->cleanup();
            gpuMSM = std::unique_ptr<GPU_MSM::GPUMSM<Curve>>(new GPU_MSM::GPUMSM<Curve>(gpuConfig));
            gpuAvailable = gpuMSM->initialize();
        }
    }
    
    bool isGPUAvailable() const {
        return gpuAvailable;
    }
    
    void printPerformanceStatistics() {
        if (gpuAvailable) {
            GPU_MSM::GPUPerformanceMonitor::getInstance().printStatistics();
        }
    }
};

// Specialized implementations for G1 and G2
using GPUEnabledG1MSM = GPUEnabledMSM<AltBn128::Engine::G1, AltBn128::Engine::F1>;
using GPUEnabledG2MSM = GPUEnabledMSM<AltBn128::Engine::G2, AltBn128::Engine::F2>;

// Global GPU MSM instances
extern std::unique_ptr<GPUEnabledG1MSM> g_gpuG1MSM;
extern std::unique_ptr<GPUEnabledG2MSM> g_gpuG2MSM;

// Initialization functions
void initializeGPUAcceleration();
void cleanupGPUAcceleration();

// Utility functions
bool isGPUAccelerationAvailable();
void printGPUPerformanceStats();

} // namespace GPU_Integration

#endif // GPU_INTEGRATION_HPP
