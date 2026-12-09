// Charge layout drawings for tab 2: geometry follows the placement rules of RPR-69 chapter IV and
// the drawn charge has the volume of the accepted TNT blocks. Set PD_SVG_DIR to write every
// drawing of this file as SVG for a visual check.
#include "pd/drawing.h"
#include "pd/io.h"
#include "pd/structure_drawing.h"
#include "test.h"

#include <cmath>
#include <cstdlib>
#include <fstream>

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

const std::vector<pd::StandardCharge>& standards() {
    static const std::vector<pd::StandardCharge> v = pd::standardCharges(builtin());
    return v;
}

const pd::StandardCharge& standard(const std::string& id) {
    for (const pd::StandardCharge& c : standards())
        if (c.record->id == id) return c;
    throw std::runtime_error("no standard charge " + id);
}

void dump(const pd::Drawing& d, const std::string& name) {
    const char* dir = std::getenv("PD_SVG_DIR");
    if (!dir) return;
    std::ofstream(std::string(dir) + "/" + name + ".svg") << pd::toSvg(d);
}

double area(const pd::Shape& s) {
    double a = 0;
    for (std::size_t i = 0; i < s.pts.size(); ++i) {
        const pd::Pt& p = s.pts[i];
        const pd::Pt& q = s.pts[(i + 1) % s.pts.size()];
        a += p.x * q.y - q.x * p.y;
    }
    return std::fabs(a) / 2;
}

const pd::Shape& only(const pd::View& v, const std::string& role) {
    auto s = v.withRole(role);
    CHECK_MSG(s.size() == 1, v.title << ": " << s.size() << " shapes with role " << role);
    return *s.at(0);
}

bool hasDim(const pd::View& v, const std::string& text) {
    for (const pd::Dimension& d : v.dims)
        if (d.text == text) return true;
    return false;
}

bool hasNote(const pd::Drawing& d, const std::string& part) {
    for (const std::string& n : d.notes)
        if (n.find(part) != std::string::npos) return true;
    return false;
}

void checkViews(const pd::Drawing& d) {
    CHECK_MSG(!d.views.empty(), d.title << ": no views");
    for (const pd::View& v : d.views) {
        CHECK_MSG(!v.bounds().empty && v.bounds().width() > 0 && v.bounds().height() > 0, d.title << " / " << v.title);
        CHECK_MSG(!v.withRole("charge").empty() || v.title == "Части сечения", d.title << " / " << v.title << ": no charge");
    }
    const std::string svg = pd::toSvg(d);
    CHECK(svg.rfind("<svg", 0) == 0);
    CHECK(svg.find("</svg>") != std::string::npos);
    CHECK(svg.find("nan") == std::string::npos && svg.find("inf") == std::string::npos);
}

}  // namespace

TEST(drawing_tnt_volume_from_block_size) {
    // 50 × 50 × 100 мм per 400 г (charges.json, RPR-69 sheet 13).
    CHECK_NEAR(pd::tntVolumePerKg(builtin()), 0.05 * 0.05 * 0.1 / 0.4, 1e-12);
}

TEST(drawing_log_charge_on_top_without_gap) {
    pd::WoodInput in;  // RPR art. 132 example: pine log D = 35 см
    in.kind = pd::WoodInput::Kind::Log;
    in.species = "medium";
    in.diameter = 0.35;
    const pd::StructResult r = pd::solveWood(builtin(), in);
    CHECK(r.ok);
    const pd::Drawing d = pd::drawWood(builtin(), in, r);
    checkViews(d);
    dump(d, "wood_log");
    const pd::View* s = d.view("Разрез");
    CHECK(s != nullptr);
    const pd::Bounds cb = pd::shapeBounds(only(*s, "charge"));
    CHECK_NEAR(cb.y0, 0.175, 1e-9);  // on the log's top, no gap (fig. 66)
    const double vol = r.accepted.mass * pd::tntVolumePerKg(builtin());
    CHECK_NEAR(cb.width() * cb.height() * cb.width(), vol, 1e-9);
    CHECK(hasDim(*s, "D = 35 см"));
    CHECK(d.view("План") != nullptr);
}

