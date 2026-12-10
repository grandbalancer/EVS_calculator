// Tab 3 «Грунты»: formulas against every golden step (tests/golden/grunty_cases.json, assert
// 'expected'), Table 24 lookups, and the worked examples through the solvers.
#include "pd/io.h"
#include "pd/soils.h"
#include "test.h"

#include <cmath>

using pd::json::Value;

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

const Value& golden() {
    static const Value v = Value::parse(pd::readTextFile(pd::test::sourceDir() + "/tests/golden/grunty_cases.json"));
    return v;
}

bool near(double a, double b, double rel = 1e-3) { return std::fabs(a - b) <= std::max(rel * std::fabs(b), 1e-6); }

std::vector<double> list(const Value& v) {
    std::vector<double> out;
    for (const Value& x : v.items()) out.push_back(x.asNumber());
    return out;
}

}  // namespace

TEST(soils_formulas_match_every_golden_step) {
    namespace s = pd::soil;
    int n = 0;
    for (const Value& c : golden()["cases"].items()) {
        for (const Value& st : c["steps"].items()) {
            const Value& i = st["in"];
            auto in = [&](const char* k) { return i[k].asNumber(); };
            const std::string calc = st["calc"].asString();
            double v = 0;
            if (calc == "f30_n") v = s::f30n(in("r"), in("h"));
            else if (calc == "f30_r") v = in("n") * in("h");
            else if (calc == "f30_h") v = in("r") / in("n");
            else if (calc == "f31") v = s::f31(in("K"), in("M"), in("h"));
            else if (calc == "f32") v = s::f32(in("K"), in("My"), in("h"));
            else if (calc == "m_inv") v = in("C") / (in("K") * std::pow(in("h"), 3));
            else if (calc == "f33") v = s::f33(list(i["K"]), list(i["z"]), in("h"));
            else if (calc == "f36_p") v = s::f36(in("a"), in("r"));
            else if (calc == "f36_r") v = in("p") / in("a");
            else if (calc == "f36_h") v = in("p") / (in("a") * in("n"));
            else if (calc == "f36_n") v = in("p") / (in("a") * in("h"));
            else if (calc == "f37") v = s::f37(in("r"));
            else if (calc == "f38") v = s::f38(in("k"), in("r"));
            else if (calc == "f39") v = s::f39(in("n"), in("h"));
            else if (calc == "f45") v = s::f45(in("C"), in("K"));
            else if (calc == "f49") v = s::f49(in("h"), in("n"));
            else if (calc == "f31_h1") v = std::cbrt(in("C") / (in("K") * in("M")));
            else if (calc == "count") v = in("L") / in("an");
            else if (calc == "total") v = in("C") * in("N");
            else if (calc == "sum") {
                for (double x : list(i["x"])) v += x;
            } else if (calc == "mul") v = in("x") * in("k");
            else if (calc == "diff") v = in("a") - in("b");
            else if (calc == "half") v = in("x") / 2;
            else if (calc == "slope_top") v = in("Bdn") + 2 * in("p") * in("k");
            else {
                CHECK_MSG(false, "unknown calc " << calc);
                continue;
            }
            if (st.has("mult"))
                for (const Value& m : st["mult"].items()) v *= m["v"].asNumber();
            const double exp = st["expected"].asNumber();
            CHECK_MSG(near(v, exp), c["id"].asString() << "." << st["name"].asString() << ": " << v << " != " << exp);
            ++n;
        }
    }
    CHECK(n == 69);
}

TEST(soils_table24_lookup_and_inverse) {
    const pd::MTable t(builtin());
    CHECK_NEAR(t.M(0), 0.33, 1e-12);
    CHECK_NEAR(t.M(2.0), 5.17, 1e-12);
    CHECK_NEAR(t.My(2.5), 3.94, 1e-12);
    CHECK_NEAR(t.M(4.1), 58.6, 1e-12);  // corrected misprint 56,6
    CHECK_NEAR(t.M(1.225), (1.41 + 1.54) / 2, 1e-9);  // linear between rows
    CHECK_NEAR(t.nFromM(1.49), 1.2 + 0.05 * (1.49 - 1.41) / (1.54 - 1.41), 1e-9);  // art. 161: n ≈ 1,23
    CHECK_NEAR(t.nFromM(0.30), 0, 1e-12);                                          // below the table: camouflet
    CHECK_NEAR(t.nFromMy(0.43), 0, 1e-12);
    for (double n = 0.2; n < 19.9; n += 0.37) CHECK_NEAR(t.nFromM(t.M(n)), n, 1e-9);
    // Between rows the table stays within 1,5 % of the textbook formula it was computed from.
    for (double n = 0; n <= 20; n += 0.01) CHECK_MSG(std::fabs(t.M(n) / pd::soil::mFormula(n) - 1) < 0.015, "n = " << n);
}

