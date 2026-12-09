#include "pd/structure_drawing.h"

#include "pd/trace.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace pd {

using std::string;

namespace {

const double kPi = 3.14159265358979323846;

struct Units {
    double factor;
    string unit;
    int decimals;
    string fmt(double m) const { return formatNumber(m * factor, decimals) + " " + unit; }
};
const Units kCm{100, "см", 1};
const Units kM{1, "м", 2};
const Units kMm{1000, "мм", 0};

// ---- charge bodies ---------------------------------------------------------------------------

// A charge as a box (or an upright cylinder) in local axes: w along the contact face in the
// section plane, h away from the face, d along the element axis (plan and side view).
struct Body {
    double w = 0, h = 0, d = 0;
    bool cylinder = false;      // upright cylinder, w = d = diameter
    bool conventional = false;  // sizes not printed: drawn dashed with a note
    double standoff = 0;        // gap between the face and the charge (cumulative charges)
    bool legs = false;          // standoff given by the open legs (КЗ-5, КЗ-7)
};

enum class Dir { Up, Down, Left, Right };

void hdim(View& v, double x0, double x1, double y, double off, const string& text) {
    v.dims.push_back({{x0, y}, {x1, y}, off, text});
}
void vdim(View& v, double x, double y0, double y1, double off, const string& text) {
    v.dims.push_back({{x, y0}, {x, y1}, off, text});
}

Hatch chargeHatch() { return Hatch::Charge; }

// Draws the body against a face whose centre is 'face', on the side 'dir'. Returns the body's
// centre. Adds the standoff dimension and the legs when the body has them.
Pt placeBody(View& v, const Body& b, Pt face, Dir dir, const Units& u) {
    double nx = 0, ny = 0;
    switch (dir) {
        case Dir::Up: ny = 1; break;
        case Dir::Down: ny = -1; break;
        case Dir::Left: nx = -1; break;
        case Dir::Right: nx = 1; break;
    }
    const bool vertical = ny != 0;
    const double near = b.standoff, far = b.standoff + b.h;
    const Pt c{face.x + nx * (near + far) / 2, face.y + ny * (near + far) / 2};
    const double ex = vertical ? b.w : b.h, ey = vertical ? b.h : b.w;
    v.shapes.push_back(rectShape(c.x - ex / 2, c.y - ey / 2, ex, ey, chargeHatch(), "charge",
                                 b.conventional ? Stroke::Dashed : Stroke::Solid));
    if (b.standoff > 0) {
        const Pt a{face.x, face.y}, e{face.x + nx * near, face.y + ny * near};
        if (b.legs) {
            // Legs from the body's near corners to the face.
            for (int s : {-1, 1}) {
                const double tx = vertical ? s * b.w / 2 : 0, ty = vertical ? 0 : s * b.w / 2;
                v.shapes.push_back(lineShape({e.x + tx, e.y + ty}, {a.x + tx * 1.3, a.y + ty * 1.3}, Stroke::Thin, "legs"));
            }
            v.dims.push_back({vertical ? Pt{a.x + b.w * 0.9, a.y} : Pt{a.x, a.y + b.w * 0.9},
                              vertical ? Pt{a.x + b.w * 0.9, face.y + ny * far} : Pt{face.x + nx * far, a.y + b.w * 0.9}, ny > 0 || nx < 0 ? -16.0 : 16.0,
                              "на ножках " + u.fmt(far)});
        } else {
            v.dims.push_back({a, e, ny > 0 || nx < 0 ? -16.0 : 16.0, "до преграды " + u.fmt(near)});
        }
    }
    return c;
}

// Top (plan) view of a body centred at c: d along x, w along y.
void bodyPlan(View& v, const Body& b, Pt c) {
    if (b.cylinder) {
        v.shapes.push_back(circleShape(c, b.w / 2, chargeHatch(), "charge", b.conventional ? Stroke::Dashed : Stroke::Solid));
        return;
    }
    v.shapes.push_back(rectShape(c.x - b.d / 2, c.y - b.w / 2, b.d, b.w, chargeHatch(), "charge",
                                 b.conventional ? Stroke::Dashed : Stroke::Solid));
}

void addWater(View& v, double x0, double x1, double y0, double y1) {
    if (y1 <= y0 || x1 <= x0) return;
    v.shapes.insert(v.shapes.begin(), rectShape(x0, y0, x1 - x0, y1 - y0, Hatch::Water, "water", Stroke::Thin));
}

double paramSi(const Record* r, const char* key) {
    if (!r) return 0;
    const Quantity* q = r->param(key);
    if (!q) return 0;
    return q->hasV ? q->v : q->lower();
}

struct Builder {
    const Catalog& cat;
    const StructResult& r;
    const ChargeMatch* sc;
    Units u;
    Drawing d;
    double volume = 0;     // accepted charge volume, m³
    double blockH = 0;     // height of a large block: one layer of a band
    double blockW = 0;     // width of a large block

    Builder(const Catalog& c, const StructResult& res, const ChargeMatch* s, Units units) : cat(c), r(res), sc(s), u(units) {
        const Record* big = cat.charges().find("tnt_400");
        if (!big) throw CatalogError("нет записи tnt_400 в charges.json");
        blockH = big->requireParam("height").value();
        blockW = big->requireParam("width").value();
        volume = r.accepted.mass * tntVolumePerKg(cat);
    }

    bool standard() const { return sc && sc->charge && sc->charge->record; }

    // Band across a face of the given span, one layer of large blocks thick (art. 140, example 1).
    Body band(double span, double vol) const {
        Body b;
        b.w = span;
        b.h = blockH;
        b.d = span > 0 ? vol / (span * blockH) : 0;
        return b;
    }
    // Compact charge: a cube of the same volume.
    Body lump(double vol) const {
        Body b;
        b.w = b.h = b.d = std::cbrt(vol);
        return b;
    }

