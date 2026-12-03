#include "pd/trace.h"

#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace pd {

CalcStep& CalcTrace::add(CalcStep step) {
    steps.push_back(std::move(step));
    return steps.back();
}

std::string formatNumber(double v, int decimals) {
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << std::fixed << std::setprecision(decimals) << v;
    std::string s = os.str();
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0") s = "0";
    for (char& c : s)
        if (c == '.') c = ',';
    return s;
}

std::string CalcTrace::toText() const {
    std::string out;
    for (const CalcStep& s : steps) {
        out += s.title + ": " + s.formula;
        if (s.passed) {
            if (!s.substitution.empty()) out += ": " + s.substitution;
            out += *s.passed ? "  -> да" : "  -> нет";
        } else {
            if (!s.substitution.empty()) out += " = " + s.substitution;
            out += " = " + formatNumber(s.value) + (s.unit.empty() ? "" : " " + s.unit);
        }
        if (!s.refs.empty()) {
            out += "  [";
            for (std::size_t i = 0; i < s.refs.size(); ++i) out += (i ? "; " : "") + s.refs[i].text();
            out += "]";
        }
        out += "\n";
        if (!s.note.empty()) out += "    " + s.note + "\n";
    }
    return out;
}

}  // namespace pd