TEST(soils_crater_rpr_art157) {
    pd::CraterInput in;  // r = 3,5 м, h = 1,75 м, суглинок, K = 1,08 (middle of 0,97-1,19)
    in.given = pd::CraterInput::Given::RH;
    in.r = 3.5;
    in.h = 1.75;
    const pd::SoilResult r = pd::solveCrater(builtin(), in);
    CHECK(r.ok);
    CHECK_NEAR(r.K, 1.08, 1e-12);
    CHECK_NEAR(r.n, 2.0, 1e-12);
    CHECK_NEAR(r.M, 5.17, 1e-12);
    CHECK(near(r.charge, 1.08 * 5.17 * std::pow(1.75, 3)));  // book 30,0 кг
    CHECK(r.accepted.mass >= r.charge);
    CHECK(near(r.bankHeight, 0.525));
    CHECK(near(r.bankRadiusMin, 17.5) && near(r.bankRadiusMax, 24.5));
    CHECK(near(r.throwDistance, 140 * 2.0 * std::sqrt(1.75)));
    CHECK(near(r.destruction, 1.13 * std::cbrt(r.charge / 1.08) * (1 - 2.0 / 18)));
    CHECK(near(r.seismicMasonry, 1.5 * r.destruction));
}

TEST(soils_crater_from_charge_layers_art161) {
    pd::CraterInput in;  // 25 кг at 2,3 м in loam (K 1,15) under 0,3 м concrete (K 2,12): art. 159 and 161
    in.given = pd::CraterInput::Given::CH;
    in.charge = 25;
    in.h = 2.3;
    in.soil.soil = "loam";
    in.soil.K = 1.15;
    in.soil.upper = {{"concrete", 2.12, 0.3}};
    const pd::SoilResult r = pd::solveCrater(builtin(), in);
    CHECK(r.ok);
    CHECK(near(r.K, 1.3865));  // book 1,38
    CHECK(near(r.M, 25 / (r.K * std::pow(2.3, 3))));
    CHECK(near(r.n, 1.228, 1e-3));  // book 1,23
    CHECK(near(r.r, r.n * 2.3));    // book 2,8 м
}

TEST(soils_camouflet_art167_and_cover_task3) {
    pd::CamoufletInput in;  // 500 кг at 11 м in loam, K = 1,15
    in.soil.K = 1.15;
    in.charge = 500;
    in.h = 11;
    pd::SoilResult r = pd::solveCamouflet(builtin(), in);
    CHECK(r.ok);
    CHECK_NEAR(r.n, 0, 1e-12);  // M = 0,327: no crater
    CHECK(near(r.seismicMasonry, 12.84, 1e-3));  // book 13,5 (error: K omitted), < 15 м either way
    CHECK_NEAR(r.coverHeight, 0, 1e-12);
    CHECK(r.criticalDepth < 11);

    in = pd::CamoufletInput{};  // Практикум task 3: 100 кг at 1,5 м, K = 1
    in.soil.K = 1.0;
    in.charge = 100;
    in.h = 1.5;
    in.mRow = "clay_heavy";
    r = pd::solveCamouflet(builtin(), in);
    CHECK(r.ok);
    CHECK(near(r.criticalDepth, std::cbrt(100 / 0.33)));  // 6,7 м
    CHECK(near(r.coverHeight, r.criticalDepth - 1.5));      // 5,2 м
    CHECK(r.n > 0);  // at 1,5 м without the heap it makes a crater
    const double r0 = std::cbrt(100.0) / 18.7;
    CHECK(near(r.displacementMin, 4.8 * r0) && near(r.displacementMax, 6.6 * r0));
}