    Body standardBody(double span) const {
        const StandardCharge& c = *sc->charge;
        Body b;
        if (c.shape == "box" || c.shape == "tape") {
            b.w = c.length;
            b.d = c.width;
            b.h = c.height;
        } else if (c.shape == "cylinder") {
            if (c.group == "elongated") {
                b.w = c.length;
                b.h = b.d = c.diameter;
            } else {
                b.w = b.d = c.diameter;
                b.h = c.height;
                b.cylinder = true;
            }
        } else if (c.shape == "ring") {
            b.w = c.length;
            b.d = c.width;
        }
        if (b.w <= 0 || b.d <= 0 || b.h <= 0) {
            b.conventional = true;
            if (b.w <= 0) b.w = span > 0 ? std::min(span, 0.3) : 0.2;
            if (b.d <= 0) b.d = std::min(b.w, 0.2);
            if (b.h <= 0) b.h = blockH;
        }
        if (sc->effect && sc->effect->distance) {
            const Quantity& q = *sc->effect->distance;
            b.standoff = q.hasV ? q.v : q.lower();
        }
        const double legs = paramSi(c.record, "height_legs_open");
        if (legs > b.h) {
            b.standoff = legs - b.h;
            b.legs = true;
        }
        return b;
    }

    string chargeName() const {
        if (standard()) return sc->charge->record->name;
        return r.accepted.text() + " (" + formatNumber(r.accepted.mass, 3) + " кг)";
    }

    void label(View& v, Pt at, Pt to) { v.labels.push_back({at, "Заряд: " + chargeName(), true, to}); }

    void commonNotes(const string& placement, bool drill = false) {
        d.notes.push_back(placement);
        if (standard()) {
            d.notes.push_back("Табельный заряд " + sc->charge->record->name + " в масштабе по габаритам из charges.json; "
                              "он подобран по таблице действия, расчётный заряд из шашек не изображён.");
            if (!sc->text.empty()) d.notes.push_back(sc->text);
            if (sc->charge->record->status != Status::Verified && sc->charge->record->status != Status::Checked)
                d.notes.push_back("Данные заряда не сверены пользователем.");
        } else if (drill) {
            d.notes.push_back("Заряд — столбик буровых шашек (⌀30 × 70 мм) в масштабе.");
        } else {
            d.notes.push_back("Заряд показан сплошным объёмом принятых шашек (большая шашка 50×50×100 мм); укладка шашек условная.");
        }
        const int n = r.chargesPerElement * r.elements;
        if (n > 1)
            d.notes.push_back("Зарядов на элемент: " + std::to_string(r.chargesPerElement) + ", элементов: " + std::to_string(r.elements) +
                              ", всего " + formatNumber(r.acceptedTotal, 3) + " кг.");
    }
};

Drawing failed(const string& title, const StructResult& r) {
    Drawing d;
    d.title = title;
    for (const string& e : r.errors) d.notes.push_back("Ошибка: " + e);
    if (r.errors.empty()) d.notes.push_back("Нет расчёта: схема не строится.");
    return d;
}

void underwaterSection(View& v, Pt chargeCentre, double depth, const Units& u) {
    const Bounds b = v.bounds();
    const double m = std::max(b.width(), b.height()) * 0.15;
    const double level = chargeCentre.y + std::max(depth, 0.0);
    addWater(v, b.x0 - m, b.x1 + m, b.y0 - m, std::max(level, b.y1 + m * 0.5));
    if (depth > 0) {
        v.shapes.push_back(lineShape({b.x0 - m, level}, {b.x1 + m, level}, Stroke::Thin, "water_level"));
        vdim(v, b.x1 + m * 0.6, chargeCentre.y, level, -14, "глубина " + u.fmt(depth));
    }
}

}  // namespace

double tntVolumePerKg(const Catalog& catalog) {
    const Record* r = catalog.charges().find("tnt_400");
    if (!r) throw CatalogError("нет записи tnt_400 в charges.json");
    return r->requireParam("length").value() * r->requireParam("width").value() * r->requireParam("height").value() /
           r->requireParam("mass").value();
}

// ---- wood ------------------------------------------------------------------------------------

