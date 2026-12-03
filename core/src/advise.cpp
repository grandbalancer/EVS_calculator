#include "pd/advise.h"

#include <algorithm>
#include <tuple>

namespace pd {

namespace {

int kindRank(const std::string& kind) {
    if (kind == "capacitor_machine") return 0;
    if (kind == "magnetoelectric_machine") return 1;
    if (kind == "power_station") return 2;
    if (kind == "mains") return 3;
    if (kind == "accumulator") return 4;
    if (kind == "dry_battery") return 5;
    return 6;
}

int totalDetonators(const EvsInput& in) {
    switch (in.scheme) {
        case Scheme::Series:
        case Scheme::SeriesGzu: return in.detonators;
        case Scheme::Pairs: return 2 * in.pairs;
        case Scheme::Parallel: return in.branches;
        case Scheme::Mixed: return in.branches * in.detonators;
    }
    return 0;
}

// Number of branches the section run is given for (1 = all section wires).
int sectionBranches(const EvsInput& in) {
    return in.scheme == Scheme::Parallel || in.scheme == Scheme::Mixed ? in.branches : 1;
}

WireRun scaled(WireRun run, double k) {
    run.length *= k;
    if (run.resistance) *run.resistance *= k;
    return run;
}

// Russian plural: 1 пара, 2 пары, 5 пар.
std::string count(int n, const char* one, const char* few, const char* many) {
    const int t = n % 100, u = n % 10;
    const char* w = (t >= 11 && t <= 14) ? many : u == 1 ? one : (u >= 2 && u <= 4) ? few : many;
    return std::to_string(n) + " " + w;
}

std::string schemeText(const EvsInput& in) {
    switch (in.scheme) {
        case Scheme::Series: return "последовательная, " + std::to_string(in.detonators) + " ЭД";
        case Scheme::SeriesGzu: return "последовательная с ГЗУ, " + std::to_string(in.detonators) + " ЭД";
        case Scheme::Pairs: return "попарно-параллельные группы, " + count(in.pairs, "пара", "пары", "пар");
        case Scheme::Parallel: return "параллельно-пучковая, " + count(in.branches, "ветвь", "ветви", "ветвей");
        case Scheme::Mixed:
            return "смешанная, " + count(in.branches, "ветвь", "ветви", "ветвей") + " по " +
                   std::to_string(in.detonators) + " ЭД";
    }
    return "";
}

bool usable(const EvsResult& r) {
    return r.ok && r.source && r.source->verdict == Verdict::Usable;
}

Advice make(AdviceKind kind, const EvsInput& in, const EvsResult& r, std::string text) {
    Advice a;
    a.kind = kind;
    a.text = std::move(text);
    a.input = in;
    a.R = r.R;
    a.I = r.I;
    a.U = r.U;
    a.verdict = r.source ? r.source->why : std::string();
    a.sourceCount = r.source && r.source->bank ? r.source->bank->total() : 1;
    return a;
}

void sources(const Catalog& cat, const EvsInput& input, int limit, std::vector<Advice>& out) {
    struct Cand {
        int rank, count;
        std::string name;
        Advice advice;
    };
    std::vector<Cand> cands;
    for (const CurrentSource& s : cat.sources().all()) {
        if (s.id == input.source) continue;
        EvsInput v = input;
        v.source = s.id;
        v.current.reset();  // the source decides DC or AC
        const EvsResult r = solveEvs(cat, v);
        if (!usable(r)) continue;
        Advice a = make(AdviceKind::Source, v, r, "Источник " + s.name);
        if (a.sourceCount > 1) a.text += ": " + r.source->why;
        cands.push_back(Cand{kindRank(s.kind), a.sourceCount, s.name, a});
    }
    std::stable_sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) {
        return std::tie(x.rank, x.count) < std::tie(y.rank, y.count);
    });
    for (int i = 0; i < static_cast<int>(cands.size()) && i < limit; ++i) out.push_back(cands[i].advice);
}

