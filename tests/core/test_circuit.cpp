// General circuit solver and scheme recognition: cross-check with the textbook solver on
// standard networks (PLAN.md, section 3, decision 4) and networks outside the method.
#include "pd/circuit.h"
#include "pd/io.h"
#include "pd/recognize.h"
#include "test.h"

using pd::json::Value;

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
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
    const std::string s = j["scheme"].asString();
    in.scheme = s == "series" ? pd::Scheme::Series
                : s == "pairs" ? pd::Scheme::Pairs
                : s == "parallel" ? pd::Scheme::Parallel
                : s == "mixed" ? pd::Scheme::Mixed
                               : pd::Scheme::SeriesGzu;
    in.detonator = j.str("detonator", "edp");
    in.detonators = static_cast<int>(j.num("detonators", 0));
    in.pairs = static_cast<int>(j.num("pairs", 0));
    in.branches = static_cast<int>(j.num("branches", 0));
    in.main = runFrom(j["main"]);
    in.section = runFrom(j["section"]);
    return in;
}

pd::NetElement wire(int a, int b, double length, pd::WireRole role = pd::WireRole::Section,
                    const std::string& id = "spp1") {
    pd::NetElement e;
    e.kind = pd::ElementKind::Wire;
    e.a = a;
    e.b = b;
    e.ref = id;
    e.length = length;
    e.role = role;
    return e;
}

pd::NetElement ed(int a, int b, const std::string& id = "edp") {
    pd::NetElement e;
    e.kind = pd::ElementKind::Detonator;
    e.a = a;
    e.b = b;
    e.ref = id;
    return e;
}

pd::NetElement resistor(int a, int b, double r) {
    pd::NetElement e;
    e.kind = pd::ElementKind::Resistor;
    e.a = a;
    e.b = b;
    e.resistance = r;
    return e;
}

// Source -> main line (2 conductors of 'mainLen' СПП-1) -> nodes A, B. Returns {A, B}.
std::pair<int, int> withMain(pd::Network& n, double mainLen = 200) {
    n.plus = n.addNode();
    n.minus = n.addNode();
    const int A = n.addNode(), B = n.addNode();
    n.add(wire(n.plus, A, mainLen, pd::WireRole::Main));
    n.add(wire(B, n.minus, mainLen, pd::WireRole::Main));
    return {A, B};
}

}  // namespace

TEST(circuit_matches_textbook_on_golden_networks) {
    const Value doc = Value::parse(pd::readTextFile(pd::test::sourceDir() + "/tests/golden/evs_cases.json"));
    for (const Value& c : doc["cases"].items()) {
        const std::string id = c["id"].asString();
        const pd::EvsInput in = inputFrom(c["solver"]);
        const pd::EvsResult book = pd::solveEvs(builtin(), in);
        const pd::StandardNetwork sn = pd::buildStandardNetwork(builtin(), in);

        const pd::CircuitResult cr = pd::solveCircuit(builtin(), sn.network, sn.options);
        CHECK_MSG(cr.ok, id << ": " << (cr.errors.empty() ? "" : cr.errors.front()));
        CHECK_MSG(std::fabs(cr.R - book.R) < 1e-6, id << ": circuit R = " << cr.R << ", method R = " << book.R);

        // Share of the network current through every detonator, as the method assumes.
        double share = 1;
        if (in.scheme == pd::Scheme::Pairs) share = 0.5;
        if (in.scheme == pd::Scheme::Parallel || in.scheme == pd::Scheme::Mixed) share = 1.0 / in.branches;
        for (std::size_t i = 0; i < sn.network.elements.size(); ++i)
            if (sn.network.elements[i].kind == pd::ElementKind::Detonator)
                CHECK_MSG(std::fabs(std::fabs(cr.flows[i].currentPerAmp) - share) < 1e-9, id << ": element " << i);

        const pd::Recognition rec = pd::recognizeScheme(builtin(), sn.network, sn.options);
        CHECK_MSG(rec.standard, id << ": " << rec.why);
        CHECK_MSG(rec.input.scheme == in.scheme, id << ": scheme " << pd::schemeKey(rec.input.scheme));
        const pd::EvsResult again = pd::solveEvs(builtin(), rec.input);
        CHECK_MSG(again.ok && std::fabs(again.R - book.R) < 1e-6 && std::fabs(again.I - book.I) < 1e-12,
                  id << ": recognised R = " << again.R << ", I = " << again.I);
    }
}

