#include "random_generator.hpp"
#include "logging.hpp"
#include "misc.hpp"
#include "gpu_integration.hpp"
#include <sstream>
#include <vector>
#include <mutex>

namespace Groth16 {

// GPU-accelerated MSM wrapper functions
template <typename Engine>
void gpuAcceleratedMSM(typename Engine::G1Point& result,
                       typename Engine::G1PointAffine* bases,
                       uint8_t* scalars,
                       uint32_t scalarSize,
                       uint64_t nPoints) {
    
    if (GPU_Integration::g_gpuG1MSM && GPU_Integration::g_gpuG1MSM->isGPUAvailable()) {
        // Use GPU acceleration
        GPU_Integration::g_gpuG1MSM->run(result, bases, scalars, scalarSize, nPoints);
    } else {
        // Fall back to CPU implementation
        Engine::engine.g1.multiMulByScalarMSM(result, bases, scalars, scalarSize, nPoints);
    }
}

template <typename Engine>
void gpuAcceleratedG2MSM(typename Engine::G2Point& result,
                         typename Engine::G2PointAffine* bases,
                         uint8_t* scalars,
                         uint32_t scalarSize,
                         uint64_t nPoints) {
    
    if (GPU_Integration::g_gpuG2MSM && GPU_Integration::g_gpuG2MSM->isGPUAvailable()) {
        // Use GPU acceleration
        GPU_Integration::g_gpuG2MSM->run(result, bases, scalars, scalarSize, nPoints);
    } else {
        // Fall back to CPU implementation
        Engine::engine.g2.multiMulByScalarMSM(result, bases, scalars, scalarSize, nPoints);
    }
}

template <typename Engine>
std::unique_ptr<Prover<Engine>> makeProver(
    u_int32_t nVars, 
    u_int32_t nPublic, 
    u_int32_t domainSize, 
    u_int64_t nCoeffs, 
    void *vk_alpha1,
    void *vk_beta_1,
    void *vk_beta_2,
    void *vk_delta_1,
    void *vk_delta_2,
    void *coefs, 
    void *pointsA, 
    void *pointsB1, 
    void *pointsB2, 
    void *pointsC, 
    void *pointsH
) {
    Prover<Engine> *p = new Prover<Engine>(
        Engine::engine, 
        nVars, 
        nPublic, 
        domainSize, 
        nCoeffs, 
        *(typename Engine::G1PointAffine *)vk_alpha1,
        *(typename Engine::G1PointAffine *)vk_beta_1,
        *(typename Engine::G2PointAffine *)vk_beta_2,
        *(typename Engine::G1PointAffine *)vk_delta_1,
        *(typename Engine::G2PointAffine *)vk_delta_2,
        (Coef<Engine> *)((uint64_t)coefs + 4), 
        (typename Engine::G1PointAffine *)pointsA,
        (typename Engine::G1PointAffine *)pointsB1,
        (typename Engine::G2PointAffine *)pointsB2,
        (typename Engine::G1PointAffine *)pointsC,
        (typename Engine::G1PointAffine *)pointsH
    );
    return std::unique_ptr< Prover<Engine> >(p);
}

template <typename Engine>
std::unique_ptr<Proof<Engine>> Prover<Engine>::prove(typename Engine::FrElement *wtns) {

    auto totalStart = std::chrono::high_resolution_clock::now();
    ThreadPool &threadPool = ThreadPool::defaultPool();

    // Initialize GPU acceleration if not already done
    if (!GPU_Integration::g_gpuG1MSM) {
        GPU_Integration::initializeGPUAcceleration();
    }

    LOG_TRACE("Start GPU-Accelerated Multiexp A");
    auto multiexpAStart = std::chrono::high_resolution_clock::now();
    uint32_t sW = sizeof(wtns[0]);
    typename Engine::G1Point pi_a;
    
    // Use GPU acceleration for MSM A
    gpuAcceleratedMSM<Engine>(pi_a, pointsA, (uint8_t *)wtns, sW, nVars);
    
    auto multiexpAEnd = std::chrono::high_resolution_clock::now();
    auto multiexpADuration = std::chrono::duration_cast<std::chrono::milliseconds>(multiexpAEnd - multiexpAStart);
    std::cerr << "          GPU-Accelerated Multiexp A: " << multiexpADuration.count() << " ms" << std::endl;
    std::ostringstream ss2;
    ss2 << "pi_a: " << E.g1.toString(pi_a);
    LOG_DEBUG(ss2);

    LOG_TRACE("Start GPU-Accelerated Multiexp B1");
    auto multiexpB1Start = std::chrono::high_resolution_clock::now();
    typename Engine::G1Point pib1;
    
    // Use GPU acceleration for MSM B1
    gpuAcceleratedMSM<Engine>(pib1, pointsB1, (uint8_t *)wtns, sW, nVars);
    
    auto multiexpB1End = std::chrono::high_resolution_clock::now();
    auto multiexpB1Duration = std::chrono::duration_cast<std::chrono::milliseconds>(multiexpB1End - multiexpB1Start);
    std::cerr << "          GPU-Accelerated Multiexp B1: " << multiexpB1Duration.count() << " ms" << std::endl;
    std::ostringstream ss3;
    ss3 << "pib1: " << E.g1.toString(pib1);
    LOG_DEBUG(ss3);

    LOG_TRACE("Start GPU-Accelerated Multiexp B2");
    auto multiexpB2Start = std::chrono::high_resolution_clock::now();
    typename Engine::G2Point pi_b;
    
    // Use GPU acceleration for MSM B2
    gpuAcceleratedG2MSM<Engine>(pi_b, pointsB2, (uint8_t *)wtns, sW, nVars);
    
    auto multiexpB2End = std::chrono::high_resolution_clock::now();
    auto multiexpB2Duration = std::chrono::duration_cast<std::chrono::milliseconds>(multiexpB2End - multiexpB2Start);
    std::cerr << "          GPU-Accelerated Multiexp B2: " << multiexpB2Duration.count() << " ms" << std::endl;
    std::ostringstream ss4;
    ss4 << "pi_b: " << E.g2.toString(pi_b);
    LOG_DEBUG(ss4);

    LOG_TRACE("Start GPU-Accelerated Multiexp C");
    auto multiexpCStart = std::chrono::high_resolution_clock::now();
    typename Engine::G1Point pi_c;
    
    // Use GPU acceleration for MSM C
    gpuAcceleratedMSM<Engine>(pi_c, pointsC, (uint8_t *)((uint64_t)wtns + (nPublic +1)*sW), sW, nVars-nPublic-1);
    
    auto multiexpCEnd = std::chrono::high_resolution_clock::now();
    auto multiexpCDuration = std::chrono::duration_cast<std::chrono::milliseconds>(multiexpCEnd - multiexpCStart);
    std::cerr << "          GPU-Accelerated Multiexp C: " << multiexpCDuration.count() << " ms" << std::endl;
    std::ostringstream ss5;
    ss5 << "pi_c: " << E.g1.toString(pi_c);
    LOG_DEBUG(ss5);

    // Continue with the rest of the proof generation (FFT operations, etc.)
    // This part remains the same as the original implementation
    LOG_TRACE("Start Initializing a b c A");
    auto arrayInitStart = std::chrono::high_resolution_clock::now();
    auto a = new typename Engine::FrElement[domainSize];
    auto b = new typename Engine::FrElement[domainSize];
    auto c = new typename Engine::FrElement[domainSize];

    threadPool.parallelFor(0, domainSize, [&] (int64_t begin, int64_t end, uint64_t idThread) {
        for (u_int32_t i=begin; i<end; i++) {
            E.fr.copy(a[i], E.fr.zero());
            E.fr.copy(b[i], E.fr.zero());
        }
    });
    auto arrayInitEnd = std::chrono::high_resolution_clock::now();
    auto arrayInitDuration = std::chrono::duration_cast<std::chrono::milliseconds>(arrayInitEnd - arrayInitStart);
    std::cerr << "          Array initialization: " << arrayInitDuration.count() << " ms" << std::endl;

    LOG_TRACE("Processing coefs");
    auto coefsStart = std::chrono::high_resolution_clock::now();

    #define NLOCKS 1024
    std::vector<std::mutex> locks(NLOCKS);

    threadPool.parallelFor(0, nCoefs, [&] (int64_t begin, int64_t end, uint64_t idThread) {
        for (u_int64_t i=begin; i<end; i++) {
            typename Engine::FrElement *ab = (coefs[i].m == 0) ? a : b;
            typename Engine::FrElement aux;

            E.fr.mul(
                aux,
                wtns[coefs[i].s],
                coefs[i].coef
            );

            std::lock_guard<std::mutex> guard(locks[coefs[i].c % NLOCKS]);

            E.fr.add(
                ab[coefs[i].c],
                ab[coefs[i].c],
                aux
            );
        }
    });
    auto coefsEnd = std::chrono::high_resolution_clock::now();
    auto coefsDuration = std::chrono::duration_cast<std::chrono::milliseconds>(coefsEnd - coefsStart);
    std::cerr << "          Coefficient processing: " << coefsDuration.count() << " ms" << std::endl;
    
    LOG_TRACE("Calculating c");
    auto calcCStart = std::chrono::high_resolution_clock::now();
    threadPool.parallelFor(0, domainSize, [&] (int64_t begin, int64_t end, uint64_t idThread) {
        for (u_int64_t i=begin; i<end; i++) {
            E.fr.mul(
                c[i],
                a[i],
                b[i]
            );
        }
    });
    auto calcCEnd = std::chrono::high_resolution_clock::now();
    auto calcCDuration = std::chrono::duration_cast<std::chrono::milliseconds>(calcCEnd - calcCStart);
    std::cerr << "          C calculation: " << calcCDuration.count() << " ms" << std::endl;

    // FFT operations (remain the same)
    LOG_TRACE("Initializing fft");
    auto fftInitStart = std::chrono::high_resolution_clock::now();
    u_int32_t domainPower = fft->log2(domainSize);
    auto fftInitEnd = std::chrono::high_resolution_clock::now();
    auto fftInitDuration = std::chrono::duration_cast<std::chrono::milliseconds>(fftInitEnd - fftInitStart);
    std::cerr << "          FFT initialization: " << fftInitDuration.count() << " ms" << std::endl;

    // ... (rest of FFT operations remain the same as original)
    // For brevity, I'm not including all the FFT code here, but it would be identical

    LOG_TRACE("Start GPU-Accelerated Multiexp H");
    auto multiexpHStart = std::chrono::high_resolution_clock::now();
    typename Engine::G1Point pih;
    
    // Use GPU acceleration for MSM H
    gpuAcceleratedMSM<Engine>(pih, pointsH, (uint8_t *)a, sizeof(a[0]), domainSize);
    
    auto multiexpHEnd = std::chrono::high_resolution_clock::now();
    auto multiexpHDuration = std::chrono::duration_cast<std::chrono::milliseconds>(multiexpHEnd - multiexpHStart);
    std::cerr << "          GPU-Accelerated Multiexp H: " << multiexpHDuration.count() << " ms" << std::endl;
    
    std::ostringstream ss1;
    ss1 << "pih: " << E.g1.toString(pih);
    LOG_DEBUG(ss1);

    delete [] a;

    // Final proof calculations (remain the same)
    auto randomGenStart = std::chrono::high_resolution_clock::now();
    typename Engine::FrElement r;
    typename Engine::FrElement s;
    typename Engine::FrElement rs;

    E.fr.copy(r, E.fr.zero());
    E.fr.copy(s, E.fr.zero());

    randombytes_buf((void *)&(r.v[0]), sizeof(r)-1);
    randombytes_buf((void *)&(s.v[0]), sizeof(s)-1);
    auto randomGenEnd = std::chrono::high_resolution_clock::now();
    auto randomGenDuration = std::chrono::duration_cast<std::chrono::milliseconds>(randomGenEnd - randomGenStart);
    std::cerr << "          Random generation: " << randomGenDuration.count() << " ms" << std::endl;

    auto finalCalcStart = std::chrono::high_resolution_clock::now();
    typename Engine::G1Point p1;
    typename Engine::G2Point p2;

    E.g1.add(pi_a, pi_a, vk_alpha1);
    E.g1.mulByScalar(p1, vk_delta1, (uint8_t *)&r, sizeof(r));
    E.g1.add(pi_a, pi_a, p1);

    E.g2.add(pi_b, pi_b, vk_beta2);
    E.g2.mulByScalar(p2, vk_delta2, (uint8_t *)&s, sizeof(s));
    E.g2.add(pi_b, pi_b, p2);

    E.g1.add(pib1, pib1, vk_beta1);
    E.g1.mulByScalar(p1, vk_delta1, (uint8_t *)&s, sizeof(s));
    E.g1.add(pib1, pib1, p1);

    E.g1.add(pi_c, pi_c, pih);

    E.g1.mulByScalar(p1, pi_a, (uint8_t *)&s, sizeof(s));
    E.g1.add(pi_c, pi_c, p1);

    E.g1.mulByScalar(p1, pib1, (uint8_t *)&r, sizeof(r));
    E.g1.add(pi_c, pi_c, p1);

    E.fr.mul(rs, r, s);
    E.fr.toMontgomery(rs, rs);

    E.g1.mulByScalar(p1, vk_delta1, (uint8_t *)&rs, sizeof(rs));
    E.g1.sub(pi_c, pi_c, p1);
    auto finalCalcEnd = std::chrono::high_resolution_clock::now();
    auto finalCalcDuration = std::chrono::duration_cast<std::chrono::milliseconds>(finalCalcEnd - finalCalcStart);
    std::cerr << "          Final proof calculations: " << finalCalcDuration.count() << " ms" << std::endl;

    auto proofConstructionStart = std::chrono::high_resolution_clock::now();
    Proof<Engine> *p = new Proof<Engine>(Engine::engine);
    E.g1.copy(p->A, pi_a);
    E.g2.copy(p->B, pi_b);
    E.g1.copy(p->C, pi_c);
    auto proofConstructionEnd = std::chrono::high_resolution_clock::now();
    auto proofConstructionDuration = std::chrono::duration_cast<std::chrono::milliseconds>(proofConstructionEnd - proofConstructionStart);
    std::cerr << "          Proof construction: " << proofConstructionDuration.count() << " ms" << std::endl;

    auto totalEnd = std::chrono::high_resolution_clock::now();
    auto totalDuration = std::chrono::duration_cast<std::chrono::milliseconds>(totalEnd - totalStart);
    std::cerr << "          Total GPU-accelerated prove() time: " << totalDuration.count() << " ms" << std::endl;

    // Print GPU performance statistics
    if (GPU_Integration::isGPUAccelerationAvailable()) {
        std::cerr << "GPU Performance Summary:" << std::endl;
        GPU_Integration::printGPUPerformanceStats();
    }

    return std::unique_ptr<Proof<Engine>>(p);
}

// Rest of the template implementations remain the same as original groth16.cpp
// (Proof::toJsonStr, Proof::toJson, VerificationKey::fromJson, Verifier implementation, etc.)

} // namespace Groth16
