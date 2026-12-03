// "Что исправить": when the chosen source does not fire the network, try other sources,
// other connection schemes of the same detonators and other wires from the catalog, and keep
// the variants for which the textbook solver (solveEvs) says the source is usable.
// No new rules: every variant is checked by the same method as the user's own input.
#pragma once

#include "pd/evs.h"

#include <string>
#include <vector>

namespace pd {

enum class AdviceKind {
    Source,  // другой источник тока
    Scheme,  // другая схема соединения тех же ЭД
    Wire     // другой провод магистрали или участков
};

struct Advice {
    AdviceKind kind = AdviceKind::Source;
    std::string text;    // one line for the result panel
    std::string note;    // assumption behind the variant, if any
    EvsInput input;      // the changed input: the UI can apply it
    double R = 0, I = 0, U = 0;
    std::string verdict; // SourceCheck::why of the variant
    int sourceCount = 1; // batteries in the bank, 1 for other sources
};

struct AdviseOptions {
    int maxSources = 6;   // best usable sources to list
    int maxSchemes = 4;
    int maxWires = 4;
};

// Variants for 'input'. With no source in the input, lists usable sources only.
// Returns nothing if the input itself has errors or its source is already usable.
std::vector<Advice> adviseEvs(const Catalog& catalog, const EvsInput& input, const AdviseOptions& options = {});

}  // namespace pd
