#include "pd/catalog.h"

#include "pd/io.h"

#include <cmath>

namespace pd {

Status parseStatus(const std::string& s) {
    if (s == "verified") return Status::Verified;
    if (s == "checked") return Status::Checked;
    if (s == "transcribed") return Status::Transcribed;
    if (s == "conflict") return Status::Conflict;
    if (s == "derived") return Status::Derived;
    throw CatalogError("unknown status \"" + s + "\"");
}

const char* statusKey(Status s) {
    switch (s) {
        case Status::Verified: return "verified";
        case Status::Checked: return "checked";
        case Status::Transcribed: return "transcribed";
        case Status::Conflict: return "conflict";
        case Status::Derived: return "derived";
    }
    return "?";
}

std::string SourceRef::text() const {
    std::string s = book;
    if (!sheets.empty()) {
        s += ", л. ";
        for (std::size_t i = 0; i < sheets.size(); ++i) {
            if (i) s += ", ";
            s += std::to_string(sheets[i]);
        }
    }
    if (!locator.empty()) s += " (" + locator + ")";
    if (!article.empty()) s += ", ст. " + article;
    if (!table.empty()) s += ", табл. " + table;
    if (!formula.empty()) s += ", ф. " + formula;
    return s;
}

double siFactorOf(const std::string& u) {
    static const std::map<std::string, double> f = {
        {"Ом", 1},      {"А", 1},        {"В", 1},       {"м", 1},     {"кг", 1},
        {"Ом/км", 1e-3}, {"мм", 1e-3},   {"мм²", 1e-6},  {"мкФ", 1e-6}, {"мДж", 1e-3},
        {"кВт", 1e3},   {"А·ч", 3600},   {"кг/км", 1e-3}, {"см", 1e-2}, {"см²", 1e-4},
        {"г", 1e-3},    {"кг/м", 1},     {"кг/м³", 1},   {"шт", 1},    {"пар", 1},
        {"раз", 1},     {"1", 1},        {"мес", 1},     {"лет", 1},   {"°C", 1},
        {"Гц", 1},      {"м³", 1},       {"с", 1},       {"мин", 60},  {"г/см³", 1e3},
    };
    auto it = f.find(u);
    if (it == f.end()) throw CatalogError("unknown unit \"" + u + "\"");
    return it->second;
}

double Quantity::value() const {
    if (!hasV) throw CatalogError("quantity \"" + raw + "\" has no single value");
    return v;
}

double Quantity::upper() const {
    if (hasMax) return max;
    if (hasV) return hasTol ? v + tol : v;
    throw CatalogError("quantity \"" + raw + "\" has no upper value");
}

double Quantity::lower() const {
    if (hasMin) return min;
    if (hasV) return hasTol ? v - tol : v;
    throw CatalogError("quantity \"" + raw + "\" has no lower value");
}

const Quantity* Record::param(const std::string& key) const {
    auto it = params.find(key);
    return it == params.end() ? nullptr : &it->second;
}

const Quantity& Record::requireParam(const std::string& key) const {
    const Quantity* q = param(key);
    if (!q || !q->numeric) throw CatalogError(id + ": no numeric parameter \"" + key + "\"");
    return *q;
}

std::string Record::paramText(const std::string& key) const {
    const Quantity* q = param(key);
    return q ? q->text : std::string();
}

double Wire::ohmPerMeter() const {
    return requireParam("r_per_km").value();
}

double Wire::conductorOhmPerMeter() const {
    return cores == 2 && basis == WireBasis::Wire ? ohmPerMeter() / 2 : ohmPerMeter();
}

Quantity quantityFromJson(const json::Value& j, const std::string& where) {
    Quantity q;
    if (!j.isObject()) throw CatalogError(where + ": quantity must be an object");
    if (j.has("text")) {
        q.text = j["text"].asString();
        return q;
    }
    q.numeric = true;
    q.unit = j["unit"].asString();
    q.raw = j["raw"].asString();
    q.siFactor = siFactorOf(q.unit);
    if (const json::Value* x = j.find("v")) q.hasV = true, q.v = x->asNumber() * q.siFactor;
    if (const json::Value* x = j.find("min")) q.hasMin = true, q.min = x->asNumber() * q.siFactor;
    if (const json::Value* x = j.find("max")) q.hasMax = true, q.max = x->asNumber() * q.siFactor;
    if (const json::Value* x = j.find("tol")) q.hasTol = true, q.tol = x->asNumber() * q.siFactor;
    if (!q.hasV && !q.hasMin && !q.hasMax) throw CatalogError(where + ": quantity without a number");
    return q;
}

namespace {

Quantity parseQuantity(const json::Value& j, const std::string& where) {
    return quantityFromJson(j, where);
}

SourceRef parseSource(const json::Value& j) {
    SourceRef s;
    s.book = j["book"].asString();
    if (const json::Value* sh = j.find("sheet")) {
        if (sh->isArray()) {
            for (const json::Value& x : sh->items()) s.sheets.push_back(x.asInt());
        } else {
            s.sheets.push_back(sh->asInt());
        }
    }
    s.locator = j.str("locator");
    s.table = j.str("table");
    s.article = j.str("article");
    s.formula = j.str("formula");
    s.kind = j.str("kind");
    return s;
}

Record parseRecord(const json::Value& j, const std::string& file, bool user) {
    Record r;
    r.id = j["id"].asString();
    const std::string where = file + ": " + r.id;
    r.name = j["name"].asString();
    r.kind = j.str("kind");
    r.status = parseStatus(j["status"].asString());
    r.file = file;
    r.user = user;
    if (const json::Value* a = j.find("aliases"))
        for (const json::Value& x : a->items()) r.aliases.push_back(x.asString());
    for (const json::Value& s : j["sources"].items()) r.sources.push_back(parseSource(s));
    if (r.sources.empty()) throw CatalogError(where + ": no sources");
    if (const json::Value* n = j.find("notes"))
        for (const json::Value& x : n->items()) r.notes.push_back(x.asString());
    if (const json::Value* p = j.find("params"))
        for (const json::Member& m : p->members())
            r.params[m.key] = parseQuantity(m.value, where + ".params." + m.key);
    r.json = j;
    return r;
}

template <class T>
void addUnique(Table<T>& table, T row, const std::string& file) {
    std::string id = row.id;
    if (!table.add(std::move(row))) throw CatalogError(file + ": duplicate id \"" + id + "\"");
}

}  // namespace

void Catalog::addFile(const std::string& name, const std::string& text, bool user) {
    try {
        json::Value doc = json::Value::parse(text);
        if (doc.str("format") != "evs-catalog/1") throw CatalogError("format is not evs-catalog/1");
        const std::string category = doc["category"].asString();
        for (const json::Value& item : doc["items"].items()) {
            Record r = parseRecord(item, name, user);
            if (category == "books") {
                addUnique(books_, std::move(r), name);
            } else if (category == "detonators") {
                addUnique(detonators_, std::move(r), name);
            } else if (category == "wires") {
                Wire w;
                static_cast<Record&>(w) = std::move(r);
                w.cores = item.has("cores") ? item["cores"].asInt() : 1;
                const std::string basis = item.str("r_basis", "core");
                if (basis != "core" && basis != "wire") throw CatalogError(w.id + ": r_basis \"" + basis + "\"");
                w.basis = basis == "wire" ? WireBasis::Wire : WireBasis::Core;
                if (w.cores != 1 && w.cores != 2) throw CatalogError(w.id + ": cores must be 1 or 2");
                w.ohmPerMeter();  // must exist
                addUnique(wires_, std::move(w), name);
            } else if (category == "sources") {
                CurrentSource s;
                static_cast<Record&>(s) = std::move(r);
                s.set = item.str("set");
                if (const json::Value* lim = item.find("limits")) {
                    for (const json::Value& l : lim->items()) {
                        MachineLimit m;
                        m.scheme = l["scheme"].asString();
                        m.ed = l.str("ed");
                        m.maxCount = parseQuantity(l["max_count"], s.id + ".limits.max_count");
                        m.maxR = parseQuantity(l["max_r"], s.id + ".limits.max_r");
                        if (l.has("source")) m.source = parseSource(l["source"]);
                        s.limits.push_back(std::move(m));
                    }
                }
                addUnique(sources_, std::move(s), name);
            } else if (category == "method") {
                addUnique(method_, std::move(r), name);
            } else if (category == "structures") {
                addUnique(structures_, std::move(r), name);
            } else if (category == "charges") {
                addUnique(charges_, std::move(r), name);
            } else if (category == "soils") {
                addUnique(soils_, std::move(r), name);
            } else {
                throw CatalogError("unknown category \"" + category + "\"");
            }
        }
    } catch (const json::Error& e) {
        throw CatalogError(name + ": " + e.what());
    } catch (const CatalogError& e) {
        const std::string msg = e.what();
        if (msg.compare(0, name.size(), name) == 0) throw;
        throw CatalogError(name + ": " + msg);
    }
}

const std::vector<std::string>& Catalog::builtinFiles() {
    static const std::vector<std::string> files = {
        "books.json",  "detonators.json",   "wires.json",  "sources.json",
        "evs_method.json", "konstruktsii.json", "charges.json", "grunty.json",
    };
    return files;
}

Catalog Catalog::loadBuiltinDirectory(const std::string& dir) {
    Catalog c;
    for (const std::string& f : builtinFiles()) c.addFile(f, readTextFile(dir + "/" + f));
    return c;
}

const MethodRule& Catalog::rule(const std::string& id) const {
    const MethodRule* r = method_.find(id);
    if (!r) throw CatalogError("evs_method.json: no rule \"" + id + "\"");
    return *r;
}

double Catalog::ruleValue(const std::string& rule, const std::string& param) const {
    return this->rule(rule).requireParam(param).value();
}

}  // namespace pd
