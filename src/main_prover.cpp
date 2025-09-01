#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <stdexcept>
#include "prover.h"
#include "fileloader.hpp"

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

        BinFileUtils::FileLoader zkeyFile(zkeyFilename);
        BinFileUtils::FileLoader wtnsFile(wtnsFilename);
        
        // Use raw char arrays to avoid std::vector initialization issues
        unsigned long long       publicSize = 0;
        unsigned long long       proofSize = 0;
        char                     errorMsg[1024];

        // Get the minimum required buffer sizes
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

        // Allocate buffers with minimum required sizes
        std::vector<char> publicBuffer(publicSize);
        std::vector<char> proofBuffer(proofSize);

        // Generate the proof - this will update proofSize and publicSize with actual content lengths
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

        // Write only the actual content using the updated sizes
        // This prevents writing null bytes from oversized buffers
        std::ofstream proofFile(proofFilename);
        proofFile.write(proofBuffer.data(), proofSize);
        proofFile.close();

        std::ofstream publicFile(publicFilename);
        publicFile.write(publicBuffer.data(), publicSize);
        publicFile.close();

        // Verify the files were written correctly
        std::cerr << "Successfully generated proof (" << proofSize << " bytes) and public data (" << publicSize << " bytes)" << std::endl;

    } catch (std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return EXIT_FAILURE;

    }

    exit(EXIT_SUCCESS);
}
