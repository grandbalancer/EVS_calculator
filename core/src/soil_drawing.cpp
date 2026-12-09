#include "pd/soil_drawing.h"

#include "pd/structure_drawing.h"  // tntVolumePerKg
#include "pd/trace.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace pd {

using std::string;

namespace {

string m(double v) { return formatNumber(v, 2) + " м"; }

Drawing failed(const string& title, const SoilResult& r) {
    Drawing d;
    d.title = title;
    for (const string& e : r.errors) d.notes.push_back("Ошибка: " + e);
    if (r.errors.empty()) d.notes.push_back("Нет расчёта: схема не строится.");
    return d;
}

// Side of the charge body in the section: a cube of the accepted (or computed) concentrated charge,
// or the square cross-section of 1 м of an elongated charge.
double chargeSide(const Catalog& c, const SoilResult& r, bool elongated) {
    const double v = tntVolumePerKg(c);
    if (elongated) return std::sqrt(r.charge * v);
    return std::cbrt((r.accepted.mass > 0 ? r.accepted.mass : r.charge) * v);
}

// Ground below the surface with the visible crater cut out: a parabola of radius r and depth p
// (a V for an elongated external charge, art. 163).
Shape groundWithCrater(double W, double D, double r, double p, bool vShape) {
    Shape s;
    s.kind = Shape::Kind::Polygon;
    s.hatch = Hatch::Ground;
    s.role = "ground";
    s.pts = {{-W, -D}, {W, -D}, {W, 0}};
    if (r > 0 && p > 0) {
        const int k = 24;
        for (int i = 0; i <= k; ++i) {
            const double x = r - 2 * r * i / k;
            const double y = vShape ? -p * (1 - std::fabs(x) / r) : -p * (1 - (x / r) * (x / r));
            s.pts.push_back({x, y});
        }
    }
    s.pts.push_back({-W, 0});
    return s;
}

// Bank of thrown-out soil from the crater edge r to l, highest (t) near the edge. Shape conventional.
void banks(View& v, double r, double l, double t) {
    if (t <= 0 || l <= r) return;
    for (int sgn : {-1, 1}) {
        Shape s;
        s.kind = Shape::Kind::Polygon;
        s.hatch = Hatch::Stemming;
        s.role = "bank";
        s.stroke = Stroke::Thin;
        s.pts = {{sgn * r, 0}, {sgn * (r + 0.12 * (l - r)), t}, {sgn * l, 0}};
        v.shapes.push_back(s);
    }
}

void addCharge(View& v, Pt c, double side) {
    v.shapes.push_back(rectShape(c.x - side / 2, c.y - side / 2, side, side, Hatch::Charge, "charge"));
}

string chargeText(const SoilResult& r, bool elongated) {
    if (elongated && r.accepted.mass <= 0) return "Заряд: " + formatNumber(r.charge, 2) + " кг/м";
    return "Заряд: " + r.accepted.text() + " (" + formatNumber(r.accepted.mass, 2) + " кг)";
}

void notesCommon(Drawing& d, const SoilResult& r) {
    d.notes.push_back("Контур воронки и вала условный: верны размеры r, p, t, l, форма между ними сглажена (РПР-69 рис. 95, ст. 162).");
    d.notes.push_back("Заряд показан сплошным объёмом шашек; масштаб общий для разреза.");
    if (r.throwDistance > 0)
        d.notes.push_back("Дальность разлёта отдельных кусков L = " + m(r.throwDistance) + ", при сильном ветре по ветру до " +
                          m(r.throwWindMax) + " (ст. 162) — на схеме не показана.");
    if (r.seismicMasonry > 0)
        d.notes.push_back("Зона опасного сотрясения: дерево, кирпич, бут " + m(r.seismicMasonry) + "; железобетон " + m(r.seismicRc) +
                          " (ст. 167).");
}

}  // namespace

