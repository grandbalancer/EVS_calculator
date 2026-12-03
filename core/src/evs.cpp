#include "pd/evs.h"

#include <cmath>

namespace pd {

const char* schemeKey(Scheme s) {
    switch (s) {
        case Scheme::Series: return "series";
        case Scheme::Pairs: return "pairs";
        case Scheme::Parallel: return "parallel";
        case Scheme::Mixed: return "mixed";
        case Scheme::SeriesGzu: return "series_gzu";
    }
    return "?";
}

const char* schemeName(Scheme s) {
    switch (s) {
        case Scheme::Series: return "последовательная";
        case Scheme::Pairs: return "последовательное соединение попарно-параллельных групп";
        case Scheme::Parallel: return "параллельно-пучковая";
        case Scheme::Mixed: return "смешанная";
        case Scheme::SeriesGzu: return "последовательная с ГЗУ";
    }
    return "?";
}

namespace {

using std::string;

string f(double v, int decimals = 3) {
    return formatNumber(v, decimals);
}

string n2s(int v) {
    return std::to_string(v);
}

std::vector<SourceRef> join(std::vector<SourceRef> a, const std::vector<SourceRef>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

constexpr double kEps = 1e-9;

class Solver {
public:
    Solver(const Catalog& c, const EvsInput& in, EvsResult& r) : cat_(c), in_(in), res_(r) {}

    void run() {
        if (!validate()) return;
        std::optional<double> rm = wireRun(in_.main, "магистральных проводов", "rм");
        std::optional<double> ru = wireRun(in_.section, "участковых проводов", "rуч");
        if (!rm || !ru) return;
        res_.rMain = *rm;
        res_.rSection = *ru;
        network();
        if (src_) checkSource();
        res_.ok = res_.errors.empty();
    }

private:
    const Catalog& cat_;
    const EvsInput& in_;
    EvsResult& res_;
    const Detonator* det_ = nullptr;
    const CurrentSource* src_ = nullptr;

    CalcTrace& tr() { return res_.trace; }
    const std::vector<SourceRef>& refs(const string& rule) const { return cat_.rule(rule).sources; }

    bool fail(const string& msg) {
        res_.errors.push_back(msg);
        return false;
    }

    string acKey() const { return res_.current == CurrentKind::Ac ? "ac" : "dc"; }
    string currentName() const { return res_.current == CurrentKind::Ac ? "переменный ток" : "постоянный ток"; }

    bool validate() {
        det_ = cat_.detonators().find(in_.detonator);
        if (!det_) return fail("Нет электродетонатора «" + in_.detonator + "» в базе");
        if (!det_->param("r_calc"))
            return fail("Для " + det_->name + " в книгах нет электрических параметров: сеть не рассчитывается");

        switch (in_.scheme) {
            case Scheme::Series:
            case Scheme::SeriesGzu:
                if (in_.detonators < 1) return fail("Число электродетонаторов должно быть не меньше 1");
                break;
            case Scheme::Pairs:
                if (in_.pairs < 1) return fail("Число пар электродетонаторов должно быть не меньше 1");
                break;
            case Scheme::Parallel:
                if (in_.branches < 1) return fail("Число ветвей должно быть не меньше 1");
                break;
            case Scheme::Mixed:
                if (in_.branches < 1) return fail("Число ветвей должно быть не меньше 1");
                if (in_.detonators < 1) return fail("Число электродетонаторов в ветви должно быть не меньше 1");
                break;
        }

        string srcKind;
        if (!in_.source.empty()) {
            src_ = cat_.sources().find(in_.source);
            if (!src_) return fail("Нет источника тока «" + in_.source + "» в базе");
            srcKind = src_->paramText("current_kind");
        }
        if (in_.current && !srcKind.empty() && (*in_.current == CurrentKind::Ac) != (srcKind == "ac"))
            return fail("Род тока сети не совпадает с родом тока источника " + src_->name);
        if (in_.current)
            res_.current = *in_.current;
        else
            res_.current = srcKind == "ac" ? CurrentKind::Ac : CurrentKind::Dc;

        if (in_.marginFactor && *in_.marginFactor < 1)
            return fail("Коэффициент запаса длины должен быть не меньше 1");
        return true;
    }

    double marginFactor() const {
        return in_.marginFactor ? *in_.marginFactor : cat_.ruleValue("line_margin", "default_factor");
    }

    std::optional<double> wireRun(const WireRun& run, const string& what, const string& sym) {
        if (run.resistance) {
            if (*run.resistance < 0) {
                fail("Сопротивление " + what + " не может быть отрицательным");
                return std::nullopt;
            }
            CalcStep s;
            s.title = "Сопротивление " + what;
            s.formula = sym + " (задано)";
            s.value = *run.resistance;
            s.unit = "Ом";
            tr().add(s);
            return *run.resistance;
        }
        if (run.length < 0) {
            fail("Длина " + what + " не может быть отрицательной");
            return std::nullopt;
        }
        if (run.wire.empty()) {
            if (run.length > 0) {
                fail("Не выбран тип " + what);
                return std::nullopt;
            }
            return 0.0;
        }
        const Wire* w = cat_.wires().find(run.wire);
        if (!w) {
            fail("Нет провода «" + run.wire + "» в базе");
            return std::nullopt;
        }
        tr().use(*w);

        double L = run.length;
        if (run.margin) {
            const double k = marginFactor();
            CalcStep s;
            s.rule = "line_margin";
            s.title = "Длина " + what + " с запасом";
            s.formula = "L = Lр · k";
            s.substitution = f(L) + " · " + f(k, 4);
            s.value = L * k;
            s.unit = "м";
            s.refs = refs("line_margin");
            tr().add(s);
            L *= k;
        }

        // docs/data_digest.md, section 1: СПП-2 (cores=2, r_basis=wire) gives the loop of both cores;
        // single-core wires and per-core values need two conductors along a route.
        const bool loop = w->cores == 2 && w->basis == WireBasis::Wire;
        double factor = 1;
        string note;
        if (run.basis == LengthBasis::Route) {
            if (loop) {
                note = w->name + ": сопротивление 1 км дано для обеих жил, длина линии равна расстоянию";
            } else if (w->cores == 1) {
                factor = 2;
                note = w->name + ": одножильный провод, линия из двух проводов, длина в оба конца";
            } else {
                factor = 2;
                note = w->name + ": сопротивление 1 км дано для одной жилы, в линии две жилы";
            }
        } else {
            if (loop) {
                factor = 0.5;
                note = w->name + ": сопротивление 1 км дано для обеих жил, на один проводник половина";
            } else {
                note = "L — общая длина проводников";
            }
        }
        const double rkm = w->ohmPerMeter() * 1000;  // Ом/км, as in the books
        const double r = factor * L * rkm / 1000;

        CalcStep s;
        s.rule = "wire_resistance";
        s.title = "Сопротивление " + what;
        if (factor == 2) {
            s.formula = sym + " = 2 · L · rпр / 1000";
            s.substitution = "2 · " + f(L) + " · " + f(rkm) + " / 1000";
        } else if (factor == 0.5) {
            s.formula = sym + " = L · (rпр / 2) / 1000";
            s.substitution = f(L) + " · (" + f(rkm) + " / 2) / 1000";
        } else {
            s.formula = sym + " = L · rпр / 1000";
            s.substitution = f(L) + " · " + f(rkm) + " / 1000";
        }
        s.value = r;
        s.unit = "Ом";
        s.refs = refs("wire_resistance");
        if (!w->sources.empty()) s.refs.push_back(w->sources.front());
        s.note = note;
        tr().add(s);
        return r;
    }

    void network() {
        tr().use(*det_);
        const double rd = det_->requireParam("r_calc").value();
        {
            CalcStep s;
            s.title = "Расчётное сопротивление ЭД";
            s.formula = "rд (" + det_->name + ")";
            s.value = rd;
            s.unit = "Ом";
            s.refs = det_->sources;
            tr().add(s);
        }

        const double rm = res_.rMain, ru = res_.rSection;
        CalcStep R;
        R.title = "Общее сопротивление сети";
        R.unit = "Ом";
        CalcStep I;
        I.title = "Потребный ток";
        I.unit = "А";

        switch (in_.scheme) {
            case Scheme::Series: {
                const int m = in_.detonators;
                res_.rDetonators = m * rd;
                R.rule = "r_series";
                R.formula = "Rобщ = rм + rуч + m · rд";
                R.substitution = f(rm) + " + " + f(ru) + " + " + n2s(m) + " · " + f(rd);
                res_.R = rm + ru + res_.rDetonators;
                seriesCurrent(I, "i_series");
                break;
            }
            case Scheme::SeriesGzu: {
                const int m = in_.detonators;
                const double rg = cat_.ruleValue("gzu", "r_coil");
                res_.rDetonators = m * (rd + rg);
                R.rule = "gzu";
                R.formula = "Rобщ = rм + rуч + m · (rд + rг)";
                R.substitution = f(rm) + " + " + f(ru) + " + " + n2s(m) + " · (" + f(rd) + " + " + f(rg) + ")";
                res_.R = rm + ru + res_.rDetonators;
                seriesCurrent(I, "i_series");
                break;
            }
            case Scheme::Pairs: {
                const int mp = in_.pairs;
                res_.rDetonators = mp * rd / 2;
                R.rule = "r_pairs";
                R.formula = "Rобщ = rм + rуч + mп · rд / 2";
                R.substitution = f(rm) + " + " + f(ru) + " + " + n2s(mp) + " · " + f(rd) + " / 2";
                res_.R = rm + ru + res_.rDetonators;
                seriesCurrent(I, "i_pairs");
                break;
            }
            case Scheme::Parallel: {
                const int n = in_.branches;
                res_.rDetonators = rd / n;
                R.rule = "r_parallel";
                R.formula = "Rобщ = rм + (rуч + rд) / n";
                R.substitution = f(rm) + " + (" + f(ru) + " + " + f(rd) + ") / " + n2s(n);
                res_.R = rm + (ru + rd) / n;
                const double i1 = det_->requireParam(acKey() == "ac" ? "i_calc_single_ac" : "i_calc_single_dc").value();
                res_.I = n * i1;
                I.rule = "i_parallel";
                I.formula = "Iпотр = n · i";
                I.substitution = n2s(n) + " · " + f(i1);
                I.refs = join(refs("i_parallel"), det_->sources);
                I.note = "i — расчётный ток одиночного ЭД, " + currentName();
                break;
            }
            case Scheme::Mixed: {
                const int n = in_.branches, m = in_.detonators;
                res_.rDetonators = m * rd / n;
                R.rule = "r_mixed";
                R.formula = "Rобщ = rм + (rуч + m · rд) / n";
                R.substitution = f(rm) + " + (" + f(ru) + " + " + n2s(m) + " · " + f(rd) + ") / " + n2s(n);
                res_.R = rm + (ru + m * rd) / n;
                const double ib = cat_.ruleValue("i_series", acKey());
                res_.I = n * ib;
                I.rule = "i_mixed";
                I.formula = "Iпотр = n · Iветви";
                I.substitution = n2s(n) + " · " + f(ib);
                I.refs = join(refs("i_mixed"), refs("i_series"));
                I.note = "ток ветви как для последовательной сети, " + currentName();
                break;
            }
        }

        R.value = res_.R;
        R.refs = refs(R.rule);
        tr().add(R);

        I.value = res_.I;
        tr().add(I);

        res_.U = res_.I * res_.R;
        CalcStep U;
        U.rule = "u_required";
        U.title = "Потребное напряжение";
        U.formula = "Uпотр = Iпотр · Rобщ";
        U.substitution = f(res_.I) + " · " + f(res_.R);
        U.value = res_.U;
        U.unit = "В";
        U.refs = refs("u_required");
        tr().add(U);
    }

    void seriesCurrent(CalcStep& I, const string& rule) {
        res_.I = cat_.ruleValue(rule, acKey());
        I.rule = rule;
        I.formula = "Iпотр";
        I.note = "схема: " + string(schemeName(in_.scheme)) + ", " + currentName();
        I.refs = refs(rule);
    }

    // ---- current source -------------------------------------------------------------------

    void checkSource() {
        SourceCheck sc;
        sc.source = src_->id;
        tr().use(*src_);
        if (src_->isMachine())
            checkMachine(sc);
        else
            checkSupply(sc);
        res_.source = sc;
    }

    CalcStep check(const string& rule, const string& title, const string& formula, const string& subst,
                   bool ok, std::vector<SourceRef> extra = {}) {
        CalcStep s;
        s.rule = rule;
        s.title = title;
        s.formula = formula;
        s.substitution = subst;
        s.passed = ok;
        s.refs = join(refs(rule), extra);
        return s;
    }

    static string cmp(double a, double b, bool ok, const string& unit) {
        return f(a) + (ok ? " ≤ " : " > ") + f(b) + (unit.empty() ? "" : " " + unit);
    }

    void checkMachine(SourceCheck& sc) {
        std::vector<const MachineLimit*> rows;
        for (const MachineLimit& l : src_->limits)
            if (l.ed == det_->id) rows.push_back(&l);
        if (rows.empty()) {
            sc.verdict = Verdict::NoData;
            sc.why = "В таблице машинки " + src_->name + " нет данных для " + det_->name;
            return;
        }
        auto row = [&](const string& scheme) -> const MachineLimit* {
            for (const MachineLimit* l : rows)
                if (l->scheme == scheme) return l;
            return nullptr;
        };
        const string title = "Проверка машинки " + src_->name;

        if (in_.scheme == Scheme::SeriesGzu) {
            checkGzuMachine(sc);
            return;
        }

        if (in_.scheme == Scheme::Mixed) {
            const MachineLimit* L = row("parallel");
            if (src_->kind != "capacitor_machine" || src_->set != "rpr69" || !L) {
                sc.verdict = Verdict::NotUsable;
                sc.why = "Смешанной схемы нет в таблице машинки " + src_->name + ": для неё машинка не применяется";
                return;
            }
            // RPR art. 114: stepped attachment of branches, checked against the parallel row.
            const MachineLimit& lim = *L;
            const Record& rule = cat_.rule("stepped_parallel_capacitor");
            const double maxBr = rule.requireParam("max_branches").upper();
            const double maxR = lim.maxR.upper();
            const bool okN = in_.branches <= maxBr + kEps;
            const bool okR = res_.R <= maxR + kEps;
            CalcStep s = check("stepped_parallel_capacitor", title, "n ≤ nmax, Rобщ ≤ Rmax (параллельное соединение)",
                               cmp(in_.branches, maxBr, okN, "ветвей") + "; " + cmp(res_.R, maxR, okR, "Ом"),
                               okN && okR, {lim.source});
            s.note = "соседние ветви присоединяются к магистрали не дальше " +
                     rule.requireParam("max_spacing").raw + " м друг от друга, в ветвях одинаковое число ЭД";
            tr().add(s);
            sc.verdict = okN && okR ? Verdict::Usable : Verdict::NotUsable;
            sc.why = okN && okR ? "Ветви присоединяются ступенчато (ст. 114), число ветвей и сопротивление в пределах таблицы"
                                : (!okN ? "Больше ветвей, чем допускает ст. 114" : "Сопротивление сети больше допустимого для машинки");
            sc.notes.push_back(s.note);
            return;
        }

        const string key = schemeKey(in_.scheme);
        const MachineLimit* L = row(key);
        if (!L) {
            sc.verdict = Verdict::NotUsable;
            sc.why = "Схемы «" + string(schemeName(in_.scheme)) + "» нет в таблице машинки " + src_->name +
                     ": для неё машинка не применяется";
            return;
        }
        const int count = in_.scheme == Scheme::Series ? in_.detonators
                          : in_.scheme == Scheme::Pairs ? in_.pairs
                                                        : in_.branches;
        const string unit = in_.scheme == Scheme::Pairs ? "пар" : "шт";
        const double maxN = L->maxCount.upper(), maxR = L->maxR.upper();
        const bool okN = count <= maxN + kEps;
        const bool okR = res_.R <= maxR + kEps;
        tr().add(check("capacitor_machine_check", title, "N ≤ Nmax, Rобщ ≤ Rmax",
                       cmp(count, maxN, okN, unit) + "; " + cmp(res_.R, maxR, okR, "Ом"), okN && okR, {L->source}));
        sc.verdict = okN && okR ? Verdict::Usable : Verdict::NotUsable;
        if (okN && okR)
            sc.why = "Число ЭД и сопротивление сети в пределах таблицы машинки";
        else if (!okN && !okR)
            sc.why = "Больше ЭД и больше сопротивление, чем допускает машинка";
        else if (!okN)
            sc.why = "Больше ЭД, чем допускает машинка";
        else
            sc.why = "Сопротивление сети больше допустимого для машинки";
    }

    // RPR art. 128: КПМ-1 and КПМ-2 with ГЗУ, formulas (17), (18).
    void checkGzuMachine(SourceCheck& sc) {
        if ((src_->id != "kpm1" && src_->id != "kpm2") || det_->id != "edp") {
            sc.verdict = Verdict::NoData;
            sc.why = "Проверка сети с ГЗУ дана в РПР-69 (ст. 128) только для КПМ-1 и КПМ-2 с ЭДП";
            return;
        }
        const int m = in_.detonators;
        const double base = res_.rMain + res_.rSection + 12.5 * m;
        const double u = 18750 / base;
        CalcStep s;
        s.rule = "gzu_capacitor_check";
        s.title = "Напряжение на ГЗУ";
        s.formula = "U = 18750 / (rм + rуч + 12,5 · m)";
        s.substitution = "18750 / (" + f(res_.rMain) + " + " + f(res_.rSection) + " + 12,5 · " + n2s(m) + ")";
        s.value = u;
        s.unit = "В";
        s.refs = refs("gzu_capacitor_check");
        tr().add(s);

        const double uIgn = cat_.ruleValue("gzu", "u_ignition");
        sc.verdict = Verdict::Usable;
        if (u < uIgn) {
            sc.why = "U < " + f(uIgn) + " В: машинка применяется без добавочного сопротивления";
            return;
        }
        sc.extraResistor = 325 - base;
        CalcStep a;
        a.rule = "gzu_capacitor_check";
        a.title = "Добавочное сопротивление в магистраль";
        a.formula = "rдоб ≥ 325 − (rм + rуч + 12,5 · m)";
        a.substitution = "325 − " + f(base);
        a.value = sc.extraResistor;
        a.unit = "Ом";
        a.refs = refs("gzu_capacitor_check");
        a.note = "общее сопротивление с добавочным не должно превышать предела машинки";
        tr().add(a);
        sc.why = "U ≥ " + f(uIgn) + " В: в магистраль включается добавочное сопротивление не менее " +
                 f(sc.extraResistor, 1) + " Ом";
    }

    void checkSupply(SourceCheck& sc) {
        const double U = res_.U, I = res_.I;
        const string kind = src_->kind;
        const string title = "Проверка источника " + src_->name;

        if (kind == "mains") {
            const double u = src_->requireParam("u").value();
            const bool ok = U <= u + kEps;
            CalcStep s = check("source_selection", title, "Uпотр ≤ Uсети", cmp(U, u, ok, "В"), ok, src_->sources);
            s.note = "ток сети не ограничен, допускается любая схема соединения (ст. 96)";
            tr().add(s);
            sc.verdict = ok ? Verdict::Usable : Verdict::NotUsable;
            sc.why = ok ? "Напряжение сети достаточно" : "Напряжение сети меньше потребного";
            return;
        }

        if (kind == "power_station") {
            const double u = src_->requireParam("u").value();
            const double i = src_->requireParam("i_nom").value();
            const bool okU = U <= u + kEps, okI = I <= i + kEps;
            tr().add(check("source_selection", title, "Uпотр ≤ Uном, Iпотр ≤ Iном",
                           cmp(U, u, okU, "В") + "; " + cmp(I, i, okI, "А"), okU && okI, src_->sources));
            sc.bankCurrent = i;
            sc.verdict = okU && okI ? Verdict::Usable : Verdict::NotUsable;
            sc.why = okU && okI ? "Номинальные напряжение и ток станции достаточны"
                                : (!okU ? "Напряжение станции меньше потребного" : "Ток станции меньше потребного");
            return;
        }

        if (kind == "accumulator") {
            supplyByRatings(sc, title);
        } else if (kind == "dry_battery") {
            supplyByEmf(sc, title);
        } else {
            sc.verdict = Verdict::NoData;
            sc.why = "Нет методики проверки для источника вида «" + kind + "»";
            return;
        }
        if (sc.verdict != Verdict::Usable) return;

        // RPR art. 67: sources giving up to 1-1,5 А are not used for parallel and mixed networks.
        if (in_.scheme == Scheme::Parallel || in_.scheme == Scheme::Mixed) {
            const double lim = cat_.rule("low_current_restriction").requireParam("max_current").upper();
            const bool ok = sc.bankCurrent > lim + kEps;
            tr().add(check("low_current_restriction", "Ток источника для параллельной и смешанной схем",
                           "Iист > " + f(lim) + " А", f(sc.bankCurrent) + (ok ? " > " : " ≤ ") + f(lim) + " А", ok));
            if (!ok) {
                sc.verdict = Verdict::NotUsable;
                sc.why = "Источник даёт ток до " + f(lim) +
                         " А: параллельное и смешанное соединение ЭД не допускается (ст. 67)";
            }
        }
    }

    void bankVerdict(SourceCheck& sc, const BankSizing& b) {
        sc.bank = b;
        sc.verdict = Verdict::Usable;
        if (b.total() == 1)
            sc.why = "Один источник обеспечивает потребные ток и напряжение";
        else if (b.n == 1)
            sc.why = "Нужно " + n2s(b.m) + " источников, соединённых последовательно";
        else if (b.m == 1)
            sc.why = "Нужно " + n2s(b.n) + " источников, соединённых параллельно";
        else
            sc.why = "Нужно " + n2s(b.total()) + " источников: параллельные группы — " + n2s(b.n) +
                     ", в каждой " + n2s(b.m) + " последовательно";
    }

    void sizingSteps(const BankSizing& b, const string& mFormula, const string& mSubst, const string& nFormula,
                     const string& nSubst, const string& rule) {
        CalcStep m;
        m.rule = rule;
        m.title = "Число источников последовательно";
        m.formula = mFormula;
        m.substitution = mSubst;
        m.value = b.mRaw;
        m.note = "принимается m = " + n2s(b.m);
        m.refs = refs(rule);
        tr().add(m);
        CalcStep n;
        n.rule = rule;
        n.title = "Число параллельных групп";
        n.formula = nFormula;
        n.substitution = nSubst;
        n.value = b.nRaw;
        n.note = "принимается n = " + n2s(b.n);
        n.refs = refs(rule);
        tr().add(n);
        if (b.total() > 1) {
            CalcStep N;
            N.rule = "source_mixed_battery";
            N.title = "Всего источников";
            N.formula = "N = m · n";
            N.substitution = n2s(b.m) + " · " + n2s(b.n);
            N.value = b.total();
            N.unit = "шт";
            N.refs = refs("source_mixed_battery");
            tr().add(N);
        }
    }

    // Accumulators: rated long-mode current and voltage (user decision 2026-11-15: 10-hour current,
    // alkaline 8-hour), formulas (10), (11), (13).
    void supplyByRatings(SourceCheck& sc, const string& title) {
        const Quantity* iq = src_->param("i_10h");
        string iName = "10-часовой разрядный ток";
        if (!iq) {
            iq = src_->param("i_8h");
            iName = "8-часовой разрядный ток";
        }
        const Quantity* uq = src_->param("u_10h");
        if (!uq) uq = src_->param("u_initial");
        if (!uq) uq = src_->param("u_nominal");
        if (!iq || !uq || !iq->numeric || !uq->numeric) {
            sc.verdict = Verdict::NoData;
            sc.why = "Для " + src_->name + " нет тока или напряжения в данных";
            return;
        }
        const double Isrc = iq->value(), Usrc = uq->value();
        CalcStep s;
        s.rule = "source_battery_sizing";
        s.title = "Ток одного источника";
        s.formula = "Iист";
        s.value = Isrc;
        s.unit = "А";
        s.note = iName + "; напряжение Uист = " + f(Usrc) + " В";
        s.refs = join(refs("source_battery_sizing"), src_->sources);
        tr().add(s);

        const BankSizing b = sizeByRatings(res_.U, res_.I, Usrc, Isrc);
        sizingSteps(b, "m ≥ Uпотр / Uист", f(res_.U) + " / " + f(Usrc), "n ≥ Iпотр / Iист",
                    f(res_.I) + " / " + f(Isrc), "source_battery_sizing");
        sc.bankCurrent = b.n * Isrc;
        tr().add(check("source_battery_sizing", title, "Iбат = n · Iист ≥ Iпотр",
                       f(sc.bankCurrent) + " ≥ " + f(res_.I) + " А", sc.bankCurrent + kEps >= res_.I));
        bankVerdict(sc, b);
    }

    // Dry batteries without a test: E0 = initial voltage, R0 = upper internal resistance (Table 11),
    // RPR art. 118 (12) and art. 120 (14)-(16).
    void supplyByEmf(SourceCheck& sc, const string& title) {
        const Quantity* eq = src_->param("u_initial");
        const Quantity* rq = src_->param("r_internal");
        if (!eq || !rq || !eq->numeric || !rq->numeric) {
            sc.verdict = Verdict::NoData;
            sc.why = "Для " + src_->name + " нет ЭДС или внутреннего сопротивления в данных";
            return;
        }
        const double E0 = eq->value(), R0 = rq->upper();
        CalcStep i1;
        i1.rule = "source_current_untested";
        i1.title = "Ток одной батареи без испытания";
        i1.formula = "Iист = E0 / (2 · R0)";
        i1.substitution = f(E0) + " / (2 · " + f(R0) + ")";
        i1.value = E0 / (2 * R0);
        i1.unit = "А";
        i1.refs = join(refs("source_current_untested"), src_->sources);
        i1.note = "E0 — начальное напряжение, R0 — верхнее значение внутреннего сопротивления";
        tr().add(i1);

        const BankSizing b = sizeByEmf(res_.I, res_.R, E0, R0);
        sizingSteps(b, "m ≥ 2 · Iпотр · Rобщ / E0", "2 · " + f(res_.I) + " · " + f(res_.R) + " / " + f(E0),
                    "n ≥ 2 · Iпотр · R0 / E0", "2 · " + f(res_.I) + " · " + f(R0) + " / " + f(E0),
                    "source_mixed_battery");
        sc.bankCurrent = bankCurrent(b.m, b.n, E0, R0, res_.R);
        CalcStep c = check("source_mixed_battery", title, "Iбат = m · E0 / (Rобщ + m · R0 / n) ≥ Iпотр",
                           f(sc.bankCurrent) + " ≥ " + f(res_.I) + " А", sc.bankCurrent + kEps >= res_.I);
        tr().add(c);
        if (sc.bankCurrent + kEps < res_.I) {
            sc.verdict = Verdict::NotUsable;
            sc.why = "Батарея не даёт потребного тока";
            return;
        }
        bankVerdict(sc, b);
    }
};

}  // namespace

EvsResult solveEvs(const Catalog& catalog, const EvsInput& input) {
    EvsResult res;
    try {
        Solver(catalog, input, res).run();
    } catch (const CatalogError& e) {
        res.errors.push_back(string("Ошибка данных: ") + e.what());
        res.ok = false;
    }
    return res;
}

}  // namespace pd