Drawing drawWood(const Catalog& catalog, const WoodInput& in, const StructResult& r, const ChargeMatch* standard) {
    using K = WoodInput::Kind;
    const string title = in.kind == K::Log ? "Дерево: бревно, контактный заряд"
                         : in.kind == K::Beam ? "Дерево: брус, контактный заряд"
                                              : "Дерево: неконтактный заряд";
    if (!r.ok) return failed(title, r);
    Builder b(catalog, r, standard, in.kind == K::Noncontact ? kM : kCm);
    b.d.title = title;
    const Units& u = b.u;

    switch (in.kind) {
        case K::Log: {
            const double D = in.diameter, R = D / 2;
            const Body body = b.standard() ? b.standardBody(D) : b.lump(b.volume);
            View s{"Разрез"};
            s.shapes.push_back(circleShape({0, 0}, R, Hatch::Wood, "element"));
            s.shapes.push_back(lineShape({-R * 1.25, 0}, {R * 1.25, 0}, Stroke::Axis));
            const Pt c = placeBody(s, body, {0, R}, Dir::Up, u);
            hdim(s, -R, R, -R, -22, "D = " + u.fmt(D));
            hdim(s, c.x - body.w / 2, c.x + body.w / 2, c.y + body.h / 2, 18, u.fmt(body.w));
            vdim(s, c.x + body.w / 2, c.y - body.h / 2, c.y + body.h / 2, -16, u.fmt(body.h));
            b.label(s, {R * 0.9, c.y + body.h}, {c.x + body.w / 2, c.y});
            if (in.underwater) underwaterSection(s, c, in.depth, u);

            View p{"План"};
            const double len = std::max(3 * D, 4 * body.d);
            p.shapes.push_back(rectShape(-len / 2, -R, len, D, Hatch::Wood, "element"));
            p.shapes.push_back(lineShape({-len / 2 - D * 0.1, 0}, {len / 2 + D * 0.1, 0}, Stroke::Axis));
            bodyPlan(p, body, {0, 0});
            vdim(p, -len / 2, -R, R, 18, "D = " + u.fmt(D));
            hdim(p, -body.d / 2, body.d / 2, -R, -22, u.fmt(body.d));
            b.d.views = {s, p};
            b.commonNotes("Заряд прикреплён к бревну вплотную, без зазора (РПР-69 ст. 132, рис. 66).");
            break;
        }
        case K::Beam: {
            const double W = in.width, H = in.thickness;
            const Body body = b.standard() ? b.standardBody(W) : b.band(W, b.volume);
            View s{"Разрез"};
            s.shapes.push_back(rectShape(-W / 2, 0, W, H, Hatch::Wood, "element"));
            const Pt c = placeBody(s, body, {0, H}, Dir::Up, u);
            hdim(s, -W / 2, W / 2, 0, -22, u.fmt(W));
            vdim(s, -W / 2, 0, H, 18, "h = " + u.fmt(H));
            vdim(s, c.x + body.w / 2, c.y - body.h / 2, c.y + body.h / 2, -16, u.fmt(body.h));
            b.label(s, {W * 0.3, c.y + body.h * 2}, {c.x + body.w / 4, c.y});
            if (in.underwater) underwaterSection(s, c, in.depth, u);

            View p{"План"};
            const double len = std::max(3 * W, 4 * body.d);
            p.shapes.push_back(rectShape(-len / 2, -W / 2, len, W, Hatch::Wood, "element"));
            bodyPlan(p, body, {0, 0});
            hdim(p, -body.d / 2, body.d / 2, -W / 2, -22, u.fmt(body.d));
            vdim(p, -len / 2, -W / 2, W / 2, 18, u.fmt(W));
            b.d.views = {s, p};
            b.commonNotes("Заряд уложен поперёк грани бруса по всей её ширине (РПР-69 ст. 133, рис. 69).");
            break;
        }
        case K::Noncontact: {
            const double D = in.diameter;
            const Body body = b.standard() ? b.standardBody(0) : b.lump(b.volume);
            View s{"Схема"};
            const bool support = in.supportLength > 0 && in.supportHeight > 0;
            const Pt c{0, 0};
            if (support) {
                const double B = in.supportLength, H = in.supportHeight;
                const double rr = in.r > 0 ? in.r : formula::noncontactRadius(B, H);
                s.shapes.push_back(rectShape(-B / 2, -H / 2, B, H, Hatch::None, "support", Stroke::Dashed));
                for (int k : {-1, 1}) s.shapes.push_back(rectShape(k * B / 2 - D / 2, -H / 2, D, H, Hatch::Wood, "element"));
                hdim(s, -B / 2, B / 2, -H / 2, -22, "B = " + u.fmt(B));
                vdim(s, -B / 2 - D / 2, -H / 2, H / 2, 18, "H = " + u.fmt(H));
                s.dims.push_back({c, {B / 2, H / 2}, 12, "r = " + u.fmt(rr)});
            } else {
                const double rr = in.r;
                s.shapes.push_back(circleShape(c, rr, Hatch::None, "zone", Stroke::Dashed));
                s.shapes.push_back(circleShape({rr, 0}, D / 2, Hatch::Wood, "element"));
                hdim(s, 0, rr, 0, -22, "r = " + u.fmt(rr));
                hdim(s, rr - D / 2, rr + D / 2, D / 2, 16, "D = " + u.fmt(D));
            }
            s.shapes.push_back(rectShape(c.x - body.w / 2, c.y - body.h / 2, body.w, body.h, chargeHatch(), "charge",
                                         body.conventional ? Stroke::Dashed : Stroke::Solid));
            b.label(s, {body.w, -body.h * 3}, {c.x + body.w / 2, c.y - body.h / 2});
            if (in.underwater) underwaterSection(s, c, in.depth, u);
            b.d.views = {s};
            b.commonNotes(support ? "Заряд в центре опоры; r до оси наиболее удалённого элемента (РПР-69 ст. 137, рис. 74; Практикум)."
                                  : "Заряд по возможности в центре группы элементов; r до оси наиболее удалённого (РПР-69 ст. 137, рис. 74).");
            break;
        }
    }
    return b.d;
}

// ---- steel -----------------------------------------------------------------------------------

namespace {

// Mass of one sheet by (22) or (23), grams: shares of a figured charge.
double sheetGrams(double h, double F) {
    const double hc = h * 100, Fc = F * 1e4;
    return hc <= 2 + 1e-9 ? formula::f22SteelThin(Fc) : formula::f23SteelThick(hc, Fc);
}

void steelWater(View& v, WaterSteel w, double x0, double x1, double yTop, double yBottom, double t) {
    switch (w) {
        case WaterSteel::None: return;
        case WaterSteel::BothSides:
            addWater(v, x0, x1, yTop, yTop + t);
            addWater(v, x0, x1, yBottom - t, yBottom);
            break;
        case WaterSteel::ChargeSide: addWater(v, x0, x1, yTop, yTop + t); break;
        case WaterSteel::OppositeSide: addWater(v, x0, x1, yBottom - t, yBottom); break;
        case WaterSteel::WoodenBar: {
            addWater(v, x0, x1, yTop, yTop + t);
            const double bw = (x1 - x0) * 0.3, bh = t * 0.3;
            v.shapes.push_back(rectShape((x0 + x1) / 2 - bw / 2, yBottom - bh, bw, bh, Hatch::Wood, "support", Stroke::Dashed));
            v.labels.push_back({{x1, yBottom - bh}, "брусок или пустая коробка (размер условный)", false, {}});
            break;
        }
    }
}

const char* waterNote(WaterSteel w) {
    switch (w) {
        case WaterSteel::None: return "";
        case WaterSteel::BothSides: return "Вода с обеих сторон (РПР-69 ст. 145, рис. 86, а).";
        case WaterSteel::ChargeSide: return "Вода со стороны заряда (РПР-69 ст. 145, рис. 86, б).";
        case WaterSteel::OppositeSide: return "Вода с противоположной стороны (РПР-69 ст. 145, рис. 86, в).";
        case WaterSteel::WoodenBar: return "Брусок или пустая коробка с обратной стороны (РПР-69 ст. 145, рис. 86, г).";
    }
    return "";
}

// Rod charge: covers the diameter, height at least 2,5 D (art. 143), otherwise compact.
Body rodBody(double vol, double D) {
    Body b;
    const double edge = std::cbrt(vol);
    b.h = std::max(2.5 * D, edge);
    b.w = std::max(D, std::sqrt(vol / b.h));
    b.d = vol / (b.w * b.h);
    return b;
}

}  // namespace