TEST(drawing_log_underwater_has_water_and_depth) {
    pd::WoodInput in;  // RPR art. 136 example: pile D = 28 см at 60 см
    in.kind = pd::WoodInput::Kind::Log;
    in.species = "weak";
    in.wet = true;
    in.diameter = 0.28;
    in.underwater = true;
    in.depth = 0.6;
    const pd::StructResult r = pd::solveWood(builtin(), in);
    const pd::Drawing d = pd::drawWood(builtin(), in, r);
    checkViews(d);
    dump(d, "wood_log_underwater");
    const pd::View& s = *d.view("Разрез");
    CHECK(!s.withRole("water").empty());
    CHECK(hasDim(s, "глубина 60 см"));
}

TEST(drawing_wood_noncontact_support_radius) {
    pd::WoodInput in;
    in.kind = pd::WoodInput::Kind::Noncontact;
    in.diameter = 0.3;
    in.supportLength = 2.4;
    in.supportHeight = 1.8;
    const pd::StructResult r = pd::solveWood(builtin(), in);
    CHECK(r.ok);
    const pd::Drawing d = pd::drawWood(builtin(), in, r);
    checkViews(d);
    dump(d, "wood_noncontact");
    const pd::View& s = d.views.at(0);
    CHECK(hasDim(s, "r = 1,5 м"));  // sqrt(1,2² + 0,9²)
    CHECK_NEAR(pd::shapeBounds(only(s, "charge")).x0 + pd::shapeBounds(only(s, "charge")).x1, 0, 1e-12);  // in the centre
    CHECK(s.withRole("element").size() == 2);
}

TEST(drawing_sheet_band_covers_full_width) {
    pd::SteelInput in;  // RPR art. 140 example 1: 80 × 1,8 см
    in.kind = pd::SteelInput::Kind::Sheet;
    in.width = 0.8;
    in.thickness = 0.018;
    const pd::StructResult r = pd::solveSteel(builtin(), in);
    const pd::Drawing d = pd::drawSteel(builtin(), in, r);
    checkViews(d);
    dump(d, "steel_sheet");
    const pd::View& s = *d.view("Разрез");
    const pd::Bounds cb = pd::shapeBounds(only(s, "charge"));
    CHECK_NEAR(cb.width(), 0.8, 1e-9);   // over the whole width (fig. 76)
    CHECK_NEAR(cb.height(), 0.05, 1e-9); // one layer of large blocks
    const pd::Bounds pb = pd::shapeBounds(only(*d.view("План"), "charge"));
    // 3,0 кг = 7 large + 1 small: depth 3,0 / 0,4 · 0,05 / 8 = 4,7 см
    CHECK_NEAR(pb.height() * cb.width() * cb.height(), r.accepted.mass * pd::tntVolumePerKg(builtin()), 1e-9);
}

TEST(drawing_steel_water_sides) {
    pd::SteelInput in;
    in.kind = pd::SteelInput::Kind::Sheet;
    in.width = 0.5;
    in.thickness = 0.01;
    in.water = pd::WaterSteel::BothSides;
    pd::StructResult r = pd::solveSteel(builtin(), in);
    pd::Drawing d = pd::drawSteel(builtin(), in, r);
    CHECK(d.view("Разрез")->withRole("water").size() == 2);
    CHECK(hasNote(d, "рис. 86, а"));
    in.water = pd::WaterSteel::WoodenBar;
    r = pd::solveSteel(builtin(), in);
    d = pd::drawSteel(builtin(), in, r);
    dump(d, "steel_sheet_wooden_bar");
    CHECK(d.view("Разрез")->withRole("water").size() == 1);
    CHECK(d.view("Разрез")->withRole("support").size() == 1);
}

