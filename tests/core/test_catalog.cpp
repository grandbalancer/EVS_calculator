#include "pd/catalog.h"
#include "test.h"

#include <algorithm>
#include <cmath>

#include <set>

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

}  // namespace

TEST(catalog_loads_all_builtin_files) {
    const pd::Catalog& c = builtin();
    CHECK(c.books().find("rpr69s"));
    CHECK(c.detonators().find("edp"));
    CHECK(c.wires().find("spp2"));
    CHECK(c.sources().all().size() == 59);
    CHECK(c.method().find("r_mixed"));
    CHECK(c.structures().find("k_wood"));
    CHECK(c.charges().find("tnt_400"));
}

TEST(catalog_converts_to_si) {
    const pd::Catalog& c = builtin();
    const pd::Wire* spp2 = c.wires().find("spp2");
    CHECK(spp2 && spp2->cores == 2 && spp2->basis == pd::WireBasis::Wire);
    CHECK_NEAR(spp2->ohmPerMeter(), 0.075, 1e-12);  // 75 Ом/км
    CHECK(spp2->requireParam("r_per_km").raw == "75");
    const pd::Wire* sp1 = c.wires().find("sp1");
    CHECK(sp1 && sp1->cores == 1 && sp1->basis == pd::WireBasis::Core);

    const pd::CurrentSource* kpm3 = c.sources().find("kpm3");
    CHECK(kpm3 && kpm3->isMachine() && kpm3->limits.size() == 3);
    CHECK_NEAR(kpm3->requireParam("capacitance").value(), 4e-6, 1e-15);  // мкФ -> Ф

    const pd::CurrentSource* acc = c.sources().find("acc_3st_60");
    CHECK(acc && !acc->isMachine());
    CHECK_NEAR(acc->requireParam("capacity_10h").value(), 60 * 3600.0, 1e-6);  // А·ч -> Кл

    const pd::CurrentSource* bat = c.sources().find("bat_bas_80_u_1_0");
    CHECK(bat);
    CHECK_NEAR(bat->requireParam("r_internal").upper(), 40, 0);
    CHECK_NEAR(bat->requireParam("r_internal").lower(), 35, 0);
}

TEST(catalog_method_constants) {
    const pd::Catalog& c = builtin();
    CHECK_NEAR(c.ruleValue("i_series", "dc"), 1.0, 0);
    CHECK_NEAR(c.ruleValue("i_series", "ac"), 1.5, 0);
    CHECK_NEAR(c.ruleValue("i_pairs", "dc"), 1.5, 0);
    CHECK_NEAR(c.ruleValue("line_margin", "default_factor"), 1.125, 0);
    CHECK_NEAR(c.ruleValue("gzu", "r_coil"), 10, 0);
    CHECK_NEAR(c.rule("low_current_restriction").requireParam("max_current").upper(), 1.5, 0);
}

TEST(catalog_statuses_and_sources) {
    const pd::Catalog& c = builtin();
    const pd::Detonator* ed8 = c.detonators().find("ed8");
    CHECK(ed8 && ed8->status == pd::Status::Conflict);
    for (const pd::CurrentSource& s : c.sources().all()) {
        CHECK_MSG(!s.sources.empty(), s.id << " has no sources");
        for (const pd::MachineLimit& l : s.limits) CHECK_MSG(!l.source.book.empty(), s.id << " limit without a source");
    }
}

TEST(catalog_user_layer_cannot_reuse_ids) {
    pd::Catalog c = builtin();
    const std::string user = R"({"format": "evs-catalog/1", "category": "detonators", "items": [
        {"id": "edp", "name": "copy", "sources": [{"book": "user"}], "status": "checked"}]})";
    bool threw = false;
    try {
        c.addFile("user_detonators.json", user, true);
    } catch (const pd::CatalogError& e) {
        threw = std::string(e.what()).find("duplicate id") != std::string::npos;
    }
    CHECK(threw);

    const std::string ok = R"({"format": "evs-catalog/1", "category": "detonators", "items": [
        {"id": "my_ed", "name": "Мой ЭД", "params": {"r_calc": {"v": 3, "unit": "Ом", "raw": "3"}},
         "sources": [{"book": "user"}], "status": "checked"}]})";
    c.addFile("user_detonators.json", ok, true);
    const pd::Detonator* mine = c.detonators().find("my_ed");
    CHECK(mine && mine->user && mine->requireParam("r_calc").value() == 3);
}

