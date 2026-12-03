#include "pd/catalog.h"
#include "test.h"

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
