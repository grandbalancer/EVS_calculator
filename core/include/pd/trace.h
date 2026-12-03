// Solution trace: every step shows the formula, the substitution, the result and the source,
// as the books do (docs/methods/evs.md, section 6). Rounding happens only for display.
#pragma once

#include "pd/catalog.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace pd {

struct CalcStep {
    std::string rule;          // method rule id, e.g. "r_series"
    std::string title;         // "Общее сопротивление сети"
    std::string formula;       // "Rобщ = rм + rуч + m · rд"
    std::string substitution;  // "50,625 + 22,5 + 100 · 2,5"
    double value = 0;          // in 'unit'
    std::string unit;          // display unit: Ом, А, В, м, шт
    std::vector<SourceRef> refs;
    std::string note;
    std::optional<bool> passed;  // set for a check step ("26 ≤ 130 пар"): value is not shown
};

struct CalcTrace {
    std::vector<CalcStep> steps;
    std::map<std::string, Status> records;  // data records used, by id (the UI flags non-verified ones)

    CalcStep& add(CalcStep step);
    void use(const Record& r) { records[r.id] = r.status; }
    std::string toText() const;  // plain-text listing for logs and tests
};

// Number for display: decimal comma, at most 'decimals' digits after it, trailing zeros removed.
std::string formatNumber(double v, int decimals = 3);

}  // namespace pd
