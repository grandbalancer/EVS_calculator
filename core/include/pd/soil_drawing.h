// Tab 3 layouts for single charges: section and plan of the crater (ditch) with the charge at its
// depth, visible depth, bank and the destruction zone; camouflet with the heap of soil.
// Dimensions come from the solver (pd/soils.h); the crater outline follows RPR-69 fig. 95
// (art. 162) only in its sizes: the curve between the sized points is drawn smooth and is conventional.
#pragma once

#include "pd/drawing.h"
#include "pd/soils.h"

namespace pd {

Drawing drawCrater(const Catalog& catalog, const CraterInput& in, const SoilResult& r);
Drawing drawExternal(const Catalog& catalog, const ExternalInput& in, const SoilResult& r);
Drawing drawCamouflet(const Catalog& catalog, const CamoufletInput& in, const SoilResult& r);

}  // namespace pd
