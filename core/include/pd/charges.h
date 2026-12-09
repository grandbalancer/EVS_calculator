// Standard factory charges (charges.json, kind "standard_charge"): dimensions for the 2D layout
// and the printed effect by material ("rows"), and the choice of a standard charge for an element.
// The choice only compares the element with the printed effect; it adds no rule of its own
// (docs/methods/konstruktsii.md, section 10).
#pragma once

#include "pd/catalog.h"

#include <optional>
#include <string>
#include <vector>

namespace pd {

// One printed effect of a charge on a material (a row of its table).
struct ChargeEffect {
    std::string material;  // steel, steel_pack, armour, rc, masonry_concrete, soil, frozen_soil, wood, steel_rod, steel_cable
    std::string label;     // as in the book
    std::string variant;   // e.g. "кольцевой" / "полукольцевой"
    std::string note;
    std::optional<Quantity> distance;     // distance from the charge to the target (КЗ-4)
    std::optional<Quantity> thickness;    // pierced or cut thickness
    std::optional<Quantity> maxDiameter;  // largest diameter cut (rods, cables, wood)
    std::optional<Quantity> hole;         // hole diameter
    // СЗ-4П: number of strands for a thickness band
    std::optional<Quantity> strands;
    std::optional<Quantity> strandsConcrete;
    std::optional<Quantity> strandsPartialRebar;
    Status status = Status::Checked;
};

struct StandardCharge {
    const Record* record = nullptr;
    std::string group;  // concentrated, elongated, cumulative_concentrated, cumulative_elongated, cumulative_ring
    std::string shape;  // box, cylinder, tape, ring, flexible
    // Overall dimensions, m; 0 when the book does not print them.
    double length = 0, width = 0, height = 0, diameter = 0;
    double mass = 0, explosiveMass = 0;  // kg; 0 when not printed
    std::vector<ChargeEffect> effects;
};

// All standard charges of the catalog, in file order. Throws CatalogError on malformed rows.
std::vector<StandardCharge> standardCharges(const Catalog& catalog);

struct ChargeMatch {
    const StandardCharge* charge = nullptr;
    const ChargeEffect* effect = nullptr;
    int strands = 0;  // СЗ-4П: strands needed (for rc: to knock out the concrete)
    int strandsPartialRebar = 0;
    std::string text;  // one line for the result panel
};

// Standard charges whose printed effect covers an element of 'material' with the given size, m:
// thickness, or diameter for rods, cables and wood. Lightest charge first.
std::vector<ChargeMatch> findStandardCharges(const std::vector<StandardCharge>& charges, const std::string& material,
                                             double size);

}  // namespace pd
