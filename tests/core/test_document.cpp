// JSON writer, .evs files and the reverse-mode layout.
#include "pd/circuit.h"
#include "pd/evs_document.h"
#include "pd/recognize.h"
#include "test.h"

#include <cmath>
#include <set>

using pd::json::Value;

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

pd::EvsInput mixed() {
    pd::EvsInput in;
    in.scheme = pd::Scheme::Mixed;
    in.branches = 4;
    in.detonators = 10;
    in.main.wire = "sp1";
    in.main.length = 250;
    in.main.margin = true;
    in.section.wire = "sp1";
    in.section.length = 60;
    in.section.basis = pd::LengthBasis::Conductor;
    in.source = "kpm2";
    return in;
}

std::vector<pd::EvsInput> allSchemes() {
    std::vector<pd::EvsInput> v;
    pd::EvsInput in;
    in.main.wire = "spp2";
    in.main.length = 400;
    in.section.wire = "spp1";
    in.section.length = 100;
    for (int m : {1, 2, 7, 40}) {
        in.scheme = pd::Scheme::Series;
        in.detonators = m;
        v.push_back(in);
        in.scheme = pd::Scheme::SeriesGzu;
        v.push_back(in);
        in.scheme = pd::Scheme::Pairs;
        in.pairs = m;
        v.push_back(in);
        in.scheme = pd::Scheme::Parallel;
        in.branches = m;
        v.push_back(in);
        in.scheme = pd::Scheme::Mixed;
        in.branches = 3;
        v.push_back(in);
    }
    return v;
}

}  // namespace

TEST(json_writer_round_trip) {
    Value v = Value::object();
    v.set("text", "Ом \"кавычки\" \\ \n\t\x01");
    Value arr = Value::array();
    for (double d : {0.1, 1e-6, 37.96875, 500.0, -2.5, 1.0 / 3, 123456789012.0}) arr.push(d);
    v.set("n", arr);
    v.set("flag", true);
    v.set("none", Value());
    Value inner = Value::object();
    inner.set("k", 1);
    v.set("obj", inner);
    v.set("flag", false);  // replaces

    const std::string text = v.dump();
    const Value back = Value::parse(text);
    CHECK(back["text"].asString() == v["text"].asString());
    for (std::size_t i = 0; i < arr.items().size(); ++i)
        CHECK(back["n"].items()[i].asNumber() == arr.items()[i].asNumber());
    CHECK(!back["flag"].asBool());
    CHECK(back["none"].isNull());
    CHECK(back["obj"]["k"].asInt() == 1);
    CHECK_MSG(text.find("500,") != std::string::npos && text.find("0.1") != std::string::npos, text);
    CHECK_MSG(text.find("\"n\": [0.1, 1e-06, 37.96875, 500, -2.5,") != std::string::npos, text);
}

TEST(evs_file_round_trip) {
    pd::EvsDocument doc = pd::buildEvsDocument(builtin(), mixed());
    doc.options.marginFactor = 1.1;
    doc.current = pd::CurrentKind::Dc;
    doc.network.elements[5].resistance = 0.7;  // a value entered by hand
    const std::string text = pd::saveEvs(doc);
    const pd::EvsDocument back = pd::loadEvs(text);
    CHECK(back.title == doc.title && back.source == "kpm2" && back.current == pd::CurrentKind::Dc);
    CHECK(back.options.marginMain && !back.options.marginSection && back.options.marginFactor == 1.1);
    CHECK(back.network.nodeCount == doc.network.nodeCount);
    CHECK(back.network.plus == doc.network.plus && back.network.minus == doc.network.minus);
    CHECK(back.network.elements.size() == doc.network.elements.size());
    for (std::size_t i = 0; i < doc.network.elements.size(); ++i) {
        const pd::NetElement &a = doc.network.elements[i], &b = back.network.elements[i];
        CHECK(a.kind == b.kind && a.a == b.a && a.b == b.b && a.ref == b.ref && a.length == b.length &&
              a.role == b.role && a.resistance == b.resistance);
    }
    for (std::size_t i = 0; i < doc.nodes.size(); ++i)
        CHECK(doc.nodes[i].x == back.nodes[i].x && doc.nodes[i].y == back.nodes[i].y);
    CHECK(pd::saveEvs(back) == text);  // stable output
    CHECK_NEAR(pd::solveCircuit(builtin(), back.network, back.options).R,
               pd::solveCircuit(builtin(), doc.network, doc.options).R, 0);
}

