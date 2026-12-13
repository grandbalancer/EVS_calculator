// Picture of an ЭВС document for reports, print and checks without Qt: wires with their
// length and resistance, detonators, ГЗУ and resistors as boxes, the current source between
// the terminals. Elements between the same two nodes are drawn side by side.
#pragma once

#include "pd/drawing.h"
#include "pd/evs_document.h"

namespace pd {

// Model units are grid cells (y up). Roles: "wire_main", "wire_section", "detonator", "gzu",
// "resistor", "source", "node". An element whose resistance is unknown gets no resistance text.
Drawing drawEvs(const Catalog& catalog, const EvsDocument& doc);

}  // namespace pd