Drawing drawSteel(const Catalog& catalog, const SteelInput& in, const StructResult& r, const ChargeMatch* standard) {
    using K = SteelInput::Kind;
    const string title = in.kind == K::Sheet     ? "Сталь: лист"
                         : in.kind == K::Figured ? (in.concentrated ? "Сталь: балка, сосредоточенный заряд" : "Сталь: балка, фигурный заряд")
                         : in.kind == K::Pipe    ? "Сталь: труба (пустотелая колонна)"
                         : in.kind == K::Rod     ? "Сталь: стержень"
                                                 : "Сталь: трос, парные заряды";
    if (!r.ok) return failed(title, r);
    Builder b(catalog, r, standard, kCm);
    b.d.title = title;
    const Units& u = b.u;
    const char* wnote = waterNote(in.water);

    switch (in.kind) {
        case K::Sheet: {
            const double W = in.width, h = in.thickness;
            const Body body = b.standard() ? b.standardBody(W) : b.band(W, b.volume);
            View s{"Разрез"};
            s.shapes.push_back(rectShape(-W / 2, 0, W, h, Hatch::Steel, "element"));
            const Pt c = placeBody(s, body, {0, h}, Dir::Up, u);
            hdim(s, -W / 2, W / 2, 0, -22, u.fmt(W));
            vdim(s, -W / 2, 0, h, 18, "h = " + u.fmt(h));
            vdim(s, c.x + body.w / 2, c.y - body.h / 2, c.y + body.h / 2, -16, u.fmt(body.h));
            b.label(s, {W * 0.2, c.y + body.h * 2.5}, {c.x, c.y + body.h / 2});
            steelWater(s, in.water, -W * 0.65, W * 0.65, h, 0, std::max(3 * (body.h + body.standoff), 0.25 * W));

            View p{"План"};
            const double len = std::max(0.6 * W, 4 * body.d);
            p.shapes.push_back(rectShape(-W / 2, -len / 2, W, len, Hatch::Steel, "element"));
            p.shapes.push_back(rectShape(-body.w / 2, -body.d / 2, body.w, body.d, chargeHatch(), "charge",
                                         body.conventional ? Stroke::Dashed : Stroke::Solid));
            hdim(p, -W / 2, W / 2, -len / 2, -22, u.fmt(W));
            vdim(p, W / 2, -body.d / 2, body.d / 2, -16, u.fmt(body.d));
            b.d.views = {s, p};
            b.commonNotes("Удлинённый заряд перекрывает лист по всей ширине; для пробоины — на её длину (РПР-69 ст. 140, рис. 76).");
            break;
        }
        case K::Figured: {
            const SteelPart *top = nullptr, *web = nullptr, *bottom = nullptr;
            double gTop = 0, gWeb = 0, gBottom = 0, gAll = 0;
            bool angles = false;
            for (const SteelPart& p : in.parts) {
                const double g = sheetGrams(p.thickness, p.area);
                gAll += g;
                switch (p.role) {
                    case SteelPart::Role::TopFlange: top = &p; gTop += g; break;
                    case SteelPart::Role::TopAngles: gTop += g; angles = true; break;
                    case SteelPart::Role::Web: web = &p; gWeb += g; break;
                    case SteelPart::Role::BottomAngles: gBottom += g; angles = true; break;
                    case SteelPart::Role::BottomFlange: bottom = &p; gBottom += g; break;
                    case SteelPart::Role::Other: break;
                }
            }
            if (top && web && bottom && gTop + gWeb + gBottom > gAll - 1e-9) {
                const double tft = top->thickness, bft = top->area / top->thickness;
                const double tfb = bottom->thickness, bfb = bottom->area / bottom->thickness;
                const double tw = web->thickness, hw = web->area / web->thickness;
                const double yTop = tfb + hw + tft;
                View s{"Разрез"};
                s.shapes.push_back(rectShape(-bfb / 2, 0, bfb, tfb, Hatch::Steel, "element"));
                s.shapes.push_back(rectShape(-tw / 2, tfb, tw, hw, Hatch::Steel, "element"));
                s.shapes.push_back(rectShape(-bft / 2, tfb + hw, bft, tft, Hatch::Steel, "element"));
                hdim(s, -bfb / 2, bfb / 2, 0, -40, u.fmt(bfb));
                hdim(s, -bft / 2, bft / 2, yTop, 40, u.fmt(bft));
                vdim(s, -std::max(bft, bfb) / 2, 0, yTop, 30, u.fmt(yTop));
                View side{"Вид сбоку"};
                if (!in.concentrated) {
                    const Body bt = b.band(bft, b.volume * gTop / gAll);
                    const Body bb = b.band(bfb, b.volume * gBottom / gAll);
                    const Body bw = b.band(hw, b.volume * gWeb / gAll);
                    placeBody(s, bt, {0, yTop}, Dir::Up, u);
                    placeBody(s, bb, {0, 0}, Dir::Down, u);
                    const Pt cw = placeBody(s, bw, {tw / 2, tfb + hw / 2}, Dir::Right, u);
                    b.label(s, {bft / 2, yTop + bt.h * 3}, {0, yTop + bt.h / 2});
                    (void)cw;
                    const double len = 2.5 * (bt.d + bb.d) + bw.d;
                    const double x0 = -len / 2;
                    side.shapes.push_back(rectShape(x0, 0, len, tfb, Hatch::Steel, "element"));
                    side.shapes.push_back(rectShape(x0, tfb, len, hw, Hatch::None, "element", Stroke::Thin));
                    side.shapes.push_back(rectShape(x0, tfb + hw, len, tft, Hatch::Steel, "element"));
                    const double xt = -(bt.d + bb.d) / 2;
                    side.shapes.push_back(rectShape(xt, yTop, bt.d, bt.h, chargeHatch(), "charge"));
                    side.shapes.push_back(rectShape(xt + bt.d, -bb.h, bb.d, bb.h, chargeHatch(), "charge"));
                    side.shapes.push_back(rectShape(xt + (bt.d + bb.d) / 2 - bw.d / 2, tfb, bw.d, hw, chargeHatch(), "charge", Stroke::Dashed));
                    hdim(side, xt, xt + bt.d, yTop + bt.h, 18, u.fmt(bt.d));
                    hdim(side, xt + bt.d, xt + bt.d + bb.d, -bb.h, -18, u.fmt(bb.d));
                    b.d.views = {s, side};
                    b.commonNotes("Части заряда охватывают сечение; части, действующие навстречу, смещены вдоль балки "
                                  "(РПР-69 ст. 141, рис. 77). Соединительные шашки не показаны.");
                    b.d.notes.push_back("Объём каждой части пропорционален её расчётной массе; часть у стенки (пунктир) — с ближней стороны.");
                    if (angles) b.d.notes.push_back("Заряды на поясные уголки показаны в составе частей на поясах.");
                } else {
                    const double cw = std::max((std::min(bft, bfb) - tw) / 2, b.blockW);
                    Body body;
                    if (b.standard()) {
                        body = b.standardBody(cw);
                    } else {
                        body.w = cw;
                        body.h = hw;
                        body.d = b.volume / (cw * hw);
                    }
                    const double bwX = body.w, bwY = std::min(body.h, hw);
                    s.shapes.push_back(rectShape(tw / 2, tfb + (hw - bwY) / 2, bwX, bwY, chargeHatch(), "charge",
                                                 body.conventional ? Stroke::Dashed : Stroke::Solid));
                    b.label(s, {bft / 2, yTop + tft * 4}, {tw / 2 + bwX / 2, tfb + hw / 2});
                    const double len = std::max(4 * body.d, 3 * yTop);
                    side.shapes.push_back(rectShape(-len / 2, 0, len, tfb, Hatch::Steel, "element"));
                    side.shapes.push_back(rectShape(-len / 2, tfb, len, hw, Hatch::None, "element", Stroke::Thin));
                    side.shapes.push_back(rectShape(-len / 2, tfb + hw, len, tft, Hatch::Steel, "element"));
                    side.shapes.push_back(rectShape(-body.d / 2, tfb + (hw - bwY) / 2, body.d, bwY, chargeHatch(), "charge"));
                    hdim(side, -body.d / 2, body.d / 2, 0, -18, u.fmt(body.d));
                    b.d.views = {s, side};
                    b.commonNotes("Сосредоточенный заряд во внутреннем углу между полками и стенкой (РПР-69 ст. 141, рис. 79).");
                }
                steelWater(s, in.water, -std::max(bft, bfb), std::max(bft, bfb), yTop, 0, yTop * 0.6);
            } else {
                // Parts without roles: each part as a separate plate with its band.
                View s{"Части сечения"};
                double y = 0;
                for (const SteelPart& p : in.parts) {
                    const double w = p.area / p.thickness;
                    const Body bp = b.band(w, b.volume * sheetGrams(p.thickness, p.area) / gAll);
                    s.shapes.push_back(rectShape(-w / 2, y, w, p.thickness, Hatch::Steel, "element"));
                    placeBody(s, bp, {0, y + p.thickness}, Dir::Up, u);
                    s.labels.push_back({{w / 2, y + p.thickness}, p.name + ": " + u.fmt(w) + " × " + u.fmt(p.thickness), false, {}});
                    y += p.thickness + bp.h + 0.06;
                }
                b.d.views = {s};
                b.commonNotes("Каждая часть рассчитана как лист (РПР-69 ст. 141); взаимное расположение частей не задано, они показаны раздельно.");
                if (in.concentrated)
                    b.d.notes.push_back("Сосредоточенный заряд размещается во внутренних углах и полостях (рис. 79): задайте пояса и стенку.");
            }
            if (b.standard()) b.d.notes.push_back("Табельный заряд на фигурной балке не рисуется: показаны шашки.");
            break;
        }
        case K::Pipe: {
            const double D = in.diameter, Ro = D / 2, Ri = Ro - in.wall;
            View s{"Разрез"};
            if (in.water == WaterSteel::OppositeSide || in.water == WaterSteel::BothSides)
                s.shapes.push_back(circleShape({0, 0}, Ri, Hatch::Water, "water", Stroke::Thin));
            s.shapes.push_back(ringSector({0, 0}, Ri, Ro, 0, 360, Hatch::Steel, "element"));
            View side{"Вид сбоку"};
            double depth = 0, t = 0;
            Pt c{0, Ro};
            Body body;
            if (b.standard()) {
                body = b.standardBody(D);
                c = placeBody(s, body, {0, Ro}, Dir::Up, u);
                depth = body.d;
                t = body.h;
            } else {
                t = b.blockH;
                const double arc = 0.75 * 2 * kPi * (Ro + t / 2);
                depth = b.volume / (arc * t);
                s.shapes.push_back(ringSector({0, 0}, Ro, Ro + t, -45, 225, chargeHatch(), "charge"));
                s.labels.push_back({{-Ro * 1.6, -Ro * 1.15}, "3/4 окружности", false, {}});
            }
            hdim(s, -Ro, Ro, -Ro - t, -22, "D = " + u.fmt(D));
            s.dims.push_back({{Ri, 0}, {Ro, 0}, 10, "a = " + u.fmt(in.wall)});
            b.label(s, {Ro * 0.6, Ro + t * 3}, {0, Ro + t / 2});
            if (in.water == WaterSteel::ChargeSide || in.water == WaterSteel::BothSides) {
                const double m = Ro * 0.8 + t;
                addWater(s, -Ro - m, Ro + m, -Ro - m, Ro + m);
            }
            const double len = std::max(3 * D, 4 * depth);
            side.shapes.push_back(rectShape(-len / 2, -Ro, len, D, Hatch::Steel, "element"));
            side.shapes.push_back(lineShape({-len / 2 - D * 0.1, 0}, {len / 2 + D * 0.1, 0}, Stroke::Axis));
            if (b.standard())
                side.shapes.push_back(rectShape(-depth / 2, Ro + body.standoff, depth, t, chargeHatch(), "charge",
                                                body.conventional ? Stroke::Dashed : Stroke::Solid));
            else
                side.shapes.push_back(rectShape(-depth / 2, -Ro - t, depth, D + 2 * t, chargeHatch(), "charge"));
            hdim(side, -depth / 2, depth / 2, Ro + t, 18, u.fmt(depth));
            b.d.views = {s, side};
            b.commonNotes("Заряд снаружи охватывает трубу не менее чем на 3/4 окружности (РПР-69 ст. 142, рис. 82).");
            break;
        }
        case K::Rod:
        case K::Cable: {
            const double D = in.diameter, R = D / 2;
            const Body body = b.standard() ? b.standardBody(D) : rodBody(b.volume, D);
            View s{"Разрез"};
            s.shapes.push_back(circleShape({0, 0}, R, Hatch::Steel, "element"));
            const Pt c = placeBody(s, body, {0, R}, Dir::Up, u);
            if (in.kind == K::Cable) placeBody(s, body, {0, -R}, Dir::Down, u);
            hdim(s, -R, R, 0, in.kind == K::Cable ? 0 : -22, "D = " + u.fmt(D));
            hdim(s, c.x - body.w / 2, c.x + body.w / 2, c.y + body.h / 2, 18, u.fmt(body.w));
            vdim(s, c.x + body.w / 2, c.y - body.h / 2, c.y + body.h / 2, -16, u.fmt(body.h));
            b.label(s, {body.w, c.y + body.h}, {c.x + body.w / 2, c.y});
            if (in.water != WaterSteel::None) {
                const double m = body.h + body.standoff + R;
                addWater(s, -m - body.w, m + body.w, -m - R, m + R);
            }
            View side{"Вид сбоку"};
            const double len = std::max(10 * D, 5 * body.d);
            side.shapes.push_back(rectShape(-len / 2, -R, len, D, Hatch::Steel, "element"));
            if (in.kind == K::Rod) {
                side.shapes.push_back(rectShape(-body.d / 2, R + body.standoff, body.d, body.h, chargeHatch(), "charge",
                                                body.conventional ? Stroke::Dashed : Stroke::Solid));
                hdim(side, -body.d / 2, body.d / 2, R + body.standoff + body.h, 18, u.fmt(body.d));
                b.d.views = {s, side};
                b.commonNotes("Заряд перекрывает весь диаметр стержня, высота не менее 2,5 диаметра (РПР-69 ст. 143).");
            } else {
                side.shapes.push_back(rectShape(-body.d, R + body.standoff, body.d, body.h, chargeHatch(), "charge"));
                side.shapes.push_back(rectShape(0, -R - body.standoff - body.h, body.d, body.h, chargeHatch(), "charge"));
                hdim(side, -body.d, 0, R + body.standoff + body.h, 18, u.fmt(body.d));
                b.d.views = {s, side};
                b.commonNotes("Два заряда с противоположных сторон троса со сдвигом, взрываются одновременно от ДШ (РПР-69 ст. 144, рис. 84).");
                b.d.notes.push_back("Величина сдвига в книге не задана: показан сдвиг на длину заряда.");
            }
            break;
        }
    }
    if (*wnote) b.d.notes.push_back(wnote);
    return b.d;
}

