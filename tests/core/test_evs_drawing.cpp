// Picture of an ЭВС network: every element is drawn, parallel elements do not overlap, wires
// carry length and resistance, the report shows the scheme. PD_SVG_DIR writes the SVGs.
#include "pd/evs_drawing.h"
#include "pd/report.h"
#include "test.h"

#include <cmath>
#include <cstdlib>
#include <fstream>

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

void dump(const pd::Drawing& d, const std::string& name) {
    const char* dir = std::getenv("PD_SVG_DIR");
    if (dir) std::ofstream(std::string(dir) + "/" + name + ".svg") << pd::toSvg(d);
}

bool labelHas(const pd::View& v, const std::string& part) {
    for (const pd::Label& l : v.labels)
        if (l.text.find(part) != std::string::npos) return true;
    return false;
}

bool noteHas(const pd::Drawing& d, const std::string& part) {
    for (const std::string& n : d.notes)
        if (n.find(part) != std::string::npos) return true;
    return false;
}

pd::Pt centre(const pd::Shape& s) {
    pd::Pt c;
    for (const pd::Pt& p : s.pts) c = {c.x + p.x / s.pts.size(), c.y + p.y / s.pts.size()};
    return c;
}

pd::EvsInput series() {
    pd::EvsInput in;
    in.scheme = pd::Scheme::Series;
    in.detonator = "edp";
    in.detonators = 12;
    in.main.wire = "spp2";
    in.main.length = 200;
    in.section.wire = "spp1";
    in.section.length = 30;
    in.source = "kpm2";
    return in;
}

}  // namespace

TEST(evs_drawing_series_network) {
    const pd::Catalog& c = builtin();
    const pd::EvsDocument doc = pd::buildEvsDocument(c, series());
    const pd::Drawing d = pd::drawEvs(c, doc);
    dump(d, "evs_series");
    const pd::View& v = d.views.at(0);
    CHECK(v.withRole("detonator").size() == 12);
    CHECK(v.withRole("wire_main").size() == 2);  // two conductors of the main line
    CHECK(v.withRole("source").size() == 1);
    CHECK(labelHas(v, "200 м") && labelHas(v, " Ом") && labelHas(v, "+") && labelHas(v, "−"));
    const pd::CurrentSource* s = c.sources().find("kpm2");
    CHECK(s && labelHas(v, s->name));
    CHECK(noteHas(d, "ЭД: ") && !noteHas(d, "неизвестно"));
    CHECK(pd::toSvg(d).find("<svg") == 0);
}

TEST(evs_drawing_parallel_elements_side_by_side) {
    const pd::Catalog& c = builtin();
    pd::EvsDocument doc;
    pd::Network& n = doc.network;
    const int p = n.addNode(), m = n.addNode(), a = n.addNode(), b = n.addNode();
    n.plus = p;
    n.minus = m;
    pd::NetElement w;
    w.ref = "spp2";
    w.length = 100;
    w.role = pd::WireRole::Main;
    w.a = p, w.b = a;
    n.add(w);
    w.a = m, w.b = b;
    n.add(w);
    pd::NetElement det;
    det.kind = pd::ElementKind::Detonator;
    det.ref = "edp";
    det.a = a, det.b = b;
    for (int i = 0; i < 3; ++i) n.add(det);
    pd::NetElement bad;
    bad.kind = pd::ElementKind::Detonator;
    bad.ref = "no_such";
    bad.a = a, bad.b = b;
    n.add(bad);
    doc.nodes = {{0, 0}, {0, 4}, {6, 0}, {6, 4}};
    const pd::Drawing d = pd::drawEvs(c, doc);
    dump(d, "evs_parallel");
    const auto boxes = d.views.at(0).withRole("detonator");
    CHECK(boxes.size() == 4);
    for (std::size_t i = 0; i < boxes.size(); ++i)
        for (std::size_t j = i + 1; j < boxes.size(); ++j) {
            const pd::Pt ci = centre(*boxes[i]), cj = centre(*boxes[j]);
            CHECK(std::hypot(ci.x - cj.x, ci.y - cj.y) > 0.5);  // wider than a box
        }
    CHECK(noteHas(d, "неизвестно"));
    CHECK(d.views.at(0).withRole("node").size() == 2);  // the two junctions a and b
}

TEST(evs_report_with_scheme) {
    const pd::Catalog& c = builtin();
    const pd::EvsInput in = series();
    const pd::Drawing d = pd::drawEvs(c, pd::buildEvsDocument(c, in));
    const std::string html = pd::toHtml(c, pd::reportEvs(c, in, pd::solveEvs(c, in), &d));
    CHECK(html.find("<svg") != std::string::npos && html.find("Схема сети") != std::string::npos);
    if (const char* dir = std::getenv("PD_SVG_DIR")) std::ofstream(std::string(dir) + "/report_evs_scheme.html") << html;
}
