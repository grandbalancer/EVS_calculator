#include "pd/user_layer.h"

#include <set>
#include <utility>

namespace pd {

using json::Value;
using std::string;

namespace {

struct Need {
    const char* key;
    const char* unit;
    const char* label;
};

// What the ЭВС solver reads (evs.cpp, source_sizing.cpp).
const std::vector<Need>& needs(UserCategory c, const string& kind) {
    static const std::vector<Need> det = {{"r_calc", "Ом", "расчётное сопротивление ЭД"}};
    static const std::vector<Need> wire = {{"r_per_km", "Ом/км", "сопротивление 1 км"}};
    static const std::vector<Need> mains = {{"u", "В", "напряжение"}};
    static const std::vector<Need> station = {{"u", "В", "напряжение"}, {"i_nom", "А", "номинальный ток"}};
    static const std::vector<Need> battery = {{"u_initial", "В", "начальное напряжение"}, {"r_internal", "Ом", "внутреннее сопротивление"}};
    static const std::vector<Need> none = {};
    switch (c) {
        case UserCategory::Detonators: return det;
        case UserCategory::Wires: return wire;
        case UserCategory::Sources:
            if (kind == "mains") return mains;
            if (kind == "power_station") return station;
            if (kind == "dry_battery") return battery;
            return none;  // machines: limits; accumulators: either-or, checked below
    }
    return none;
}

Value num(double v, const char* unit) {
    Value q = Value::object();
    q.set("v", v);
    q.set("unit", unit);
    q.set("raw", "");
    return q;
}

Value userSource() {
    Value s = Value::object();
    s.set("book", "user");
    s.set("kind", "user");
    s.set("locator", "введено пользователем");
    Value a = Value::array();
    a.push(s);
    return a;
}

bool idTaken(const Catalog& c, UserCategory cat, const string& id) {
    switch (cat) {
        case UserCategory::Detonators: return c.detonators().find(id) != nullptr;
        case UserCategory::Wires: return c.wires().find(id) != nullptr;
        case UserCategory::Sources: return c.sources().find(id) != nullptr;
    }
    return false;
}

// A numeric parameter with the right unit; adds a message when it is missing or wrong.
void checkNumber(const Value& params, const Need& n, std::vector<string>& out) {
    const Value* q = params.find(n.key);
    if (!q) {
        out.push_back(string("Не задано: ") + n.label);
        return;
    }
    try {
        const Quantity x = quantityFromJson(*q, n.key);
        if (x.unit != n.unit) out.push_back(string(n.label) + ": единица «" + x.unit + "», нужна «" + n.unit + "»");
        if (x.upper() <= 0) out.push_back(string(n.label) + " должно быть больше нуля");
    } catch (const CatalogError&) {
        out.push_back(string(n.label) + ": нет числа");
    }
}

bool hasNumber(const Value& params, const char* key) {
    const Value* q = params.find(key);
    if (!q) return false;
    try {
        return quantityFromJson(*q, key).upper() > 0;
    } catch (const CatalogError&) {
        return false;
    }
}

}  // namespace

const char* userFileName(UserCategory c) {
    switch (c) {
        case UserCategory::Detonators: return "user_detonators.json";
        case UserCategory::Wires: return "user_wires.json";
        case UserCategory::Sources: return "user_sources.json";
    }
    return "";
}

const char* userCategoryKey(UserCategory c) {
    switch (c) {
        case UserCategory::Detonators: return "detonators";
        case UserCategory::Wires: return "wires";
        case UserCategory::Sources: return "sources";
    }
    return "";
}

std::vector<std::string> userSourceKinds() {
    return {"capacitor_machine", "magnetoelectric_machine", "dry_battery", "accumulator", "power_station", "mains"};
}

json::Value userTemplate(UserCategory c, const std::string& sourceKind) {
    Value o = Value::object();
    o.set("id", "");
    o.set("name", "");
    Value params = Value::object();
    switch (c) {
        case UserCategory::Detonators:
            o.set("kind", "detonator");
            params.set("r_calc", num(0, "Ом"));
            params.set("i_calc_single_dc", num(0, "А"));
            params.set("i_calc_single_ac", num(0, "А"));
            break;
        case UserCategory::Wires:
            o.set("kind", "user_wire");
            o.set("cores", 2);
            o.set("r_basis", "core");
            params.set("r_per_km", num(0, "Ом/км"));
            break;
        case UserCategory::Sources: {
            o.set("kind", sourceKind);
            for (const Need& n : needs(c, sourceKind)) params.set(n.key, num(0, n.unit));
            if (sourceKind == "accumulator") {
                params.set("i_10h", num(0, "А"));
                params.set("u_10h", num(0, "В"));
            }
            if (sourceKind == "mains" || sourceKind == "power_station") {
                Value t = Value::object();
                t.set("text", "dc");
                params.set("current_kind", t);
            }
            Value limits = Value::array();
            if (sourceKind == "capacitor_machine" || sourceKind == "magnetoelectric_machine") {
                Value l = Value::object();
                l.set("scheme", "series");
                l.set("ed", "edp");
                l.set("max_count", num(0, "шт"));
                l.set("max_r", num(0, "Ом"));
                limits.push(l);
            }
            o.set("limits", limits);
            break;
        }
    }
    o.set("params", params);
    o.set("sources", userSource());
    o.set("status", "verified");
    return o;
}

std::vector<std::string> checkUserRecord(const Catalog& catalog, UserCategory c, const json::Value& item) {
    std::vector<string> out;
    const string id = item.str("id");
    if (id.empty()) out.push_back("Не задан код элемента");
    else if (idTaken(catalog, c, id)) out.push_back("Код «" + id + "» уже занят");
    if (item.str("name").empty()) out.push_back("Не задано название");
    const Value empty = Value::object();
    const Value* params = item.find("params");
    const Value& p = params ? *params : empty;
    const string kind = item.str("kind");
    for (const Need& n : needs(c, kind)) checkNumber(p, n, out);
    if (c == UserCategory::Wires) {
        const Value* cores = item.find("cores");
        if (!cores || !cores->isNumber() || (cores->asNumber() != 1 && cores->asNumber() != 2))
            out.push_back("Число жил провода: 1 или 2");
        const string basis = item.str("r_basis");
        if (basis != "core" && basis != "wire") out.push_back("Сопротивление задано на одну жилу (core) или на весь провод (wire)");
    }
    if (c == UserCategory::Sources) {
        const std::vector<string> kinds = userSourceKinds();
        bool known = false;
        for (const string& k : kinds) known = known || k == kind;
        if (!known) out.push_back("Неизвестный вид источника «" + kind + "»");
        if (kind == "accumulator") {
            if (!hasNumber(p, "i_10h") && !hasNumber(p, "i_8h")) out.push_back("Не задан разрядный ток (10-часовой или 8-часовой)");
            if (!hasNumber(p, "u_10h") && !hasNumber(p, "u_nominal")) out.push_back("Не задано напряжение аккумулятора");
        }
        if (kind == "mains" || kind == "power_station") {
            const Value* ck = p.find("current_kind");
            const string t = ck ? ck->str("text") : "";
            if (t != "dc" && t != "ac") out.push_back("Род тока: dc (постоянный) или ac (переменный)");
        }
        if (kind == "capacitor_machine" || kind == "magnetoelectric_machine") {
            static const std::set<string> schemes = {"series", "pairs", "parallel", "mixed", "series_gzu"};
            const Value* limits = item.find("limits");
            if (!limits || limits->items().empty()) out.push_back("Для машинки нужна хотя бы одна строка возможностей (схема, ЭД, число, сопротивление)");
            else
                for (const Value& l : limits->items()) {
                    if (!schemes.count(l.str("scheme"))) out.push_back("Неизвестная схема «" + l.str("scheme") + "» в возможностях машинки");
                    if (!catalog.detonators().find(l.str("ed"))) out.push_back("Неизвестный ЭД «" + l.str("ed") + "» в возможностях машинки");
                    checkNumber(l, {"max_count", "шт", "наибольшее число ЭД"}, out);
                    checkNumber(l, {"max_r", "Ом", "наибольшее сопротивление сети"}, out);
                }
        }
    }
    return out;
}

std::string userFileText(UserCategory c, const std::vector<json::Value>& items) {
    Value root = Value::object();
    root.set("format", "evs-catalog/1");
    root.set("category", userCategoryKey(c));
    root.set("description", "Свои элементы пользователя");
    Value arr = Value::array();
    for (const Value& v : items) arr.push(v);
    root.set("items", arr);
    return root.dump(2) + "\n";
}

std::vector<std::string> addUserFile(Catalog& catalog, UserCategory c, const std::string& text) {
    std::vector<string> out;
    Value doc;
    try {
        doc = Value::parse(text);
    } catch (const json::Error& e) {
        return {string("Файл своих элементов повреждён: ") + e.what()};
    }
    if (doc.str("category") != userCategoryKey(c)) return {"В файле не те элементы (ожидалась категория «" + string(userCategoryKey(c)) + "»)"};
    std::set<string> seen;
    if (const Value* items = doc.find("items"))
        for (const Value& it : items->items()) {
            const string id = it.str("id");
            for (const string& e : checkUserRecord(catalog, c, it)) out.push_back("«" + it.str("name", id) + "»: " + e);
            if (!seen.insert(id).second) out.push_back("Код «" + id + "» повторяется в файле");
        }
    if (!out.empty()) return out;
    Catalog copy = catalog;
    try {
        copy.addFile(userFileName(c), text, true);
    } catch (const CatalogError& e) {
        return {string("Ошибка в своих элементах: ") + e.what()};
    } catch (const json::Error& e) {
        return {string("Ошибка в своих элементах: ") + e.what()};
    }
    catalog = std::move(copy);
    return {};
}

}  // namespace pd
