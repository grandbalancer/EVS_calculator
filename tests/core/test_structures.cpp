// Tab 2 «Конструкции»: formulas against every golden step, then every golden case through the
// element solvers (tests/golden/konstruktsii_cases.json, assert 'expected').
#include "pd/io.h"
#include "pd/structures.h"
#include "test.h"

#include <cmath>
#include <map>

using pd::json::Value;

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

const Value& golden() {
    static const Value v = Value::parse(pd::readTextFile(pd::test::sourceDir() + "/tests/golden/konstruktsii_cases.json"));
    return v;
}

bool near(double a, double b) {
    return std::fabs(a - b) <= std::max(1e-3 * std::fabs(b), 1e-6);
}

// Expected value of a step, by case id and step name.
double expected(const std::string& caseId, const std::string& step) {
    for (const Value& c : golden()["cases"].items())
        if (c["id"].asString() == caseId)
            for (const Value& s : c["steps"].items())
                if (s["name"].asString() == step) return s["expected"].asNumber();
    throw std::runtime_error("no golden step " + caseId + "." + step);
}

double g2kg(double g) { return g / 1000; }

}  // namespace

TEST(structures_formulas_match_every_golden_step) {
    int n = 0;
    for (const Value& c : golden()["cases"].items()) {
        for (const Value& s : c["steps"].items()) {
            if (s.has("not_in_program")) continue;  // plastite rules: TNT only (decision 2026-12-10)
            const Value& i = s["in"];
            const std::string calc = s["calc"].asString();
            auto in = [&](const char* k) { return i[k].asNumber(); };
            double v = 0;
            if (calc == "f19") v = pd::formula::f19WoodLog(in("K"), in("D"));
            else if (calc == "f20") v = pd::formula::f20WoodBeam(in("K"), in("F"), in("h"));
            else if (calc == "f21") v = pd::formula::f21WoodNoncontact(in("K"), in("D"), in("r"));
            else if (calc == "f22") v = pd::formula::f22SteelThin(in("F"));
            else if (calc == "f23") v = pd::formula::f23SteelThick(in("h"), in("F"));
            else if (calc == "f25") v = pd::formula::f25SteelRod(in("D"), 200);
            else if (calc == "f26") v = pd::formula::f26Concentrated(in("A"), in("B"), in("R"));
            else if (calc == "f27") v = pd::formula::f27Elongated(in("A"), in("B"), in("R"), in("l"));
            else if (calc == "f28") v = pd::formula::f28Shpur(in("K"), in("h"));
            else if (calc == "f29") v = pd::formula::f29Noncontact(in("A"), in("h"), in("r"));
            else if (calc == "f29_r") v = pd::formula::f29Distance(in("C"), in("A"), in("h"), in("factor"));
            else if (calc == "pipe_F") v = pd::formula::pipeArea(in("D"), in("a"));
            else if (calc == "r_geom") v = pd::formula::noncontactRadius(in("B"), in("H"));
            else if (calc == "count") v = pd::formula::countAlong(in("L"), in("a"));
            else if (calc == "total") v = in("C") * in("N") * i.num("N_r", 1);
            else {
                CHECK_MSG(false, "unknown calc " << calc);
                continue;
            }
            if (const Value* ms = s.find("mult"))
                for (const Value& m : ms->items()) {
                    // The multiplier must be the one in the data.
                    const pd::Record* r = builtin().structures().find(m["rule"].asString());
                    CHECK_MSG(r, m["rule"].asString());
                    if (r) {
                        const pd::Quantity& q = r->requireParam(m["param"].asString());
                        const double data = q.hasV ? q.v : q.upper();
                        CHECK_MSG(std::fabs(data - m["v"].asNumber()) < 1e-3, c["id"].asString() << "." << s["name"].asString());
                    }
                    v *= m["v"].asNumber();
                }
            CHECK_MSG(near(v, s["expected"].asNumber()),
                      c["id"].asString() << "." << s["name"].asString() << ": " << v << " vs " << s["expected"].asNumber());
            ++n;
        }
    }
    CHECK(n == 50);  // 52 steps, 2 with plastite rules
}