TEST(soils_ditch_elongated_art171) {
    pd::CraterInput in;  // p = 1,75 м, a = 0,5, n = 2, loam K = 1,0, ditch 100 м
    in.kind = pd::CraterInput::Kind::Elongated;
    in.given = pd::CraterInput::Given::PN;
    in.p = 1.75;
    in.a = 0.5;
    in.n = 2.0;
    in.soil.K = 1.0;
    in.length = 100;
    pd::SoilResult r = pd::solveCrater(builtin(), in);
    CHECK(r.ok);
    CHECK(near(r.h, 1.75) && near(r.r, 3.5));
    CHECK_NEAR(r.M, 2.59, 1e-12);
    CHECK(near(r.charge, 1.0 * 2.59 * 1.75 * 1.75));  // book 7,95 кг/м
    CHECK(near(r.total, r.charge * 100));              // book 795 кг
    CHECK(near(r.length, 103.5));
    CHECK(near(r.destruction, 1.2 * std::sqrt(r.charge / 1.0) * (1 - std::cbrt(2.0) / 3)));

    in.kind = pd::CraterInput::Kind::Concentrated;  // the same ditch by concentrated charges: C of one charge
    r = pd::solveCrater(builtin(), in);
    CHECK(near(r.charge, 1.0 * 5.17 * std::pow(1.75, 3)));  // book 28 кг
}

TEST(soils_practicum_tasks_1_2_7) {
    pd::CraterInput in;  // task 1: p = 2 м, n = 1,5, K = 1, a = 0,5
    in.given = pd::CraterInput::Given::PN;
    in.p = 2;
    in.n = 1.5;
    in.a = 0.5;
    in.soil.K = 1.0;
    pd::SoilResult r = pd::solveCrater(builtin(), in);
    CHECK(near(r.h, 2.0 / 0.75));
    CHECK(near(r.charge, 2.35 * std::pow(2.0 / 0.75, 3)));  // 44,6 кг; book 41 with h = 2,6

    in = pd::CraterInput{};  // task 2: 50 кг at 0,9 м, K = 1
    in.given = pd::CraterInput::Given::CH;
    in.charge = 50;
    in.h = 0.9;
    in.soil.K = 1.0;
    r = pd::solveCrater(builtin(), in);
    CHECK(near(r.n, 4.2 + 0.1 * (50 / 0.729 - 64.0) / (69.8 - 64.0)));  // ≈ 4,28; book ≅ 4,3
    CHECK(near(r.throwDistance, 140 * r.n * std::sqrt(0.9)));          // book 572 м with n = 4,3

    in = pd::CraterInput{};  // task 7: loam K1 = 1,1 frozen 0,5 м, p = 1,8 м, n = 2, a = 0,5
    in.given = pd::CraterInput::Given::PN;
    in.p = 1.8;
    in.n = 2;
    in.a = 0.5;
    in.soil.K = 1.1;
    in.soil.frozen = true;
    in.soil.frozenDepth = 0.5;
    r = pd::solveCrater(builtin(), in);
    CHECK(r.ok);
    CHECK(near(r.K, 1.3631));  // book 1,36
    CHECK(near(r.charge, r.K * 5.17 * std::pow(1.8, 3)));  // book 41 кг
}

TEST(soils_frozen_and_rules) {
    pd::CraterInput in;
    in.given = pd::CraterInput::Given::NH;
    in.n = 2;
    in.h = 2;
    in.soil.soil = "clay";
    in.soil.frozen = true;  // the whole depth frozen: ×1,5
    pd::SoilResult r = pd::solveCrater(builtin(), in);
    CHECK(near(r.K, 1.5 * (1.17 + 1.28) / 2));
    in.soil.soil = "granite";  // rock keeps K (art. 160)
    r = pd::solveCrater(builtin(), in);
    CHECK(near(r.K, (1.78 + 2.28) / 2));
    CHECK(!r.warnings.empty());
    in.soil.soil = "loam";
    in.soil.frozen = false;
    in.soil.K = 1.5;  // outside 0,97-1,19: allowed with a warning
    r = pd::solveCrater(builtin(), in);
    CHECK(r.ok && !r.warnings.empty());

    in = pd::CraterInput{};  // deeper than 25 м: ×0,2·√h
    in.given = pd::CraterInput::Given::NH;
    in.n = 1;
    in.h = 36;
    r = pd::solveCrater(builtin(), in);
    CHECK(near(r.charge, 1.08 * 1.0 * std::pow(36.0, 3) * 0.2 * 6));

    in.h = 0;  // missing input
    r = pd::solveCrater(builtin(), in);
    CHECK(!r.ok && !r.errors.empty());
    in.h = 2;
    in.n = 25;  // beyond Table 24
    r = pd::solveCrater(builtin(), in);
    CHECK(!r.ok);

    in = pd::CraterInput{};  // rock with n ≥ 2: visible depth = h (art. 162)
    in.given = pd::CraterInput::Given::NH;
    in.n = 2.5;
    in.h = 1.2;
    in.soil.soil = "granite";
    in.aRow = "rock_concrete";
    r = pd::solveCrater(builtin(), in);
    CHECK_NEAR(r.p, 1.2, 1e-12);
}

