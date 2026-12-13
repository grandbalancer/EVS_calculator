#include "pd/choices.h"

namespace pd {

namespace {

const Record& need(const Table<Record>& table, const std::string& id) {
    const Record* r = table.find(id);
    if (!r) throw CatalogError("no table \"" + id + "\"");
    return *r;
}

template <class T>
std::vector<Choice> records(const Table<T>& table) {
    std::vector<Choice> out;
    for (const T& r : table.all()) out.push_back({r.id, r.name, r.kind, r.status});
    return out;
}

}  // namespace

std::vector<Choice> tableChoices(const Table<Record>& table, const std::string& id, const std::string& column) {
    const Record& r = need(table, id);
    std::vector<Choice> out;
    for (const json::Value& row : r.json["rows"].items()) {
        Choice c;
        c.key = row.str("key");
        c.label = row.str("label", c.key);
        c.status = row.has("status") ? parseStatus(row.str("status")) : r.status;
        if (!column.empty())
            if (const json::Value* q = row.find(column)) {
                const Quantity v = quantityFromJson(*q, id + "." + column);
                c.hint = v.raw + (v.unit.empty() || v.unit == "1" ? "" : " " + v.unit);
            }
        out.push_back(c);
    }
    return out;
}

std::vector<Choice> columnChoices(const Table<Record>& table, const std::string& id) {
    const Record& r = need(table, id);
    std::vector<Choice> out;
    if (const json::Value* cols = r.json.find("columns"))
        for (const auto& m : cols->members()) out.push_back({m.key, m.value.asString(), "", r.status});
    return out;
}

std::vector<Choice> woodSpecies(const Catalog& c) { return tableChoices(c.structures(), "k_wood", "dry"); }
std::vector<Choice> masonryMaterials(const Catalog& c) { return tableChoices(c.structures(), "a_material", "A"); }
std::vector<Choice> chargePlacements(const Catalog& c) { return tableChoices(c.structures(), "b_tamping", "B_open"); }
std::vector<Choice> soils(const Catalog& c) { return tableChoices(c.soils(), "k_soil", "K"); }
std::vector<Choice> visibleDepthRows(const Catalog& c) { return tableChoices(c.soils(), "a_soil", "a"); }
std::vector<Choice> camoufletRows(const Catalog& c) { return tableChoices(c.soils(), "m_camouflet", "concentrated"); }
std::vector<Choice> rockCategories(const Catalog& c) { return columnChoices(c.soils(), "overdrill"); }
std::vector<Choice> detonatorChoices(const Catalog& c) { return records(c.detonators()); }
std::vector<Choice> wireChoices(const Catalog& c) { return records(c.wires()); }
std::vector<Choice> sourceChoices(const Catalog& c) { return records(c.sources()); }

}  // namespace pd
