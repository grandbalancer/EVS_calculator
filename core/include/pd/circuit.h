// General circuit solver (nodal analysis) for any network drawn on the canvas.
// It gives the total resistance and the share of the network current through every element.
// The books give no verdict for networks outside the method: results are labelled "вне методики"
// by the UI; the textbook verdict comes from solveEvs (docs/methods/evs.md).
#pragma once

#include "pd/network.h"

#include <string>
#include <vector>

namespace pd {

struct ElementFlow {
    double resistance = 0;     // Ом
    double currentPerAmp = 0;  // current through the element per 1 А of network current (sign: a -> b)
    double voltagePerAmp = 0;  // voltage a - b per 1 А of network current, В
    bool connected = true;     // false if the element is not in the part of the network fed by the source
};

struct CircuitResult {
    bool ok = false;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    double R = 0;                    // resistance between the terminals, Ом
    std::vector<ElementFlow> flows;  // in the order of Network::elements
    int weakestDetonator = -1;       // element index with the smallest |current|
    double weakestShare = 0;         // its |current| per 1 А of network current
    int detonatorCount = 0;
};

CircuitResult solveCircuit(const Catalog& catalog, const Network& network, const ResistanceOptions& options);

}  // namespace pd