TEST(soils_external_charges) {
    pd::ExternalInput in;  // (40): C = 18·K·r³
    in.r = 1.0;
    in.soil.K = 1.0;
    pd::SoilResult r = pd::solveExternal(builtin(), in);
    CHECK(r.ok);
    CHECK(near(r.charge, 18.0));
    in.kind = pd::ExternalInput::Kind::Elongated;  // (41): Cy = 7·K·r²
    in.length = 10;
    r = pd::solveExternal(builtin(), in);
    CHECK(near(r.charge, 7.0) && near(r.total, 70.0));
    CHECK(r.accepted.mass >= 70.0 - 1e-9);
}

TEST(soils_trace_cites_records) {
    pd::CraterInput in;
    in.given = pd::CraterInput::Given::RN;
    in.r = 3;
    in.n = 2;
    const pd::SoilResult r = pd::solveCrater(builtin(), in);
    CHECK(r.ok);
    for (const pd::CalcStep& s : r.trace.steps) CHECK_MSG(s.rule.empty() || !s.refs.empty(), s.title << ": no source");
    CHECK(r.trace.records.count("k_soil") && r.trace.records.count("m_function") && r.trace.records.count("f31_concentrated"));
}

// ---- layouts -----------------------------------------------------------------------------------

#include "pd/soil_drawing.h"

#include <cstdlib>
#include <fstream>

namespace {

void dumpSoil(const pd::Drawing& d, const std::string& name) {
    const char* dir = std::getenv("PD_SVG_DIR");
    if (dir) std::ofstream(std::string(dir) + "/" + name + ".svg") << pd::toSvg(d);
}

bool hasDimText(const pd::View& v, const std::string& t) {
    for (const pd::Dimension& d : v.dims)
        if (d.text == t) return true;
    return false;
}

}  // namespace

TEST(soils_crater_drawing) {
    pd::CraterInput in;  // art. 157
    in.given = pd::CraterInput::Given::RH;
    in.r = 3.5;
    in.h = 1.75;
    const pd::SoilResult r = pd::solveCrater(builtin(), in);
    const pd::Drawing d = pd::drawCrater(builtin(), in, r);
    dumpSoil(d, "soil_crater");
    CHECK(d.views.size() == 2);
    const pd::View& s = *d.view("Разрез");
    CHECK(hasDimText(s, "h = 1,75 м") && hasDimText(s, "r = 3,5 м"));
    const pd::Bounds cb = pd::shapeBounds(*s.withRole("charge").at(0));
    CHECK_NEAR((cb.y0 + cb.y1) / 2, -1.75, 1e-9);  // charge centre at depth h
    CHECK(s.withRole("bank").size() == 2);
    // The crater cut reaches the visible depth p.
    double lowest = 0;
    for (const pd::Pt& p : s.withRole("ground").at(0)->pts)
        if (std::fabs(p.x) < 1e-9) lowest = p.y;
    CHECK_NEAR(lowest, -r.p, 1e-9);
    CHECK(pd::toSvg(d).find("nan") == std::string::npos);
}

TEST(soils_ditch_external_camouflet_drawings) {
    pd::CraterInput in;  // art. 171, elongated
    in.kind = pd::CraterInput::Kind::Elongated;
    in.given = pd::CraterInput::Given::PN;
    in.p = 1.75;
    in.a = 0.5;
    in.n = 2;
    in.soil.K = 1.0;
    in.length = 100;
    pd::SoilResult r = pd::solveCrater(builtin(), in);
    pd::Drawing d = pd::drawCrater(builtin(), in, r);
    dumpSoil(d, "soil_ditch");
    CHECK(hasDimText(*d.view("План"), "L = 103,5 м"));

    pd::ExternalInput ex;
    ex.r = 1.0;
    r = pd::solveExternal(builtin(), ex);
    d = pd::drawExternal(builtin(), ex, r);
    dumpSoil(d, "soil_external");
    CHECK(d.views.size() == 1 && !d.views[0].withRole("charge").empty());

    pd::CamoufletInput cm;  // Практикум task 3
    cm.soil.K = 1.0;
    cm.charge = 100;
    cm.h = 1.5;
    r = pd::solveCamouflet(builtin(), cm);
    d = pd::drawCamouflet(builtin(), cm, r);
    dumpSoil(d, "soil_camouflet");
    CHECK(d.views.size() == 1 && d.views[0].withRole("heap").size() == 1);
    CHECK(hasDimText(d.views[0], "H = 5,22 м"));

    in.h = 0;  // failed result: no views
    in.given = pd::CraterInput::Given::NH;
    r = pd::solveCrater(builtin(), in);
    d = pd::drawCrater(builtin(), in, r);
    CHECK(d.views.empty());
}

