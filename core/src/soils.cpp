#include "pd/soils.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace pd {

using std::string;

// ---- formulas --------------------------------------------------------------------------------

namespace soil {

double f30n(double r, double h) { return r / h; }
double f31(double K, double M, double h) { return K * M * h * h * h; }
double deepFactor(double h) { return h > 25 ? 0.2 * std::sqrt(h) : 1.0; }
double f32(double K, double My, double h) { return K * My * h * h; }
double f33(const std::vector<double>& K, const std::vector<double>& z, double h) {
    double sum = 0, below = 0;
    for (std::size_t i = 0; i < K.size() && i < z.size(); ++i) {
        sum += K[i] * z[i] * (below + z[i] / 2);
        below += z[i];
    }
    return sum / (h * h / 2);
}
double f35(double l0, double B) { return l0 + B / 2; }
double f36(double a, double r) { return a * r; }
double f37(double r) { return 0.15 * r; }
double f38(double k, double r) { return k * r; }
double f39(double n, double h) { return 140 * n * std::sqrt(h); }
double f40(double K, double r) { return 18 * K * r * r * r; }
double f41(double K, double r) { return 7 * K * r * r; }
double f42(double m, double r0) { return m * r0; }
double f43(double C) { return std::cbrt(C) / 18.7; }
double f44(double Cy) { return std::sqrt(Cy) / 70; }
double f45(double C, double K) { return 1.13 * std::cbrt(C / K); }
double f46(double Cy, double K) { return 1.2 * std::sqrt(Cy / K); }
double f47(double C, double K, double n) { return f45(C, K) * (1 - n / 18); }
double f48(double Cy, double K, double n) { return f46(Cy, K) * (1 - std::cbrt(n) / 3); }
double f49(double h, double n) { return 0.7 * h * std::sqrt(n * n + 1); }
double f50(double C, double m) { return 2 * C / (m * m * m); }
double f51(double K1, double V) { return K1 * V; }
double f52(double H) { return H <= 3 ? (1.125 - 0.225 * H) * H : 0.45 * H; }
double f53(double q, double V) { return q * V; }
double f54(double K, double N, double h, double H) { return 0.3 * K * N * h * h * H; }
double f55(double h, double D) { return h + D; }
double f56(double D, double m) { return 1.25 * D / m + 0.01; }
double mFormula(double n) {
    const double a = 3 * n * n + 4;
    return 2 * a * a / (n + 97);
}

}  // namespace soil

// ---- Table 24 --------------------------------------------------------------------------------

MTable::MTable(const Catalog& catalog) {
    const Record* r = catalog.soils().find("m_function");
    if (!r) throw CatalogError("grunty.json: no \"m_function\"");
    for (const json::Value& row : r->json["rows"].items()) {
        n_.push_back(quantityFromJson(row["n"], "m_function.n").value());
        M_.push_back(quantityFromJson(row["M"], "m_function.M").value());
        My_.push_back(quantityFromJson(row["My"], "m_function.My").value());
    }
    if (n_.size() < 2) throw CatalogError("grunty.json: m_function has too few rows");
}

namespace {

double interp(const std::vector<double>& x, const std::vector<double>& y, double v) {
    if (v <= x.front()) return y.front();
    if (v >= x.back()) return y.back();
    const auto it = std::upper_bound(x.begin(), x.end(), v);
    const std::size_t i = static_cast<std::size_t>(it - x.begin());
    const double t = (v - x[i - 1]) / (x[i] - x[i - 1]);
    return y[i - 1] + t * (y[i] - y[i - 1]);
}

// Inverse of an increasing column; equal neighbouring values (M = 0,33 at n = 0 and 0,10) give the
// larger n of the flat part only when the value is above it.
double inverse(const std::vector<double>& n, const std::vector<double>& f, double v) {
    if (v <= f.front()) return 0;
    for (std::size_t i = 1; i < f.size(); ++i)
        if (v <= f[i] && f[i] > f[i - 1]) return n[i - 1] + (v - f[i - 1]) / (f[i] - f[i - 1]) * (n[i] - n[i - 1]);
    return n.back();
}

}  // namespace

