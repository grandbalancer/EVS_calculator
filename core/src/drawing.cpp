#include "pd/drawing.h"

#include <algorithm>
#include <cmath>
#include <locale>
#include <sstream>

namespace pd {

namespace {
const double kPi = 3.14159265358979323846;
}

void Bounds::add(Pt p) {
    if (empty) {
        x0 = x1 = p.x;
        y0 = y1 = p.y;
        empty = false;
        return;
    }
    x0 = std::min(x0, p.x);
    x1 = std::max(x1, p.x);
    y0 = std::min(y0, p.y);
    y1 = std::max(y1, p.y);
}

void Bounds::add(const Bounds& b) {
    if (b.empty) return;
    add(Pt{b.x0, b.y0});
    add(Pt{b.x1, b.y1});
}

Bounds shapeBounds(const Shape& s) {
    Bounds b;
    if (s.kind == Shape::Kind::Circle) {
        b.add(Pt{s.c.x - s.r, s.c.y - s.r});
        b.add(Pt{s.c.x + s.r, s.c.y + s.r});
    } else {
        for (const Pt& p : s.pts) b.add(p);
    }
    return b;
}

Bounds View::bounds() const {
    Bounds b;
    for (const Shape& s : shapes) b.add(shapeBounds(s));
    for (const Dimension& d : dims) {
        b.add(d.a);
        b.add(d.b);
    }
    for (const Label& l : labels) {
        b.add(l.at);
        if (l.leader) b.add(l.to);
    }
    return b;
}

std::vector<const Shape*> View::withRole(const std::string& role) const {
    std::vector<const Shape*> out;
    for (const Shape& s : shapes)
        if (s.role == role) out.push_back(&s);
    return out;
}

const View* Drawing::view(const std::string& t) const {
    for (const View& v : views)
        if (v.title == t) return &v;
    return nullptr;
}

Shape rectShape(double x, double y, double w, double h, Hatch hatch, const std::string& role, Stroke stroke) {
    Shape s;
    s.kind = Shape::Kind::Polygon;
    s.pts = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    s.hatch = hatch;
    s.role = role;
    s.stroke = stroke;
    return s;
}

Shape circleShape(Pt c, double r, Hatch hatch, const std::string& role, Stroke stroke) {
    Shape s;
    s.kind = Shape::Kind::Circle;
    s.c = c;
    s.r = r;
    s.hatch = hatch;
    s.role = role;
    s.stroke = stroke;
    return s;
}

Shape ringSector(Pt c, double r0, double r1, double a0, double a1, Hatch hatch, const std::string& role) {
    Shape s;
    s.kind = Shape::Kind::Polygon;
    s.hatch = hatch;
    s.role = role;
    const int n = std::max(8, static_cast<int>(std::ceil(std::fabs(a1 - a0) / 5)));
    for (int i = 0; i <= n; ++i) {
        const double a = (a0 + (a1 - a0) * i / n) * kPi / 180;
        s.pts.push_back({c.x + r1 * std::cos(a), c.y + r1 * std::sin(a)});
    }
    for (int i = n; i >= 0; --i) {
        const double a = (a0 + (a1 - a0) * i / n) * kPi / 180;
        s.pts.push_back({c.x + r0 * std::cos(a), c.y + r0 * std::sin(a)});
    }
    return s;
}

Shape lineShape(Pt a, Pt b, Stroke stroke, const std::string& role) {
    Shape s;
    s.kind = Shape::Kind::Polyline;
    s.pts = {a, b};
    s.stroke = stroke;
    s.role = role;
    return s;
}

// ---- SVG -------------------------------------------------------------------------------------

namespace {

std::string esc(const std::string& t) {
    std::string out;
    for (char ch : t) {
        switch (ch) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += ch;
        }
    }
    return out;
}

const char* hatchId(Hatch h) {
    switch (h) {
        case Hatch::Wood: return "wood";
        case Hatch::Steel: return "steel";
        case Hatch::Brick: return "brick";
        case Hatch::Stone: return "stone";
        case Hatch::Concrete: return "concrete";
        case Hatch::ReinforcedConcrete: return "rc";
        case Hatch::Charge: return "charge";
        case Hatch::Water: return "water";
        case Hatch::Ground: return "ground";
        case Hatch::Stemming: return "stemming";
        case Hatch::None: break;
    }
    return "";
}

const char* kDefs = R"(<defs>
<pattern id="wood" width="8" height="8" patternUnits="userSpaceOnUse"><rect width="8" height="8" fill="#f3e3c3"/><path d="M0,8 L8,0" stroke="#9a6b2f" stroke-width="0.8"/></pattern>
<pattern id="steel" width="4" height="4" patternUnits="userSpaceOnUse"><rect width="4" height="4" fill="#e6e8ec"/><path d="M0,4 L4,0" stroke="#30343a" stroke-width="0.7"/></pattern>
<pattern id="brick" width="10" height="10" patternUnits="userSpaceOnUse"><rect width="10" height="10" fill="#f6ddd3"/><path d="M0,10 L10,0" stroke="#a0522d" stroke-width="0.8"/></pattern>
<pattern id="stone" width="12" height="12" patternUnits="userSpaceOnUse"><rect width="12" height="12" fill="#ebe6dc"/><path d="M0,12 L12,0 M0,6 L6,0" stroke="#6b6355" stroke-width="0.7"/></pattern>
<pattern id="concrete" width="10" height="10" patternUnits="userSpaceOnUse"><rect width="10" height="10" fill="#eeeeee"/><circle cx="3" cy="3" r="0.9" fill="#555"/><circle cx="8" cy="7" r="0.6" fill="#555"/></pattern>
<pattern id="rc" width="10" height="10" patternUnits="userSpaceOnUse"><rect width="10" height="10" fill="#e9e9e9"/><circle cx="3" cy="3" r="0.9" fill="#555"/><path d="M0,10 L10,0" stroke="#555" stroke-width="0.6"/></pattern>
<pattern id="charge" width="6" height="6" patternUnits="userSpaceOnUse"><rect width="6" height="6" fill="#f4c7c3"/><path d="M0,6 L6,0 M0,0 L6,6" stroke="#b3261e" stroke-width="0.7"/></pattern>
<pattern id="water" width="12" height="6" patternUnits="userSpaceOnUse"><rect width="12" height="6" fill="#dcebf8"/><path d="M0,3 Q3,1 6,3 T12,3" fill="none" stroke="#3b78b5" stroke-width="0.6"/></pattern>
<pattern id="ground" width="10" height="10" patternUnits="userSpaceOnUse"><rect width="10" height="10" fill="#efe7d6"/><path d="M0,10 L10,0" stroke="#7a6a4a" stroke-width="0.6"/></pattern>
<pattern id="stemming" width="6" height="6" patternUnits="userSpaceOnUse"><rect width="6" height="6" fill="#f2efe8"/><circle cx="2" cy="2" r="0.8" fill="#8a7f6a"/><circle cx="5" cy="5" r="0.6" fill="#8a7f6a"/></pattern>
</defs>
)";

