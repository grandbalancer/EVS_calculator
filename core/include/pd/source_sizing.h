// Number of batteries or accumulators for a network (RPR-69 art. 117-120, formulas (10)-(16)).
#pragma once

namespace pd {

struct BankSizing {
    double mRaw = 0;  // series count before rounding up
    double nRaw = 0;  // parallel count before rounding up
    int m = 1;        // sources in series in one group
    int n = 1;        // parallel groups
    int total() const { return m * n; }  // (13) N = m * n
};

// Rounds a required count up; 1e-9 absorbs floating-point noise (4,0000000001 -> 4).
int countUp(double x);

// By rated voltage and current of one source: m >= U / Uист (10), n >= I / Iист (11).
BankSizing sizeByRatings(double U, double I, double Usrc, double Isrc);

// By EMF and internal resistance when the voltage under load is unknown (art. 120):
// m >= 2*I*R / E0 (14), n >= 2*I*R0 / E0 (15).
BankSizing sizeByEmf(double I, double R, double E0, double R0);

// Current of a mixed battery: I = m*E0 / (R + m*R0/n) (16).
double bankCurrent(int m, int n, double E0, double R0, double R);

}  // namespace pd