double MTable::M(double n) const { return interp(n_, M_, n); }
double MTable::My(double n) const { return interp(n_, My_, n); }
double MTable::nFromM(double M) const { return inverse(n_, M_, M); }
double MTable::nFromMy(double My) const { return inverse(n_, My_, My); }

// ---- solver context --------------------------------------------------------------------------

namespace {

string f(double v, int d = 3) { return formatNumber(v, d); }

void require(bool ok, const string& msg) {
    if (!ok) throw std::invalid_argument(msg);
}

class Ctx {
public:
    Ctx(const Catalog& c, SoilResult& r) : cat(c), res(r) {}
    const Catalog& cat;
    SoilResult& res;

    const Record& rec(const string& id) const {
        const Record* r = cat.soils().find(id);
        if (!r) throw CatalogError("grunty.json: no \"" + id + "\"");
        res.trace.use(*r);
        return *r;
    }
    const json::Value& row(const string& table, const string& key) const {
        const Record& r = rec(table);
        for (const json::Value& x : r.json["rows"].items())
            if (x.str("key") == key) return x;
        throw std::invalid_argument("В таблице «" + r.name + "» нет строки «" + key + "»");
    }
    Quantity cell(const string& table, const json::Value& row, const string& col) const {
        const json::Value* j = row.find(col);
        if (!j) throw CatalogError(table + ": no column \"" + col + "\"");
        return quantityFromJson(*j, table + "." + col);
    }
    const Quantity& param(const string& id, const string& key) const { return rec(id).requireParam(key); }

    void step(const string& rule, const string& title, const string& formula, const string& subst, double value,
              const string& unit, const string& note = {}) {
        CalcStep s;
        s.rule = rule;
        s.title = title;
        s.formula = formula;
        s.substitution = subst;
        s.value = value;
        s.unit = unit;
        s.note = note;
        if (!rule.empty()) s.refs = rec(rule).sources;
        res.trace.add(s);
    }
    void warn(const string& w) { res.warnings.push_back(w); }

