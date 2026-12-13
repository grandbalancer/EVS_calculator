// Drawing model for the charge layouts of tabs 2 and 3: a drawing is a set of 2D views (plan,
// section, side view), each made of shapes with hatching, dimension lines and labels.
// Model coordinates are metres with y pointing up; every view is drawn to its own scale.
// The Qt app renders a Drawing on a QGraphicsScene; toSvg() gives the same picture without Qt
// (tests, visual checks on the Mac, export).
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace pd {

struct Pt {
    double x = 0, y = 0;
};

struct Bounds {
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool empty = true;
    void add(Pt p);
    void add(const Bounds& b);
    double width() const { return empty ? 0 : x1 - x0; }
    double height() const { return empty ? 0 : y1 - y0; }
};

// Fill of a closed shape. Materials follow the usual drawing conventions; the renderer decides
// the exact pattern.
enum class Hatch { None, Wood, Steel, Brick, Stone, Concrete, ReinforcedConcrete, Charge, Water, Ground, Stemming };

enum class Stroke {
    Solid,   // visible outline
    Thin,    // secondary lines (water level, support outline)
    Dashed,  // hidden edges, conventional shapes
    Axis     // centre lines
};

struct Shape {
    enum class Kind { Polyline, Polygon, Circle } kind = Kind::Polygon;
    std::vector<Pt> pts;  // Polyline, Polygon
    Pt c;                 // Circle centre
    double r = 0;         // Circle radius
    Hatch hatch = Hatch::None;
    Stroke stroke = Stroke::Solid;
    std::string role;  // "element", "charge", "water", "stemming", "support", "zone": for tests and the UI
};

// Aligned linear dimension between a and b. The dimension line is drawn 'offset' paper units
// (pixels at 100 %) away from the measured points, to the left of the direction a -> b.
struct Dimension {
    Pt a, b;
    double offset = 20;
    std::string text;  // "80 см"
};

struct Label {
    Pt at;              // text anchor (model)
    std::string text;
    bool leader = false;
    Pt to;              // leader end (model) when 'leader'
    bool centred = false;  // text centred on 'at' (otherwise it starts there)
};

struct View {
    View() = default;
    explicit View(std::string t) : title(std::move(t)) {}
    std::string title;  // "Разрез", "План", "Вид сбоку"
    std::vector<Shape> shapes;
    std::vector<Dimension> dims;
    std::vector<Label> labels;
    Bounds bounds() const;  // shapes, dimension points and labels (model units)
    // Shapes with the given role.
    std::vector<const Shape*> withRole(const std::string& role) const;
};

struct Drawing {
    std::string title;
    std::vector<View> views;
    std::vector<std::string> notes;  // shown under the views: conventions, what is not to scale
    // Fixed paper scale in pixels per model unit: the cells grow with the views (schemes with
    // text on every element). 0: every view is fitted into the cell size given to toSvg.
    double unitPx = 0;
    const View* view(const std::string& title) const;
};

// ---- Shape helpers ---------------------------------------------------------------------------
Shape rectShape(double x, double y, double w, double h, Hatch hatch, const std::string& role,
                Stroke stroke = Stroke::Solid);
Shape circleShape(Pt c, double r, Hatch hatch, const std::string& role, Stroke stroke = Stroke::Solid);
// Annulus sector between radii r0 < r1 from angle a0 to a1 (degrees, counter-clockwise).
Shape ringSector(Pt c, double r0, double r1, double a0, double a1, Hatch hatch, const std::string& role);
Shape lineShape(Pt a, Pt b, Stroke stroke, const std::string& role = "");
// Bounding box of one shape (model units).
Bounds shapeBounds(const Shape& s);

// ---- Export ----------------------------------------------------------------------------------
// Standalone SVG: views side by side, each fitted into a cell of the given size in pixels.
std::string toSvg(const Drawing& d, double cellWidth = 440, double cellHeight = 360);

}  // namespace pd
