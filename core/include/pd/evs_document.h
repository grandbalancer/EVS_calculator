// ЭВС document: the drawn network with node positions, saved as a .evs file (JSON, format
// "evs-network/1"), and the reverse mode that builds such a document from the method parameters.
#pragma once

#include "pd/evs.h"
#include "pd/network.h"

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace pd {

class DocumentError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Grid coordinates (cells); the editor snaps to the grid and chooses the cell size.
struct Point {
    double x = 0, y = 0;
};

struct EvsDocument {
    std::string title;
    Network network;
    std::vector<Point> nodes;  // one per network node
    ResistanceOptions options; // slack margin for main and section wires
    std::string source;        // sources.json id, may be empty
    std::optional<CurrentKind> current;
};

// JSON text of a .evs file.
std::string saveEvs(const EvsDocument& doc);

// Reads a .evs file. Throws DocumentError with a Russian message (bad JSON, unknown format,
// broken node index). Catalog ids are not checked here: solveCircuit reports unknown ones.
EvsDocument loadEvs(const std::string& text);

// Reverse mode: the standard network for 'input' with an automatic layout on the grid.
// Source on the left, main line to the right; a series chain runs along the top row and back
// along the bottom row; parallel branches fan out from the ends of the main line as columns.
EvsDocument buildEvsDocument(const Catalog& catalog, const EvsInput& input);

}  // namespace pd
