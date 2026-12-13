#include "pd/evs_drawing.h"

#include "pd/trace.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace pd {

namespace {

using std::string;

constexpr double kBoxLength = 0.8;  // grid cells
constexpr double kBoxWidth = 0.32;
constexpr double kSideStep = 0.6;   // distance between elements drawn side by side
constexpr double kNodeRadius = 0.07;

Pt add(Pt a, Pt b, double k = 1) { return {a.x + b.x * k, a.y + b.y * k}; }

Pt pos(const EvsDocument& doc, int node) {
    const Point p = node >= 0 && node < static_cast<int>(doc.nodes.size()) ? doc.nodes[node] : Point{};
    return {p.x, -p.y};  // grid y runs down, model y up
}

// Box of length 'len' centred at m along the unit vector u.
Shape box(Pt m, Pt u, double len, double wid, const string& role) {
    const Pt n{-u.y, u.x};
    Shape s;
    s.kind = Shape::Kind::Polygon;
    s.role = role;
    s.pts = {add(add(m, u, -len / 2), n, -wid / 2), add(add(m, u, len / 2), n, -wid / 2), add(add(m, u, len / 2), n, wid / 2),
             add(add(m, u, -len / 2), n, wid / 2)};
    return s;
}

Label label(Pt at, string text, bool centred = false) {
    Label l;
    l.centred = centred;
    l.at = at;
    l.text = std::move(text);
    return l;
}

Shape polyline(std::vector<Pt> pts, Stroke stroke, const string& role) {
    Shape s;
    s.kind = Shape::Kind::Polyline;
    s.pts = std::move(pts);
    s.stroke = stroke;
    s.role = role;
    return s;
}

string roleOf(const NetElement& e) {
    switch (e.kind) {
        case ElementKind::Wire: return e.role == WireRole::Main ? "wire_main" : "wire_section";
        case ElementKind::Detonator: return "detonator";
        case ElementKind::Gzu: return "gzu";
        case ElementKind::Resistor: return "resistor";
    }
    return "";
}

// Element path from a to b shifted sideways by 'side': a, two bends, b. Returns the middle
// segment through 'm0'/'m1'.
std::vector<Pt> path(Pt a, Pt b, double side, Pt& m0, Pt& m1) {
    const Pt d{b.x - a.x, b.y - a.y};
    const double len = std::hypot(d.x, d.y);
    const Pt u{d.x / len, d.y / len}, n{-u.y, u.x};
    const double bend = side == 0 ? 0 : std::min(0.3, len / 4);
    m0 = add(add(a, u, bend), n, side);
    m1 = add(add(b, u, -bend), n, side);
    if (side == 0) return {a, b};
    return {a, m0, m1, b};
}

}  // namespace