TEST(structures_wood_cases) {
    using K = pd::WoodInput::Kind;
    auto solve = [](pd::WoodInput in) {
        const pd::StructResult r = pd::solveWood(builtin(), in);
        CHECK_MSG(r.ok, (r.errors.empty() ? "" : r.errors.front()));
        return r;
    };
    pd::WoodInput in;
    in.kind = K::Log;
    in.wet = true;
    in.diameter = 0.35;
    pd::StructResult r = solve(in);  // ст. 132
    CHECK(near(r.charge, g2kg(expected("rpr69_art132", "C"))));
    CHECK_NEAR(r.accepted.mass, 1.8, 1e-9);  // book: 1800 г

    in = pd::WoodInput{};
    in.kind = K::Beam;
    in.width = 0.40;
    in.thickness = 0.32;
    r = solve(in);  // ст. 133
    CHECK(near(r.charge, g2kg(expected("rpr69_art133", "C"))));
    CHECK_NEAR(r.accepted.mass, 1.4, 1e-9);

    in = pd::WoodInput{};
    in.diameter = 0.60;
    CHECK(near(solve(in).charge, g2kg(expected("rpr69_art135", "C"))));

    in = pd::WoodInput{};
    in.wet = true;
    in.diameter = 0.28;
    in.underwater = true;
    in.depth = 0.60;  // ≥ 2 · 0,28
    r = solve(in);    // ст. 136
    CHECK(near(r.charge, g2kg(expected("rpr69_art136", "C_underwater"))));
    CHECK_NEAR(r.accepted.mass, 0.6, 1e-9);  // book: 600 г
    in.depth = 0.50;  // < 0,56: as in air
    r = solve(in);
    CHECK(near(r.charge, g2kg(expected("rpr69_art136", "C"))) && !r.warnings.empty());

    in = pd::WoodInput{};
    in.kind = K::Noncontact;
    in.diameter = 0.30;
    in.r = 1.5;
    CHECK(near(solve(in).charge, expected("rpr69_art137a", "C")));

    in = pd::WoodInput{};
    in.kind = K::Noncontact;
    in.diameter = 0.28;
    in.r = 1.75;
    in.underwater = true;
    in.depth = 1.0;  // ≥ r/2; K is taken for wet wood
    r = solve(in);
    CHECK(near(r.charge, expected("rpr69_art137b", "C_underwater")));

    in = pd::WoodInput{};  // Практикум №1: 20 piles under water
    in.wet = true;
    in.diameter = 0.32;
    in.underwater = true;
    in.depth = 1.0;
    in.elements = 20;
    r = solve(in);
    CHECK(near(r.charge, g2kg(expected("prakt2023_k1", "C_underwater"))));
    CHECK(near(r.total, g2kg(expected("prakt2023_k1", "C_total"))));

    in = pd::WoodInput{};  // Практикум №2: r from the support size
    in.kind = K::Noncontact;
    in.diameter = 0.30;
    in.supportLength = 4.2;
    in.supportHeight = 2.0;
    in.elements = 4;
    r = solve(in);
    CHECK(near(r.charge, expected("prakt2023_k2", "C")));
    CHECK(near(r.total, expected("prakt2023_k2", "C_total")));
}

