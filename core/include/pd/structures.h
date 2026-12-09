// Tab 2 «Подрывание конструкций»: charge masses for elements of wood, steel, masonry, concrete and
// reinforced concrete. Method passport: docs/methods/konstruktsii.md (approved 2026-12-10).
// Calculation in TNT only. Coefficients and multipliers come from data/builtin/konstruktsii.json;
// formulas (19)-(29) of RPR-69 chapter IV are coded here, each step cites its record.
// Inputs are SI (m); the trace shows the book units (г and см for wood and steel, кг and м for masonry).
#pragma once

#include "pd/catalog.h"
#include "pd/trace.h"

#include <string>
#include <vector>

namespace pd {

// ---- Formulas in the book's units (golden steps are checked against these) ----------------
namespace formula {
double f19WoodLog(double K, double D_cm);                      // г
double f20WoodBeam(double K, double F_cm2, double h_cm);       // г
double f21WoodNoncontact(double K, double D_m, double r_m);    // кг
double noncontactRadius(double B_m, double H_m);               // м, r = sqrt((B/2)^2 + (H/2)^2)
double f22SteelThin(double F_cm2);                             // г
double f23SteelThick(double h_cm, double F_cm2);               // г
double pipeArea(double D_cm, double a_cm);                     // см², F = pi*D*a (exact pi, decision 2026-12-10)
double f25SteelRod(double D_cm, double smallCharge_g);         // г; D <= 2 см: the small charge
double f26Concentrated(double A, double B, double R_m);        // кг
double f27Elongated(double A, double B, double R_m, double l_m);  // кг
double f28Shpur(double K, double h_m);                         // кг
double f29Noncontact(double A, double h_m, double r_m);        // кг
double f29Distance(double C_kg, double A, double h_m, double factor);  // м, r for a given charge
int countAlong(double L, double spacing);                      // ceil(L / spacing), at least 1
}  // namespace formula

// ---- Accepted charge: rounded UP to standard TNT blocks (rule 'rounding_up') ---------------
struct BlockSet {
    int boxes = 0;  // ящики по 25 кг
    int large = 0;  // шашки 400 г
    int small = 0;  // шашки 200 г
    int drill = 0;  // буровые шашки 75 г (шпуровые заряды)
    double mass = 0;  // kg
    std::string text() const;  // "4 шашки по 400 г + 1 шашка 200 г"
};
// Contact and non-contact charges: 400 г and 200 г blocks (and 25 кг boxes from 25 кг up);
// shpur charges: 75 г drill blocks.
BlockSet roundUpToBlocks(const Catalog& catalog, double kg, bool drillBlocks);

// ---- Result ---------------------------------------------------------------------------------
struct StructResult {
    bool ok = false;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    double charge = 0;       // computed mass of one charge, kg (before rounding)
    int chargesPerElement = 1;
    int elements = 1;
    double total = 0;        // computed total, kg
    BlockSet accepted;       // one charge, rounded up
    double acceptedTotal = 0;  // kg
    // Geometry for the layout drawing (m); 0 when it does not apply.
    double radius = 0;      // masonry: design breach radius R
    double spacing = 0;     // distance between charges along the element (2R; shpurs: h)
    double shpurDepth = 0;  // depth h of a shpur
    int perRow = 1, rows = 1;  // charges along the element and rows of them
    CalcTrace trace;
};

enum class WaterSteel {
    None,          // в воздухе
    BothSides,     // вода с обеих сторон: ×2
    ChargeSide,    // трубы, не заполненные водой, обшивка, омываемая со стороны заряда: ÷1,5
    OppositeSide,  // вода с противоположной стороны (обшивка изнутри, труба с водой): ×4
    WoodenBar      // с деревянным бруском или пустой коробкой с обратной стороны: ×1
};

// ---- Wood (art. 131-137) ----------------------------------------------------------------------
struct WoodInput {
    enum class Kind { Log, Beam, Noncontact } kind = Kind::Log;
    std::string species = "medium";  // k_wood row: weak | medium | hard
    bool wet = false;                // свежесрубленная, влажная, на корню
    double diameter = 0;   // Log: D; Noncontact: D of the farthest element
    double width = 0;      // Beam: width of the section
    double thickness = 0;  // Beam: thickness h in the direction of the blast
    double r = 0;          // Noncontact: distance to the axis of the farthest element (0: from B and H)
    double supportLength = 0, supportHeight = 0;  // Noncontact: B and H of a one-row support
    bool underwater = false;
    double depth = 0;      // depth of the charge under water
    int elements = 1;      // identical elements (piles, supports)
};
StructResult solveWood(const Catalog& catalog, const WoodInput& in);

// ---- Steel (art. 139-145) ---------------------------------------------------------------------
struct SteelPart {
    enum class Role { Other, TopFlange, TopAngles, Web, BottomAngles, BottomFlange };
    std::string name;
    double thickness = 0;  // design thickness h (with gaps, rivet heads, welds)
    double area = 0;       // cross-section F in the cutting plane, m²
    Role role = Role::Other;  // for the layout drawing only: an I-beam is drawn from its flanges and web
};
struct SteelInput {
    enum class Kind { Sheet, Figured, Pipe, Rod, Cable } kind = Kind::Sheet;
    double width = 0;      // Sheet: width (or design hole length)
    double thickness = 0;  // Sheet: design thickness h
    std::vector<SteelPart> parts;    // Figured: each part as a sheet
    bool concentrated = false;       // Figured: two concentrated charges in the corners (×2)
    double diameter = 0;   // Pipe: outer D; Rod, Cable: D
    double wall = 0;       // Pipe: wall thickness a
    bool armour = false;   // броня: ×2
    WaterSteel water = WaterSteel::None;
    int elements = 1;
};
StructResult solveSteel(const Catalog& catalog, const SteelInput& in);

// ---- Brick, stone, concrete, reinforced concrete (art. 146-152) -------------------------------
struct MasonryInput {
    enum class Kind { Concentrated, Elongated, Shpur, Noncontact } kind = Kind::Concentrated;
    std::string material = "brick_cement";  // a_material row
    std::string placement = "external";     // b_tamping row
    bool tamped = false;
    double thickness = 0;  // H (Shpur: wall thickness; Noncontact: element thickness h)
    double width = 0;      // element width, for the choice concentrated / elongated (0: not checked)
    double length = 0;     // Elongated: l; Concentrated, Shpur: wall length for a row of charges (0: one charge)
    bool hole = false;     // пробить отверстие (Concentrated, Noncontact)
    bool lining = false;   // противооткольная одежда (Concentrated): ×6
    double r = 0;          // Noncontact: distance from the charge to the element axis
    double shpurDepth = 0; // Shpur: 0 = normal depth from Table 22
    int shpurRows = 1;     // Shpur: rows of shpurs
    bool underwater = false;
    double depth = 0;
    int elements = 1;
};
StructResult solveMasonry(const Catalog& catalog, const MasonryInput& in);

}  // namespace pd
