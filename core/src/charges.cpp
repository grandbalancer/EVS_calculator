#include "pd/charges.h"
#include "pd/trace.h"

#include <algorithm>
#include <cmath>

namespace pd {

namespace {

std::optional<Quantity> rowQuantity(const json::Value& row, const char* key, const std::string& where) {
    const json::Value* j = row.find(key);
    if (!j) return std::nullopt;
    return quantityFromJson(*j, where + "." + key);
}

double paramOr0(const Record& r, const char* key) {
    const Quantity* q = r.param(key);
    return q && q->numeric && q->hasV ? q->v : 0.0;
}

std::string mm(double m) {
    return formatNumber(m * 1000, 1) + " мм";
}

}  // namespace

std::vector<StandardCharge> standardCharges(const Catalog& catalog) {
    std::vector<StandardCharge> out;
    for (const Record& r : catalog.charges().all()) {
        if (r.kind != "standard_charge") continue;
        StandardCharge c;
        c.record = &r;
        c.group = r.json.str("group");
        c.shape = r.json.str("shape");
        c.length = paramOr0(r, "length");
        c.width = paramOr0(r, "width");
        c.height = paramOr0(r, "height");
        c.diameter = paramOr0(r, "diameter");
        c.mass = paramOr0(r, "mass");
        c.explosiveMass = paramOr0(r, "explosive_mass");
        if (const json::Value* rows = r.json.find("rows")) {
            int i = 0;
            for (const json::Value& row : rows->items()) {
                const std::string where = r.id + ".rows[" + std::to_string(i++) + "]";
                ChargeEffect e;
                e.material = row["material"].asString();
                e.label = row.str("label");
                e.variant = row.str("variant");
                e.note = row.str("note");
                e.distance = rowQuantity(row, "distance", where);
                e.thickness = rowQuantity(row, "thickness", where);
                e.maxDiameter = rowQuantity(row, "max_diameter", where);
                e.hole = rowQuantity(row, "hole", where);
                e.strands = rowQuantity(row, "strands", where);
                e.strandsConcrete = rowQuantity(row, "strands_concrete", where);
                e.strandsPartialRebar = rowQuantity(row, "strands_partial_rebar", where);
                e.status = row.has("status") ? parseStatus(row["status"].asString()) : r.status;
                c.effects.push_back(std::move(e));
            }
        }
        out.push_back(std::move(c));
    }
    return out;
}

std::vector<ChargeMatch> findStandardCharges(const std::vector<StandardCharge>& charges, const std::string& material,
                                             double size) {
    constexpr double eps = 1e-9;
    std::vector<ChargeMatch> out;
    for (const StandardCharge& c : charges) {
        const std::string& name = c.record->name;
        // СЗ-4П: thickness bands give the number of strands; the first band that covers the size.
        bool strandTable = false;
        for (const ChargeEffect& e : c.effects)
            if (e.material == material && (e.strands || e.strandsConcrete)) {
                strandTable = true;
                if (!e.thickness || e.thickness->upper() + eps < size) continue;
                ChargeMatch m;
                m.charge = &c;
                m.effect = &e;
                if (e.strands) {
                    m.strands = static_cast<int>(e.strands->value());
                    m.text = name + ": " + std::to_string(m.strands) + " нитей (толщина " + e.thickness->raw + " см)";
                } else {
                    m.strands = static_cast<int>(e.strandsConcrete->value());
                    m.strandsPartialRebar = e.strandsPartialRebar ? static_cast<int>(e.strandsPartialRebar->value()) : 0;
                    m.text = name + ": " + std::to_string(m.strands) + " нитей для выбивания бетона, " +
                             std::to_string(m.strandsPartialRebar) + " с частичным перебиванием арматуры (толщина " +
                             e.thickness->raw + " см)";
                }
                if (e.status == Status::Conflict) m.text += "; спорная строка таблицы";
                out.push_back(m);
                break;
            }
        if (strandTable) continue;

        // Other charges: every printed effect that covers the size (КЗ-4: each distance that does).
        for (const ChargeEffect& e : c.effects) {
            if (e.material != material) continue;
            const std::optional<Quantity>& cap = e.thickness ? e.thickness : e.maxDiameter;
            if (!cap || cap->upper() + eps < size) continue;
            ChargeMatch m;
            m.charge = &c;
            m.effect = &e;
            m.text = name;
            if (!e.variant.empty()) m.text += " (" + e.variant + ")";
            m.text += std::string(e.thickness ? ": пробивает до " : ": перебивает диаметр до ") + mm(cap->upper());
            if (e.distance) m.text += " с расстояния " + e.distance->raw + " м";
            if (e.hole) m.text += ", пробоина " + e.hole->raw + " мм";
            out.push_back(m);
        }
    }
    auto weight = [](const ChargeMatch& m) {
        const StandardCharge& c = *m.charge;
        const double w = c.explosiveMass > 0 ? c.explosiveMass : c.mass;
        return w > 0 ? w : 1e9;  // unknown mass last
    };
    std::stable_sort(out.begin(), out.end(), [&](const ChargeMatch& a, const ChargeMatch& b) { return weight(a) < weight(b); });
    return out;
}

}  // namespace pd
