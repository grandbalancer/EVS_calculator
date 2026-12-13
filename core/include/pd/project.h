// Project files of tabs 2 and 3: what the user entered for one calculation, saved as JSON
// (format "pd-charges/1", extension .pdz). The ЭВС tab keeps its own .evs files (evs_document.h).
// Lengths are stored in metres (SI) whatever the tab shows; catalog rows by their keys.
#pragma once

#include "pd/evs_document.h"  // DocumentError
#include "pd/soils.h"
#include "pd/structures.h"

#include <string>

namespace pd {

struct ChargesProject {
    enum class Kind {
        Wood, Steel, Masonry,                                   // tab 2
        Crater, External, Camouflet,                            // tab 3, throw charges
        StoneThrow, Boulder, PotShot, Borehole, Cavity          // tab 3, special works
    } kind = Kind::Wood;
    std::string title;
    std::string standardCharge;  // charges.json id chosen for the layout, may be empty
    WoodInput wood;
    SteelInput steel;
    MasonryInput masonry;
    CraterInput crater;
    ExternalInput external;
    CamoufletInput camouflet;
    double stoneVolume = 0;
    BoulderInput boulder;
    PotShotInput potShot;
    BoreholeInput borehole;
    CavityInput cavity;
};

const char* projectKindKey(ChargesProject::Kind k);  // "wood", "crater", ...
bool isSoilsKind(ChargesProject::Kind k);              // tab 3

// JSON text of a .pdz file: only the input of the chosen kind is written.
std::string saveProject(const ChargesProject& p);

// Reads a .pdz file. Throws DocumentError with a Russian message. Missing fields keep their
// defaults, so files from older versions still open; unknown enum values are errors.
ChargesProject loadProject(const std::string& text);

}  // namespace pd