Drawing drawCrater(const Catalog& catalog, const CraterInput& in, const SoilResult& r) {
    const bool el = in.kind == CraterInput::Kind::Elongated;
    const string title = el ? "Грунт: ров удлинённым зарядом" : "Грунт: воронка сосредоточенным зарядом";
    if (!r.ok) return failed(title, r);
    Drawing d;
    d.title = title;
    const double side = chargeSide(catalog, r, el);
    const double l = std::max(r.bankRadiusMax, r.r * 1.5);
    const double depth = std::max(r.h + std::max(r.destruction, side) * 1.2, r.p * 1.5);

    View s("Разрез");
    // The bank reaches l = 5…7 r: the section shows the crater area and cuts the bank with a break.
    const double W = std::max({1.8 * r.r, r.destruction * 1.25, side * 4});
    const double peak = r.r + std::min(0.12 * (l - r.r), 0.35 * (W - r.r));
    s.shapes.push_back(groundWithCrater(W, depth, r.r, r.p, false));
    if (r.bankHeight > 0) {
        const double tEnd = r.bankHeight * (l - W) / (l - peak);
        for (int sgn : {-1, 1}) {
            Shape b;
            b.kind = Shape::Kind::Polygon;
            b.hatch = Hatch::Stemming;
            b.role = "bank";
            b.stroke = Stroke::Thin;
            b.pts = {{sgn * r.r, 0}, {sgn * peak, r.bankHeight}, {sgn * W, std::max(tEnd, 0.0)}, {sgn * W, 0}};
            s.shapes.push_back(b);
            s.shapes.push_back(lineShape({sgn * W, -depth * 0.1}, {sgn * W, r.bankHeight * 1.4}, Stroke::Thin, "break"));
        }
        s.labels.push_back({{W * 0.55, r.bankHeight * 2.2}, "вал до l = " + m(l) + " →", false, {}});
    }
    if (r.r > 0) {  // the true crater (funnel to the charge), dashed
        Shape f;
        f.kind = Shape::Kind::Polyline;
        f.stroke = Stroke::Dashed;
        f.role = "funnel";
        f.pts = {{-r.r, 0}, {0, -r.h}, {r.r, 0}};
        s.shapes.push_back(f);
    }
    if (r.destruction > 0) s.shapes.push_back(circleShape({0, -r.h}, r.destruction, Hatch::None, "zone", Stroke::Dashed));
    addCharge(s, {0, -r.h}, side);
    s.shapes.push_back(lineShape({0, 0.3 * r.r}, {0, -depth}, Stroke::Axis));
    s.dims.push_back({{-side, -r.h}, {-side, 0}, 30, "h = " + m(r.h)});
    s.dims.push_back({{0, -r.p}, {0, 0}, -14, "p = " + m(r.p)});
    s.dims.push_back({{0, 0}, {r.r, 0}, 22, "r = " + m(r.r)});
    if (r.bankHeight > 0) s.dims.push_back({{peak, 0}, {peak, r.bankHeight}, -14, "t = " + m(r.bankHeight)});
    if (r.destruction > 0)
        s.labels.push_back({{r.destruction * 0.75, -r.h - r.destruction * 0.75}, "R = " + m(r.destruction), false, {}});
    s.labels.push_back({{-W, -depth * 0.85}, chargeText(r, el), true, {-side / 2, -r.h - side / 2}});

    View p("План");
    if (el) {
        const double l0 = in.length > 0 ? in.length : 6 * r.r;
        const double L = in.length > 0 ? r.length : l0 + r.r;
        p.shapes.push_back(rectShape(-L / 2, -r.r, L, 2 * r.r, Hatch::None, "crater"));
        p.shapes.push_back(rectShape(-L / 2, -l, L, 2 * l, Hatch::None, "zone", Stroke::Dashed));
        p.shapes.push_back(rectShape(-l0 / 2, -side / 2, l0, side, Hatch::Charge, "charge"));
        p.dims.push_back({{-L / 2, -r.r}, {-L / 2, r.r}, 18, "B = " + m(2 * r.r)});
        if (in.length > 0) {
            p.dims.push_back({{-l0 / 2, -l}, {l0 / 2, -l}, -18, "l₀ = " + m(l0)});
            p.dims.push_back({{-L / 2, l}, {L / 2, l}, 18, "L = " + m(L)});
        }
    } else {
        p.shapes.push_back(circleShape({0, 0}, l, Hatch::None, "zone", Stroke::Dashed));
        p.shapes.push_back(circleShape({0, 0}, r.r, Hatch::None, "crater"));
        p.shapes.push_back(rectShape(-side / 2, -side / 2, side, side, Hatch::Charge, "charge"));
        p.dims.push_back({{0, 0}, {r.r, 0}, 16, "r = " + m(r.r)});
        p.dims.push_back({{0, 0}, {0, -l}, -16, "l = " + m(l)});
    }
    d.views = {s, p};
    notesCommon(d, r);
    d.notes.push_back("Пунктир в разрезе: воронка выброса до заряда и зона разрушения радиусом R (ст. 166).");
    return d;
}

