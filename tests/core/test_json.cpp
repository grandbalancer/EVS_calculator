#include "pd/json.h"
#include "pd/trace.h"
#include "test.h"

using pd::json::Value;

TEST(json_parses_document) {
    Value v = Value::parse(R"({"a": [1, -2.5, 3e2], "b": "Ом \u00b2 \ud83d\ude00", "c": true, "d": null, "e": {}})");
    CHECK(v.isObject());
    CHECK(v["a"].items().size() == 3);
    CHECK_NEAR(v["a"].items()[1].asNumber(), -2.5, 0);
    CHECK_NEAR(v["a"].items()[2].asNumber(), 300, 0);
    CHECK(v["b"].asString() == "Ом \xC2\xB2 \xF0\x9F\x98\x80");
    CHECK(v["c"].asBool());
    CHECK(v["d"].isNull());
    CHECK(v["e"].members().empty());
    CHECK(v["missing"].isNull());
    CHECK(v.num("missing", 7) == 7);
}

TEST(json_number_is_exact) {
    // 0.1 must parse to the same double as the C++ literal (no hand-rolled accumulation).
    CHECK(Value::parse("0.1").asNumber() == 0.1);
    CHECK(Value::parse("37.5").asNumber() == 37.5);
    CHECK(Value::parse("1.125").asNumber() == 1.125);
}

TEST(json_rejects_bad_input) {
    const char* bad[] = {"", "{", "[1,]", "{\"a\" 1}", "01", "1.", "\"abc", "tru", "{\"a\":1,\"a\":2}", "[1] x",
                         "\"\\ud800\""};
    for (const char* s : bad) {
        bool threw = false;
        try {
            Value::parse(s);
        } catch (const pd::json::Error&) {
            threw = true;
        }
        CHECK_MSG(threw, "accepted: " << s);
    }
}

TEST(json_error_has_position) {
    try {
        Value::parse("{\n  \"a\": x\n}");
        CHECK(false);
    } catch (const pd::json::Error& e) {
        CHECK_MSG(std::string(e.what()).find("line 2") != std::string::npos, e.what());
    }
}

TEST(format_number_uses_decimal_comma) {
    CHECK(pd::formatNumber(37.96875) == "37,969");
    CHECK(pd::formatNumber(80) == "80");
    CHECK(pd::formatNumber(1.5) == "1,5");
    CHECK(pd::formatNumber(-0.0001) == "0");
    CHECK(pd::formatNumber(1.125, 4) == "1,125");
}
