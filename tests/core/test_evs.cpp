// ЭВС textbook solver: worked examples (tests/golden/evs_cases.json, assert 'expected'),
// Praktikum 1.4 exercise variants (smoke) and the rules of docs/methods/evs.md.
#include "pd/evs.h"
#include "pd/io.h"
#include "test.h"

#include <cstdio>

using pd::json::Value;

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

Value golden(const std::string& file) {
    return Value::parse(pd::readTextFile(pd::test::sourceDir() + "/tests/golden/" + file));
}

pd::Scheme schemeFrom(const std::string& s) {
    if (s == "series") return pd::Scheme::Series;
    if (s == "pairs") return pd::Scheme::Pairs;
    if (s == "parallel") return pd::Scheme::Parallel;
    if (s == "mixed") return pd::Scheme::Mixed;
    if (s == "series_gzu") return pd::Scheme::SeriesGzu;
    throw std::runtime_error("scheme " + s);
}

pd::WireRun runFrom(const Value& j) {
    pd::WireRun r;
    if (j.has("resistance")) r.resistance = j["resistance"].asNumber();
    r.wire = j.str("wire");
    r.length = j.num("length", 0);
    r.basis = j.str("basis", "route") == "conductor" ? pd::LengthBasis::Conductor : pd::LengthBasis::Route;
    r.margin = j.has("margin") && j["margin"].asBool();
    return r;
}

pd::EvsInput inputFrom(const Value& j) {
    pd::EvsInput in;
    in.scheme = schemeFrom(j["scheme"].asString());
    in.detonator = j.str("detonator", "edp");
    in.detonators = static_cast<int>(j.num("detonators", 0));
    in.pairs = static_cast<int>(j.num("pairs", 0));
    in.branches = static_cast<int>(j.num("branches", 0));
    in.main = runFrom(j["main"]);
    in.section = runFrom(j["section"]);
    return in;
}

pd::WireRun route(const std::string& wire, double length, bool margin = false) {
    pd::WireRun r;
    r.wire = wire;
    r.length = length;
    r.margin = margin;
    return r;
}

pd::EvsInput series(int m, const std::string& source = {}) {
    pd::EvsInput in;
    in.scheme = pd::Scheme::Series;
    in.detonators = m;
    in.main = route("spp2", 500);
    in.section = route("spp2", 100);
    in.source = source;
    return in;
}

}  // namespace

TEST(evs_golden_cases) {
    const Value doc = golden("evs_cases.json");
    int n = 0;
    for (const Value& c : doc["cases"].items()) {
        const std::string id = c["id"].asString();
        const pd::EvsInput in = inputFrom(c["solver"]);
        const pd::EvsResult r = pd::solveEvs(builtin(), in);
        CHECK_MSG(r.ok, id << ": " << (r.errors.empty() ? "" : r.errors.front()));
        const double tol = c.num("tol", 0.01);
        const Value& ex = c["expected"];
        const struct {
            const char* key;
            double got;
        } fields[] = {{"r_m", r.rMain}, {"r_uch", r.rSection}, {"r_ed", r.rDetonators},
                      {"R", r.R},       {"I", r.I},           {"U", r.U}};
        for (const auto& f : fields)
            if (ex.has(f.key))
                CHECK_MSG(std::fabs(f.got - ex[f.key].asNumber()) <= tol,
                          id << ": " << f.key << " = " << f.got << ", expected " << ex[f.key].asNumber());

        if (const Value* verdicts = c.find("verdicts")) {
            for (const Value& v : verdicts->items()) {
                pd::EvsInput withSource = in;
                withSource.source = v["source"].asString();
                const pd::EvsResult rs = pd::solveEvs(builtin(), withSource);
                CHECK(rs.ok && rs.source);
                const bool usable = rs.source && rs.source->verdict == pd::Verdict::Usable;
                CHECK_MSG(usable == v["usable"].asBool(),
                          id << " / " << withSource.source << ": " << (rs.source ? rs.source->why : "no check"));
            }
        }
        ++n;
    }
    CHECK(n == 8);
}

TEST(evs_trace_cites_sources) {
    pd::EvsInput in = inputFrom(golden("evs_cases.json")["cases"].items()[3]["solver"]);  // Практикум, задача 1
    in.source = "kpm3";
    const pd::EvsResult r = pd::solveEvs(builtin(), in);
    CHECK(r.ok);
    for (const pd::CalcStep& s : r.trace.steps)
        if (!s.rule.empty()) CHECK_MSG(!s.refs.empty(), "step without a source: " << s.title);
    const std::string text = r.trace.toText();
    CHECK_MSG(text.find("Rобщ = rм + rуч + m · rд = 50,625 + 22,5 + 100 · 2,5 = 323,125 Ом") != std::string::npos, text);
    CHECK_MSG(text.find("L = Lр · k = 600 · 1,125 = 675 м") != std::string::npos, text);
    CHECK(r.trace.records.count("spp2") && r.trace.records.count("edp") && r.trace.records.count("kpm3"));
}