TEST(structures_steel_cases) {
    using K = pd::SteelInput::Kind;
    auto solve = [](pd::SteelInput in) {
        const pd::StructResult r = pd::solveSteel(builtin(), in);
        CHECK_MSG(r.ok, (r.errors.empty() ? "" : r.errors.front()));
        return r;
    };
    pd::SteelInput in;
    in.width = 0.80;
    in.thickness = 0.018;
    CHECK(near(solve(in).charge, g2kg(expected("rpr69_art140a", "C"))));  // (22)

    in.width = 0.60;
    in.thickness = 0.037;  // two strips 1,3 + gasket 0,6 + rivets 0,5
    CHECK(near(solve(in).charge, g2kg(expected("rpr69_art140b", "C"))));  // (23)

    in = pd::SteelInput{};
    in.kind = K::Figured;  // ст. 141: parts by area
    in.parts = {{"верхний пояс", 0.028, 140e-4}, {"верхние уголки", 0.01, 38e-4}, {"стенка", 0.01, 128e-4},
                {"нижние уголки", 0.01, 38e-4}, {"нижний пояс", 0.036, 180e-4}};
    double sum = 0;
    for (const char* s : {"C1_top_flange", "C2_top_angles", "C3_web", "C4_bottom_angles", "C5_bottom_flange"})
        sum += expected("rpr69_art141", s);
    pd::StructResult r = solve(in);
    CHECK(near(r.charge, g2kg(sum)));
    in.concentrated = true;
    CHECK(near(solve(in).charge, g2kg(2 * sum)));

    in = pd::SteelInput{};
    in.kind = K::Pipe;
    in.diameter = 0.32;
    in.wall = 0.02;
    CHECK(near(solve(in).charge, g2kg(expected("rpr69_art142", "C"))));  // exact π

    in = pd::SteelInput{};
    in.kind = K::Rod;
    in.diameter = 0.045;
    CHECK(near(solve(in).charge, g2kg(expected("rpr69_art143", "C"))));
    in.diameter = 0.015;
    CHECK_NEAR(solve(in).charge, 0.2, 1e-12);  // D ≤ 2 см: 200 г

    in = pd::SteelInput{};
    in.kind = K::Cable;
    in.diameter = 0.025;
    r = solve(in);
    CHECK(near(r.charge, g2kg(expected("rpr69_art144", "C_each"))) && r.chargesPerElement == 2);

    in = pd::SteelInput{};  // Практикум №3: two sheets 1,4 см with a 1 см gap
    in.width = 1.0;
    in.thickness = 0.038;
    CHECK(near(solve(in).charge, g2kg(expected("prakt2023_k3", "C"))));

    in = pd::SteelInput{};  // Практикум №4: 4 pipes, then filled with water (×4)
    in.kind = K::Pipe;
    in.diameter = 0.80;
    in.wall = 0.018;
    in.elements = 4;
    r = solve(in);
    CHECK(near(r.total, g2kg(expected("prakt2023_k4", "C_total"))));
    in.water = pd::WaterSteel::OppositeSide;
    CHECK(near(solve(in).total, g2kg(expected("prakt2023_k4", "C_total_water"))));

    in = pd::SteelInput{};  // Практикум №5: 6 cables, pairs of TNT charges
    in.kind = K::Cable;
    in.diameter = 0.05;
    in.elements = 6;
    r = solve(in);
    CHECK(near(r.charge, g2kg(expected("prakt2023_k5", "C_each"))));
    CHECK(near(r.total, g2kg(expected("prakt2023_k5", "C_total"))));

    in = pd::SteelInput{};
    in.width = 0.5;
    in.thickness = 0.01;
    in.armour = true;
    CHECK(near(solve(in).charge, g2kg(2 * 20 * 50)));  // броня ×2
    in.kind = K::Rod;
    in.diameter = 0.03;
    CHECK(!pd::solveSteel(builtin(), in).ok);  // armour factor is for sheets
}

TEST(structures_masonry_cases) {
    using K = pd::MasonryInput::Kind;
    auto solve = [](pd::MasonryInput in) {
        const pd::StructResult r = pd::solveMasonry(builtin(), in);
        CHECK_MSG(r.ok, (r.errors.empty() ? "" : r.errors.front()));
        return r;
    };
    pd::MasonryInput in;
    in.material = "rc_concrete";
    in.thickness = 0.8;
    in.width = 0.8;
    pd::StructResult r = solve(in);  // ст. 147, пример 1
    CHECK(near(r.charge, expected("rpr69_art147a", "C")));
    CHECK(r.warnings.empty());

    in.thickness = 1.0;
    in.hole = true;
    CHECK(near(solve(in).charge, expected("rpr69_art147b", "C")));  // ×3

    in = pd::MasonryInput{};
    in.kind = K::Elongated;
    in.material = "rc_concrete_rebar";
    in.thickness = 0.2;
    in.length = 3.0;
    CHECK(near(solve(in).charge, expected("rpr69_art149a", "C")));

    in = pd::MasonryInput{};
    in.kind = K::Shpur;
    in.material = "brick_cement";
    in.thickness = 0.75;
    r = solve(in);  // ст. 149, пример 2
    CHECK(near(r.charge, expected("rpr69_art149b", "C")));
    CHECK_NEAR(r.accepted.mass, 0.15, 1e-9);  // two drill blocks, as in the book
    CHECK(r.accepted.drill == 2);

    in = pd::MasonryInput{};
    in.kind = K::Noncontact;
    in.material = "brick_cement";
    in.thickness = 0.6;
    in.r = 2.0;
    in.hole = true;
    CHECK(near(solve(in).charge, expected("rpr69_art151", "C")));

    in = pd::MasonryInput{};  // Практикум №6: 4 RC posts
    in.material = "rc_concrete";
    in.thickness = 0.8;
    in.elements = 4;
    CHECK(near(solve(in).total, expected("prakt2023_k6", "C_total")));

    in = pd::MasonryInput{};  // Практикум №8: brick wall 0,8 × 60 м
    in.material = "brick_cement";
    in.thickness = 0.8;
    in.length = 60;
    r = solve(in);
    CHECK(near(r.charge, expected("prakt2023_k8", "C")) && r.chargesPerElement == 38);
    CHECK(near(r.total, expected("prakt2023_k8", "C_total")));
    in.kind = K::Elongated;
    CHECK(near(solve(in).charge, expected("prakt2023_k8", "C_y_total")));
    in.kind = K::Shpur;  // 0,8 м lies between rows 0,75 and 0,90: the smaller row
    in.shpurRows = 2;
    r = solve(in);
    CHECK(near(r.charge, expected("prakt2023_k8", "C_shpur")));
    CHECK(near(r.total, expected("prakt2023_k8", "C_shpur_total")));
}

