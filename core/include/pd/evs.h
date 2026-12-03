// Electric blasting network (ЭВС) calculation by the textbook method.
// Method passport: docs/methods/evs.md (approved 2026-11-15). Constants come from
// data/builtin/evs_method.json by rule id; formulas are coded here and cite those rules.
#pragma once

#include "pd/catalog.h"
#include "pd/source_sizing.h"
#include "pd/trace.h"

#include <optional>
#include <string>
#include <vector>

namespace pd {

enum class Scheme {
    Series,     // последовательная
    Pairs,      // последовательное соединение попарно-параллельных групп
    Parallel,   // параллельно-пучковая: n ветвей по одному ЭД
    Mixed,      // смешанная: n ветвей по m последовательных ЭД
    SeriesGzu   // последовательная с грозозащитным прибором ГЗУ перед каждым ЭД
};

enum class CurrentKind { Dc, Ac };

const char* schemeKey(Scheme s);   // series | pairs | parallel | mixed | series_gzu
const char* schemeName(Scheme s);  // Russian name for messages

// How the length of a wire run is measured.
enum class LengthBasis {
    Route,     // distance along the line; both conductors are counted (docs/data_digest.md, section 1)
    Conductor  // total length of single conductors, e.g. pieces between detonators in a series chain
};

struct WireRun {
    std::string wire;            // wires.json id; empty if 'resistance' is given or there is no wire
    double length = 0;           // m
    LengthBasis basis = LengthBasis::Route;
    bool margin = false;         // add the slack factor (user's choice, off by default)
    std::optional<double> resistance;  // Ом, entered directly instead of wire + length
};

struct EvsInput {
    Scheme scheme = Scheme::Series;
    std::string detonator = "edp";
    int detonators = 0;  // Series, SeriesGzu: m; Mixed: m in one branch
    int pairs = 0;       // Pairs: m_p
    int branches = 0;    // Parallel, Mixed: n
    WireRun main;        // магистральные провода
    WireRun section;     // участковые: all of them (Series, Pairs, SeriesGzu) or one branch (Parallel, Mixed)
    std::optional<double> marginFactor;  // default: line_margin.default_factor (1,125)
    std::optional<CurrentKind> current;  // default: from the source (stations, mains), else DC
    std::string source;                  // sources.json id; empty = no source check
};

enum class Verdict {
    Usable,     // обеспечивает взрыв сети
    NotUsable,  // не обеспечивает или не применяется для этой схемы
    NoData      // в книгах нет данных для этого сочетания
};

struct SourceCheck {
    std::string source;
    Verdict verdict = Verdict::NoData;
    std::string why;
    std::optional<BankSizing> bank;  // batteries and accumulators
    double bankCurrent = 0;          // А, current the source (battery) can give
    double extraResistor = 0;        // Ом, ГЗУ with КПМ-1/КПМ-2 (art. 128), 0 if not needed
    std::vector<std::string> notes;
};

struct EvsResult {
    bool ok = false;
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    CurrentKind current = CurrentKind::Dc;
    double rMain = 0;        // rм, Ом
    double rSection = 0;     // rуч, Ом
    double rDetonators = 0;  // detonator part of the formula, Ом (m·rд, mп·rд/2, rд/n, ...)
    double R = 0;            // Rобщ, Ом
    double I = 0;            // Iпотр, А
    double U = 0;            // Uпотр, В
    std::optional<SourceCheck> source;
    CalcTrace trace;
};

EvsResult solveEvs(const Catalog& catalog, const EvsInput& input);

}  // namespace pd