TEST(evs_file_rejects_damage) {
    const std::string good = pd::saveEvs(pd::buildEvsDocument(builtin(), mixed()));
    auto rejects = [](const std::string& text) {
        try {
            pd::loadEvs(text);
        } catch (const pd::DocumentError&) {
            return true;
        }
        return false;
    };
    CHECK(!rejects(good));
    CHECK(rejects("{"));
    CHECK(rejects(R"({"format": "evs-catalog/1"})"));
    std::string bad = good;
    bad.replace(bad.find("\"a\": 2"), 6, "\"a\": 999");
    CHECK(rejects(bad));
    bad = good;
    bad.replace(bad.find("\"kind\": \"wire\""), 14, "\"kind\": \"rope\"");
    CHECK(rejects(bad));
}

TEST(reverse_layout_is_on_grid_and_distinct) {
    for (const pd::EvsInput& in : allSchemes()) {
        const pd::EvsDocument doc = pd::buildEvsDocument(builtin(), in);
        const std::string what = std::string(pd::schemeKey(in.scheme)) + " " + std::to_string(in.detonators) + "/" +
                                 std::to_string(in.pairs) + "/" + std::to_string(in.branches);
        CHECK(static_cast<int>(doc.nodes.size()) == doc.network.nodeCount);
        std::set<std::pair<double, double>> seen;
        for (const pd::Point& p : doc.nodes) {
            CHECK_MSG(p.x == std::round(p.x) && p.y == std::round(p.y), what);
            CHECK_MSG(seen.insert({p.x, p.y}).second, what << ": two nodes at (" << p.x << ", " << p.y << ")");
        }
        for (const pd::NetElement& e : doc.network.elements) {
            const pd::Point a = doc.nodes[e.a], b = doc.nodes[e.b];
            CHECK_MSG(a.x != b.x || a.y != b.y, what << ": zero-length element");
        }
        // The laid-out document is still the same network.
        const pd::Recognition rec = pd::recognizeScheme(builtin(), doc.network, doc.options);
        // Degenerate cases are recognised as their simpler equivalent (docs/methods/evs.md, section 3):
        // one branch of one detonator is a series network, mixed with one detonator per branch is parallel.
        pd::Scheme expected = in.scheme;
        if (in.scheme == pd::Scheme::Parallel && in.branches == 1) expected = pd::Scheme::Series;
        if (in.scheme == pd::Scheme::Mixed && in.detonators == 1) expected = pd::Scheme::Parallel;
        CHECK_MSG(rec.standard && rec.input.scheme == expected, what << ": " << rec.why);
    }
}

TEST(reverse_layout_series_shape) {
    pd::EvsInput in;
    in.scheme = pd::Scheme::Series;
    in.detonators = 3;
    in.main.wire = "spp2";
    in.main.length = 100;
    in.section.wire = "spp1";
    in.section.length = 30;
    const pd::EvsDocument doc = pd::buildEvsDocument(builtin(), in);
    // Source on the left, ends of the main line to the right of it, chain further right.
    CHECK(doc.nodes[doc.network.plus].x == 0 && doc.nodes[doc.network.minus].x == 0);
    for (int i = 4; i < doc.network.nodeCount; ++i) CHECK(doc.nodes[i].x > doc.nodes[2].x - 1e-9);
}