TEST(evs_praktikum_variants_smoke) {
    // Практикум 1.4, Table 1: every 'ready' variant gives a full result with a source verdict.
    const Value doc = golden("prakt2023_tasks_1_4.json");
    int ready = 0;
    for (const Value& t : doc["variants"].items()) {
        if (t["status"].asString() != "ready") continue;
        pd::EvsInput in;
        in.scheme = schemeFrom(t["scheme"].asString());
        const int count = t["count"].asInt();
        if (in.scheme == pd::Scheme::Pairs) in.pairs = count;
        else if (in.scheme == pd::Scheme::Parallel) in.branches = count;
        else in.detonators = count;
        const std::string wire = t["wire"].asString();
        const Value& main = t["main"];
        in.main = route(wire, main["value_m"].asNumber(), main["kind"].asString() != "length");
        in.section = route(wire, t["section"]["value_m"].asNumber());
        in.source = t["current_source"].asString();
        const pd::EvsResult r = pd::solveEvs(builtin(), in);
        const int variant = t["variant"].asInt();
        CHECK_MSG(r.ok, "variant " << variant << ": " << (r.errors.empty() ? "" : r.errors.front()));
        CHECK(r.R > 0 && r.I > 0 && r.U > 0);
        CHECK_MSG(r.source && r.source->verdict != pd::Verdict::NoData, "variant " << variant);
        if (r.source)
            std::printf("    вариант %2d: R = %7.2f Ом, I = %.1f А, U = %7.1f В, %s: %s\n", variant, r.R, r.I, r.U,
                        in.source.c_str(), r.source->why.c_str());
        ++ready;
    }
    CHECK(ready == 9);
}

TEST(evs_mixed_matches_series_and_parallel) {
    // docs/methods/evs.md, section 3: n = 1 gives the series formula, m = 1 the parallel one.
    pd::EvsInput mixed;
    mixed.scheme = pd::Scheme::Mixed;
    mixed.main = route("spp2", 300);
    mixed.section = route("spp2", 50);
    mixed.branches = 1;
    mixed.detonators = 12;
    pd::EvsInput ser = mixed;
    ser.scheme = pd::Scheme::Series;
    CHECK_NEAR(pd::solveEvs(builtin(), mixed).R, pd::solveEvs(builtin(), ser).R, 1e-9);
    CHECK_NEAR(pd::solveEvs(builtin(), mixed).I, pd::solveEvs(builtin(), ser).I, 1e-9);

    mixed.branches = 5;
    mixed.detonators = 1;
    pd::EvsInput par = mixed;
    par.scheme = pd::Scheme::Parallel;
    CHECK_NEAR(pd::solveEvs(builtin(), mixed).R, pd::solveEvs(builtin(), par).R, 1e-9);
}

TEST(evs_wire_length_basis) {
    // docs/data_digest.md, section 1: СПП-2 R = r·L; СП-2 and single-core wires R = 2·r·L.
    pd::EvsInput in = series(1);
    in.section = pd::WireRun{};
    in.main = route("spp2", 1000);
    CHECK_NEAR(pd::solveEvs(builtin(), in).rMain, 75, 1e-9);
    in.main = route("sp2", 1000);
    CHECK_NEAR(pd::solveEvs(builtin(), in).rMain, 50, 1e-9);
    in.main = route("spp1", 1000);
    CHECK_NEAR(pd::solveEvs(builtin(), in).rMain, 75, 1e-9);
    in.main.basis = pd::LengthBasis::Conductor;
    CHECK_NEAR(pd::solveEvs(builtin(), in).rMain, 37.5, 1e-9);
    in.main = route("spp2", 1000, true);
    in.marginFactor = 1.1;
    CHECK_NEAR(pd::solveEvs(builtin(), in).rMain, 82.5, 1e-9);
}

TEST(evs_alternating_current) {
    pd::EvsInput in = series(10, "mains_ac_220");
    const pd::EvsResult r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.current == pd::CurrentKind::Ac);
    CHECK_NEAR(r.I, 1.5, 0);
    CHECK(r.source && r.source->verdict == pd::Verdict::Usable);

    pd::EvsInput par = in;
    par.scheme = pd::Scheme::Parallel;
    par.branches = 3;
    CHECK_NEAR(pd::solveEvs(builtin(), par).I, 3.0, 1e-12);  // 3 · 1 А (ЭДП, переменный ток)

    in.current = pd::CurrentKind::Dc;
    CHECK(!pd::solveEvs(builtin(), in).ok);  // DC network on AC mains
}