    // A value chosen inside a printed range: the user's value, else the middle.
    double pick(const Quantity& q, double given, const string& what) {
        const double lo = q.lower(), hi = q.upper();
        if (given > 0) {
            if (given < lo - 1e-9 || given > hi + 1e-9)
                warn(what + " " + f(given) + " вне напечатанного диапазона " + q.raw);
            return given;
        }
        return (lo + hi) / 2;
    }
};

template <class Fn>
SoilResult run(const Catalog& catalog, Fn fn) {
    SoilResult r;
    Ctx c(catalog, r);
    try {
        fn(c);
    } catch (const CatalogError& e) {
        r.errors.push_back(string("Ошибка данных: ") + e.what());
    } catch (const std::invalid_argument& e) {
        r.errors.push_back(e.what());
    }
    r.ok = r.errors.empty();
    return r;
}

// Art. 160: frozen cohesive soils ×1,5; rock and dry non-cohesive soils keep K. Rows of Table 23
// that are plainly rock, concrete or loose sand keep K; rows that mix both kinds get ×1,5 with a
// warning (docs/questions.md, Г-13).
bool frozenKeepsK(const string& soil) {
    static const char* keep[] = {"sand_loose", "granite", "quartzite", "basalt", "porphyrite", "sandstone_strong", "concrete", "rc"};
    for (const char* k : keep)
        if (soil == k) return true;
    return false;
}
bool frozenUnclear(const string& soil) {
    static const char* mixed[] = {"sand_dense", "strong_clay_loess", "sandstone_clay", "sandstone_lime", "fresh_fill", "topsoil"};
    for (const char* k : mixed)
        if (soil == k) return true;
    return false;
}

// K of one Table 23 row.
double rowK(Ctx& c, const string& soil, double given) {
    const json::Value& row = c.row("k_soil", soil);
    const Quantity q = c.cell("k_soil", row, "K");
    const double K = c.pick(q, given, "K");
    c.step("k_soil", "Удельный расход ВВ", "K (" + row.str("label") + ")", given > 0 ? "задан" : "середина диапазона " + q.raw, K,
           "кг/м³");
    return K;
}

// Design K at the line of least resistance h: Table 23, frozen soil (art. 160), layers (art. 159).
double designK(Ctx& c, const SoilInput& s, double h) {
    double K1 = rowK(c, s.soil, s.K);
    if (s.frozen && !s.upper.empty())
        throw std::invalid_argument("Мёрзлый грунт вместе со слоями пока не поддерживается: задайте мёрзлый слой как верхний слой");
    if (s.frozen) {
        if (frozenKeepsK(s.soil)) {
            c.warn("Для скальных пород и сухих несвязных грунтов K при промерзании не увеличивается (ст. 160)");
            return K1;
        }
        if (frozenUnclear(s.soil))
            c.warn("Строка табл. 23 объединяет связные и несвязные (скальные) грунты: ×1,5 применён, проверьте по ст. 160");
        const double k = c.param("frozen_soil", "factor").value();
        const double K2 = K1 * k;
        if (s.frozenDepth <= 0 || s.frozenDepth >= h - 1e-9) {
            c.step("frozen_soil", "Мёрзлый грунт", "K · 1,5", f(K1) + " · " + f(k), K2, "кг/м³");
            return K2;
        }
        c.step("frozen_soil", "Мёрзлый слой тоньше глубины заложения", "K₂ = 1,5 · K₁", f(K1) + " · " + f(k), K2, "кг/м³",
               "два слоя по формуле (33)");
        const double z2 = s.frozenDepth, z1 = h - z2;
        const double Kr = soil::f33({K1, K2}, {z1, z2}, h);
        c.step("f33_layers", "Расчётный удельный расход", "Kрасч = (K₁z₁·z₁/2 + K₂z₂(z₁ + z₂/2)) / (h·h/2)",
               "(" + f(K1) + "·" + f(z1) + "·" + f(z1 / 2) + " + " + f(K2) + "·" + f(z2) + "·(" + f(z1) + " + " + f(z2 / 2) + ")) / (" + f(h) +
                   "·" + f(h / 2) + ")",
               Kr, "кг/м³");
        return Kr;
    }
    if (s.upper.empty()) return K1;
    std::vector<double> K{K1}, z{0};
    double above = 0;
    for (const SoilLayer& l : s.upper) {
        require(l.thickness > 0, "Толщина слоя должна быть больше нуля");
        K.push_back(rowK(c, l.soil, l.K));
        z.push_back(l.thickness);
        above += l.thickness;
    }
    require(above < h - 1e-9, "Верхние слои толще глубины заложения заряда");
    z[0] = h - above;
    c.step("f33_layers", "Толщина первого слоя", "z₁ = h − (z₂ + z₃ + …)", f(h) + " − " + f(above), z[0], "м");
    const double Kr = soil::f33(K, z, h);
    c.step("f33_layers", "Расчётный удельный расход", "Kрасч по формуле (33)", "", Kr, "кг/м³");
    return Kr;
}

double pickA(Ctx& c, const string& aRow, double given) {
    const json::Value& row = c.row("a_soil", aRow);
    const Quantity q = c.cell("a_soil", row, "a");
    const double a = c.pick(q, given, "a");
    c.step("a_soil", "Коэффициент a", "a (" + row.str("label") + ")", given > 0 ? "задан" : "середина диапазона " + q.raw, a, "");
    return a;
}

// Crater and safety numbers common to crater and external charges.
void zones(Ctx& c, bool elongated, double K, double n, double charge, bool stones) {
    SoilResult& r = c.res;
    const double tk = c.param("f37_bank_height", "k").value();
    r.bankHeight = tk * r.r;
    c.step("f37_bank_height", "Наибольшая высота вала", "t = 0,15 · r", f(tk) + " · " + f(r.r), r.bankHeight, "м");
    const Quantity& lk = c.param("f38_bank_radius", "k");
    r.bankRadiusMin = soil::f38(lk.lower(), r.r);
    r.bankRadiusMax = soil::f38(lk.upper(), r.r);
    c.step("f38_bank_radius", "Радиус внешней границы вала", "l = (5…7) · r", f(lk.lower()) + "…" + f(lk.upper()) + " · " + f(r.r),
           r.bankRadiusMax, "м", "от " + f(r.bankRadiusMin) + " до " + f(r.bankRadiusMax) + " м");
    if (r.h > 0) {
        double L = soil::f39(n, r.h);
        c.step("f39_throw", "Наибольшая дальность разлёта кусков", "L = 140 · n · √h", "140 · " + f(n) + " · √" + f(r.h), L, "м");
        if (stones) {
            const double k = c.param("f39_throw", "stones").value();
            L *= k;
            c.step("f39_throw", "Камни в грунте", "L · 1,5", "", L, "м");
        }
        r.throwDistance = L;
        r.throwWindMax = L * c.param("f39_throw", "wind").upper();
        c.step("f39_throw", "При сильном ветре по ветру", "L · (1,25…1,5)", f(L) + " · " + f(c.param("f39_throw", "wind").upper()),
               r.throwWindMax, "м", "крупные куски по направлению ветра");
    }
    if (n > 0) {
        r.destruction = elongated ? soil::f48(charge, K, n) : soil::f47(charge, K, n);
        c.step(elongated ? "f48_destruction_elongated" : "f47_destruction", "Радиус зоны разрушения",
               elongated ? "R = 1,2 · √(Cу/K) · (1 − ∛n/3)" : "R = 1,13 · ∛(C/K) · (1 − n/18)",
               (elongated ? "1,2 · √(" : "1,13 · ∛(") + f(charge) + "/" + f(K) + ") · (1 − " + (elongated ? "∛" + f(n) + "/3" : f(n) + "/18") + ")",
               r.destruction, "м");
    } else {
        r.destruction = elongated ? soil::f46(charge, K) : soil::f45(charge, K);
        c.step(elongated ? "f46_destruction_camouflet_elongated" : "f45_destruction_camouflet", "Радиус зоны разрушения (камуфлет)",
               elongated ? "R = 1,2 · √(Cу/K)" : "R = 1,13 · ∛(C/K)",
               (elongated ? "1,2 · √(" : "1,13 · ∛(") + f(charge) + "/" + f(K) + ")", r.destruction, "м");
    }
    const double km = c.param("seismic_zone", "masonry").value(), kr = c.param("seismic_zone", "rc").value();
    r.seismicMasonry = km * r.destruction;
    r.seismicRc = kr * r.destruction;
    c.step("seismic_zone", "Зона опасного сотрясения: дерево, кирпич, бут", "Rсотр = 1,5 · R", f(km) + " · " + f(r.destruction),
           r.seismicMasonry, "м");
    c.step("seismic_zone", "Зона опасного сотрясения: железобетон", "Rсотр = R", "", r.seismicRc, "м");
}

void displacementZone(Ctx& c, const string& mRow, bool elongated, double charge) {
    if (mRow.empty()) return;
    const json::Value& row = c.row("m_camouflet", mRow);
    const Quantity m = c.cell("m_camouflet", row, elongated ? "elongated" : "concentrated");
    const double r0 = elongated ? soil::f44(charge) : soil::f43(charge);
    c.step(elongated ? "f44_charge_radius_elongated" : "f43_charge_radius", "Радиус заряда", elongated ? "r₀ = √Cу / 70" : "r₀ = ∛C / 18,7",
           (elongated ? "√" : "∛") + f(charge) + (elongated ? " / 70" : " / 18,7"), r0, "м");
    c.res.displacementMin = soil::f42(m.lower(), r0);
    c.res.displacementMax = soil::f42(m.upper(), r0);
    c.step("f42_displacement", "Радиус зоны вытеснения", "Rвыт = m · r₀", m.raw + " · " + f(r0), c.res.displacementMax, "м",
           "m по табл. 26 (" + row.str("label") + "): от " + f(c.res.displacementMin) + " до " + f(c.res.displacementMax) + " м");
}

}  // namespace