class Writer {
public:
    Writer() { os_.imbue(std::locale::classic()); }
    std::ostringstream& os() { return os_; }
    std::string num(double v) {
        std::ostringstream s;
        s.imbue(std::locale::classic());
        s.setf(std::ios::fixed);
        s.precision(2);
        s << v;
        return s.str();
    }

private:
    std::ostringstream os_;
};

struct Frame {
    double scale = 1, ox = 0, oy = 0;  // paper = (x - x0) * scale + ox, flipped y
    Bounds b;
    double px(double x) const { return ox + (x - b.x0) * scale; }
    double py(double y) const { return oy + (b.y1 - y) * scale; }
};

const char* strokeAttrs(Stroke s) {
    switch (s) {
        case Stroke::Solid: return R"(stroke="#1f1f1f" stroke-width="1.3")";
        case Stroke::Thin: return R"(stroke="#3d3d3d" stroke-width="0.7")";
        case Stroke::Dashed: return R"(stroke="#3d3d3d" stroke-width="0.9" stroke-dasharray="5,3")";
        case Stroke::Axis: return R"(stroke="#555" stroke-width="0.6" stroke-dasharray="12,3,2,3")";
    }
    return "";
}

void drawShape(Writer& w, const Frame& f, const Shape& s) {
    std::string fill = s.hatch == Hatch::None ? "none" : std::string("url(#") + hatchId(s.hatch) + ")";
    auto& os = w.os();
    if (s.kind == Shape::Kind::Circle) {
        os << "<circle cx=\"" << w.num(f.px(s.c.x)) << "\" cy=\"" << w.num(f.py(s.c.y)) << "\" r=\"" << w.num(s.r * f.scale)
           << "\" fill=\"" << fill << "\" " << strokeAttrs(s.stroke) << "/>\n";
        return;
    }
    os << (s.kind == Shape::Kind::Polygon ? "<polygon" : "<polyline") << " points=\"";
    for (std::size_t i = 0; i < s.pts.size(); ++i)
        os << (i ? " " : "") << w.num(f.px(s.pts[i].x)) << "," << w.num(f.py(s.pts[i].y));
    os << "\" fill=\"" << (s.kind == Shape::Kind::Polygon ? fill : "none") << "\" " << strokeAttrs(s.stroke) << "/>\n";
}