TEST(evs_input_errors) {
    pd::EvsInput in = series(0);
    CHECK(!pd::solveEvs(builtin(), in).ok);
    in = series(5);
    in.detonator = "edzd";
    CHECK(!pd::solveEvs(builtin(), in).ok);
    in = series(5, "no_such_source");
    CHECK(!pd::solveEvs(builtin(), in).ok);
    in = series(5);
    in.main.wire.clear();
    CHECK(!pd::solveEvs(builtin(), in).ok);  // length without a wire type
    in = series(5);
    in.main.length = -1;
    CHECK(!pd::solveEvs(builtin(), in).ok);
}

TEST(evs_machine_without_scheme_or_detonator) {
    pd::EvsInput in = series(10, "kvp4_100");
    in.scheme = pd::Scheme::Pairs;
    in.pairs = 10;
    pd::EvsResult r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::NotUsable);

    in = series(10, "kpm3");
    in.detonator = "ed8";
    r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::NoData);  // Table 3.1 is for ЭДП

    in = series(10, "kpm1");
    in.detonator = "ed8";
    r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::Usable);  // RPR Table 7 has ЭД-8
}

TEST(evs_mixed_with_capacitor_machine) {
    pd::EvsInput in;
    in.scheme = pd::Scheme::Mixed;
    in.branches = 4;
    in.detonators = 2;
    in.main = route("spp2", 100);
    in.section = route("spp2", 10);
    in.source = "kpm2";  // RPR art. 114, parallel row of Table 9: up to 50 Ом
    pd::EvsResult r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::Usable);
    in.branches = 5;
    r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::NotUsable);  // more than 4 branches
    in.branches = 4;
    in.source = "kpm3";
    r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::NotUsable);  // no mixed row in Table 3.1
}

TEST(evs_gzu_with_kpm1) {
    // RPR art. 128: U = 18750 / (rм + rуч + 12,5·m); U >= 60 В needs an extra resistor 325 - (...).
    pd::EvsInput in;
    in.scheme = pd::Scheme::SeriesGzu;
    in.detonators = 10;
    in.main.resistance = 20;
    in.section.resistance = 5;
    in.source = "kpm1";
    pd::EvsResult r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::Usable);
    CHECK_NEAR(r.source->extraResistor, 325 - 150, 1e-9);  // U = 125 В
    in.detonators = 30;
    r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->extraResistor == 0);  // U = 18750 / 400 = 46,9 В
    in.source = "kpm3";
    r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::NoData);
}

TEST(evs_accumulator_bank) {
    // Series network, 40 ЭДП: R = 37,5 + 7,5 + 100 = 145 Ом, U = 145 В; 3СТ-60 gives 6 В, 6 А -> 25 in series.
    pd::EvsInput in = series(40, "acc_3st_60");
    const pd::EvsResult r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::Usable);
    CHECK(r.source->bank && r.source->bank->m == 25 && r.source->bank->n == 1);
}

TEST(evs_dry_battery_and_low_current) {
    // БАС-80-У-1,0: E0 = 102 В, R0 = 40 Ом -> Iист = 1,275 А (12).
    pd::EvsInput in = series(10, "bat_bas_80_u_1_0");
    pd::EvsResult r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::Usable && r.source->bank);
    CHECK(r.source->bankCurrent >= r.I);

    pd::EvsInput par = in;
    par.scheme = pd::Scheme::Parallel;
    par.branches = 2;  // I = 1 А: one battery would do, but art. 67 forbids sources up to 1,5 А
    r = pd::solveEvs(builtin(), par);
    CHECK(r.ok && r.source->bank && r.source->bank->total() == 1);
    CHECK(r.source->verdict == pd::Verdict::NotUsable);

    par.branches = 6;  // I = 3 А: several batteries in parallel give more than 1,5 А
    r = pd::solveEvs(builtin(), par);
    CHECK(r.ok && r.source->verdict == pd::Verdict::Usable && r.source->bank->n > 1);
}

TEST(evs_power_station) {
    pd::EvsInput in = series(20, "ps_ab_0_5_p_30");  // 30 В, 16,7 А, DC
    pd::EvsResult r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.current == pd::CurrentKind::Dc);
    CHECK(r.source->verdict == pd::Verdict::NotUsable);  // U = 95 В > 30 В
    in.detonators = 1;
    in.main = route("spp2", 100);
    in.section = pd::WireRun{};
    r = pd::solveEvs(builtin(), in);
    CHECK(r.ok && r.source->verdict == pd::Verdict::Usable);
}