TEST(structures_masonry_rules) {
    using K = pd::MasonryInput::Kind;
    pd::MasonryInput in;
    in.material = "rc_concrete";
    in.thickness = 0.5;
    in.tamped = true;
    pd::StructResult r = pd::solveMasonry(builtin(), in);
    CHECK(r.ok && near(r.charge, 5.0 * 6.5 * 0.125));  // external, tamped, reinforced concrete: B = 6,5
    in.underwater = true;
    CHECK(near(pd::solveMasonry(builtin(), in).charge, 5.0 * 6.5 * 0.125 * 1.5));
    in = pd::MasonryInput{};
    in.thickness = 0.5;
    in.width = 2.0;
    CHECK(!pd::solveMasonry(builtin(), in).warnings.empty());  // wider than 2 thicknesses
    in = pd::MasonryInput{};
    in.kind = K::Shpur;
    in.thickness = 0.9;
    r = pd::solveMasonry(builtin(), in);
    CHECK(r.ok && !r.warnings.empty());  // disputed row 0,90
    in.thickness = 0.4;
    CHECK(!pd::solveMasonry(builtin(), in).ok);  // below the table
    in.thickness = 1.1;  // inside the row 1,0-1,2: normal depth 0,65-0,80 in proportion
    r = pd::solveMasonry(builtin(), in);
    CHECK(r.ok && near(r.charge, 0.67 * std::pow(0.725, 3)));
    in = pd::MasonryInput{};
    in.kind = K::Noncontact;
    in.material = "rc_concrete";
    in.thickness = 0.5;
    in.r = 2;
    in.hole = true;
    CHECK(!pd::solveMasonry(builtin(), in).ok);  // ×3 is for unreinforced walls only
}

TEST(structures_blocks) {
    const pd::BlockSet b = pd::roundUpToBlocks(builtin(), 1.7864, false);
    CHECK(b.large == 4 && b.small == 1 && b.boxes == 0);
    CHECK_NEAR(b.mass, 1.8, 1e-9);
    const pd::BlockSet big = pd::roundUpToBlocks(builtin(), 135.0, false);
    CHECK(big.boxes == 5 && big.large == 25 && big.small == 0);
    CHECK_NEAR(big.mass, 135.0, 1e-9);
    CHECK(pd::roundUpToBlocks(builtin(), 0.2, false).small == 1);  // exact multiple: no extra block
    CHECK(pd::roundUpToBlocks(builtin(), 0.4, false).large == 1);
    CHECK(pd::roundUpToBlocks(builtin(), 0.125, true).drill == 2);
}

TEST(structures_trace_cites_records) {
    pd::MasonryInput in;
    in.material = "rc_concrete";
    in.thickness = 0.8;
    const pd::StructResult r = pd::solveMasonry(builtin(), in);
    CHECK(r.ok);
    for (const pd::CalcStep& s : r.trace.steps)
        if (!s.rule.empty()) CHECK_MSG(!s.refs.empty(), s.title);
    const std::string t = r.trace.toText();
    CHECK_MSG(t.find("C = A · B · R³ = 5 · 9 · 0,8³ = 23,04 кг") != std::string::npos, t);
}