// ---- masonry, concrete, reinforced concrete --------------------------------------------------

namespace {

Hatch masonryHatch(const string& m) {
    if (m.compare(0, 5, "brick") == 0) return Hatch::Brick;
    if (m.compare(0, 5, "stone") == 0) return Hatch::Stone;
    if (m.compare(0, 3, "rc_") == 0) return Hatch::ReinforcedConcrete;
    return Hatch::Concrete;
}

// Plan of a row of charges along a length L (x), first at 'first' from the end, step 'a'.
// Long rows are drawn with a break: the first three charges and the last one.
void rowPlan(View& p, const Body& body, double L, double first, double a, int n, double y0, double y1, Hatch h, const Units& u) {
    const double yc = (y0 + y1) / 2;
    auto at = [&](int i) { return std::min(first + a * i, L - body.d / 2); };
    if (n <= 6) {
        p.shapes.push_back(rectShape(0, y0, L, y1 - y0, h, "element"));
        for (int i = 0; i < n; ++i) bodyPlan(p, body, {at(i), yc});
        hdim(p, 0, L, y0, -40, "L = " + u.fmt(L));
    } else {
        const double cut = first + 2 * a + a * 0.6;  // after the third charge
        const double tail = a + first;               // shown before the far end
        const double gap = a * 0.5;
        const double shift = (L - tail) - (cut + gap);  // the far part moves left by this
        p.shapes.push_back(rectShape(0, y0, cut, y1 - y0, h, "element"));
        p.shapes.push_back(rectShape(cut + gap, y0, tail, y1 - y0, h, "element"));
        for (int i = 0; i < 3; ++i) bodyPlan(p, body, {at(i), yc});
        bodyPlan(p, body, {at(n - 1) - shift, yc});
        for (double x : {cut, cut + gap}) p.shapes.push_back(lineShape({x, y0 - (y1 - y0) * 0.1}, {x, y1 + (y1 - y0) * 0.1}, Stroke::Thin, "break"));
        p.labels.push_back({{cut, y1 + (y1 - y0) * 0.25}, "… всего " + std::to_string(n), false, {}});
        p.dims.push_back({{0, y0}, {cut + gap + tail, y0}, -40, "L = " + u.fmt(L)});
    }
    hdim(p, 0, at(0), y1, 18, u.fmt(first));
    if (n > 1) hdim(p, at(0), at(1), y1, 18, u.fmt(a));
}

}  // namespace

