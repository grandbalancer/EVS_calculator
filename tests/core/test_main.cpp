#include "test.h"

#include <cstdio>
#include <exception>

namespace pd::test {

namespace {
int g_failures = 0;
}

std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

void fail(const char* file, int line, const std::string& msg) {
    ++g_failures;
    std::printf("    %s:%d: %s\n", file, line, msg.c_str());
}

std::string sourceDir() {
    return PD_SOURCE_DIR;
}

}  // namespace pd::test

int main(int argc, char** argv) {
    using namespace pd::test;
    const std::string filter = argc > 1 ? argv[1] : "";
    int failedCases = 0, run = 0;
    for (const Case& c : registry()) {
        if (!filter.empty() && std::string(c.name).find(filter) == std::string::npos) continue;
        const int before = g_failures;
        try {
            c.fn();
        } catch (const std::exception& e) {
            fail(c.name, 0, std::string("exception: ") + e.what());
        }
        ++run;
        const bool ok = g_failures == before;
        if (!ok) ++failedCases;
        std::printf("%s %s\n", ok ? "ok  " : "FAIL", c.name);
    }
    std::printf("\n%d tests, %d failed\n", run, failedCases);
    return failedCases == 0 ? 0 : 1;
}
