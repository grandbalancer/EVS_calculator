// Recognises a standard scheme of the method (docs/methods/evs.md, section 3) in a drawn network,
// so that the textbook verdict (solveEvs) can be given for it. The network is reduced to series
// and parallel parts; the result is an EvsInput with the summed resistances rм and rуч.
#pragma once

#include "pd/evs.h"
#include "pd/network.h"

#include <string>
#include <vector>

namespace pd {

struct Recognition {
    bool standard = false;  // the network is one of the method's schemes
    std::string why;        // reason when it is not (shown with "вне методики")
    EvsInput input;         // scheme, detonator, counts, main/section as resistances; no source
    std::vector<std::string> notes;
};

Recognition recognizeScheme(const Catalog& catalog, const Network& network, const ResistanceOptions& options);

}  // namespace pd