void drawDimension(Writer& w, const Frame& f, const Dimension& d) {
    auto& os = w.os();
    const double ax = f.px(d.a.x), ay = f.py(d.a.y), bx = f.px(d.b.x), by = f.py(d.b.y);
    double dx = bx - ax, dy = by - ay;
    const double len = std::hypot(dx, dy);
    if (len < 1e-6) return;
    dx /= len;
    dy /= len;
    // Left of a->b in model coordinates is left in paper coordinates mirrored by the y flip.
    const double nx = dy, ny = -dx;
    const double o = d.offset;
    const double sgn = o >= 0 ? 1 : -1;
    const double a2x = ax + nx * o, a2y = ay + ny * o, b2x = bx + nx * o, b2y = by + ny * o;
    const std::string line = R"(stroke="#1f4e8c" stroke-width="0.7")";
    // extension lines
    os << "<line x1=\"" << w.num(ax + nx * sgn * 2) << "\" y1=\"" << w.num(ay + ny * sgn * 2) << "\" x2=\"" << w.num(a2x + nx * sgn * 4)
       << "\" y2=\"" << w.num(a2y + ny * sgn * 4) << "\" " << line << "/>\n";
    os << "<line x1=\"" << w.num(bx + nx * sgn * 2) << "\" y1=\"" << w.num(by + ny * sgn * 2) << "\" x2=\"" << w.num(b2x + nx * sgn * 4)
       << "\" y2=\"" << w.num(b2y + ny * sgn * 4) << "\" " << line << "/>\n";
    // dimension line with slanted ticks
    os << "<line x1=\"" << w.num(a2x) << "\" y1=\"" << w.num(a2y) << "\" x2=\"" << w.num(b2x) << "\" y2=\"" << w.num(b2y) << "\" " << line
       << "/>\n";
    for (int k = 0; k < 2; ++k) {
        const double cx = k ? b2x : a2x, cy = k ? b2y : a2y;
        const double tx = (dx + nx) * 3.5, ty = (dy + ny) * 3.5;
        os << "<line x1=\"" << w.num(cx - tx) << "\" y1=\"" << w.num(cy - ty) << "\" x2=\"" << w.num(cx + tx) << "\" y2=\""
           << w.num(cy + ty) << "\" stroke=\"#1f4e8c\" stroke-width=\"1.2\"/>\n";
    }
    // text above the line, kept readable (never upside down)
    double ang = std::atan2(dy, dx) * 180 / kPi;
    if (ang > 90) ang -= 180;
    if (ang <= -90) ang += 180;
    // Text above the line in its reading direction (SVG rotates clockwise, y points down).
    const double ar = ang * kPi / 180;
    const double mx = (a2x + b2x) / 2 + std::sin(ar) * 3, my = (a2y + b2y) / 2 - std::cos(ar) * 3;
    os << "<text x=\"" << w.num(mx) << "\" y=\"" << w.num(my) << "\" font-size=\"11\" fill=\"#1f4e8c\" text-anchor=\"middle\""
       << " transform=\"rotate(" << w.num(ang)
       << " " << w.num(mx) << " " << w.num(my) << ")\">" << esc(d.text) << "</text>\n";
}

