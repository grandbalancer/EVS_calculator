// Network graph shared by the ЭВС editor and the reverse mode (PLAN.md, section 3, decision 6).
// Every element connects two nodes. A drawn wire is ONE conductor: a two-wire line is two elements.
#pragma once

#include "pd/catalog.h"
#include "pd/evs.h"

#include <optional>
#include <string>
#include <vector>

namespace pd {

enum class ElementKind {
    Wire,       // one conductor of a wire from wires.json
    Detonator,  // electric detonator from detonators.json (calculated resistance r_calc)
    Gzu,        // lightning protection device ГЗУ (coil resistance from evs_method.json 'gzu')
    Resistor    // a resistance entered by the user (e.g. an extra resistor in the main line)
};

enum class WireRole { Main, Section };  // магистральный / участковый: the slack margin is chosen per role

struct NetElement {
    ElementKind kind = ElementKind::Wire;
    int a = 0, b = 0;                  // node indices
    std::string ref;                   // wire or detonator id
    double length = 0;                 // m, conductor length (Wire)
    WireRole role = WireRole::Section; // Wire
    std::optional<double> resistance;  // Ом: required for Resistor, overrides the catalog otherwise
};

struct Network {
    int nodeCount = 0;
    int plus = -1, minus = -1;  // terminals where the current source is connected
    std::vector<NetElement> elements;

    int addNode() { return nodeCount++; }
    int add(const NetElement& e) {
        elements.push_back(e);
        return static_cast<int>(elements.size()) - 1;
    }
};

struct ResistanceOptions {
    bool marginMain = false;
    bool marginSection = false;
    std::optional<double> marginFactor;  // default: line_margin.default_factor
};

// Resistance of one element, Ом. Throws CatalogError for unknown ids or missing data.
double elementResistance(const Catalog& catalog, const NetElement& e, const ResistanceOptions& options);

// Graph of a standard scheme from the method parameters (reverse mode, before layout).
// Section wires are split evenly into pieces between the detonators; each main line is two conductors.
struct StandardNetwork {
    Network network;
    ResistanceOptions options;
};
StandardNetwork buildStandardNetwork(const Catalog& catalog, const EvsInput& input);

}  // namespace pd