TEST(drawing_ibeam_figured_and_concentrated) {
    using R = pd::SteelPart::Role;
    pd::SteelInput in;  // RPR art. 141 example: built-up I-beam
    in.kind = pd::SteelInput::Kind::Figured;
    in.parts = {{"верхний пояс", 0.028, 140e-4, R::TopFlange}, {"верхние уголки", 0.01, 38e-4, R::TopAngles},
                {"стенка", 0.01, 128e-4, R::Web}, {"нижние уголки", 0.01, 38e-4, R::BottomAngles},
                {"нижний пояс", 0.036, 180e-4, R::BottomFlange}};
    pd::StructResult r = pd::solveSteel(builtin(), in);
    pd::Drawing d = pd::drawSteel(builtin(), in, r);
    checkViews(d);
    dump(d, "steel_ibeam_figured");
    const pd::View& s = *d.view("Разрез");
    CHECK(s.withRole("charge").size() == 3);  // top, bottom, web (fig. 77)
    const pd::View& side = *d.view("Вид сбоку");
    // Volumes: section area × depth seen in the side view; the sum is the accepted charge.
    auto sc = s.withRole("charge");
    auto vc = side.withRole("charge");
    CHECK(vc.size() == 3);
    const double vol = area(*sc[0]) * pd::shapeBounds(*vc[0]).width() + area(*sc[1]) * pd::shapeBounds(*vc[1]).width() +
          area(*sc[2]) * pd::shapeBounds(*vc[2]).width();
    CHECK_NEAR(vol, r.accepted.mass * pd::tntVolumePerKg(builtin()), 1e-9);
    // Top and bottom parts act towards each other: shifted along the beam.
    CHECK(pd::shapeBounds(*vc[1]).x0 >= pd::shapeBounds(*vc[0]).x1 - 1e-12);

    in.concentrated = true;
    r = pd::solveSteel(builtin(), in);
    d = pd::drawSteel(builtin(), in, r);
    checkViews(d);
    dump(d, "steel_ibeam_concentrated");
    const pd::Bounds cb = pd::shapeBounds(only(*d.view("Разрез"), "charge"));
    CHECK_NEAR(cb.x0, 0.005, 1e-9);  // against the web, in the inner corner (fig. 79)
    CHECK(hasNote(d, "рис. 79"));

    in.parts = {{"полоса", 0.02, 100e-4}};
    in.concentrated = false;
    r = pd::solveSteel(builtin(), in);
    d = pd::drawSteel(builtin(), in, r);
    CHECK(d.view("Части сечения") != nullptr);
}

TEST(drawing_pipe_three_quarters_and_rod_height) {
    pd::SteelInput in;  // RPR art. 142 example: D = 32 см, a = 2 см
    in.kind = pd::SteelInput::Kind::Pipe;
    in.diameter = 0.32;
    in.wall = 0.02;
    pd::StructResult r = pd::solveSteel(builtin(), in);
    pd::Drawing d = pd::drawSteel(builtin(), in, r);
    checkViews(d);
    dump(d, "steel_pipe");
    const pd::Bounds ring = pd::shapeBounds(only(*d.view("Разрез"), "charge"));
    CHECK(ring.y0 < -0.1 && ring.y0 > -0.21);  // 3/4 of the circle: open at the bottom
    CHECK(hasNote(d, "3/4"));

    in = pd::SteelInput{};  // art. 143 example: rod D = 4,5 см
    in.kind = pd::SteelInput::Kind::Rod;
    in.diameter = 0.045;
    r = pd::solveSteel(builtin(), in);
    d = pd::drawSteel(builtin(), in, r);
    checkViews(d);
    dump(d, "steel_rod");
    const pd::Bounds cb = pd::shapeBounds(only(*d.view("Разрез"), "charge"));
    CHECK(cb.height() >= 2.5 * 0.045 - 1e-12);
    CHECK(cb.width() >= 0.045 - 1e-12);

    in.kind = pd::SteelInput::Kind::Cable;
    r = pd::solveSteel(builtin(), in);
    d = pd::drawSteel(builtin(), in, r);
    checkViews(d);
    dump(d, "steel_cable");
    auto side = d.view("Вид сбоку")->withRole("charge");
    CHECK(side.size() == 2);
    CHECK(pd::shapeBounds(*side[0]).y0 > 0 && pd::shapeBounds(*side[1]).y1 < 0);  // opposite sides
    CHECK(pd::shapeBounds(*side[1]).x0 >= pd::shapeBounds(*side[0]).x1 - 1e-12);  // shifted
}