// ---- single throw charges --------------------------------------------------------------------

SoilResult solveCrater(const Catalog& catalog, const CraterInput& in) {
    return run(catalog, [&](Ctx& c) {
        using G = CraterInput::Given;
        const bool el = in.kind == CraterInput::Kind::Elongated;
        const MTable t(catalog);
        c.rec("m_function");
        SoilResult& r = c.res;
        double a = 0;
        const bool needA = in.given == G::PN;
        if (needA) a = pickA(c, in.aRow, in.a);
        const bool rock = in.aRow == "rock_concrete";

        switch (in.given) {
            case G::NH:
                require(in.n > 0 && in.h > 0, "Задайте n и h");
                r.n = in.n, r.h = in.h, r.r = in.n * in.h;
                c.step("f30_n", "Радиус воронки", "r = n · h", f(r.n) + " · " + f(r.h), r.r, "м");
                break;
            case G::RN:
                require(in.n > 0 && in.r > 0, "Задайте r и n");
                r.n = in.n, r.r = in.r, r.h = in.r / in.n;
                c.step("f30_n", "Линия наименьшего сопротивления", "h = r / n", f(r.r) + " / " + f(r.n), r.h, "м");
                break;
            case G::RH:
                require(in.r > 0 && in.h > 0, "Задайте r и h");
                r.r = in.r, r.h = in.h, r.n = in.r / in.h;
                c.step("f30_n", "Показатель действия взрыва", "n = r / h", f(r.r) + " / " + f(r.h), r.n, "");
                break;
            case G::PN:
                require(in.p > 0 && in.n > 0, "Задайте видимую глубину p и n");
                r.n = in.n;
                if (rock && in.n >= 2) {
                    r.h = in.p;
                    c.step("f36_visible_depth", "Линия наименьшего сопротивления", "в скале и бетоне при n ≥ 2: h = p", "", r.h, "м");
                } else {
                    r.h = in.p / (a * in.n);
                    c.step("f36_visible_depth", "Линия наименьшего сопротивления", "h = p / (a · n)",
                           f(in.p) + " / (" + f(a) + " · " + f(in.n) + ")", r.h, "м");
                }
                r.r = r.n * r.h;
                c.step("f30_n", "Радиус воронки", "r = n · h", f(r.n) + " · " + f(r.h), r.r, "м");
                break;
            case G::CH:
                require(in.charge > 0 && in.h > 0, "Задайте массу заряда и h");
                r.h = in.h;
                break;
        }
        r.K = designK(c, in.soil, r.h);

        if (in.given == G::CH) {
            r.charge = in.charge;
            r.M = el ? in.charge / (r.K * r.h * r.h) : in.charge / (r.K * r.h * r.h * r.h);
            c.step("crater_from_charge", el ? "Функция Mу" : "Функция M", el ? "Mу = Cу / (K · h²)" : "M = C / (K · h³)",
                   f(in.charge) + " / (" + f(r.K) + " · " + f(r.h) + (el ? "²)" : "³)"), r.M, "");
            r.n = el ? t.nFromMy(r.M) : t.nFromM(r.M);
            c.step("m_function", "Показатель действия взрыва", "n по табл. 24", "", r.n, "",
                   r.n <= 0 ? "M не больше значения при n = 0: воронка не образуется (камуфлет)" : "между строками линейно");
            if (r.n >= t.maxN() - 1e-9) c.warn("M больше последней строки табл. 24 (n = 20)");
            r.r = r.n * r.h;
            c.step("f30_n", "Радиус воронки", "r = n · h", f(r.n) + " · " + f(r.h), r.r, "м");
        } else {
            require(r.n <= t.maxN() + 1e-9, "n больше последней строки табл. 24 (20)");
            if (r.n < 1) c.warn("n < 1: это заряд рыхления, а не выброса (ст. 156)");
            r.M = el ? t.My(r.n) : t.M(r.n);
            c.step("m_function", el ? "Функция Mу" : "Функция M", el ? "Mу(n) по табл. 24" : "M(n) по табл. 24", "n = " + f(r.n), r.M, "",
                   "между строками линейно");
            if (el) {
                r.charge = soil::f32(r.K, r.M, r.h);
                c.step("f32_elongated", "Погонная масса удлинённого заряда", "Cу = K · Mу · h²",
                       f(r.K) + " · " + f(r.M) + " · " + f(r.h) + "²", r.charge, "кг/м");
            } else {
                r.charge = soil::f31(r.K, r.M, r.h);
                c.step("f31_concentrated", "Масса сосредоточенного заряда", "C = K · M · h³",
                       f(r.K) + " · " + f(r.M) + " · " + f(r.h) + "³", r.charge, "кг");
                const double deep = soil::deepFactor(r.h);
                if (deep != 1.0) {
                    r.charge *= deep;
                    c.step("f31_concentrated", "Глубина больше 25 м", "C · 0,2 · √h", "0,2 · √" + f(r.h), r.charge, "кг");
                }
            }
        }
        // Visible depth.
        if (in.given != G::PN) {
            if (rock && r.n >= 2) {
                r.p = r.h;
                c.step("f36_visible_depth", "Видимая глубина", "в скале и бетоне при n ≥ 2: p = h", "", r.p, "м");
            } else {
                if (a <= 0) a = pickA(c, in.aRow, in.a);
                r.p = soil::f36(a, r.r);
                c.step("f36_visible_depth", "Видимая глубина воронки", "p = a · r", f(a) + " · " + f(r.r), r.p, "м");
            }
        } else {
            r.p = in.p;
        }
        // Totals.
        r.total = r.charge;
        if (el && in.length > 0) {
            r.total = r.charge * in.length;
            c.step("f32_elongated", "Полная масса удлинённого заряда", "C = Cу · l₀", f(r.charge) + " · " + f(in.length), r.total, "кг");
            r.length = soil::f35(in.length, 2 * r.r);
            c.step("crater_from_charge", "Длина рва поверху", "L = l₀ + B/2, B = 2r", f(in.length) + " + " + f(r.r), r.length, "м");
        }
        if (!el || in.length > 0) {
            r.accepted = roundUpToBlocks(catalog, r.total, false);
            c.step("soil_rounding_up", "Принятый заряд", "округление вверх до шашек", r.accepted.text(), r.accepted.mass, "кг",
                   "расчёт в тротиле");
        }
        zones(c, el, r.K, r.n, r.charge, in.stones);
        displacementZone(c, in.mRow, el, r.charge);
        // Critical depth for this charge (n = 0).
        const double M0 = el ? t.My(0) : t.M(0);
        r.criticalDepth = el ? std::sqrt(r.charge / (r.K * M0)) : std::cbrt(r.charge / (r.K * M0));
        c.step("camouflet", "Критическая глубина для этого заряда", el ? "h = √(Cу / (K · Mу₀))" : "h = ∛(C / (K · M₀))",
               f(r.charge) + " / (" + f(r.K) + " · " + f(M0) + ")", r.criticalDepth, "м", "глубже воронка не образуется");
    });
}