Drawing drawMasonry(const Catalog& catalog, const MasonryInput& in, const StructResult& r, const ChargeMatch* standard) {
    using K = MasonryInput::Kind;
    const string title = in.kind == K::Concentrated ? "Кладка, бетон: сосредоточенный контактный заряд"
                         : in.kind == K::Elongated  ? "Кладка, бетон: удлинённый заряд"
                         : in.kind == K::Shpur      ? "Кладка, бетон: шпуровые заряды"
                                                    : "Кладка, бетон: неконтактный заряд";
    if (!r.ok) return failed(title, r);
    Builder b(catalog, r, standard, kM);
    b.d.title = title;
    const Units& u = b.u;
    const double H = in.thickness;
    const Hatch mat = masonryHatch(in.material);
    const bool rc = in.material.compare(0, 3, "rc_") == 0;

    switch (in.kind) {
        case K::Concentrated:
        case K::Elongated: {
            const bool elongated = in.kind == K::Elongated;
            Body body;
            if (b.standard()) {
                body = b.standardBody(elongated ? in.length : 0);
            } else if (elongated) {
                const double side = std::sqrt(b.volume / in.length);
                body.w = body.h = side;
                body.d = in.length;
            } else {
                body = b.lump(b.volume);
            }
            const double R = r.radius > 0 ? r.radius : H;
            const string& key = in.placement;
            View s{"Разрез"};
            Pt c;
            if (key == "wall_ground" || key == "well_behind_wall") {
                // Vertical wall of thickness H (x), charge against its face (Table 20 schemes).
                const bool well = key == "well_behind_wall";
                const double ground = well ? 2 * H + body.w + 0.3 * H : 0;
                const double top = ground + 1.5 * H;
                const double foot = -0.6 * H;
                if (well) {
                    s.shapes.push_back(rectShape(H, foot, 2.5 * H, ground - foot, Hatch::Ground, "ground"));
                } else {
                    s.shapes.push_back(rectShape(H, foot, 2.5 * H, -foot, Hatch::Ground, "ground"));
                }
                s.shapes.push_back(rectShape(0, foot, H, top - foot, mat, "element"));
                const double yc = well ? ground - 2 * H - body.w / 2 : body.w / 2;
                if (well)
                    s.shapes.push_back(rectShape(H, yc + body.w / 2, body.h, ground - yc - body.w / 2, Hatch::None, "well", Stroke::Dashed));
                c = placeBody(s, body, {H, yc}, Dir::Right, u);
                hdim(s, 0, H, top, 18, "H = " + u.fmt(H));
                hdim(s, 0, H, yc, -14, "R = " + u.fmt(R));
                if (well) vdim(s, H + 2.5 * H, yc, ground, -16, "не менее 2H = " + u.fmt(2 * H));
                b.label(s, {H + 1.2 * H, (well ? ground : 0) + 0.8 * H}, {c.x + body.h / 2, c.y});
                b.d.notes.push_back("Высота стены и грунт показаны условно.");
            } else {
                const double W = in.width > 0 ? in.width : std::max(2 * H, body.w * 4);
                s.shapes.push_back(rectShape(-W / 2, 0, W, H, mat, "element"));
                if (in.width > 0) hdim(s, -W / 2, W / 2, 0, -22, u.fmt(W));
                vdim(s, -W / 2, 0, H, 18, "H = " + u.fmt(H));
                if (key == "external" || key == "niche") {
                    const bool niche = key == "niche";
                    if (in.tamped) {
                        const double tw = body.w + 2 * R, th = body.h + R;
                        s.shapes.push_back(rectShape(-tw / 2, H, tw, niche ? R : th, Hatch::Stemming, "stemming", Stroke::Thin));
                        vdim(s, tw / 2, niche ? H : H + body.h, niche ? H + R : H + th, -14, "забивка ≥ R");
                    }
                    c = placeBody(s, body, {0, niche ? H - body.h : H}, Dir::Up, u);
                } else {
                    // Charge inside: its centre at R from the far face (Table 20).
                    const double yc = R;
                    const double top = yc + body.h / 2;
                    s.shapes.push_back(rectShape(-body.w / 2, top, body.w, H - top, in.tamped ? Hatch::Stemming : Hatch::None,
                                                 in.tamped ? "stemming" : "channel", in.tamped ? Stroke::Thin : Stroke::Dashed));
                    c = placeBody(s, body, {0, yc - body.h / 2}, Dir::Up, u);
                }
                vdim(s, W / 2, 0, std::min(R, H), -16, "R = " + u.fmt(R));
                b.label(s, {W * 0.25, H + body.h * 3 + (in.tamped ? R : 0)}, {c.x + body.w / 2, c.y});
                if (in.underwater) underwaterSection(s, c, in.depth, u);

                View p{"План"};
                if (elongated) {
                    const double B = std::max(2 * H, body.w * 6);
                    p.shapes.push_back(rectShape(0, -B / 2, in.length, B, mat, "element"));
                    p.shapes.push_back(rectShape(0, -body.w / 2, in.length, body.w, chargeHatch(), "charge",
                                                 body.conventional ? Stroke::Dashed : Stroke::Solid));
                    hdim(p, 0, in.length, -B / 2, -22, "l = " + u.fmt(in.length));
                } else if (in.length > 0 && r.spacing > 0) {
                    rowPlan(p, body, in.length, R, r.spacing, r.chargesPerElement, -W / 2, W / 2, mat, u);
                } else {
                    p.shapes.push_back(rectShape(-W / 2, -W / 2, W, W, mat, "element"));
                    bodyPlan(p, body, {0, 0});
                    if (in.hole || in.lining) {
                        p.shapes.push_back(circleShape({0, 0}, H, Hatch::None, "zone", Stroke::Dashed));
                        p.labels.push_back({{H * 0.7, H * 0.8}, "пробоина ≈ 2H", false, {}});
                    }
                    if (in.width > 0) hdim(p, -W / 2, W / 2, -W / 2, -22, u.fmt(W));
                }
                b.d.views = {s, p};
            }
            if (b.d.views.empty()) b.d.views = {s};
            b.commonNotes(elongated ? "Удлинённый заряд по длине l (РПР-69 ст. 148, рис. 90); расположение по табл. 20."
                                    : "Сосредоточенный заряд (РПР-69 ст. 147, рис. 89); расположение и R по табл. 20.");
            if (!elongated && in.length > 0)
                b.d.notes.push_back("Шаг зарядов ≈ 2R, от торца ≈ R (Практикум, листы 39–40).");
            if (in.tamped && (key == "external" || key == "niche"))
                b.d.notes.push_back("Слой забивки (грунт, мешки с землёй) не меньше R (РПР-69 табл. 20, примечание); форма условная.");
            if (in.hole || in.lining) b.d.notes.push_back("Диаметр пробоины около двух толщин (РПР-69 ст. 147, сноска).");
            if (rc && in.underwater) b.d.notes.push_back("Железобетон под водой: заряд ×1,5 (РПР-69 ст. 152).");
            break;
        }
        case K::Shpur: {
            const Record* drillRec = catalog.charges().find("tnt_75");
            if (!drillRec) throw CatalogError("нет записи tnt_75 в charges.json");
            const double dd = drillRec->requireParam("diameter").value(), dl = drillRec->requireParam("length").value();
            const double h = r.shpurDepth, a = r.spacing > 0 ? r.spacing : h;
            const double column = r.accepted.drill * dl;
            const int shown = std::min(r.perRow, 3);
            const double W = std::max(a * (shown + 1), 2 * H);
            View s{"Разрез"};
            s.shapes.push_back(rectShape(-W / 2, 0, W, H, mat, "element"));
            const double x0 = -a * (shown - 1) / 2;
            for (int i = 0; i < shown; ++i) {
                const double x = x0 + i * a;
                const double bottom = H - h, top = std::min(bottom + column, H);
                s.shapes.push_back(rectShape(x - dd / 2, bottom, dd, top - bottom, chargeHatch(), "charge"));
                if (top < H) s.shapes.push_back(rectShape(x - dd / 2, top, dd, H - top, Hatch::Stemming, "stemming", Stroke::Thin));
            }
            vdim(s, -W / 2, 0, H, 18, "H = " + u.fmt(H));
            vdim(s, x0 + (shown - 1) * a + dd / 2, H - h, H, -14, "h = " + u.fmt(h));
            if (shown > 1) hdim(s, x0, x0 + a, H, 18, "a = " + u.fmt(a));
            vdim(s, x0 - dd / 2, H - h, H - h + std::min(column, h), 14, u.fmt(column));
            s.labels.push_back({{x0 + a * 0.4, H - h * 0.35}, "забивка", true, {x0, H - h * 0.2}});
            b.label(s, {x0 + a * 0.4, H - h - H * 0.25}, {x0, H - h + column / 2});
            if (in.underwater) underwaterSection(s, {x0, H - h}, in.depth, u);

            View p{"План"};
            const int rowsShown = std::min(r.rows, 3);
            const double L = in.length > 0 ? in.length : a * r.perRow;
            const double Bp = a * (rowsShown + 1);
            p.shapes.push_back(rectShape(0, 0, std::min(L, a * (shown + 1)), Bp, mat, "element"));
            for (int j = 0; j < rowsShown; ++j)
                for (int i = 0; i < shown; ++i)
                    p.shapes.push_back(circleShape({a * (i + 1), a * (j + 1)}, dd / 2, chargeHatch(), "charge"));
            if (shown > 1) hdim(p, a, 2 * a, 0, -22, "a ≈ h = " + u.fmt(a));
            if (r.perRow > shown || r.rows > rowsShown)
                p.labels.push_back({{a * shown, Bp}, "… всего " + std::to_string(r.perRow) + " × " + std::to_string(r.rows), false, {}});
            b.d.views = {s, p};
            b.commonNotes("Шпуровой заряд в глубине шпура, выше — забивка (РПР-69 ст. 149, рис. 91); шаг ≈ h (Практикум, листы 39–40).", true);
            b.d.notes.push_back("Диаметр шпура показан равным диаметру буровой шашки (30 мм); по книге он такой, чтобы заряд занимал около половины глубины.");
            if (column > h * 0.6)
                b.d.notes.push_back("Заряд занимает больше половины глубины шпура: нужен шпур большего диаметра (до 7,5 см) или порошкообразное ВВ.");
            break;
        }
        case K::Noncontact: {
            const Body body = b.standard() ? b.standardBody(0) : b.lump(b.volume);
            const double W = in.width > 0 ? in.width : H;
            View s{"Разрез"};
            s.shapes.push_back(rectShape(-W / 2, -H / 2, W, H, mat, "element"));
            s.shapes.push_back(lineShape({0, -H * 0.75}, {0, H * 0.75}, Stroke::Axis));
            const Pt c{-in.r, 0};
            s.shapes.push_back(rectShape(c.x - body.w / 2, c.y - body.h / 2, body.w, body.h, chargeHatch(), "charge",
                                         body.conventional ? Stroke::Dashed : Stroke::Solid));
            hdim(s, c.x, 0, -H / 2, -30, "r = " + u.fmt(in.r));
            hdim(s, -W / 2, W / 2, H / 2, 18, u.fmt(W));
            vdim(s, W / 2, -H / 2, H / 2, -16, "h = " + u.fmt(H));
            b.label(s, {c.x, body.h * 3}, {c.x, c.y + body.h / 2});
            if (in.underwater) underwaterSection(s, c, in.depth, u);
            b.d.views = {s};
            b.commonNotes("Неконтактный заряд на расстоянии r от оси элемента (РПР-69 ст. 151, формула (29)).");
            break;
        }
    }
    return b.d;
}

