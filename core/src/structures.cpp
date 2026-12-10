#include "pd/structures.h"

#include <cmath>
#include <stdexcept>

namespace pd {

// ---- formulas ------------------------------------------------------------------------------

namespace formula {

double f19WoodLog(double K, double D) {
    const double c = K * D * D;
    return D > 30 ? c * D / 30 : c;
}
double f20WoodBeam(double K, double F, double h) {
    const double c = K * F;
    return h > 30 ? c * h / 30 : c;
}
double f21WoodNoncontact(double K, double D, double r) { return 30 * K * D * r * r; }
double noncontactRadius(double B, double H) { return std::sqrt((B / 2) * (B / 2) + (H / 2) * (H / 2)); }
double f22SteelThin(double F) { return 20 * F; }
double f23SteelThick(double h, double F) { return 10 * h * F; }
// Own constant: M_PI is not defined by MinGW in strict C++17 mode.
const double kPi = 3.14159265358979323846;
double pipeArea(double D, double a) { return kPi * D * a; }
double f25SteelRod(double D, double small) { return D <= 2 ? small : 10 * D * D * D; }
double f26Concentrated(double A, double B, double R) { return A * B * R * R * R; }
double f27Elongated(double A, double B, double R, double l) { return 0.5 * A * B * R * R * l; }
double f28Shpur(double K, double h) { return K * h * h * h; }
double f29Noncontact(double A, double h, double r) { return 10 * A * h * r * r; }
double f29Distance(double C, double A, double h, double factor) { return std::sqrt(C / (10 * A * h * factor)); }
int countAlong(double L, double spacing) {
    if (spacing <= 0) return 1;
    return std::max(1, static_cast<int>(std::ceil(L / spacing - 1e-9)));
}

}  // namespace formula

// ---- blocks --------------------------------------------------------------------------------

std::string BlockSet::text() const {
    std::string s;
    auto part = [&](int n, const char* what) {
        if (n <= 0) return;
        if (!s.empty()) s += " + ";
        s += std::string(what) + " × " + std::to_string(n);
    };
    part(boxes, "ящик 25 кг");
    part(large, "шашка 400 г");
    part(small, "шашка 200 г");
    part(drill, "буровая шашка 75 г");
    return s.empty() ? "—" : s;
}

namespace {

double chargeMass(const Catalog& c, const char* id) {
    const Record* r = c.charges().find(id);
    if (!r) throw CatalogError(std::string("charges.json: no \"") + id + "\"");
    return r->requireParam("mass").value();
}

}  // namespace

BlockSet roundUpToBlocks(const Catalog& catalog, double kg, bool drillBlocks) {
    BlockSet b;
    if (kg <= 0) return b;
    if (drillBlocks) {
        const double m75 = chargeMass(catalog, "tnt_75");
        b.drill = static_cast<int>(std::ceil(kg / m75 - 1e-9));
        b.mass = b.drill * m75;
        return b;
    }
    const double m400 = chargeMass(catalog, "tnt_400"), m200 = chargeMass(catalog, "tnt_200");
    const double box = chargeMass(catalog, "tnt_box");
    // Work in whole small blocks to avoid floating-point remainders.
    long n200 = static_cast<long>(std::ceil(kg / m200 - 1e-9));
    const long perLarge = std::lround(m400 / m200), perBox = std::lround(box / m200);
    if (kg >= box) {
        b.boxes = static_cast<int>(n200 / perBox);
        n200 -= static_cast<long>(b.boxes) * perBox;
    }
    b.large = static_cast<int>(n200 / perLarge);
    b.small = static_cast<int>(n200 % perLarge);
    b.mass = b.boxes * box + b.large * m400 + b.small * m200;
    return b;
}

// ---- solver context ------------------------------------------------------------------------

namespace {

using std::string;

string f(double v, int d = 3) { return formatNumber(v, d); }

class Ctx {
public:
    Ctx(const Catalog& c, StructResult& r) : cat(c), res(r) {}

    const Catalog& cat;
    StructResult& res;

