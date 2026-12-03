// RPR-69 art. 117-120 worked examples: tests/golden/source_sizing_cases.json ('expected', not 'book').
#include "pd/io.h"
#include "pd/json.h"
#include "pd/source_sizing.h"
#include "test.h"

using pd::json::Value;

TEST(source_sizing_golden) {
    const Value doc = Value::parse(pd::readTextFile(pd::test::sourceDir() + "/tests/golden/source_sizing_cases.json"));
    int n = 0;
    for (const Value& c : doc["cases"].items()) {
        const std::string id = c["id"].asString(), kind = c["kind"].asString();
        const Value& in = c["input"];
        const Value& ex = c["expected"];
        pd::BankSizing b;
        double extra[2] = {0, 0};
        if (kind == "mixed_e0r0") {
            const double I = in["I"].asNumber(), R = in["R"].asNumber(), E0 = in["E0"].asNumber(), R0 = in["R0"].asNumber();
            b = pd::sizeByEmf(I, R, E0, R0);
            extra[0] = pd::bankCurrent(b.m, b.n, E0, R0, R);
            extra[1] = pd::bankCurrent(b.m, b.n - 1, E0, R0, R);
            CHECK_NEAR(extra[0], ex["I_bat"].asNumber(), 0.01);
            CHECK_NEAR(extra[1], ex["I_bat_n7"].asNumber(), 0.01);
            CHECK(b.m * (b.n - 1) == ex["N_reduced"].asInt());
        } else {
            b = pd::sizeByRatings(in["U"].asNumber(), in["I"].asNumber(), in["U_src"].asNumber(), in["I_src"].asNumber());
        }
        if (ex.has("m_raw")) CHECK_NEAR(b.mRaw, ex["m_raw"].asNumber(), 0.001);
        if (ex.has("m")) CHECK_MSG(b.m == ex["m"].asInt(), id << ": m = " << b.m);
        if (ex.has("n_raw")) CHECK_NEAR(b.nRaw, ex["n_raw"].asNumber(), 0.001);
        if (ex.has("n")) CHECK_MSG(b.n == ex["n"].asInt(), id << ": n = " << b.n);
        if (ex.has("N")) CHECK_MSG(b.total() == ex["N"].asInt(), id << ": N = " << b.total());
        if (ex.has("U_bat")) CHECK_NEAR(b.m * in["U_src"].asNumber(), ex["U_bat"].asNumber(), 0.01);
        ++n;
    }
    CHECK(n == 4);
}

TEST(count_up_absorbs_noise) {
    CHECK(pd::countUp(4.0000000001) == 4);
    CHECK(pd::countUp(4.01) == 5);
    CHECK(pd::countUp(0.2) == 1);
    CHECK(pd::countUp(0) == 1);
}
