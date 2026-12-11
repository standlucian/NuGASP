// Checks computeSnipContinuum(limit) == full computation on [0, limit] for all m and several limits.
#include "RunByRunEngine.h"
#include <random>
#include <cstdio>
#include <cstring>
int main() {
    std::mt19937 rng(12345);
    long bad = 0, checks = 0;
    for (int trial = 0; trial < 3; ++trial) {
        const int n = 65536;
        std::vector<double> s(n);
        for (int i = 0; i < n; ++i) {
            double mu = 200.0 * std::exp(-i / 3000.0) + 2.0;
            for (int pk = 100; pk < 6000; pk += 137 + 31 * trial) mu += 800.0 * std::exp(-0.5 * (i - pk) * (i - pk) / 4.0);
            s[i] = std::poisson_distribution<int>(mu)(rng);
        }
        for (int m = 4; m <= 80; m += (m < 20 ? 1 : 4)) {
            const auto full = RunByRunEngine::computeSnipContinuum(s, m);
            for (int lim : {0, 50, 1500, 3000, 20000, 65535, 70000}) {
                const auto part = RunByRunEngine::computeSnipContinuum(s, m, lim);
                ++checks;
                const int upto = std::min(lim, n - 1);
                if (part.size() != full.size() || std::memcmp(part.data(), full.data(), (upto + 1) * sizeof(double)) != 0) {
                    if (bad < 5) std::printf("MISMATCH m=%d limit=%d\n", m, lim);
                    ++bad;
                }
            }
        }
    }
    std::printf("%ld checks, %ld mismatches\n", checks, bad);
    return bad != 0;
}
