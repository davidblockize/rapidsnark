#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <chrono>
#include "prover.h"
#include "fileloader.hpp"

// Include ffiasm GPU integration for initialization
#include "../depends/ffiasm/c/gpu/gpu_integration.hpp"

int main(int argc, char **argv)
{
    if (argc != 5) {
        std::cerr << "Invalid number of parameters" << std::endl;
        std::cerr << "Usage: prover <circuit.zkey> <witness.wtns> <proof.json> <public.json>" << std::endl;
        return EXIT_FAILURE;
    }

    try {
        const std::string zkeyFilename = argv[1];
        const std::string wtnsFilename = argv[2];
        const std::string proofFilename = argv[3];
        const std::string publicFilename = argv[4];

        auto totalStart = std::chrono::high_resolution_clock::now();
        
        // Initialize GPU acceleration
        std::cerr << "Initializing GPU acceleration..." << std::endl;
        ffiasm_gpu::GPUIntegration::initializeGPUAcceleration();
        
        // Step 1: Load zkey file
        BinFileUtils::FileLoader zkeyFile(zkeyFilename);
        
        // Step 2: Load witness file
        BinFileUtils::FileLoader wtnsFile(wtnsFilename);
        
        // Use raw char arrays to avoid std::vector initialization issues
        unsigned long long       publicSize = 0;
        unsigned long long       proofSize = 0;
        char                     errorMsg[1024];

        // Step 3: Calculate buffer sizes
        int error = groth16_public_size_for_zkey_buf(
                     zkeyFile.dataBuffer(),
                     zkeyFile.dataSize(),
                     &publicSize,
                     errorMsg,
                     sizeof(errorMsg));

        if (error != PROVER_OK) {
            throw std::runtime_error(errorMsg);
        }

        groth16_proof_size(&proofSize);

        // Step 4: Allocate buffers
        std::vector<char> publicBuffer(publicSize);
        std::vector<char> proofBuffer(proofSize);

        // Step 5: Generate the proof
        auto step5Start = std::chrono::high_resolution_clock::now();
        std::cerr << "Step 5: Generating proof (this may take a while)..." << std::endl;
        error = groth16_prover(
                   zkeyFile.dataBuffer(),
                   zkeyFile.dataSize(),
                   wtnsFile.dataBuffer(),
                   wtnsFile.dataSize(),
                   proofBuffer.data(),
                   &proofSize,        // This gets updated with actual proof content length
                   publicBuffer.data(),
                   &publicSize,       // This gets updated with actual public data length
                   errorMsg,
                   sizeof(errorMsg));

        if (error != PROVER_OK) {
            throw std::runtime_error(errorMsg);
        }
        auto step5End = std::chrono::high_resolution_clock::now();
        auto step5Duration = std::chrono::duration_cast<std::chrono::milliseconds>(step5End - step5Start);
        std::cerr << "Step 5 completed: " << step5Duration.count() << " ms" << std::endl;

        // Step 6: Write proof file
        std::ofstream proofFile(proofFilename);
        proofFile.write(proofBuffer.data(), proofSize);
        proofFile.close();

        // Step 7: Write public file
        std::ofstream publicFile(publicFilename);
        publicFile.write(publicBuffer.data(), publicSize);
        publicFile.close();

        // Calculate total time
        auto totalEnd = std::chrono::high_resolution_clock::now();
        auto totalDuration = std::chrono::duration_cast<std::chrono::milliseconds>(totalEnd - totalStart);

        // Print summary
        std::cerr << "\n=== TIMING SUMMARY ===" << std::endl;
        std::cerr << "Proof generation: " << step5Duration.count() << " ms" << std::endl;
        std::cerr << "Total time: " << totalDuration.count() << " ms" << std::endl;
        std::cerr << "Successfully generated proof (" << proofSize << " bytes) and public data (" << publicSize << " bytes)" << std::endl;

    } catch (std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return EXIT_FAILURE;

    }

    exit(EXIT_SUCCESS);
}
