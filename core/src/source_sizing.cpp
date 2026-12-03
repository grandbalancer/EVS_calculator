#include "pd/source_sizing.h"

#include <algorithm>
#include <cmath>

namespace pd {

int countUp(double x) {
    return std::max(1, static_cast<int>(std::ceil(x - 1e-9)));
}

BankSizing sizeByRatings(double U, double I, double Usrc, double Isrc) {
    BankSizing b;
    b.mRaw = U / Usrc;
    b.nRaw = I / Isrc;
    b.m = countUp(b.mRaw);
    b.n = countUp(b.nRaw);
    return b;
}

BankSizing sizeByEmf(double I, double R, double E0, double R0) {
    BankSizing b;
    b.mRaw = 2 * I * R / E0;
    b.nRaw = 2 * I * R0 / E0;
    b.m = countUp(b.mRaw);
    b.n = countUp(b.nRaw);
    return b;
}

double bankCurrent(int m, int n, double E0, double R0, double R) {
    return m * E0 / (R + m * R0 / n);
}

}  // namespace pd
