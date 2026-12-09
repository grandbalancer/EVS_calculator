// Tab 2 charge layouts: plan, section and side views of an element with its charge, to scale,
// with dimensions. Placement follows RPR-69 chapter IV (docs/methods/konstruktsii.md, section 12):
// log art. 132 fig. 66; beam art. 133 fig. 69; non-contact art. 137 fig. 74; sheet art. 140 fig. 76;
// steel beams art. 141 figs. 77, 79; pipes art. 142 fig. 82; rods art. 143; cables art. 144 fig. 84;
// underwater art. 145 fig. 86; masonry art. 147-149 figs. 89-91 and the schemes of Table 20.
// The computed charge is drawn as the solid volume of its accepted TNT blocks (sizes from charges.json);
// how the blocks are stacked is not prescribed by the book and is drawn as one body.
#pragma once

#include "pd/charges.h"
#include "pd/drawing.h"
#include "pd/structures.h"

namespace pd {

// 'standard' (optional): draw this standard factory charge instead of the TNT blocks.
// A failed result gives a drawing without views and with the errors as notes.
Drawing drawWood(const Catalog& catalog, const WoodInput& in, const StructResult& r, const ChargeMatch* standard = nullptr);
Drawing drawSteel(const Catalog& catalog, const SteelInput& in, const StructResult& r, const ChargeMatch* standard = nullptr);
Drawing drawMasonry(const Catalog& catalog, const MasonryInput& in, const StructResult& r,
                    const ChargeMatch* standard = nullptr);

// A standard charge alone: top and side views with its overall dimensions (mm).
Drawing drawStandardCharge(const StandardCharge& c);

// Volume of TNT per kilogram, m³/kg, from the large block's size and mass (derived).
double tntVolumePerKg(const Catalog& catalog);

}  // namespace pd