Drawing drawExternal(const Catalog& catalog, const ExternalInput& in, const SoilResult& r) {
    const bool el = in.kind == ExternalInput::Kind::Elongated;
    const string title = el ? "Грунт: наружный удлинённый заряд" : "Грунт: наружный сосредоточенный заряд";
    if (!r.ok) return failed(title, r);
    Drawing d;
    d.title = title;
    const double side = chargeSide(catalog, r, el);
    View s("Разрез");
    const double W = r.r * 1.8;
    s.shapes.push_back(groundWithCrater(W, std::max(r.p * 2.2, side * 3), r.r, r.p, el));
    banks(s, r.r, r.r * 1.6, r.bankHeight);
    s.shapes.push_back(rectShape(-side / 2, 0, side, side, Hatch::Charge, "charge"));
    s.dims.push_back({{0, -r.p}, {0, 0}, -14, "p = " + m(r.p)});
    s.dims.push_back({{-r.r, 0}, {r.r, 0}, 30, (el ? "B = " : "2r = ") + m(2 * r.r)});
    s.labels.push_back({{r.r * 0.4, side * 4}, chargeText(r, el), true, {side / 2, side}});
    d.views = {s};
    d.notes.push_back(el ? "Ров треугольного профиля (ст. 163)." : "Воронка в виде параболоида (ст. 163).");
    d.notes.push_back("Заряд на поверхности грунта; контур выемки условный, верны размеры r и p.");
    return d;
}

Drawing drawCamouflet(const Catalog& catalog, const CamoufletInput& in, const SoilResult& r) {
    const string title = "Грунт: камуфлет";
    if (!r.ok) return failed(title, r);
    (void)in;
    Drawing d;
    d.title = title;
    const double side = chargeSide(catalog, r, false);
    const double R = std::max(r.seismicMasonry, r.destruction);
    const double W = std::max(R, r.criticalDepth) * 1.3;
    View s("Разрез");
    s.shapes.push_back(groundWithCrater(W, r.h + R * 1.15, 0, 0, false));
    if (r.coverHeight > 0) {  // heap of soil on top; its width is not given by the book
        Shape heap;
        heap.kind = Shape::Kind::Polygon;
        heap.hatch = Hatch::Stemming;
        heap.role = "heap";
        heap.stroke = Stroke::Thin;
        const double top = std::max(r.coverHeight, side), base = r.criticalDepth;
        heap.pts = {{-base - top, 0}, {base + top, 0}, {base * 0.5, r.coverHeight}, {-base * 0.5, r.coverHeight}};
        s.shapes.push_back(heap);
        s.dims.push_back({{base * 0.5, 0}, {base * 0.5, r.coverHeight}, -16, "H = " + m(r.coverHeight)});
    }
    s.shapes.push_back(circleShape({0, -r.h}, r.destruction, Hatch::None, "zone", Stroke::Dashed));
    if (r.seismicMasonry > r.destruction) s.shapes.push_back(circleShape({0, -r.h}, r.seismicMasonry, Hatch::None, "zone", Stroke::Axis));
    addCharge(s, {0, -r.h}, side);
    s.dims.push_back({{-side, -r.h}, {-side, 0}, 24, "h = " + m(r.h)});
    s.dims.push_back({{side, -r.h}, {side, -r.h + r.criticalDepth}, -24, "h₁ = " + m(r.criticalDepth)});
    s.labels.push_back({{r.destruction * 0.72, -r.h - r.destruction * 0.72}, "R = " + m(r.destruction), false, {}});
    if (r.seismicMasonry > r.destruction)
        s.labels.push_back({{r.seismicMasonry * 0.72, -r.h + r.seismicMasonry * 0.72}, "Rсотр = " + m(r.seismicMasonry), false, {}});
    s.labels.push_back({{-W * 0.9, -r.h * 0.3}, chargeText(r, false), true, {-side / 2, -r.h}});
    d.views = {s};
    d.notes.push_back(r.n > 0 ? "Без навала заряд образует воронку (n = " + formatNumber(r.n, 2) + ")."
                              : "Заряд глубже критической: воронка не образуется (ст. 164).");
    if (r.coverHeight > 0)
        d.notes.push_back("Навал грунта высотой H = h₁ − h (Практикум, задача №3); ширина навала в книге не задана, показана условно.");
    d.notes.push_back("Пунктир: зона разрушения R (ст. 166); штрихпунктир: зона опасного сотрясения для дерева, кирпича, бута (ст. 167).");
    return d;
}

}  // namespace pd