// ---- external charges ------------------------------------------------------------------------

SoilResult solveExternal(const Catalog& catalog, const ExternalInput& in) {
    return run(catalog, [&](Ctx& c) {
        const bool el = in.kind == ExternalInput::Kind::Elongated;
        require(in.r > 0, "Задайте радиус воронки (половину ширины рва)");
        SoilResult& r = c.res;
        require(!in.soil.frozen && in.soil.upper.empty(), "Для наружного заряда K берётся по одному материалу");
        r.K = rowK(c, in.soil.soil, in.soil.K);
        r.r = in.r;
        if (el) {
            r.charge = soil::f41(r.K, r.r);
            c.step("f41_external_elongated", "Наружный удлинённый заряд", "Cу = 7 · K · r²", "7 · " + f(r.K) + " · " + f(r.r) + "²", r.charge,
                   "кг/м");
        } else {
            r.charge = soil::f40(r.K, r.r);
            c.step("f40_external", "Наружный сосредоточенный заряд", "C = 18 · K · r³", "18 · " + f(r.K) + " · " + f(r.r) + "³", r.charge,
                   "кг");
        }
        const double a = pickA(c, in.aRow, in.a);
        r.p = soil::f36(a, r.r);
        c.step("f36_visible_depth", "Видимая глубина", "p = a · r", f(a) + " · " + f(r.r), r.p, "м");
        r.total = r.charge;
        if (el && in.length > 0) {
            r.total = r.charge * in.length;
            c.step("f41_external_elongated", "Полная масса", "C = Cу · l₀", f(r.charge) + " · " + f(in.length), r.total, "кг");
        }
        if (!el || in.length > 0) {
            r.accepted = roundUpToBlocks(catalog, r.total, false);
            c.step("soil_rounding_up", "Принятый заряд", "округление вверх до шашек", r.accepted.text(), r.accepted.mass, "кг");
        }
        const double tk = c.param("f37_bank_height", "k").value();
        r.bankHeight = tk * r.r;
        c.step("f37_bank_height", "Наибольшая высота вала", "t = 0,15 · r", f(tk) + " · " + f(r.r), r.bankHeight, "м");
        c.warn("Для наружного заряда книга не даёт дальности разлёта (формула (39) — для зарядов в грунте)");
    });
}

