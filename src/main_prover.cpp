#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <chrono>
#include "prover.h"
#include "fileloader.hpp"

// Include MSM for GPU acceleration
#include "../depends/ffiasm/c/msm.hpp"
#include "../depends/ffiasm/c/alt_bn128.hpp"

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
        
        // Step 1: Load zkey file
        auto step1Start = std::chrono::high_resolution_clock::now();
        std::cerr << "Step 1: Loading zkey file..." << std::endl;
        BinFileUtils::FileLoader zkeyFile(zkeyFilename);
        auto step1End = std::chrono::high_resolution_clock::now();
        auto step1Duration = std::chrono::duration_cast<std::chrono::milliseconds>(step1End - step1Start);
        std::cerr << "Step 1 completed: " << step1Duration.count() << " ms" << std::endl;
        
        // Step 2: Load witness file
        auto step2Start = std::chrono::high_resolution_clock::now();
        std::cerr << "Step 2: Loading witness file..." << std::endl;
        BinFileUtils::FileLoader wtnsFile(wtnsFilename);
        auto step2End = std::chrono::high_resolution_clock::now();
        auto step2Duration = std::chrono::duration_cast<std::chrono::milliseconds>(step2End - step2Start);
        std::cerr << "Step 2 completed: " << step2Duration.count() << " ms" << std::endl;
        
        // Use raw char arrays to avoid std::vector initialization issues
        unsigned long long       publicSize = 0;
        unsigned long long       proofSize = 0;
        char                     errorMsg[1024];

        // Step 3: Calculate buffer sizes
        auto step3Start = std::chrono::high_resolution_clock::now();
        std::cerr << "Step 3: Calculating buffer sizes..." << std::endl;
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
        auto step3End = std::chrono::high_resolution_clock::now();
        auto step3Duration = std::chrono::duration_cast<std::chrono::milliseconds>(step3End - step3Start);
        std::cerr << "Step 3 completed: " << step3Duration.count() << " ms (public: " << publicSize << " bytes, proof: " << proofSize << " bytes)" << std::endl;

        // Step 4: Allocate buffers
        auto step4Start = std::chrono::high_resolution_clock::now();
        std::cerr << "Step 4: Allocating buffers..." << std::endl;
        std::vector<char> publicBuffer(publicSize);
        std::vector<char> proofBuffer(proofSize);
        auto step4End = std::chrono::high_resolution_clock::now();
        auto step4Duration = std::chrono::duration_cast<std::chrono::milliseconds>(step4End - step4Start);
        std::cerr << "Step 4 completed: " << step4Duration.count() << " ms" << std::endl;

        // Step 5: Generate the proof
        auto step5Start = std::chrono::high_resolution_clock::now();
        std::cerr << "Step 5: Generating proof (this may take a while)..." << std::endl;
        
        // Enable GPU acceleration for MSM operations
        std::cerr << "Enabling GPU acceleration for MSM operations..." << std::endl;
        if (MSM<AltBn128::Curve<AltBn128::RawFq>, AltBn128::RawFq>::enableGlobalGPU()) {
            std::cerr << "GPU acceleration enabled successfully!" << std::endl;
        } else {
            std::cerr << "GPU acceleration failed, will use CPU fallback" << std::endl;
        }
        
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
        auto step6Start = std::chrono::high_resolution_clock::now();
        std::cerr << "Step 6: Writing proof file..." << std::endl;
        std::ofstream proofFile(proofFilename);
        proofFile.write(proofBuffer.data(), proofSize);
        proofFile.close();
        auto step6End = std::chrono::high_resolution_clock::now();
        auto step6Duration = std::chrono::duration_cast<std::chrono::milliseconds>(step6End - step6Start);
        std::cerr << "Step 6 completed: " << step6Duration.count() << " ms" << std::endl;

        // Step 7: Write public file
        auto step7Start = std::chrono::high_resolution_clock::now();
        std::cerr << "Step 7: Writing public file..." << std::endl;
        std::ofstream publicFile(publicFilename);
        publicFile.write(publicBuffer.data(), publicSize);
        publicFile.close();
        auto step7End = std::chrono::high_resolution_clock::now();
        auto step7Duration = std::chrono::duration_cast<std::chrono::milliseconds>(step7End - step7Start);
        std::cerr << "Step 7 completed: " << step7Duration.count() << " ms" << std::endl;

        // Calculate total time
        auto totalEnd = std::chrono::high_resolution_clock::now();
        auto totalDuration = std::chrono::duration_cast<std::chrono::milliseconds>(totalEnd - totalStart);

        // Print summary
        std::cerr << "\n=== TIMING SUMMARY ===" << std::endl;
        std::cerr << "File loading (zkey + witness): " << (step1Duration + step2Duration).count() << " ms" << std::endl;
        std::cerr << "Buffer size calculation: " << step3Duration.count() << " ms" << std::endl;
        std::cerr << "Buffer allocation: " << step4Duration.count() << " ms" << std::endl;
        std::cerr << "Proof generation: " << step5Duration.count() << " ms" << std::endl;
        std::cerr << "File writing: " << (step6Duration + step7Duration).count() << " ms" << std::endl;
        std::cerr << "Total time: " << totalDuration.count() << " ms" << std::endl;
        std::cerr << "Successfully generated proof (" << proofSize << " bytes) and public data (" << publicSize << " bytes)" << std::endl;

    } catch (std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return EXIT_FAILURE;

    }

    exit(EXIT_SUCCESS);
}
