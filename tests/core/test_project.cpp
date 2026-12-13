// .pdz project files of tabs 2 and 3: every kind survives save and load, and the loaded input
// gives the same result; broken files give Russian errors.
#include "pd/io.h"
#include "pd/project.h"
#include "test.h"

#include <cmath>

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

pd::ChargesProject roundTrip(const pd::ChargesProject& p) { return pd::loadProject(pd::saveProject(p)); }

bool throwsDocError(const std::string& text) {
    try {
        pd::loadProject(text);
    } catch (const pd::DocumentError&) {
        return true;
    }
    return false;
}

}  // namespace

TEST(project_tab2_round_trip) {
    using K = pd::ChargesProject::Kind;
    pd::ChargesProject p;
    p.kind = K::Wood;
    p.title = "Сваи моста";
    p.wood.kind = pd::WoodInput::Kind::Log;
    p.wood.diameter = 0.28;
    p.wood.species = "weak";
    p.wood.wet = true;
    p.wood.underwater = true;
    p.wood.depth = 0.6;
    p.wood.elements = 4;
    pd::ChargesProject q = roundTrip(p);
    CHECK(q.kind == K::Wood && q.title == "Сваи моста");
    CHECK(std::fabs(pd::solveWood(builtin(), q.wood).acceptedTotal - pd::solveWood(builtin(), p.wood).acceptedTotal) < 1e-12);
    CHECK(q.wood.species == "weak" && q.wood.wet && q.wood.elements == 4);

    p = pd::ChargesProject{};
    p.kind = K::Steel;
    p.steel.kind = pd::SteelInput::Kind::Figured;
    p.steel.parts = {{"верхний пояс", 0.028, 140e-4, pd::SteelPart::Role::TopFlange}, {"стенка", 0.01, 128e-4, pd::SteelPart::Role::Web}};
    p.steel.water = pd::WaterSteel::OppositeSide;
    p.steel.concentrated = true;
    p.standardCharge = "kz5";
    q = roundTrip(p);
    CHECK(q.steel.parts.size() == 2 && q.steel.parts[1].role == pd::SteelPart::Role::Web && q.steel.parts[0].name == "верхний пояс");
    CHECK(q.steel.water == pd::WaterSteel::OppositeSide && q.steel.concentrated && q.standardCharge == "kz5");
    CHECK(std::fabs(pd::solveSteel(builtin(), q.steel).charge - pd::solveSteel(builtin(), p.steel).charge) < 1e-12);

    p = pd::ChargesProject{};
    p.kind = K::Masonry;
    p.masonry.kind = pd::MasonryInput::Kind::Shpur;
    p.masonry.material = "concrete_building";
    p.masonry.thickness = 1.1;
    p.masonry.length = 5;
    p.masonry.shpurRows = 2;
    q = roundTrip(p);
    CHECK(q.masonry.kind == pd::MasonryInput::Kind::Shpur && q.masonry.shpurRows == 2);
    CHECK(std::fabs(pd::solveMasonry(builtin(), q.masonry).total - pd::solveMasonry(builtin(), p.masonry).total) < 1e-12);
}

TEST(project_tab3_round_trip) {
    using K = pd::ChargesProject::Kind;
    pd::ChargesProject p;
    p.kind = K::Crater;
    p.crater.kind = pd::CraterInput::Kind::Elongated;
    p.crater.given = pd::CraterInput::Given::PN;
    p.crater.p = 1.75;
    p.crater.n = 2;
    p.crater.a = 0.5;
    p.crater.length = 100;
    p.crater.soil.K = 1.1;
    p.crater.soil.upper = {{"concrete", 2.12, 0.3}};
    p.crater.stones = true;
    pd::ChargesProject q = roundTrip(p);
    CHECK(pd::isSoilsKind(q.kind));
    CHECK(q.crater.given == pd::CraterInput::Given::PN && q.crater.soil.upper.size() == 1 && q.crater.soil.upper[0].soil == "concrete");
    CHECK(std::fabs(pd::solveCrater(builtin(), q.crater).total - pd::solveCrater(builtin(), p.crater).total) < 1e-12);

    p = pd::ChargesProject{};
    p.kind = K::Borehole;
    p.borehole.rock.soil = "granite";
    p.borehole.benchHeight = 12;
    p.borehole.toeBurden = 4;
    p.borehole.N = 1.1;
    p.borehole.category = "cat_10_11";
    q = roundTrip(p);
    CHECK(q.borehole.category == "cat_10_11" && q.borehole.rock.soil == "granite");
    CHECK(std::fabs(pd::solveBorehole(builtin(), q.borehole).charge - pd::solveBorehole(builtin(), p.borehole).charge) < 1e-12);

    for (K k : {K::External, K::Camouflet, K::StoneThrow, K::Boulder, K::PotShot, K::Cavity}) {
        p = pd::ChargesProject{};
        p.kind = k;
        p.stoneVolume = 3;
        p.potShot.shots = 3;
        p.cavity.mRow = "clay_common";
        q = roundTrip(p);
        CHECK_MSG(q.kind == k, pd::projectKindKey(k));
    }
    CHECK(q.cavity.mRow == "clay_common");
}

TEST(project_errors_and_defaults) {
    CHECK(throwsDocError("{"));
    CHECK(throwsDocError("{\"format\": \"evs-network/1\"}"));
    CHECK(throwsDocError("{\"format\": \"pd-charges/1\", \"kind\": \"mine\"}"));
    CHECK(throwsDocError("{\"format\": \"pd-charges/1\", \"kind\": \"steel\", \"input\": {\"water\": \"lava\"}}"));
    // Missing fields keep the defaults.
    const pd::ChargesProject p = pd::loadProject("{\"format\": \"pd-charges/1\", \"kind\": \"wood\", \"input\": {\"diameter\": 0.3}}");
    CHECK(p.kind == pd::ChargesProject::Kind::Wood && std::fabs(p.wood.diameter - 0.3) < 1e-12 && p.wood.species == "medium");
}
