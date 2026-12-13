// User-defined elements: templates, checks with Russian messages, loading into the catalog
// (user = true) without touching the built-in data, and use in the ЭВС solver.
#include "pd/evs.h"
#include "pd/io.h"
#include "pd/user_layer.h"
#include "test.h"

#include <cmath>

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

pd::json::Value detonator(const std::string& id, double r) {
    pd::json::Value d = pd::userTemplate(pd::UserCategory::Detonators);
    d.set("id", id);
    d.set("name", "Мой ЭД " + id);
    pd::json::Value q = pd::json::Value::object();
    q.set("v", r);
    q.set("unit", "Ом");
    q.set("raw", "");
    pd::json::Value params = d["params"];
    params.set("r_calc", q);
    d.set("params", params);
    return d;
}

bool mentions(const std::vector<std::string>& errs, const std::string& part) {
    for (const std::string& e : errs)
        if (e.find(part) != std::string::npos) return true;
    return false;
}

}  // namespace

TEST(user_layer_detonator_used_by_solver) {
    pd::Catalog c = builtin();
    const std::string text = pd::userFileText(pd::UserCategory::Detonators, {detonator("my_ed", 3.0)});
    const auto errs = pd::addUserFile(c, pd::UserCategory::Detonators, text);
    CHECK_MSG(errs.empty(), (errs.empty() ? "" : errs[0]));
    const pd::Detonator* d = c.detonators().find("my_ed");
    CHECK(d != nullptr && d->user && d->status == pd::Status::Verified);
    CHECK(builtin().detonators().find("my_ed") == nullptr);  // built-in data untouched

    pd::EvsInput in;
    in.scheme = pd::Scheme::Series;
    in.detonator = "my_ed";
    in.detonators = 10;
    in.main.resistance = 5.0;
    const pd::EvsResult r = pd::solveEvs(c, in);
    CHECK(r.ok);
    CHECK(std::fabs(r.rDetonators - 30.0) < 1e-9);  // 10 × 3,0 Ом
}

TEST(user_layer_checks) {
    pd::Catalog c = builtin();
    auto errs = pd::checkUserRecord(c, pd::UserCategory::Detonators, detonator("edp", 2));
    CHECK(mentions(errs, "уже занят"));
    errs = pd::checkUserRecord(c, pd::UserCategory::Detonators, pd::userTemplate(pd::UserCategory::Detonators));
    CHECK(mentions(errs, "Не задан код") && mentions(errs, "Не задано название") && mentions(errs, "больше нуля"));

    pd::json::Value w = pd::userTemplate(pd::UserCategory::Wires);
    w.set("id", "my_wire");
    w.set("name", "Мой провод");
    w.set("r_basis", "loop");
    errs = pd::checkUserRecord(c, pd::UserCategory::Wires, w);
    CHECK(mentions(errs, "одну жилу") && mentions(errs, "сопротивление 1 км"));

    pd::json::Value m = pd::userTemplate(pd::UserCategory::Sources, "capacitor_machine");
    m.set("id", "my_machine");
    m.set("name", "Моя машинка");
    errs = pd::checkUserRecord(c, pd::UserCategory::Sources, m);
    CHECK(mentions(errs, "наибольшее число ЭД"));  // the template row is empty

    pd::json::Value a = pd::userTemplate(pd::UserCategory::Sources, "accumulator");
    a.set("id", "my_acc");
    a.set("name", "Мой аккумулятор");
    errs = pd::checkUserRecord(c, pd::UserCategory::Sources, a);
    CHECK(mentions(errs, "разрядный ток") && mentions(errs, "напряжение аккумулятора"));

    // A file with an error adds nothing.
    const std::string bad = pd::userFileText(pd::UserCategory::Detonators, {detonator("ok_ed", 2), detonator("ok_ed", 2)});
    errs = pd::addUserFile(c, pd::UserCategory::Detonators, bad);
    CHECK(mentions(errs, "повторяется"));
    CHECK(c.detonators().find("ok_ed") == nullptr);
    CHECK(!pd::addUserFile(c, pd::UserCategory::Wires, bad).empty());  // wrong category
    CHECK(!pd::addUserFile(c, pd::UserCategory::Detonators, "{").empty());
}