// ---- a standard charge alone -----------------------------------------------------------------

Drawing drawStandardCharge(const StandardCharge& c) {
    Drawing d;
    const string name = c.record ? c.record->name : "?";
    d.title = "Табельный заряд " + name;
    const Units& u = kMm;
    View top{"Вид сверху"}, side{"Вид сбоку"};
    const bool printed = (c.length > 0 && c.width > 0) || c.diameter > 0;
    if (!printed) {
        d.notes.push_back("Габариты в книгах не напечатаны: заряд не рисуется.");
        return d;
    }
    if (c.shape == "cylinder") {
        const double D = c.diameter;
        if (c.group == "elongated") {
            const double L = c.length;
            top.shapes.push_back(rectShape(0, -D / 2, L, D, Hatch::Charge, "charge"));
            hdim(top, 0, L, -D / 2, -22, u.fmt(L));
            side.shapes.push_back(circleShape({0, 0}, D / 2, Hatch::Charge, "charge"));
            hdim(side, -D / 2, D / 2, -D / 2, -22, "⌀ " + u.fmt(D));
        } else {
            top.shapes.push_back(circleShape({0, 0}, D / 2, Hatch::Charge, "charge"));
            hdim(top, -D / 2, D / 2, -D / 2, -22, "⌀ " + u.fmt(D));
            side.shapes.push_back(rectShape(-D / 2, 0, D, c.height, Hatch::Charge, "charge"));
            hdim(side, -D / 2, D / 2, 0, -22, "⌀ " + u.fmt(D));
            vdim(side, D / 2, 0, c.height, -16, u.fmt(c.height));
            const double legs = paramSi(c.record, "height_legs_open");
            if (legs > c.height) {
                side.shapes.push_back(lineShape({-D / 2, 0}, {-D * 0.65, -(legs - c.height)}, Stroke::Thin, "legs"));
                side.shapes.push_back(lineShape({D / 2, 0}, {D * 0.65, -(legs - c.height)}, Stroke::Thin, "legs"));
                vdim(side, -D * 0.65, -(legs - c.height), c.height, 22, "на ножках " + u.fmt(legs));
            }
        }
    } else {
        const double L = c.length, W = c.width, H = c.height;
        top.shapes.push_back(rectShape(0, 0, L, W, Hatch::Charge, "charge"));
        hdim(top, 0, L, 0, -22, u.fmt(L));
        vdim(top, 0, 0, W, 18, u.fmt(W));
        if (H > 0) {
            side.shapes.push_back(rectShape(0, 0, L, H, Hatch::Charge, "charge"));
            hdim(side, 0, L, 0, -22, u.fmt(L));
            vdim(side, L, 0, H, -16, u.fmt(H));
        }
        if (c.shape == "ring") d.notes.push_back("Кольцевой заряд: показаны габариты в плане, форма условная.");
    }
    d.views.push_back(top);
    if (!side.shapes.empty()) d.views.push_back(side);
    if (c.record && c.record->status == Status::Transcribed) d.notes.push_back("Размеры переписаны со скана РПР-69 и ждут сверки.");
    d.notes.push_back("Масштаб по габаритам из charges.json; детали корпуса не показаны.");
    return d;
}

}  // namespace pd