TEST(drawing_masonry_row_of_charges_with_break) {
    pd::MasonryInput in;  // Практикум: brick wall 0,8 m thick, 60 m long
    in.kind = pd::MasonryInput::Kind::Concentrated;
    in.material = "brick_cement";
    in.placement = "external";
    in.thickness = 0.8;
    in.length = 60;
    const pd::StructResult r = pd::solveMasonry(builtin(), in);
    CHECK(r.ok);
    CHECK(r.chargesPerElement == 38);
    CHECK_NEAR(r.radius, 0.8, 1e-12);
    CHECK_NEAR(r.spacing, 1.6, 1e-12);
    const pd::Drawing d = pd::drawMasonry(builtin(), in, r);
    checkViews(d);
    dump(d, "masonry_wall_row");
    const pd::View& p = *d.view("План");
    CHECK(p.withRole("charge").size() == 4);  // three first and the last
    CHECK(p.withRole("break").size() == 2);
    CHECK(hasDim(p, "L = 60 м"));
    CHECK(hasDim(p, "0,8 м") && hasDim(p, "1,6 м"));
    CHECK(hasDim(*d.view("Разрез"), "R = 0,8 м"));
}

TEST(drawing_masonry_placements_of_table_20) {
    pd::MasonryInput in;
    in.kind = pd::MasonryInput::Kind::Concentrated;
    in.material = "concrete_building";
    in.thickness = 1.2;
    for (const char* key : {"external", "niche", "sleeve_third", "middle", "wall_ground", "well_behind_wall"}) {
        for (bool tamped : {false, true}) {
            in.placement = key;
            in.tamped = tamped;
            const pd::StructResult r = pd::solveMasonry(builtin(), in);
            CHECK_MSG(r.ok, key);
            const pd::Drawing d = pd::drawMasonry(builtin(), in, r);
            checkViews(d);
            dump(d, std::string("masonry_") + key + (tamped ? "_tamped" : ""));
            const pd::View& s = *d.view("Разрез");
            const pd::Bounds cb = pd::shapeBounds(only(s, "charge"));
            const std::string k = key;
            if (k == "external") CHECK_NEAR(cb.y0, 1.2, 1e-9);
            if (k == "niche") CHECK_NEAR(cb.y1, 1.2, 1e-9);
            if (k == "sleeve_third") CHECK_NEAR((cb.y0 + cb.y1) / 2, 0.8, 1e-3);  // R = 2/3 H from the far face
            if (k == "middle") CHECK_NEAR((cb.y0 + cb.y1) / 2, 0.6, 1e-9);
            if (k == "wall_ground") CHECK(cb.x0 >= 1.2 - 1e-9 && cb.y0 >= -1e-9);
            if (k == "well_behind_wall") CHECK(hasDim(s, "не менее 2H = 2,4 м"));
            if (tamped && (k == "external" || k == "niche")) CHECK(s.withRole("stemming").size() == 1);
        }
    }
}

