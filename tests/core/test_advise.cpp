// "Что исправить": variants found by adviseEvs must be usable by the textbook solver itself.
#include "pd/advise.h"
#include "test.h"

#include <cstdio>

namespace {

const pd::Catalog& builtin() {
    static const pd::Catalog c = pd::Catalog::loadBuiltinDirectory(pd::test::sourceDir() + "/data/builtin");
    return c;
}

pd::WireRun route(const std::string& wire, double length, bool margin = false) {
    pd::WireRun r;
    r.wire = wire;
    r.length = length;
    r.margin = margin;
    return r;
}

// Практикум, задача 3: 4 ЭДП параллельно, магистраль 400 м СПП-2, ветви по 40 м; КПМ-3 не обеспечивает (R 31,4 > 30).
pd::EvsInput task3() {
    pd::EvsInput in;
    in.scheme = pd::Scheme::Parallel;
    in.branches = 4;
    in.main = route("spp2", 400);
    in.section = route("spp2", 40);
    in.source = "kpm3";
    return in;
}

bool has(const std::vector<pd::Advice>& v, pd::AdviceKind k) {
    for (const pd::Advice& a : v)
        if (a.kind == k) return true;
    return false;
}

}  // namespace

TEST(advise_task3_finds_all_kinds) {
    const std::vector<pd::Advice> adv = pd::adviseEvs(builtin(), task3());
    CHECK(has(adv, pd::AdviceKind::Source));
    CHECK(has(adv, pd::AdviceKind::Scheme));
    CHECK(has(adv, pd::AdviceKind::Wire));
    for (const pd::Advice& a : adv) {
        const pd::EvsResult r = pd::solveEvs(builtin(), a.input);
        CHECK_MSG(r.ok && r.source && r.source->verdict == pd::Verdict::Usable, a.text);
        CHECK_NEAR(r.R, a.R, 1e-12);
        std::printf("    %s (R = %.2f Ом)%s%s\n", a.text.c_str(), a.R, a.note.empty() ? "" : "; ", a.note.c_str());
    }
}

TEST(advise_task3_expected_variants) {
    const std::vector<pd::Advice> adv = pd::adviseEvs(builtin(), task3());
    bool kpm2 = false, series = false, sp1 = false;
    for (const pd::Advice& a : adv) {
        kpm2 = kpm2 || (a.kind == pd::AdviceKind::Source && a.input.source == "kpm2");  // Table 9: 6 ЭД, 50 Ом
        series = series || (a.kind == pd::AdviceKind::Scheme && a.input.scheme == pd::Scheme::Series &&
                            a.input.detonators == 4);  // R = 30 + 12 + 10 = 52 <= 600
        sp1 = sp1 || (a.kind == pd::AdviceKind::Wire && a.input.main.wire == "sp1");  // rм = 20: R = 21,4 <= 30
    }
    CHECK(kpm2);
    CHECK(series);
    CHECK(sp1);
}

TEST(advise_keeps_detonator_count_and_section_length) {
    for (const pd::Advice& a : pd::adviseEvs(builtin(), task3())) {
        if (a.kind != pd::AdviceKind::Scheme) continue;
        const pd::EvsInput& v = a.input;
        int d = 0, k = 1;
        switch (v.scheme) {
            case pd::Scheme::Series: d = v.detonators; break;
            case pd::Scheme::Pairs: d = 2 * v.pairs; break;
            case pd::Scheme::Parallel: d = v.branches, k = v.branches; break;
            case pd::Scheme::Mixed: d = v.branches * v.detonators, k = v.branches; break;
            default: break;
        }
        CHECK_MSG(d == 4, a.text);
        CHECK_NEAR(v.section.length * k, 160, 1e-9);  // 4 branches x 40 m in total
    }
}

TEST(advise_nothing_when_usable_or_invalid) {
    pd::EvsInput ok = task3();
    ok.source = "kpm2";
    CHECK(pd::adviseEvs(builtin(), ok).empty());
    pd::EvsInput bad = task3();
    bad.branches = 0;
    CHECK(pd::adviseEvs(builtin(), bad).empty());
}

TEST(advise_without_source_lists_sources) {
    pd::EvsInput in = task3();
    in.source.clear();
    const std::vector<pd::Advice> adv = pd::adviseEvs(builtin(), in);
    CHECK(!adv.empty() && static_cast<int>(adv.size()) <= pd::AdviseOptions{}.maxSources);
    for (const pd::Advice& a : adv) CHECK(a.kind == pd::AdviceKind::Source);
}

TEST(advise_task2_kpm1a) {
    // Практикум, задача 2: КПМ-1А не обеспечивает (R > 80 Ом); КПМ-3 должна быть среди вариантов.
    pd::EvsInput in;
    in.scheme = pd::Scheme::Pairs;
    in.pairs = 26;
    in.main = route("spp2", 450, true);
    in.section = route("spp1", 700, true);
    in.source = "kpm1a";
    bool kpm3 = false;
    for (const pd::Advice& a : pd::adviseEvs(builtin(), in))
        kpm3 = kpm3 || (a.kind == pd::AdviceKind::Source && a.input.source == "kpm3");
    CHECK(kpm3);
}
