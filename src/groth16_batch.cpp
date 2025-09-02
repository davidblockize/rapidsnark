#include "random_generator.hpp"
#include "logging.hpp"
#include "misc.hpp"
#include <sstream>
#include <vector>
#include <mutex>
#include <chrono>

namespace Groth16 {

template <typename Engine>
std::unique_ptr<Proof<Engine>> Prover<Engine>::proveBatch(typename Engine::FrElement *wtns) {

    auto totalStart = std::chrono::high_resolution_clock::now();
    ThreadPool &threadPool = ThreadPool::defaultPool();

    LOG_TRACE("Start Batch MSM Processing");
    auto batchMSMStart = std::chrono::high_resolution_clock::now();
    
    uint32_t sW = sizeof(wtns[0]);
    
    // Prepare batch MSM inputs for A, B1, B2, C operations
    std::vector<typename Engine::G1Point> g1Results(3);  // A, B1, C
    std::vector<typename Engine::G2Point> g2Results(1);  // B2
    
    std::vector<typename Engine::G1PointAffine*> g1BasesArray = {pointsA, pointsB1, pointsC};
    std::vector<typename Engine::G2PointAffine*> g2BasesArray = {pointsB2};
    
    std::vector<uint8_t*> g1ScalarsArray = {
        (uint8_t *)wtns,  // A
        (uint8_t *)wtns,  // B1  
        (uint8_t *)((uint64_t)wtns + (nPublic + 1) * sW)  // C
    };
    std::vector<uint8_t*> g2ScalarsArray = {(uint8_t *)wtns};  // B2
    
    std::vector<unsigned int> g1ScalarSizes = {sW, sW, sW};
    std::vector<unsigned int> g2ScalarSizes = {sW};
    
    std::vector<unsigned int> g1NArray = {nVars, nVars, nVars - nPublic - 1};
    std::vector<unsigned int> g2NArray = {nVars};
    
    // Execute batch MSM for G1 operations (A, B1, C)
    E.g1.multiMulByScalarMSMBatch(g1Results, g1BasesArray, g1ScalarsArray, 
                                   g1ScalarSizes, g1NArray);
    
    // Execute MSM for G2 operation (B2) - G2 doesn't support batch yet
    typename Engine::G2Point pi_b;
    E.g2.multiMulByScalarMSM(pi_b, pointsB2, (uint8_t *)wtns, sW, nVars);
    
    // Extract individual results
    typename Engine::G1Point pi_a = g1Results[0];
    typename Engine::G1Point pib1 = g1Results[1]; 
    typename Engine::G1Point pi_c = g1Results[2];
    
    auto batchMSMEnd = std::chrono::high_resolution_clock::now();
    auto batchMSMDuration = std::chrono::duration_cast<std::chrono::milliseconds>(batchMSMEnd - batchMSMStart);
    std::cerr << "          Batch MSM (A+B1+C): " << batchMSMDuration.count() << " ms" << std::endl;
    
    // Log individual results
    std::ostringstream ss2;
    ss2 << "pi_a: " << E.g1.toString(pi_a);
    LOG_DEBUG(ss2);
    
    std::ostringstream ss3;
    ss3 << "pib1: " << E.g1.toString(pib1);
    LOG_DEBUG(ss3);
    
    std::ostringstream ss4;
    ss4 << "pi_b: " << E.g2.toString(pi_b);
    LOG_DEBUG(ss4);
    
    std::ostringstream ss5;
    ss5 << "pi_c: " << E.g1.toString(pi_c);
    LOG_DEBUG(ss5);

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

    LOG_TRACE("Initializing fft");
    auto fftInitStart = std::chrono::high_resolution_clock::now();
    u_int32_t domainPower = fft->log2(domainSize);
    auto fftInitEnd = std::chrono::high_resolution_clock::now();
    auto fftInitDuration = std::chrono::duration_cast<std::chrono::milliseconds>(fftInitEnd - fftInitStart);
    std::cerr << "          FFT initialization: " << fftInitDuration.count() << " ms" << std::endl;

    LOG_TRACE("Start iFFT A");
    auto ifftAStart = std::chrono::high_resolution_clock::now();
    fft->ifft(a, domainSize);
    auto ifftAEnd = std::chrono::high_resolution_clock::now();
    auto ifftADuration = std::chrono::duration_cast<std::chrono::milliseconds>(ifftAEnd - ifftAStart);
    std::cerr << "          iFFT A: " << ifftADuration.count() << " ms" << std::endl;
    
    LOG_TRACE("a After ifft:");
    LOG_DEBUG(E.fr.toString(a[0]).c_str());
    LOG_DEBUG(E.fr.toString(a[1]).c_str());
    LOG_TRACE("Start Shift A");

    auto shiftAStart = std::chrono::high_resolution_clock::now();
    threadPool.parallelFor(0, domainSize, [&] (int64_t begin, int64_t end, uint64_t idThread) {
        for (u_int64_t i=begin; i<end; i++) {
            E.fr.mul(a[i], a[i], fft->root(domainPower+1, i));
        }
    });
    auto shiftAEnd = std::chrono::high_resolution_clock::now();
    auto shiftADuration = std::chrono::duration_cast<std::chrono::milliseconds>(shiftAEnd - shiftAStart);
    std::cerr << "          Shift A: " << shiftADuration.count() << " ms" << std::endl;

    LOG_TRACE("a After shift:");
    LOG_DEBUG(E.fr.toString(a[0]).c_str());
    LOG_DEBUG(E.fr.toString(a[1]).c_str());
    LOG_TRACE("Start FFT A");
    auto fftAStart = std::chrono::high_resolution_clock::now();
    fft->fft(a, domainSize);
    auto fftAEnd = std::chrono::high_resolution_clock::now();
    auto fftADuration = std::chrono::duration_cast<std::chrono::milliseconds>(fftAEnd - fftAStart);
    std::cerr << "          FFT A: " << fftADuration.count() << " ms" << std::endl;
    
    LOG_TRACE("a After fft:");
    LOG_DEBUG(E.fr.toString(a[0]).c_str());
    LOG_DEBUG(E.fr.toString(a[1]).c_str());
    LOG_TRACE("Start iFFT B");
    auto ifftBStart = std::chrono::high_resolution_clock::now();
    fft->ifft(b, domainSize);
    auto ifftBEnd = std::chrono::high_resolution_clock::now();
    auto ifftBDuration = std::chrono::duration_cast<std::chrono::milliseconds>(ifftBEnd - ifftBStart);
    std::cerr << "          iFFT B: " << ifftBDuration.count() << " ms" << std::endl;
    
    LOG_TRACE("b After ifft:");
    LOG_DEBUG(E.fr.toString(b[0]).c_str());
    LOG_DEBUG(E.fr.toString(b[1]).c_str());
    LOG_TRACE("Start Shift B");
    auto shiftBStart = std::chrono::high_resolution_clock::now();
    threadPool.parallelFor(0, domainSize, [&] (int64_t begin, int64_t end, uint64_t idThread) {
        for (u_int64_t i=begin; i<end; i++) {
            E.fr.mul(b[i], b[i], fft->root(domainPower+1, i));
        }
    });
    auto shiftBEnd = std::chrono::high_resolution_clock::now();
    auto shiftBDuration = std::chrono::duration_cast<std::chrono::milliseconds>(shiftBEnd - shiftBStart);
    std::cerr << "          Shift B: " << shiftBDuration.count() << " ms" << std::endl;
    
    LOG_TRACE("b After shift:");
    LOG_DEBUG(E.fr.toString(b[0]).c_str());
    LOG_DEBUG(E.fr.toString(b[1]).c_str());
    LOG_TRACE("Start FFT B");
    auto fftBStart = std::chrono::high_resolution_clock::now();
    fft->fft(b, domainSize);
    auto fftBEnd = std::chrono::high_resolution_clock::now();
    auto fftBDuration = std::chrono::duration_cast<std::chrono::milliseconds>(fftBEnd - fftBStart);
    std::cerr << "          FFT B: " << fftBDuration.count() << " ms" << std::endl;
    
    LOG_TRACE("b After fft:");
    LOG_DEBUG(E.fr.toString(b[0]).c_str());
    LOG_DEBUG(E.fr.toString(b[1]).c_str());
    LOG_TRACE("Start iFFT C");
    auto ifftCStart = std::chrono::high_resolution_clock::now();
    fft->ifft(c, domainSize);
    auto ifftCEnd = std::chrono::high_resolution_clock::now();
    auto ifftCDuration = std::chrono::duration_cast<std::chrono::milliseconds>(ifftCEnd - ifftCStart);
    std::cerr << "          iFFT C: " << ifftCDuration.count() << " ms" << std::endl;
    
    LOG_TRACE("c After ifft:");
    LOG_DEBUG(E.fr.toString(c[0]).c_str());
    LOG_DEBUG(E.fr.toString(c[1]).c_str());
    LOG_TRACE("Start Shift C");
    auto shiftCStart = std::chrono::high_resolution_clock::now();
    threadPool.parallelFor(0, domainSize, [&] (int64_t begin, int64_t end, uint64_t idThread) {
        for (u_int64_t i=begin; i<end; i++) {
            E.fr.mul(c[i], c[i], fft->root(domainPower+1, i));
        }
    });
    auto shiftCEnd = std::chrono::high_resolution_clock::now();
    auto shiftCDuration = std::chrono::duration_cast<std::chrono::milliseconds>(shiftCEnd - shiftCStart);
    std::cerr << "          Shift C: " << shiftCDuration.count() << " ms" << std::endl;
    
    LOG_TRACE("c After shift:");
    LOG_DEBUG(E.fr.toString(c[0]).c_str());
    LOG_DEBUG(E.fr.toString(c[1]).c_str());
    LOG_TRACE("Start FFT C");
    auto fftCStart = std::chrono::high_resolution_clock::now();
    fft->fft(c, domainSize);
    auto fftCEnd = std::chrono::high_resolution_clock::now();
    auto fftCDuration = std::chrono::duration_cast<std::chrono::milliseconds>(fftCEnd - fftCStart);
    std::cerr << "          FFT C: " << fftCDuration.count() << " ms" << std::endl;
    
    LOG_TRACE("c After fft:");
    LOG_DEBUG(E.fr.toString(c[0]).c_str());
    LOG_DEBUG(E.fr.toString(c[1]).c_str());
    LOG_TRACE("Start ABC calculation");
    auto abcStart = std::chrono::high_resolution_clock::now();
    threadPool.parallelFor(0, domainSize, [&] (int64_t begin, int64_t end, uint64_t idThread) {
        for (u_int64_t i=begin; i<end; i++) {
            E.fr.mul(a[i], a[i], b[i]);
            E.fr.mul(a[i], a[i], c[i]);
        }
    });
    auto abcEnd = std::chrono::high_resolution_clock::now();
    auto abcDuration = std::chrono::duration_cast<std::chrono::milliseconds>(abcEnd - abcStart);
    std::cerr << "          ABC calculation: " << abcDuration.count() << " ms" << std::endl;
    
    LOG_TRACE("abc:");
    LOG_DEBUG(E.fr.toString(a[0]).c_str());
    LOG_DEBUG(E.fr.toString(a[1]).c_str());

    delete [] b;
    delete [] c;

    LOG_TRACE("Start Multiexp H");
    auto multiexpHStart = std::chrono::high_resolution_clock::now();
    typename Engine::G1Point pih;
    E.g1.multiMulByScalarMSM(pih, pointsH, (uint8_t *)a, sizeof(a[0]), domainSize);
    auto multiexpHEnd = std::chrono::high_resolution_clock::now();
    auto multiexpHDuration = std::chrono::duration_cast<std::chrono::milliseconds>(multiexpHEnd - multiexpHStart);
    std::cerr << "          Multiexp H: " << multiexpHDuration.count() << " ms" << std::endl;
    
    std::ostringstream ss1;
    ss1 << "pih: " << E.g1.toString(pih);
    LOG_DEBUG(ss1);

    delete [] a;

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
    std::cerr << "          Total core prove() time: " << totalDuration.count() << " ms" << std::endl;

    return std::unique_ptr<Proof<Engine>>(p);
}

} // namespace Groth16