TEST(circuit_series_by_hand) {
    // 3 ЭДП in series, main line 2 x 200 m of СПП-1 (37,5 Ом/км), two section pieces of 10 m.
    pd::Network n;
    auto [A, B] = withMain(n);
    const int x = n.addNode(), y = n.addNode(), z = n.addNode(), w = n.addNode();
    n.add(wire(A, x, 10));
    n.add(ed(x, y));
    n.add(ed(y, z));
    n.add(wire(z, w, 10));
    n.add(ed(w, B));
    const pd::CircuitResult r = pd::solveCircuit(builtin(), n, {});
    CHECK(r.ok);
    CHECK_NEAR(r.R, 2 * 200 * 0.0375 + 2 * 10 * 0.0375 + 3 * 2.5, 1e-9);
    CHECK(r.detonatorCount == 3);
    const pd::Recognition rec = pd::recognizeScheme(builtin(), n, {});
    CHECK(rec.standard && rec.input.scheme == pd::Scheme::Series && rec.input.detonators == 3);
    CHECK_NEAR(*rec.input.main.resistance, 15, 1e-9);
    CHECK_NEAR(*rec.input.section.resistance, 0.75, 1e-9);
}

TEST(circuit_unequal_branches_are_outside_method) {
    // Two parallel branches: 10 m and 100 m of СПП-1 to one ЭДП each.
    pd::Network n;
    auto [A, B] = withMain(n);
    const int a1 = n.addNode(), a2 = n.addNode();
    n.add(wire(A, a1, 10));
    const int near = n.add(ed(a1, B));
    n.add(wire(A, a2, 100));
    const int far = n.add(ed(a2, B));
    const pd::CircuitResult r = pd::solveCircuit(builtin(), n, {});
    CHECK(r.ok);
    const double r1 = 0.375 + 2.5, r2 = 3.75 + 2.5;
    CHECK_NEAR(r.R, 15 + r1 * r2 / (r1 + r2), 1e-9);
    CHECK_NEAR(r.flows[near].currentPerAmp, r2 / (r1 + r2), 1e-9);
    CHECK(r.weakestDetonator == far);
    const pd::Recognition rec = pd::recognizeScheme(builtin(), n, {});
    CHECK(!rec.standard);
    CHECK_MSG(rec.why.find("разным") != std::string::npos, rec.why);
}

TEST(circuit_bridge_network) {
    // Wheatstone bridge of 5 equal 1 Ом resistors between the terminals: R = 1 Ом, no current in the bridge.
    pd::Network n;
    n.plus = n.addNode();
    n.minus = n.addNode();
    const int a = n.addNode(), b = n.addNode();
    n.add(resistor(n.plus, a, 1));
    n.add(resistor(n.plus, b, 1));
    const int bridge = n.add(resistor(a, b, 1));
    n.add(resistor(a, n.minus, 1));
    n.add(resistor(b, n.minus, 1));
    n.add(ed(n.plus, n.minus));
    const pd::CircuitResult r = pd::solveCircuit(builtin(), n, {});
    CHECK(r.ok);
    CHECK_NEAR(r.R, 1.0 * 2.5 / 3.5, 1e-9);
    CHECK_NEAR(r.flows[bridge].currentPerAmp, 0, 1e-12);
    const pd::Recognition rec = pd::recognizeScheme(builtin(), n, {});
    CHECK(!rec.standard);
}