// ---- camouflet -------------------------------------------------------------------------------

SoilResult solveCamouflet(const Catalog& catalog, const CamoufletInput& in) {
    return run(catalog, [&](Ctx& c) {
        require(in.charge > 0 && in.h > 0, "Задайте массу заряда и глубину");
        const MTable t(catalog);
        c.rec("m_function");
        SoilResult& r = c.res;
        r.h = in.h;
        r.charge = in.charge;
        r.total = in.charge;
        r.K = designK(c, in.soil, r.h);
        r.M = in.charge / (r.K * r.h * r.h * r.h);
        c.step("crater_from_charge", "Функция M", "M = C / (K · h³)", f(in.charge) + " / (" + f(r.K) + " · " + f(r.h) + "³)", r.M, "");
        r.n = t.nFromM(r.M);
        c.step("m_function", "Показатель действия взрыва", "n по табл. 24", "", r.n, "",
               r.n <= 0 ? "воронка не образуется (камуфлет)" : "образуется воронка");
        r.r = r.n * r.h;
        const double M0 = t.M(0);
        r.criticalDepth = std::cbrt(in.charge / (r.K * M0));
        c.step("camouflet", "Критическая глубина (n = 0)", "h₁ = ∛(C / (K · M₀))", "∛(" + f(in.charge) + " / (" + f(r.K) + " · " + f(M0) + "))",
               r.criticalDepth, "м");
        r.coverHeight = std::max(0.0, r.criticalDepth - r.h);
        c.step("prakt_camouflet_cover", "Высота навала грунта, чтобы не было воронки", "H = h₁ − h", f(r.criticalDepth) + " − " + f(r.h),
               r.coverHeight, "м", r.coverHeight <= 0 ? "заряд уже глубже критической глубины" : "");
        if (r.n > 0) {
            r.destruction = soil::f47(in.charge, r.K, r.n);
            c.step("f47_destruction", "Радиус зоны разрушения", "R = 1,13 · ∛(C/K) · (1 − n/18)", "", r.destruction, "м");
        } else {
            r.destruction = soil::f45(in.charge, r.K);
            c.step("f45_destruction_camouflet", "Радиус зоны разрушения (камуфлет)", "R = 1,13 · ∛(C/K)",
                   "1,13 · ∛(" + f(in.charge) + "/" + f(r.K) + ")", r.destruction, "м");
        }
        const double km = c.param("seismic_zone", "masonry").value(), kr = c.param("seismic_zone", "rc").value();
        r.seismicMasonry = km * r.destruction;
        r.seismicRc = kr * r.destruction;
        c.step("seismic_zone", "Зона опасного сотрясения: дерево, кирпич, бут", "Rсотр = 1,5 · R", f(km) + " · " + f(r.destruction),
               r.seismicMasonry, "м");
        c.step("seismic_zone", "Зона опасного сотрясения: железобетон", "Rсотр = R", "", r.seismicRc, "м");
        displacementZone(c, in.mRow, false, in.charge);
    });
}

}  // namespace pd