// ---- special works -------------------------------------------------------------------------------

TEST(soils_stone_throw_and_boulder) {
    pd::WorkResult r = pd::solveStoneThrow(builtin(), 2.0);  // (51): C = 5,0 · V
    CHECK(r.ok);
    CHECK(near(r.charge, 10.0));
    CHECK(r.accepted.mass >= 10.0 - 1e-9 && r.warnings.empty());
    r = pd::solveStoneThrow(builtin(), 16);  // over 15 м³: break it first
    CHECK(r.ok && !r.warnings.empty());

    pd::BoulderInput b;  // (53): q = 0,06…0,3 K
    b.rock.soil = "granite";
    b.volume = 1.0;
    b.height = 1.2;
    r = pd::solveBoulder(builtin(), b);
    CHECK(r.ok);
    const double K = (1.78 + 2.28) / 2;
    CHECK(near(r.chargeMin, 0.06 * K) && near(r.chargeMax, 0.3 * K));
    CHECK(near(r.length, 0.6) && near(r.lengthMax, 0.9));
    CHECK(r.accepted.mass == 0);  // no value chosen inside the range
    b.q = 0.3;
    r = pd::solveBoulder(builtin(), b);
    CHECK(near(r.charge, 0.3) && r.accepted.mass >= 0.3);
}

TEST(soils_pot_shot_portions) {
    pd::PotShotInput in;  // (50): Ck = 2C/m³, loam heavy m = 4,8…6,6
    in.charge = 100;
    in.mRow = "clay_heavy";
    pd::WorkResult r = pd::solvePotShot(builtin(), in);
    CHECK(r.ok);
    CHECK(near(r.chargeMin, 200 / std::pow(6.6, 3)) && near(r.chargeMax, 200 / std::pow(4.8, 3)));
    CHECK(r.portions.size() == 1);
    in.m = 5.0;
    in.shots = 3;  // 20 %, 30 %, rest
    r = pd::solvePotShot(builtin(), in);
    const double Ck = 200 / 125.0;
    CHECK(near(r.charge, Ck));
    CHECK(r.portions.size() == 3 && near(r.portions[0], 0.2 * Ck) && near(r.portions[1], 0.3 * Ck) && near(r.portions[2], 0.5 * Ck));
    in.shots = 2;  // one third first
    r = pd::solvePotShot(builtin(), in);
    CHECK(near(r.portions[0], Ck * 0.3333) && near(r.portions[0] + r.portions[1], Ck));
    in.mRow.clear();
    CHECK(!pd::solvePotShot(builtin(), in).ok);
}

TEST(soils_borehole_charge) {
    pd::BoreholeInput in;  // (54): C = 0,3·K·N·h²·H
    in.rock.soil = "granite";
    in.rock.K = 2.0;
    in.benchHeight = 12;
    in.toeBurden = 4;
    pd::WorkResult r = pd::solveBorehole(builtin(), in);
    CHECK(r.ok);
    CHECK(near(r.chargeMin, 0.3 * 2.0 * 0.9 * 16 * 12) && near(r.chargeMax, 0.3 * 2.0 * 1.4 * 16 * 12));
    CHECK(near(r.spacingMax, 0.85 * 4) && near(r.stemming, 3.0));
    in.N = 1.0;
    in.category = "cat_8_9";  // H = 12 м between 10 and 15: the 10 м row (0,85 м)
    r = pd::solveBorehole(builtin(), in);
    CHECK(near(r.charge, 0.3 * 2.0 * 1.0 * 16 * 12) && near(r.spacing, 4.0));
    CHECK(near(r.overdrill, 0.85) && near(r.length, 12.85));
}

TEST(soils_cavity_borehole) {
    pd::CavityInput in;  // (55), (56): H = h + D; d = 1,25·D/m + 0,01, m for elongated charges
    in.depth = 3.0;
    in.diameter = 0.8;
    in.mRow = "clay_plastic";  // 37,5…46,0
    pd::WorkResult r = pd::solveCavity(builtin(), in);
    CHECK(r.ok);
    CHECK(near(r.length, 3.8));
    CHECK(near(r.diameter, 1.25 * 0.8 / 46.0 + 0.01) && near(r.diameterMax, 1.25 * 0.8 / 37.5 + 0.01));
    CHECK(!r.warnings.empty());  // the mass by volume waits for question Г-6
}