    const Record& rec(const string& id) const {
        const Record* r = cat.structures().find(id);
        if (!r) throw CatalogError("konstruktsii.json: no \"" + id + "\"");
        res.trace.use(*r);
        return *r;
    }

    // Numeric parameter of a record: single value, else the upper bound, else the lower one.
    double param(const string& id, const string& key) const {
        const Quantity& q = rec(id).requireParam(key);
        return q.hasV ? q.v : (q.hasMax ? q.max : q.min);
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

    // Applies a multiplier from the data and records it.
    double mult(double value, const string& unit, const string& rule, const string& key, const string& title,
                const string& note = {}) {
        const double k = param(rule, key);
        step(rule, title, "C · k", f(value) + " · " + f(k, 4), value * k, unit, note);
        return value * k;
    }

    void warn(const string& w) { res.warnings.push_back(w); }
};

void finish(Ctx& c, double chargeKg, int perElement, int elements, bool drill) {
    StructResult& r = c.res;
    r.charge = chargeKg;
    r.chargesPerElement = perElement;
    if (r.rows <= 1) r.perRow = perElement;
    r.elements = elements;
    r.total = chargeKg * perElement * elements;
    r.accepted = roundUpToBlocks(c.cat, chargeKg, drill);
    r.acceptedTotal = r.accepted.mass * perElement * elements;
    if (perElement * elements > 1)
        c.step("group_charges", "Общий расход ВВ", "Cобщ = C · N",
               f(chargeKg) + " · " + std::to_string(perElement * elements), r.total, "кг",
               "зарядов на элемент: " + std::to_string(perElement) + ", элементов: " + std::to_string(elements));
    c.step("rounding_up", "Принятый заряд", "округление вверх до шашек", r.accepted.text(), r.accepted.mass, "кг",
           "расчёт в тротиле");
    r.ok = r.errors.empty();
}

template <class Fn>
StructResult run(const Catalog& catalog, Fn fn) {
    StructResult r;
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

void require(bool ok, const string& msg) {
    if (!ok) throw std::invalid_argument(msg);
}

}  // namespace

// ---- wood ----------------------------------------------------------------------------------

StructResult solveWood(const Catalog& catalog, const WoodInput& in) {
    return run(catalog, [&](Ctx& c) {
        require(in.elements >= 1, "Число элементов должно быть не меньше 1");
        const bool noncontact = in.kind == WoodInput::Kind::Noncontact;
        bool wet = in.wet;
        if (noncontact && in.underwater && !wet) {
            wet = true;
            c.warn("Неконтактный заряд под водой: K берётся для влажной древесины (ст. 137)");
        }
        const json::Value& row = c.row("k_wood", in.species);
        const double K = c.cell("k_wood", row, wet ? "wet" : "dry").value();
        c.step("k_wood", "Коэффициент K", "K (" + row.str("label") + ", " + (wet ? "влажная" : "сухая") + ")", "", K, "");

        double kg = 0;
        if (in.kind == WoodInput::Kind::Log || in.kind == WoodInput::Kind::Beam) {
            double g = 0, thick = 0;
            if (in.kind == WoodInput::Kind::Log) {
                require(in.diameter > 0, "Задайте диаметр бревна");
                const double D = in.diameter * 100;
                thick = in.diameter;
                g = formula::f19WoodLog(K, D);
                c.step("f19_wood_log", "Контактный заряд для бревна", D > 30 ? "C = K · D² · D / 30" : "C = K · D²",
                       f(K) + " · " + f(D) + "²" + (D > 30 ? " · " + f(D) + " / 30" : ""), g, "г");
            } else {
                require(in.width > 0 && in.thickness > 0, "Задайте ширину и толщину бруса");
                const double F = in.width * in.thickness * 1e4, h = in.thickness * 100;
                thick = in.thickness;
                c.step("f20_wood_beam", "Площадь сечения", "F = b · h", f(in.width * 100) + " · " + f(h), F, "см²");
                g = formula::f20WoodBeam(K, F, h);
                c.step("f20_wood_beam", "Контактный заряд для бруса", h > 30 ? "C = K · F · h / 30" : "C = K · F",
                       f(K) + " · " + f(F) + (h > 30 ? " · " + f(h) + " / 30" : ""), g, "г");
            }
            if (in.underwater) {
                const double need = c.param("wood_underwater_contact", "min_depth") * thick;
                if (in.depth + 1e-9 >= need)
                    g = c.mult(g, "г", "wood_underwater_contact", "factor", "Под водой",
                               "глубина " + f(in.depth) + " м ≥ 2 толщин (" + f(need) + " м)");
                else
                    c.warn("Глубина меньше двух толщин элемента: заряд как в воздухе (ст. 136)");
            }
            kg = g / 1000;
        } else {
            require(in.diameter > 0, "Задайте диаметр наиболее удалённого элемента");
            double r = in.r;
            if (r <= 0) {
                require(in.supportLength > 0 && in.supportHeight > 0, "Задайте расстояние r или длину и высоту опоры");
                r = formula::noncontactRadius(in.supportLength, in.supportHeight);
                c.step("wood_noncontact_geometry", "Расстояние до наиболее удалённого элемента", "r = √((B/2)² + (H/2)²)",
                       "√((" + f(in.supportLength) + "/2)² + (" + f(in.supportHeight) + "/2)²)", r, "м");
            }
            if (r <= 2 * in.diameter) c.warn("Формула (21) применима при r > 2D");
            kg = formula::f21WoodNoncontact(K, in.diameter, r);
            c.step("f21_wood_noncontact", "Неконтактный заряд", "C = 30 · K · D · r²",
                   "30 · " + f(K) + " · " + f(in.diameter) + " · " + f(r) + "²", kg, "кг");
            if (in.underwater) {
                const double need = c.param("wood_underwater_noncontact", "min_depth") * r;
                if (in.depth + 1e-9 >= need)
                    kg = c.mult(kg, "кг", "wood_underwater_noncontact", "factor", "Под водой",
                                "глубина " + f(in.depth) + " м ≥ r/2 (" + f(need) + " м)");
                else
                    c.warn("Глубина меньше r/2: заряд как в воздухе (ст. 137)");
            }
        }
        finish(c, kg, 1, in.elements, false);
    });
}

// ---- steel ---------------------------------------------------------------------------------

namespace {

// One sheet or one part: formula (22) up to 2 см, (23) above. Returns grams.
double steelSheet(Ctx& c, double h_m, double F_m2, const string& title) {
    const double h = h_m * 100, F = F_m2 * 1e4;
    if (h <= 2 + 1e-9) {
        const double g = formula::f22SteelThin(F);
        c.step("f22_steel_sheet_thin", title, "C = 20 · F", "20 · " + f(F), g, "г", "h = " + f(h) + " см ≤ 2 см");
        return g;
    }
    const double g = formula::f23SteelThick(h, F);
    c.step("f23_steel_sheet_thick", title, "C = 10 · h · F", "10 · " + f(h) + " · " + f(F), g, "г", "h = " + f(h) + " см > 2 см");
    return g;
}

}  // namespace

StructResult solveSteel(const Catalog& catalog, const SteelInput& in) {
    return run(catalog, [&](Ctx& c) {
        require(in.elements >= 1, "Число элементов должно быть не меньше 1");
        using K = SteelInput::Kind;
        double g = 0;
        int perElement = 1;
        switch (in.kind) {
            case K::Sheet: {
                require(in.width > 0 && in.thickness > 0, "Задайте ширину и расчётную толщину листа");
                const double F = in.width * in.thickness;
                c.step("f22_steel_sheet_thin", "Площадь сечения", "F = b · h", f(in.width * 100) + " · " + f(in.thickness * 100), F * 1e4, "см²",
                       "расчётная толщина включает зазоры, головки заклёпок, сварные швы (ст. 139)");
                g = steelSheet(c, in.thickness, F, "Заряд для листа");
                break;
            }
            case K::Figured: {
                require(!in.parts.empty(), "Задайте части сечения");
                for (const SteelPart& p : in.parts) {
                    require(p.thickness > 0 && p.area > 0, "У каждой части нужны толщина и площадь");
                    g += steelSheet(c, p.thickness, p.area, "Часть «" + p.name + "»");
                }
                c.step("steel_beam", "Фигурный заряд", "C = ΣCi", "", g, "г",
                       "части, действующие навстречу, смещаются вдоль балки; соединительные шашки в расчёт не входят");
                if (in.concentrated)
                    g = c.mult(g, "г", "steel_beam", "concentrated_factor", "Сосредоточенные заряды во внутренних углах");
                break;
            }
            case K::Pipe: {
                require(in.diameter > 0 && in.wall > 0, "Задайте наружный диаметр и толщину стенки");
                const double F = formula::pipeArea(in.diameter * 100, in.wall * 100);
                c.step("steel_pipe", "Площадь сечения стенки", "F = π · D · a", "π · " + f(in.diameter * 100) + " · " + f(in.wall * 100),
                       F, "см²", "заряд не менее чем на 3/4 окружности");
                g = steelSheet(c, in.wall, F / 1e4, "Заряд для трубы");
                break;
            }
            case K::Rod:
            case K::Cable: {
                require(in.diameter > 0, "Задайте диаметр");
                const double D = in.diameter * 100;
                const double small = c.param("f25_steel_rod", "small_tnt") * 1000;  // kg -> г
                g = formula::f25SteelRod(D, small);
                if (D <= 2)
                    c.step("f25_steel_rod", "Заряд для стержня", "D ≤ 2 см: C = " + f(small) + " г", "", g, "г");
                else
                    c.step("f25_steel_rod", in.kind == K::Rod ? "Заряд для стержня" : "Каждый из парных зарядов", "C = 10 · D³",
                           "10 · " + f(D) + "³", g, "г", "высота заряда не меньше 2,5 толщины стержня");
                if (in.kind == K::Cable) {
                    perElement = static_cast<int>(c.param("steel_cable", "pair"));
                    c.warn("Трос: два заряда с разных сторон со смещением, взрываются одновременно (ст. 144)");
                }
                break;
            }
        }
        if (in.armour) {
            require(in.kind == K::Sheet || in.kind == K::Figured, "Множитель для брони дан для листов");
            g = c.mult(g, "г", "steel_armour", "factor", "Броня");
        }
        switch (in.water) {
            case WaterSteel::None: break;
            case WaterSteel::BothSides:
                require(in.kind != K::Pipe, "Для труб выберите: не заполнена водой или заполнена водой");
                g = c.mult(g, "г", "steel_underwater", "water_both_sides", "Вода с обеих сторон");
                break;
            case WaterSteel::ChargeSide:
                require(in.kind == K::Pipe || in.kind == K::Sheet, "Это условие дано для труб и обшивки");
                g = c.mult(g, "г", "steel_underwater", "water_charge_side", "Вода только со стороны заряда");
                break;
            case WaterSteel::OppositeSide:
                require(in.kind == K::Pipe || in.kind == K::Sheet, "Это условие дано для обшивки и труб, заполненных водой");
                g = c.mult(g, "г", "steel_underwater", "water_opposite_side", "Вода с противоположной стороны");
                break;
            case WaterSteel::WoodenBar:
                require(in.kind == K::Sheet, "Это условие дано для листов");
                g = c.mult(g, "г", "steel_underwater", "with_wooden_bar", "Брусок или пустая коробка с обратной стороны");
                break;
        }
        finish(c, g / 1000, perElement, in.elements, false);
    });
}

// ---- masonry and concrete ------------------------------------------------------------------

namespace {

bool isRc(const string& material) {
    return material.compare(0, 3, "rc_") == 0;
}

string shpurColumn(const string& material) {
    if (material.compare(0, 5, "brick") == 0) return "brick";
    if (material.compare(0, 5, "stone") == 0) return "stone";
    if (material.compare(0, 8, "concrete") == 0) return "concrete";
    if (isRc(material)) return "rc";
    throw std::invalid_argument("Для материала «" + material + "» нет столбца в табл. 22");
}

}  // namespace

StructResult solveMasonry(const Catalog& catalog, const MasonryInput& in) {
    return run(catalog, [&](Ctx& c) {
        using K = MasonryInput::Kind;
        require(in.elements >= 1, "Число элементов должно быть не меньше 1");
        require(in.thickness > 0, "Задайте толщину элемента");
        const double H = in.thickness;
        const bool rc = isRc(in.material);
        double kg = 0;
        int perElement = 1;
        bool drill = false;

        auto materialA = [&]() {
            const json::Value& row = c.row("a_material", in.material);
            const double A = c.cell("a_material", row, "A").value();
            c.step("a_material", "Коэффициент материала", "A (" + row.str("label") + ")", "", A, "кг/м³");
            return A;
        };
        auto tamping = [&](double& B, double& R) {
            const json::Value& row = c.row("b_tamping", in.placement);
            string col = in.tamped ? "B_tamped" : "B_open";
            if (in.tamped && rc && row.has("B_tamped_rc")) col = "B_tamped_rc";
            B = c.cell("b_tamping", row, col).value();
            const double k = c.cell("b_tamping", row, "R_factor").value();
            R = k * H;
            c.step("b_tamping", "Коэффициент забивки", "B (" + row.str("label") + (in.tamped ? ", с забивкой" : ", без забивки") + ")",
                   "", B, "");
            c.step("b_tamping", "Расчётный радиус разрушения", "R = k · H", f(k, 4) + " · " + f(H), R, "м");
        };

        switch (in.kind) {
            case K::Concentrated: {
                if (in.width > 0 && in.width > 2 * H + 1e-9)
                    c.warn("Ширина больше двух толщин: по методике нужен удлинённый заряд (27)");
                const double A = materialA();
                double B = 0, R = 0;
                tamping(B, R);
                kg = formula::f26Concentrated(A, B, R);
                c.step("f26_concentrated", "Сосредоточенный заряд", "C = A · B · R³",
                       f(A) + " · " + f(B) + " · " + f(R) + "³", kg, "кг");
                if (in.lining)
                    kg = c.mult(kg, "кг", "holes_contact", "lining_factor", "Пробивание при противооткольной одежде");
                else if (in.hole)
                    kg = c.mult(kg, "кг", "holes_contact", "factor", "Пробивание отверстия", "решение 2026-12-10: всегда ×3");
                if (in.underwater && rc) kg = c.mult(kg, "кг", "masonry_underwater", "rc_contact", "Железобетон под водой");
                c.res.radius = R;
                if (in.length > 0) {
                    const double a = 2 * R;
                    perElement = formula::countAlong(in.length, a);
                    c.res.spacing = a;
                    c.step("group_charges", "Число зарядов вдоль стены", "N = L / (2R)", f(in.length) + " / " + f(a), perElement, "шт",
                           "округление вверх; от торца до заряда ≈ R");
                }
                break;
            }
            case K::Elongated: {
                require(in.length > 0, "Задайте длину удлинённого заряда");
                if (in.width > 0 && in.width <= 2 * H + 1e-9)
                    c.warn("Ширина не больше двух толщин: по методике нужен сосредоточенный заряд (26)");
                const double A = materialA();
                double B = 0, R = 0;
                tamping(B, R);
                const double cy = formula::f27Elongated(A, B, R, 1.0);
                c.step("f27_elongated", "Погонная масса заряда", "Cу = 0,5 · A · B · R²", "0,5 · " + f(A) + " · " + f(B) + " · " + f(R) + "²",
                       cy, "кг/м");
                c.res.radius = R;
                kg = formula::f27Elongated(A, B, R, in.length);
                c.step("f27_elongated", "Удлинённый заряд", "C = Cу · l", f(cy) + " · " + f(in.length), kg, "кг");
                if (in.underwater && rc) kg = c.mult(kg, "кг", "masonry_underwater", "rc_contact", "Железобетон под водой");
                break;
            }
            case K::Shpur: {
                const string col = shpurColumn(in.material);
                const Record& t = c.rec("k_shpur");
                const json::Value* chosen = nullptr;
                double Hlo = 0, Hhi = 0;
                for (const json::Value& row : t.json["rows"].items()) {
                    const Quantity q = c.cell("k_shpur", row, "H");
                    const double lo = q.lower(), hi = q.upper();
                    if (H + 1e-9 >= lo) {
                        chosen = &row;  // the last row whose start is not above H: the row or the nearest smaller one
                        Hlo = lo;
                        Hhi = hi;
                    }
                }
                require(chosen != nullptr, "Толщина меньше первой строки табл. 22 (0,5 м)");
                const Quantity last = c.cell("k_shpur", t.json["rows"].items().back(), "H");
                require(H <= last.upper() + 1e-9, "Толщина больше последней строки табл. 22 (2,0 м)");
                const json::Value& row = *chosen;
                const double Kc = c.cell("k_shpur", row, col).value();
                const bool between = H > Hhi + 1e-9;
                c.step("k_shpur", "Коэффициент K", "K (H = " + c.cell("k_shpur", row, "H").raw + " м, " + col + ")", "", Kc, "",
                       between ? "толщина между строками: ближайшая меньшая строка (решение 2026-12-10)" : "");
                if (row.str("status") == "conflict")
                    c.warn("Строка табл. 22 для H = 0,90 м спорная: значения взяты как напечатано (решение 2026-12-10)");
                double h = in.shpurDepth;
                if (h <= 0) {
                    const Quantity hn = c.cell("k_shpur", row, "h_norm");
                    if (hn.hasV || Hhi <= Hlo) {
                        h = hn.hasV ? hn.v : hn.upper();
                    } else {
                        const double t01 = std::min(1.0, std::max(0.0, (H - Hlo) / (Hhi - Hlo)));
                        h = hn.lower() + t01 * (hn.upper() - hn.lower());
                    }
                    c.step("k_shpur", "Нормальная глубина шпура", "h (табл. 22)", "", h, "м",
                           hn.hasV ? "" : "внутри строки по толщине пропорционально");
                }
                kg = formula::f28Shpur(Kc, h);
                c.step("f28_shpur", "Шпуровой заряд", "C = K · h³", f(Kc) + " · " + f(h) + "³", kg, "кг",
                       "диаметр шпура такой, чтобы заряд занимал около половины глубины");
                require(in.shpurRows >= 1, "Число рядов шпуров должно быть не меньше 1");
                const int n = in.length > 0 ? formula::countAlong(in.length, h) : 1;
                if (in.length > 0)
                    c.step("group_charges", "Число шпуров в ряду", "N = L / h", f(in.length) + " / " + f(h), n, "шт");
                perElement = n * in.shpurRows;
                c.res.shpurDepth = h;
                c.res.spacing = h;
                c.res.perRow = n;
                c.res.rows = in.shpurRows;
                drill = true;
                break;
            }
            case K::Noncontact: {
                require(in.r > 0, "Задайте расстояние от заряда до оси элемента");
                const double A = materialA();
                kg = formula::f29Noncontact(A, H, in.r);
                c.step("f29_noncontact", "Неконтактный заряд", "C = 10 · A · h · r²",
                       "10 · " + f(A) + " · " + f(H) + " · " + f(in.r) + "²", kg, "кг");
                if (in.hole) {
                    require(!rc, "Увеличение для пробивания отверстий неконтактным зарядом дано только для неармированных стен");
                    kg = c.mult(kg, "кг", "f29_noncontact", "holes_factor", "Пробивание отверстия");
                }
                if (in.underwater) {
                    const double need = c.param("masonry_underwater", "noncontact_min_depth") * in.r;
                    if (in.depth + 1e-9 >= need)
                        kg = c.mult(kg, "кг", "masonry_underwater", "noncontact", "Под водой", "глубина ≥ r/2");
                    else
                        c.warn("Глубина меньше r/2: заряд как в воздухе (ст. 152)");
                }
                break;
            }
        }
        finish(c, kg, perElement, in.elements, drill);
    });
}

}  // namespace pd