Drawing drawEvs(const Catalog& catalog, const EvsDocument& doc) {
    const Network& net = doc.network;
    Drawing d;
    d.title = doc.title.empty() ? "Схема электровзрывной сети" : doc.title;
    d.unitPx = 46;
    View v("Схема сети");

    // Elements between the same pair of nodes, in their order.
    std::map<std::pair<int, int>, std::vector<int>> pairs;
    for (std::size_t i = 0; i < net.elements.size(); ++i) {
        const NetElement& e = net.elements[i];
        if (e.a < 0 || e.b < 0 || e.a >= net.nodeCount || e.b >= net.nodeCount || e.a == e.b) continue;
        pairs[{std::min(e.a, e.b), std::max(e.a, e.b)}].push_back(static_cast<int>(i));
    }
    // Source between the terminals: one more "element" on the plus-minus pair.
    const bool source = net.plus >= 0 && net.minus >= 0 && net.plus != net.minus && net.plus < net.nodeCount && net.minus < net.nodeCount;
    if (source) pairs[{std::min(net.plus, net.minus), std::max(net.plus, net.minus)}].push_back(-1);

    std::vector<int> degree(std::max(0, net.nodeCount), 0);
    std::set<string> detonators;
    bool unknown = false;
    for (const auto& kv : pairs) {
        const std::vector<int>& list = kv.second;
        for (std::size_t k = 0; k < list.size(); ++k) {
            const int i = list[k];
            const int na = i < 0 ? net.plus : net.elements[i].a, nb = i < 0 ? net.minus : net.elements[i].b;
            const Pt a = pos(doc, na), b = pos(doc, nb);
            if (std::hypot(b.x - a.x, b.y - a.y) < 1e-9) continue;  // both nodes in one place
            ++degree[na];
            ++degree[nb];
            const double side = (static_cast<double>(k) - (list.size() - 1) / 2.0) * kSideStep;
            Pt m0, m1;
            const std::vector<Pt> pts = path(a, b, side, m0, m1);
            const Pt dm{m1.x - m0.x, m1.y - m0.y};
            const double mlen = std::hypot(dm.x, dm.y);
            const Pt u{dm.x / mlen, dm.y / mlen};
            const Pt mid{(m0.x + m1.x) / 2, (m0.y + m1.y) / 2};
            // Text above a horizontal element, to the right of a vertical one.
            const Pt up = std::fabs(u.x) >= std::fabs(u.y) ? Pt{0, 1} : Pt{1, 0};
            if (i < 0) {
                v.shapes.push_back(polyline(pts, Stroke::Solid, "source_lead"));
                const double bl = std::min(1.2, mlen * 0.6);
                v.shapes.push_back(box(mid, u, bl, 0.5, "source"));
                const CurrentSource* s = doc.source.empty() ? nullptr : catalog.sources().find(doc.source);
                const string name = s ? s->name : doc.source.empty() ? "Источник тока" : doc.source;
                v.labels.push_back(label(add(mid, up, 0.35), name));
                v.labels.push_back(label(add(a, up, -0.45), "+"));
                v.labels.push_back(label(add(b, up, -0.45), "−"));
                continue;
            }
            const NetElement& e = net.elements[i];
            const string role = roleOf(e);
            string r;
            try {
                r = formatNumber(elementResistance(catalog, e, doc.options), 3) + " Ом";
            } catch (const std::exception&) {
                unknown = true;
            }
            if (e.kind == ElementKind::Wire) {
                v.shapes.push_back(polyline(pts, e.role == WireRole::Main ? Stroke::Solid : Stroke::Thin, role));
                string text = formatNumber(e.length, 2) + " м";
                if (!r.empty()) text += " · " + r;
                v.labels.push_back(label(add(mid, up, 0.12), text, up.y > 0));
                continue;
            }
            const double bl = std::min(kBoxLength, mlen * 0.6);
            v.shapes.push_back(polyline({pts.front(), add(mid, u, -bl / 2)}, Stroke::Solid, role + "_lead"));
            if (pts.size() == 4) v.shapes.back().pts.insert(v.shapes.back().pts.begin() + 1, m0);
            v.shapes.push_back(polyline({add(mid, u, bl / 2), m1, pts.back()}, Stroke::Solid, role + "_lead"));
            if (pts.size() == 2) v.shapes.back().pts.erase(v.shapes.back().pts.begin() + 1);
            v.shapes.push_back(box(mid, u, bl, kBoxWidth, role));
            if (e.kind == ElementKind::Detonator) {
                const Detonator* det = catalog.detonators().find(e.ref);
                detonators.insert((det ? det->name : e.ref) + (r.empty() ? "" : ", r = " + r));
            } else if (e.kind == ElementKind::Gzu) {
                v.labels.push_back(label(add(mid, up, 0.25), "ГЗУ" + (r.empty() ? "" : " · " + r), up.y > 0));
            } else {
                v.labels.push_back(label(add(mid, up, 0.25), "R = " + (r.empty() ? "?" : r), up.y > 0));
            }
        }
    }
    for (int i = 0; i < net.nodeCount; ++i)
        if (degree[i] != 2 && degree[i] > 0) v.shapes.push_back(circleShape(pos(doc, i), kNodeRadius, Hatch::None, "node"));

    d.views.push_back(std::move(v));
    d.notes.push_back("Прямоугольник — электродетонатор (ЭД); жирная линия — магистральный провод, тонкая — участковый.");
    d.notes.push_back("У провода: длина жилы, м · её сопротивление, Ом" +
                      string(doc.options.marginMain || doc.options.marginSection ? " (с запасом на провисание, где он включён)." : "."));
    for (const string& s : detonators) d.notes.push_back("ЭД: " + s + ".");
    if (unknown) d.notes.push_back("Сопротивление части элементов неизвестно: в справочных данных его нет.");
    return d;
}

}  // namespace pd