TEST(drawing_masonry_elongated_shpur_noncontact) {
    pd::MasonryInput in;
    in.kind = pd::MasonryInput::Kind::Elongated;
    in.material = "rc_concrete";
    in.thickness = 0.3;
    in.length = 2.0;
    pd::StructResult r = pd::solveMasonry(builtin(), in);
    pd::Drawing d = pd::drawMasonry(builtin(), in, r);
    checkViews(d);
    dump(d, "masonry_elongated");
    CHECK_NEAR(pd::shapeBounds(only(*d.view("План"), "charge")).width(), 2.0, 1e-9);

    in = pd::MasonryInput{};  // RPR art. 149 example: two drill blocks
    in.kind = pd::MasonryInput::Kind::Shpur;
    in.material = "brick_cement";
    in.thickness = 0.5;
    in.length = 3;
    in.shpurRows = 2;
    r = pd::solveMasonry(builtin(), in);
    CHECK(r.ok);
    d = pd::drawMasonry(builtin(), in, r);
    checkViews(d);
    dump(d, "masonry_shpur");
    const pd::View& s = *d.view("Разрез");
    const pd::Bounds cb = pd::shapeBounds(*s.withRole("charge").at(0));
    CHECK_NEAR(cb.height(), r.accepted.drill * 0.07, 1e-9);  // a column of 70 мм drill blocks
    CHECK_NEAR(cb.y0, 0.5 - r.shpurDepth, 1e-9);             // at the bottom of the shpur
    CHECK(!s.withRole("stemming").empty());
    CHECK(d.view("План")->withRole("charge").size() == 6);  // 3 shown per row, 2 rows

    in = pd::MasonryInput{};
    in.kind = pd::MasonryInput::Kind::Noncontact;
    in.material = "concrete_building";
    in.thickness = 0.6;
    in.r = 1.5;
    r = pd::solveMasonry(builtin(), in);
    d = pd::drawMasonry(builtin(), in, r);
    checkViews(d);
    dump(d, "masonry_noncontact");
    CHECK(hasDim(d.views.at(0), "r = 1,5 м"));
    CHECK(hasNote(d, "ст. 151"));
}

TEST(drawing_standard_charges_to_scale) {
    pd::Drawing d = pd::drawStandardCharge(standard("sz1"));
    dump(d, "standard_sz1");
    CHECK(hasDim(d.views.at(0), "126 мм") && hasDim(d.views.at(0), "116 мм"));
    CHECK(hasNote(d, "ждут сверки"));  // СЗ-1 is transcribed
    d = pd::drawStandardCharge(standard("kz5"));
    dump(d, "standard_kz5");
    CHECK(hasDim(*d.view("Вид сбоку"), "на ножках 618 мм"));
    d = pd::drawStandardCharge(standard("kz4"));  // sizes not printed
    CHECK(d.views.empty());

    // A cumulative charge on a slab: the open legs keep it off the surface.
    pd::MasonryInput in;
    in.kind = pd::MasonryInput::Kind::Concentrated;
    in.material = "rc_concrete";
    in.thickness = 0.4;
    const pd::StructResult r = pd::solveMasonry(builtin(), in);
    pd::ChargeMatch m;
    m.charge = &standard("kz5");
    d = pd::drawMasonry(builtin(), in, r, &m);
    checkViews(d);
    dump(d, "masonry_kz5");
    const pd::Bounds cb = pd::shapeBounds(only(*d.view("Разрез"), "charge"));
    CHECK_NEAR(cb.y0, 0.4 + 0.618 - 0.28, 1e-9);
    CHECK_NEAR(cb.height(), 0.28, 1e-9);
    CHECK(hasNote(d, "КЗ-5"));
}

TEST(drawing_failed_result_has_no_views) {
    pd::WoodInput in;
    in.kind = pd::WoodInput::Kind::Log;  // no diameter
    const pd::StructResult r = pd::solveWood(builtin(), in);
    CHECK(!r.ok);
    const pd::Drawing d = pd::drawWood(builtin(), in, r);
    CHECK(d.views.empty());
    CHECK(!d.notes.empty() && d.notes[0].rfind("Ошибка", 0) == 0);
}

TEST(drawing_svg_escapes_and_uses_points) {
    pd::Drawing d;
    d.title = "a < b & c";
    pd::View v("Вид");
    v.shapes.push_back(pd::rectShape(0, 0, 1.5, 0.5, pd::Hatch::Concrete, "element"));
    v.dims.push_back({{0, 0}, {1.5, 0}, -20, "1,5 м"});
    d.views.push_back(v);
    const std::string svg = pd::toSvg(d);
    CHECK(svg.find("a &lt; b &amp; c") != std::string::npos);
    CHECK(svg.find("url(#concrete)") != std::string::npos);
    CHECK(svg.find("1,5 м") != std::string::npos);
    // coordinates use a decimal point whatever the locale
    CHECK(svg.find("points=\"") != std::string::npos);
    const std::size_t p = svg.find("points=\"");
    CHECK(svg.substr(p, 40).find(',') != std::string::npos && svg.substr(p, 12).find('.') != std::string::npos);
}
