// Tab 3 «Подрывание грунтов и скальных пород»: charges in soils and rock.
// Method passport: docs/methods/grunty.md (draft, open questions in docs/questions.md).
// Data: data/builtin/grunty.json (catalog category "soils"). Calculation in TNT only.
// This first part covers what does not depend on the open questions: formulas (30)-(56), Table 24,
// layered and frozen soils, single throw charges (concentrated and elongated), external charges,
// camouflets and the safety zones. Groups of charges, loosening and means of initiation follow
// after the user's answers.
#pragma once

#include "pd/catalog.h"
#include "pd/structures.h"  // BlockSet, roundUpToBlocks
#include "pd/trace.h"

#include <string>
#include <vector>

namespace pd {

// ---- Formulas of RPR-69 chapter V (SI: m, kg) -------------------------------------------------
namespace soil {
double f30n(double r, double h);                       // n = r / h
double f31(double K, double M, double h);              // C = K·M·h³ (without the deep factor)
double deepFactor(double h);                           // 0,2·√h for h > 25 м, else 1
double f32(double K, double My, double h);             // Cy = K·My·h²
double f33(const std::vector<double>& K, const std::vector<double>& z, double h);  // Kрасч, layers from the charge up
double f35(double l0, double B);                       // ditch length on top L = l0 + B/2
double f36(double a, double r);                        // visible depth p = a·r
double f37(double r);                                  // bank height t = 0,15·r
double f38(double k, double r);                        // bank radius l = k·r
double f39(double n, double h);                        // throw distance L = 140·n·√h
double f40(double K, double r);                        // external concentrated C = 18·K·r³
double f41(double K, double r);                        // external elongated Cy = 7·K·r²
double f42(double m, double r0);                       // displacement radius
double f43(double C);                                  // charge radius r0 = ∛C / 18,7
double f44(double Cy);                                 // r0 = √Cy / 70
double f45(double C, double K);                        // destruction radius, camouflet, concentrated
double f46(double Cy, double K);                       // the same, elongated
double f47(double C, double K, double n);              // destruction radius, throw or loosening, concentrated
double f48(double Cy, double K, double n);             // the same, elongated
double f49(double h, double n);                        // normal spacing an = 0,7·h·√(n²+1)
double f50(double C, double m);                        // pot-shooting charge Ck = 2C/m³
double f51(double K1, double V);                       // stone throwing C = K1·V
double f52(double H);                                  // first-row h for bench height H (≤ 5 м)
double f53(double q, double V);                        // boulder breaking C = q·V
double f54(double K, double N, double h, double H);    // borehole charge C = 0,3·K·N·h²·H
double f55(double h, double D);                        // cavity borehole depth H = h + D
double f56(double D, double m);                        // cavity borehole diameter d = 1,25·D/m + 0,01
double mFormula(double n);                             // textbook 2019 (5.5): M = 2(3n²+4)²/(n+97)
}  // namespace soil

// ---- Table 24: M and My of n ------------------------------------------------------------------
class MTable {
public:
    explicit MTable(const Catalog& catalog);  // throws CatalogError
    double M(double n) const;      // linear between rows; n in [0, 20]
    double My(double n) const;
    double nFromM(double M) const;   // inverse; 0 for M at or below the first row (camouflet)
    double nFromMy(double My) const;
    double maxN() const { return n_.back(); }

private:
    std::vector<double> n_, M_, My_;
};

// ---- Soil and the specific charge K -----------------------------------------------------------
struct SoilLayer {
    std::string soil;  // k_soil row key
    double K = 0;      // 0: middle of the printed range
    double thickness = 0;
};

struct SoilInput {
    std::string soil = "loam";  // k_soil row of the soil around the charge
    double K = 0;                // 0: middle of the range of Table 23
    // Frozen cohesive soil (art. 160): K ×1,5. frozenDepth: thickness of the frozen layer from the
    // surface; 0 means the whole depth is frozen; if it is smaller than h, two layers by (33).
    bool frozen = false;
    double frozenDepth = 0;
    // Layers above the charge's own soil, from the bottom up (art. 159). The first layer's thickness
    // is h minus the others (34).
    std::vector<SoilLayer> upper;
};

// ---- Results ----------------------------------------------------------------------------------
struct SoilResult {
    bool ok = false;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    double K = 0;      // design specific charge, кг/м³
    double n = 0;
    double h = 0;      // line of least resistance, м
    double r = 0;      // crater radius or half width of the ditch, м
    double p = 0;      // visible depth, м
    double M = 0;      // M or My
    double charge = 0;   // C, кг (concentrated) or Cy, кг/м (elongated)
    double total = 0;    // C, or Cy·l0 when the length is given
    double length = 0;   // elongated: ditch length on top (35), м
    BlockSet accepted;   // total rounded up to blocks
    double bankHeight = 0;                       // t
    double bankRadiusMin = 0, bankRadiusMax = 0; // l = 5…7 r
    double throwDistance = 0;                    // L by (39); ×1,5 when the input says there are stones
    double throwWindMax = 0;                     // downwind with strong wind: +50 % (the book: +25…50 %)
    double destruction = 0;                      // R by (45)-(48)
    double seismicMasonry = 0;                   // dangerous shaking: wood, brick, rubble (1,5 R)
    double seismicRc = 0;                        // reinforced concrete (R)
    double displacementMin = 0, displacementMax = 0;  // R_vyt by (42) for the printed m range (Table 26 row given)
    double criticalDepth = 0;                    // h at which n = 0 for this charge
    double coverHeight = 0;                      // soil to heap on top so that no crater forms
    CalcTrace trace;
};

// ---- Single throw charges (art. 155-162, 164-167) -------------------------------------------
struct CraterInput {
    enum class Kind { Concentrated, Elongated } kind = Kind::Concentrated;
    // Which two quantities are given.
    enum class Given {
        NH,  // n and h
        RN,  // crater radius r and n
        RH,  // r and h
        PN,  // visible depth p and n (with a)
        CH   // charge (C or Cy) and h: the crater it makes (art. 161)
    } given = Given::RN;
    SoilInput soil;
    double n = 0, h = 0, r = 0, p = 0, charge = 0;
    std::string aRow = "sand_wet_loam";  // a_soil row for the visible depth
    double a = 0;                        // 0: middle of the row's range
    double length = 0;                   // elongated: charge length l0, м (0: per metre only)
    std::string mRow;                    // optional Table 26 row for the displacement zone
    bool stones = false;                 // stones in the soil: throw distance ×1,5
};
SoilResult solveCrater(const Catalog& catalog, const CraterInput& in);

// ---- External charges on the surface (art. 163) ---------------------------------------------
struct ExternalInput {
    enum class Kind { Concentrated, Elongated } kind = Kind::Concentrated;
    SoilInput soil;
    double r = 0;       // crater radius or half width of the ditch
    std::string aRow = "sand_wet_loam";
    double a = 0;
    double length = 0;  // elongated: charge length l0
};
SoilResult solveExternal(const Catalog& catalog, const ExternalInput& in);

// ---- Camouflet (art. 164-167; Практикум task 3) -------------------------------------------
// A charge C at depth h: does it make a crater, the zones around it, and how much soil to heap on
// top so that no crater forms.
struct CamoufletInput {
    SoilInput soil;
    double charge = 0;  // C, кг
    double h = 0;       // depth of the charge centre, м
    std::string mRow;   // optional Table 26 row for the displacement zone
};
SoilResult solveCamouflet(const Catalog& catalog, const CamoufletInput& in);

// ---- Special works that do not depend on the open questions ---------------------------------
// Results with ranges: the books give coefficients as ranges here (q, m, N), and the program shows
// both ends unless the user enters a value.
struct WorkResult {
    bool ok = false;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    double charge = 0;                     // the main charge, кг (for a user value or a single formula)
    double chargeMin = 0, chargeMax = 0;   // when the coefficient is a printed range
    BlockSet accepted;                     // charge (or chargeMax) rounded up to blocks
    std::vector<double> portions;          // pot shooting: charges of the successive shots, кг
    double length = 0, lengthMax = 0;      // shpur or borehole length (range), м
    double spacing = 0, spacingMax = 0;    // distance between shpurs, boreholes or rows, м
    double diameter = 0, diameterMax = 0;  // borehole diameter (range), м
    double overdrill = 0;                  // Table 29, м
    double stemming = 0;                   // minimum stemming length, м
    CalcTrace trace;
};

// Throwing a partly buried stone 5-10 м aside, charge under it (art. 178, (51)).
WorkResult solveStoneThrow(const Catalog& catalog, double volume);

// Breaking a boulder by shpur charges (art. 186, (53)): q = 0,06…0,3 K of Table 23.
struct BoulderInput {
    SoilInput rock;       // Table 23 row of the stone
    double volume = 0;    // м³
    double height = 0;    // height of the stone, м
    double q = 0;         // user's specific charge, кг/м³ (0: show the printed range)
};
WorkResult solveBoulder(const Catalog& catalog, const BoulderInput& in);

// Pot (chamber) shot at the bottom of a shpur (art. 175, (50)): Ck = 2C/m³, in 1-3 shots.
struct PotShotInput {
    double charge = 0;   // main charge C for which the pot is made, кг
    std::string mRow;    // Table 26 row
    double m = 0;        // user's m (0: the printed range)
    int shots = 1;       // 1, 2 or 3 successive shots
};
WorkResult solvePotShot(const Catalog& catalog, const PotShotInput& in);

// Borehole charges on a bench (art. 190-192, (54)): C = 0,3·K·N·h²·H.
struct BoreholeInput {
    SoilInput rock;
    double benchHeight = 0;  // H, м
    double toeBurden = 0;    // h, line of resistance at the toe, м
    double N = 0;            // a / h (0: the printed range 0,9-1,4)
    std::string category;    // Table 29 column (cat_5_7, cat_8_9, cat_10_11, cat_12_16); empty: no overdrill
};
WorkResult solveBorehole(const Catalog& catalog, const BoreholeInput& in);

// Cavity (well) made by an elongated charge in a borehole (art. 196-197, (55), (56)): the
// borehole depth and diameter. The charge mass from the borehole volume waits for question Г-6.
struct CavityInput {
    double depth = 0;     // h, depth of the cavity, м
    double diameter = 0;  // D, diameter of the cavity, м
    std::string mRow;     // Table 26 row (elongated column)
};
WorkResult solveCavity(const Catalog& catalog, const CavityInput& in);

}  // namespace pd