void drawLabel(Writer& w, const Frame& f, const Label& l) {
    auto& os = w.os();
    const double x = f.px(l.at.x), y = f.py(l.at.y);
    if (l.leader)
        os << "<line x1=\"" << w.num(x) << "\" y1=\"" << w.num(y) << "\" x2=\"" << w.num(f.px(l.to.x)) << "\" y2=\"" << w.num(f.py(l.to.y))
           << "\" stroke=\"#444\" stroke-width=\"0.6\"/>\n";
    os << "<text x=\"" << w.num(l.centred ? x : x + 3) << "\" y=\"" << w.num(y - 3) << "\" font-size=\"11\" fill=\"#222\""
       << (l.centred ? " text-anchor=\"middle\"" : "") << ">" << esc(l.text) << "</text>\n";
}

}  // namespace

std::string toSvg(const Drawing& d, double cellW, double cellH) {
    Writer w;
    const double margin = 70, titleH = 28;
    const std::size_t n = std::max<std::size_t>(1, d.views.size());
    if (d.unitPx > 0) {
        cellW = cellH = 0;
        for (const View& v : d.views) {
            const Bounds b = v.bounds();
            cellW = std::max(cellW, b.width() * d.unitPx + 2 * margin);
            cellH = std::max(cellH, b.height() * d.unitPx + 2 * margin + 10);
        }
    }
    // Wide enough for the longest note (about 6 px per character at 11 px).
    std::size_t longest = d.title.size();
    for (const std::string& note : d.notes) longest = std::max(longest, note.size());
    const double width = std::max(cellW * n, 20 + 6.0 * static_cast<double>(longest) / 1.7);
    const double notesH = 16.0 * d.notes.size() + (d.notes.empty() ? 0 : 10);
    const double height = titleH + cellH + notesH + 8;
    auto& os = w.os();
    os << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << w.num(width) << "\" height=\"" << w.num(height) << "\" viewBox=\"0 0 "
       << w.num(width) << " " << w.num(height) << "\" font-family=\"Arial, sans-serif\">\n";
    os << kDefs;
    os << "<rect width=\"100%\" height=\"100%\" fill=\"#ffffff\"/>\n";
    os << "<text x=\"10\" y=\"18\" font-size=\"14\" font-weight=\"bold\" fill=\"#111\">" << esc(d.title) << "</text>\n";
    for (std::size_t i = 0; i < d.views.size(); ++i) {
        const View& v = d.views[i];
        const double cx = cellW * i, cy = titleH;
        os << "<text x=\"" << w.num(cx + cellW / 2) << "\" y=\"" << w.num(cy + 14) << "\" font-size=\"12\" text-anchor=\"middle\" fill=\"#333\">"
           << esc(v.title) << "</text>\n";
        Frame f;
        f.b = v.bounds();
        if (f.b.empty) continue;
        const double bw = std::max(f.b.width(), 1e-6), bh = std::max(f.b.height(), 1e-6);
        f.scale = d.unitPx > 0 ? d.unitPx : std::min((cellW - 2 * margin) / bw, (cellH - 2 * margin - 10) / bh);
        f.ox = cx + (cellW - bw * f.scale) / 2;
        f.oy = cy + 10 + (cellH - bh * f.scale) / 2;
        for (const Shape& s : v.shapes) drawShape(w, f, s);
        for (const Dimension& dm : v.dims) drawDimension(w, f, dm);
        for (const Label& l : v.labels) drawLabel(w, f, l);
    }
    double y = titleH + cellH + 14;
    for (const std::string& note : d.notes) {
        os << "<text x=\"10\" y=\"" << w.num(y) << "\" font-size=\"11\" fill=\"#444\">" << esc(note) << "</text>\n";
        y += 16;
    }
    os << "</svg>\n";
    return os.str();
}

}  // namespace pd