void schemes(const Catalog& cat, const EvsInput& input, int limit, std::vector<Advice>& out) {
    if (input.scheme == Scheme::SeriesGzu) return;  // ГЗУ stands before every detonator: keep the scheme
    const int D = totalDetonators(input);
    const WireRun totalSection = scaled(input.section, sectionBranches(input));

    std::vector<EvsInput> variants;
    auto variant = [&](Scheme s, int detonators, int pairs, int branches) {
        EvsInput v = input;
        v.scheme = s;
        v.detonators = detonators;
        v.pairs = pairs;
        v.branches = branches;
        v.section = scaled(totalSection, 1.0 / sectionBranches(v));
        variants.push_back(v);
    };
    variant(Scheme::Series, D, 0, 0);
    if (D % 2 == 0) variant(Scheme::Pairs, 0, D / 2, 0);
    for (int n = 2; n <= D / 2; ++n)
        if (D % n == 0) variant(Scheme::Mixed, D / n, 0, n);
    if (D > 1) variant(Scheme::Parallel, 0, 0, D);

    struct Cand {
        double R;
        Advice advice;
    };
    std::vector<Cand> cands;
    for (const EvsInput& v : variants) {
        if (v.scheme == input.scheme && totalDetonators(v) == D && v.branches == input.branches &&
            v.detonators == input.detonators && v.pairs == input.pairs)
            continue;
        const EvsResult r = solveEvs(cat, v);
        if (!usable(r)) continue;
        Advice a = make(AdviceKind::Scheme, v, r, "Схема: " + schemeText(v));
        if (sectionBranches(v) > 1 && sectionBranches(v) != sectionBranches(input))
            a.note = "участковые провода той же общей длины, поровну на каждую ветвь";
        else if (sectionBranches(v) != sectionBranches(input))
            a.note = "участковые провода той же общей длины, что во всех ветвях исходной схемы";
        cands.push_back(Cand{r.R, a});
    }
    std::stable_sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) { return x.R < y.R; });
    for (int i = 0; i < static_cast<int>(cands.size()) && i < limit; ++i) out.push_back(cands[i].advice);
}

void wires(const Catalog& cat, const EvsInput& input, int limit, std::vector<Advice>& out) {
    struct Cand {
        double R;
        Advice advice;
    };
    std::vector<Cand> cands;
    auto nameOf = [&](const std::string& id) {
        const Wire* w = cat.wires().find(id);
        return w ? w->name : id;
    };
    auto tryRun = [&](bool main, bool section, const Wire& w) {
        EvsInput v = input;
        if (main) v.main.wire = w.id;
        if (section) v.section.wire = w.id;
        const EvsResult r = solveEvs(cat, v);
        if (!usable(r)) return;
        std::string text;
        if (main && section)
            text = "Магистраль и участки из провода " + w.name;
        else if (main)
            text = "Магистраль из провода " + w.name + " вместо " + nameOf(input.main.wire);
        else
            text = "Участки из провода " + w.name + " вместо " + nameOf(input.section.wire);
        cands.push_back(Cand{r.R, make(AdviceKind::Wire, v, r, text)});
    };
    const bool mainWire = !input.main.wire.empty() && !input.main.resistance;
    const bool sectionWire = !input.section.wire.empty() && !input.section.resistance;
    for (const Wire& w : cat.wires().all()) {
        if (mainWire && w.id != input.main.wire) tryRun(true, false, w);
        if (sectionWire && w.id != input.section.wire) tryRun(false, true, w);
        if (mainWire && sectionWire && w.id != input.main.wire && w.id != input.section.wire) tryRun(true, true, w);
    }
    std::stable_sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) { return x.R < y.R; });
    for (int i = 0; i < static_cast<int>(cands.size()) && i < limit; ++i) out.push_back(cands[i].advice);
}

}  // namespace

std::vector<Advice> adviseEvs(const Catalog& catalog, const EvsInput& input, const AdviseOptions& options) {
    std::vector<Advice> out;
    const EvsResult base = solveEvs(catalog, input);
    if (!base.ok || usable(base)) return out;
    sources(catalog, input, options.maxSources, out);
    if (input.source.empty()) return out;
    schemes(catalog, input, options.maxSchemes, out);
    wires(catalog, input, options.maxWires, out);
    return out;
}

}  // namespace pd
