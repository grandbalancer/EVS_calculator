// Calculation reports: every tab builds a report with inputs, results, drawing, trace and the
// list of unverified records; the HTML is well formed and escapes text. Set PD_SVG_DIR to write
// the example reports as HTML files for a visual check.
#include "pd/io.h"
#include "pd/report.h"
#include "pd/soil_drawing.h"
#include "pd/structure_drawing.h"
#include "test.h"

#include <cstdlib>
#include <fstream>

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

void dumpHtml(const std::string& html, const std::string& name) {
    const char* dir = std::getenv("PD_SVG_DIR");
    if (dir) std::ofstream(std::string(dir) + "/" + name + ".html") << html;
}

bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

int count(const std::string& s, const std::string& part) {
    int n = 0;
    for (std::size_t p = s.find(part); p != std::string::npos; p = s.find(part, p + part.size())) ++n;
    return n;
}

}  // namespace

TEST(report_wood_has_all_parts) {
    pd::WoodInput in;
    in.kind = pd::WoodInput::Kind::Log;
    in.diameter = 0.35;
    in.wet = true;
    const pd::StructResult r = pd::solveWood(builtin(), in);
    const pd::Report rep = pd::reportWood(builtin(), in, r, pd::drawWood(builtin(), in, r));
    const std::string html = pd::toHtml(builtin(), rep);
    dumpHtml(html, "report_wood");
    CHECK(has(html, "<h2>Исходные данные</h2>") && has(html, "<h2>Результат</h2>") && has(html, "<h2>Ход решения</h2>"));
    CHECK(has(html, "35 см") && has(html, "Породы средней крепости"));
    CHECK(has(html, "<svg"));
    CHECK(count(html, "<table") == count(html, "</table>"));
    CHECK(count(html, "<tr>") == count(html, "</tr>"));
    // Every step cites its source.
    CHECK(has(html, "rpr69s, л. 60"));
    // Records not verified by the user are listed.
    CHECK(has(html, "Данные, ещё не проверенные пользователем"));
    // Qt mode: a placeholder instead of the SVG.
    const std::string qt = pd::toHtml(builtin(), rep, pd::ReportImages::Placeholder);
    CHECK(has(qt, "<img src=\"drawing:0\"") && !has(qt, "<svg"));
}

TEST(report_escapes_and_errors) {
    pd::Report rep;
    rep.title = "A < B & C";
    rep.inputs.push_back({"x <y>", "1 & 2"});
    rep.errors.push_back("Ошибка <тест>");
    const std::string html = pd::toHtml(builtin(), rep);
    CHECK(has(html, "A &lt; B &amp; C") && has(html, "x &lt;y&gt;") && has(html, "1 &amp; 2") && has(html, "Ошибка &lt;тест&gt;"));
    CHECK(!has(html, "<h2>Ход решения</h2>"));  // no steps, no section
}

TEST(report_every_tab_builds) {
    const pd::Catalog& c = builtin();
    // ЭВС: the textbook solver with a source check.
    pd::EvsInput e;
    e.scheme = pd::Scheme::Series;
    e.detonators = 20;
    e.main.wire = "spp2";
    e.main.length = 200;
    const pd::EvsResult er = pd::solveEvs(c, e);
    std::string html = pd::toHtml(c, pd::reportEvs(c, e, er));
    dumpHtml(html, "report_evs");
    CHECK(has(html, "Общее сопротивление сети") && has(html, "последовательная"));

    pd::SteelInput s;
    s.kind = pd::SteelInput::Kind::Pipe;
    s.diameter = 0.32;
    s.wall = 0.02;
    pd::StructResult sr = pd::solveSteel(c, s);
    html = pd::toHtml(c, pd::reportSteel(c, s, sr, pd::drawSteel(c, s, sr)));
    CHECK(has(html, "Наружный диаметр") && has(html, "32 см"));

    pd::MasonryInput m;
    m.kind = pd::MasonryInput::Kind::Concentrated;
    m.thickness = 0.8;
    m.length = 60;
    pd::StructResult mr = pd::solveMasonry(c, m);
    html = pd::toHtml(c, pd::reportMasonry(c, m, mr, pd::drawMasonry(c, m, mr)));
    dumpHtml(html, "report_masonry");
    CHECK(has(html, "Зарядов на элемент") && has(html, "38"));

    pd::CraterInput cr;
    cr.given = pd::CraterInput::Given::RH;
    cr.r = 3.5;
    cr.h = 1.75;
    pd::SoilResult sres = pd::solveCrater(c, cr);
    html = pd::toHtml(c, pd::reportCrater(c, cr, sres, pd::drawCrater(c, cr, sres)));
    dumpHtml(html, "report_crater");
    CHECK(has(html, "Радиус воронки r") && has(html, "Зона опасного сотрясения"));

    pd::CamoufletInput cm;
    cm.charge = 100;
    cm.h = 1.5;
    sres = pd::solveCamouflet(c, cm);
    html = pd::toHtml(c, pd::reportCamouflet(c, cm, sres, pd::drawCamouflet(c, cm, sres)));
    CHECK(has(html, "Высота навала"));

    pd::BoreholeInput b;
    b.rock.soil = "granite";
    b.benchHeight = 12;
    b.toeBurden = 4;
    const pd::WorkResult wr = pd::solveBorehole(c, b);
    html = pd::toHtml(c, pd::reportWork("Скважинные заряды", {{"Высота уступа", "12 м"}}, wr));
    CHECK(has(html, "Масса заряда по диапазону книги"));
}
