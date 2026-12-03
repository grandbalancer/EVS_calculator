// Tiny test harness: no third-party framework, so the core builds offline with any C++17 compiler.
#pragma once

#include <cmath>
#include <sstream>
#include <string>
#include <vector>

namespace pd::test {

struct Case {
    const char* name;
    void (*fn)();
};

std::vector<Case>& registry();
void fail(const char* file, int line, const std::string& msg);
std::string sourceDir();  // repository root (PD_SOURCE_DIR)

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

}  // namespace pd::test

#define PD_CAT2(a, b) a##b
#define PD_CAT(a, b) PD_CAT2(a, b)

#define TEST(name)                                                         \
    static void name();                                                    \
    static ::pd::test::Registrar PD_CAT(registrar_, name)(#name, &name);   \
    static void name()

#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) ::pd::test::fail(__FILE__, __LINE__, "CHECK(" #cond ") failed"); \
    } while (0)

#define CHECK_MSG(cond, msg)                                                     \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::ostringstream pd_os_;                                           \
            pd_os_ << msg;                                                       \
            ::pd::test::fail(__FILE__, __LINE__, pd_os_.str());                  \
        }                                                                        \
    } while (0)

#define CHECK_NEAR(actual, expected, tol)                                                          \
    do {                                                                                           \
        const double pd_a_ = (actual), pd_e_ = (expected);                                         \
        if (!(std::fabs(pd_a_ - pd_e_) <= (tol))) {                                                \
            std::ostringstream pd_os_;                                                             \
            pd_os_ << #actual << " = " << pd_a_ << ", expected " << pd_e_ << " (tol " << (tol) << ")"; \
            ::pd::test::fail(__FILE__, __LINE__, pd_os_.str());                                    \
        }                                                                                          \
    } while (0)