TEST(catalog_rejects_unknown_unit) {
    pd::Catalog c;
    const std::string bad = R"({"format": "evs-catalog/1", "category": "detonators", "items": [
        {"id": "x", "name": "x", "params": {"r": {"v": 1, "unit": "furlong", "raw": "1"}},
         "sources": [{"book": "user"}], "status": "checked"}]})";
    bool threw = false;
    try {
        c.addFile("bad.json", bad);
    } catch (const pd::CatalogError& e) {
        threw = std::string(e.what()).find("bad.json") == 0;
    }
    CHECK(threw);
}

TEST(catalog_soils_tables_are_consistent) {
    // Tab 3 data (grunty.json): Table 24 must grow with n (the n = 4,1 misprint is corrected),
    // Table 23 ranges are ordered.
    const pd::Catalog& c = builtin();
    const pd::Record* m = c.soils().find("m_function");
    CHECK(m != nullptr);
    double prevN = -1, prevM = 0, prevMy = 0;
    int rows = 0;
    for (const pd::json::Value& row : m->json["rows"].items()) {
        const double n = pd::quantityFromJson(row["n"], "n").value();
        const double M = pd::quantityFromJson(row["M"], "M").value();
        const double My = pd::quantityFromJson(row["My"], "My").value();
        CHECK_MSG(n > prevN && M >= prevM && My >= prevMy, "Table 24 not increasing at n = " << n);
        // Textbook 2019 formula (5.5), from which Table 24 was computed: equal to the printed digits.
        const double f = 2 * (3 * n * n + 4) * (3 * n * n + 4) / (n + 97);
        CHECK_MSG(std::fabs(f - M) <= 0.006 * std::max(1.0, M), "Table 24 M(" << n << ") = " << M << ", formula " << f);
        if (n > 0.5) {  // smooth growth: each step at most 1,6 times the previous one
            CHECK_MSG(M / prevM < 1.6, "Table 24 jump at n = " << n);
        }
        prevN = n, prevM = M, prevMy = My;
        ++rows;
    }
    CHECK(rows == 100);
    const pd::Record* k = c.soils().find("k_soil");
    CHECK(k != nullptr);
    for (const pd::json::Value& row : k->json["rows"].items()) {
        const pd::Quantity q = pd::quantityFromJson(row["K"], "K");
        CHECK(q.lower() > 0 && q.lower() <= q.upper());
    }
}

#include "pd/choices.h"

TEST(choices_for_forms) {
    const pd::Catalog& c = builtin();
    const auto soils = pd::soils(c);
    CHECK(soils.size() == 17);
    CHECK(soils[3].key == "loam" && soils[3].label == "Суглинок" && soils[3].hint == "0,97—1,19 кг/м³");
    const auto wood = pd::woodSpecies(c);
    CHECK(wood.size() == 3 && wood[1].key == "medium");
    const auto mat = pd::masonryMaterials(c);
    CHECK(!mat.empty() && mat[0].hint.find("кг/м³") != std::string::npos);
    CHECK(pd::chargePlacements(c).size() == 6);
    CHECK(pd::visibleDepthRows(c).size() == 5);
    CHECK(pd::camoufletRows(c).size() == 9);
    const auto cats = pd::rockCategories(c);
    CHECK(cats.size() == 4 && cats[0].key == "cat_5_7" && cats[3].label == "XII—XVI");
    CHECK(pd::sourceChoices(c).size() == 59 && !pd::wireChoices(c).empty() && !pd::detonatorChoices(c).empty());
    // A conflict row keeps its own status (Table 22, H = 0,90 м).
    bool conflict = false;
    for (const pd::Choice& ch : pd::tableChoices(c.structures(), "k_shpur", ""))
        if (ch.status == pd::Status::Conflict) conflict = true;
    CHECK(conflict);
}
