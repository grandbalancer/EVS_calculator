// Standard factory charges: loading from charges.json and the choice by material and size.
#include "pd/charges.h"
#include "test.h"

#include <set>

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

const std::vector<pd::StandardCharge>& charges() {
    static const std::vector<pd::StandardCharge> v = pd::standardCharges(builtin());
    return v;
}

const pd::StandardCharge* byId(const std::string& id) {
    for (const pd::StandardCharge& c : charges())
        if (c.record->id == id) return &c;
    return nullptr;
}

std::set<std::string> ids(const std::vector<pd::ChargeMatch>& v) {
    std::set<std::string> s;
    for (const pd::ChargeMatch& m : v) s.insert(m.charge->record->id);
    return s;
}

}  // namespace

TEST(charges_load_with_dimensions) {
    CHECK(charges().size() == 17);
    const pd::StandardCharge* sz3a = byId("sz3a");
    CHECK(sz3a && sz3a->shape == "box" && sz3a->group == "concentrated");
    CHECK_NEAR(sz3a->length, 0.200, 1e-12);
    CHECK_NEAR(sz3a->width, 0.142, 1e-12);
    CHECK_NEAR(sz3a->height, 0.098, 1e-12);
    CHECK_NEAR(sz3a->explosiveMass, 2.8, 1e-12);
    const pd::StandardCharge* kz5 = byId("kz5");
    CHECK(kz5 && kz5->shape == "cylinder");
    CHECK_NEAR(kz5->diameter, 0.215, 1e-12);
    CHECK(kz5->effects.size() == 3);
    CHECK_NEAR(kz5->effects[1].thickness->upper(), 1.40, 1e-12);  // 140 см of reinforced concrete
    CHECK_NEAR(kz5->effects[1].hole->value(), 0.045, 1e-12);
    for (const pd::StandardCharge& c : charges()) {
        CHECK_MSG(!c.shape.empty() && !c.group.empty(), c.record->id);
        CHECK_MSG(!c.record->sources.empty(), c.record->id);
    }
}

TEST(charges_kz4_by_distance) {
    // Table 1.7: reinforced concrete 1,4 м is pierced from 1-2,5 м (200 см) and 3-5 м (150 см), not from 7 м (130 см).
    const std::vector<pd::ChargeMatch> m = pd::findStandardCharges(charges(), "rc", 1.4);
    int kz4 = 0;
    for (const pd::ChargeMatch& x : m)
        if (x.charge->record->id == "kz4") {
            ++kz4;
            CHECK(x.effect->distance);
            CHECK_MSG(x.text.find("с расстояния") != std::string::npos, x.text);
        }
    CHECK(kz4 == 2);
    CHECK(ids(m).count("kzu") == 0);  // КЗУ: 1000 мм
}

TEST(charges_steel_and_order) {
    // Steel 100 мм: КЗУ (120 мм) yes, ЛКЗ-80 (80 мм) no.
    std::vector<pd::ChargeMatch> m = pd::findStandardCharges(charges(), "steel", 0.100);
    CHECK(ids(m) == std::set<std::string>{"kzu"});
    // Steel 25 мм: КЗУ-2, УМКЗ, ЛКЗ-80, КЗУ; lightest first.
    m = pd::findStandardCharges(charges(), "steel", 0.025);
    CHECK(ids(m).count("kzu2") && ids(m).count("umkz") && ids(m).count("lkz80") && ids(m).count("kzu"));
    for (std::size_t i = 1; i < m.size(); ++i) {
        const auto w = [](const pd::ChargeMatch& x) {
            const double v = x.charge->explosiveMass > 0 ? x.charge->explosiveMass : x.charge->mass;
            return v > 0 ? v : 1e9;  // mass not printed (СЗ-4П): last
        };
        CHECK(w(m[i - 1]) <= w(m[i]));
    }
    CHECK(m.front().charge->record->id == "umkz");  // 0,185 кг ВВ
}

TEST(charges_diameters_and_rings) {
    std::vector<pd::ChargeMatch> m = pd::findStandardCharges(charges(), "steel_cable", 0.060);
    CHECK(m.size() == 1 && m[0].charge->record->id == "kzk" && m[0].effect->variant == "кольцевой");
    m = pd::findStandardCharges(charges(), "wood", 0.200);
    CHECK(ids(m) == (std::set<std::string>{"sz1e", "umkz"}));
    CHECK(pd::findStandardCharges(charges(), "wood", 0.300).empty());
}

TEST(charges_sz4p_strands) {
    std::vector<pd::ChargeMatch> m = pd::findStandardCharges(charges(), "steel", 0.02);
    const pd::ChargeMatch* sz4p = nullptr;
    for (const pd::ChargeMatch& x : m)
        if (x.charge->record->id == "sz4p") sz4p = &x;
    CHECK(sz4p && sz4p->strands == 2);  // 1,5...2,5 см

    // 3 см falls between the printed rows "2,5...2,5" and "3,5...4,0": the next row (4 strands) is taken.
    m = pd::findStandardCharges(charges(), "steel", 0.03);
    sz4p = nullptr;
    for (const pd::ChargeMatch& x : m)
        if (x.charge->record->id == "sz4p") sz4p = &x;
    CHECK(sz4p && sz4p->strands == 4);

    m = pd::findStandardCharges(charges(), "rc", 0.35);
    sz4p = nullptr;
    for (const pd::ChargeMatch& x : m)
        if (x.charge->record->id == "sz4p") sz4p = &x;
    CHECK(sz4p && sz4p->strands == 2 && sz4p->strandsPartialRebar == 8);  // row 40 см
}