TEST(circuit_dead_end_and_detached_detonators) {
    pd::Network n;
    auto [A, B] = withMain(n);
    n.add(ed(A, B));
    const int stub = n.addNode();
    n.add(wire(A, stub, 20));
    const int deadEnd = n.add(ed(stub, n.addNode()));  // hangs on one wire: no current
    const int island = n.add(ed(n.addNode(), n.addNode()));  // not connected at all
    const pd::CircuitResult r = pd::solveCircuit(builtin(), n, {});
    CHECK(r.ok);
    CHECK(r.flows[deadEnd].connected && std::fabs(r.flows[deadEnd].currentPerAmp) < 1e-12);
    CHECK(!r.flows[island].connected);
    CHECK(!r.warnings.empty());
    CHECK(r.weakestShare < 1e-9);
    const pd::Recognition rec = pd::recognizeScheme(builtin(), n, {});
    CHECK(!rec.standard);
    CHECK_MSG(rec.why.find("2 ЭД") != std::string::npos, rec.why);
}

TEST(circuit_short_and_open) {
    pd::Network n;
    auto [A, B] = withMain(n);
    n.add(ed(A, B));
    n.add(resistor(A, B, 0));  // a bare wire across the detonator
    pd::CircuitResult r = pd::solveCircuit(builtin(), n, {});
    CHECK(r.ok && r.weakestShare < 1e-6);  // detonator bypassed
    CHECK(!pd::recognizeScheme(builtin(), n, {}).standard);

    pd::Network s;
    s.plus = s.addNode();
    s.minus = s.addNode();
    s.add(resistor(s.plus, s.minus, 0));
    r = pd::solveCircuit(builtin(), s, {});
    CHECK(!r.ok);  // short circuit of the source

    pd::Network o;
    auto [A2, B2] = withMain(o);
    o.add(ed(A2, o.addNode()));
    (void)B2;
    r = pd::solveCircuit(builtin(), o, {});
    CHECK(!r.ok);  // open circuit
}

TEST(circuit_mixed_detonator_types_outside_method) {
    pd::Network n;
    auto [A, B] = withMain(n);
    const int x = n.addNode();
    n.add(ed(A, x, "edp"));
    n.add(ed(x, B, "ed8"));
    const pd::CircuitResult r = pd::solveCircuit(builtin(), n, {});
    CHECK(r.ok);
    CHECK_NEAR(r.R, 15 + 2.5 + 4, 1e-9);
    const pd::Recognition rec = pd::recognizeScheme(builtin(), n, {});
    CHECK(!rec.standard);
    CHECK_MSG(rec.why.find("109") != std::string::npos, rec.why);
}

TEST(circuit_margin_by_role) {
    pd::Network n;
    auto [A, B] = withMain(n, 100);
    n.add(ed(A, B));
    pd::ResistanceOptions opt;
    opt.marginMain = true;
    CHECK_NEAR(pd::solveCircuit(builtin(), n, opt).R, 2 * 100 * 1.125 * 0.0375 + 2.5, 1e-9);
    opt.marginFactor = 1.15;
    CHECK_NEAR(pd::solveCircuit(builtin(), n, opt).R, 2 * 100 * 1.15 * 0.0375 + 2.5, 1e-9);
}

TEST(circuit_large_network_is_fast) {
    // 300 ЭД in 30 branches of 10: the dense solver must stay well under a second.
    pd::EvsInput in;
    in.scheme = pd::Scheme::Mixed;
    in.branches = 30;
    in.detonators = 10;
    in.main.wire = "spp2";
    in.main.length = 500;
    in.section.wire = "spp1";
    in.section.length = 60;
    in.section.basis = pd::LengthBasis::Conductor;
    const pd::StandardNetwork sn = pd::buildStandardNetwork(builtin(), in);
    const pd::CircuitResult r = pd::solveCircuit(builtin(), sn.network, sn.options);
    CHECK(r.ok && r.detonatorCount == 300);
    CHECK_NEAR(r.R, pd::solveEvs(builtin(), in).R, 1e-6);
}
