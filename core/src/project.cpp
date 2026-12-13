#include "pd/project.h"

#include "pd/json.h"

#include <utility>
#include <vector>

namespace pd {

using json::Value;
using std::string;

namespace {

const char* kFormat = "pd-charges/1";

// ---- enum <-> key tables -------------------------------------------------------------------

template <class E>
using Names = std::vector<std::pair<E, const char*>>;

const Names<ChargesProject::Kind>& kindNames() {
    using K = ChargesProject::Kind;
    static const Names<K> n = {{K::Wood, "wood"},           {K::Steel, "steel"},       {K::Masonry, "masonry"},
                               {K::Crater, "crater"},       {K::External, "external"}, {K::Camouflet, "camouflet"},
                               {K::StoneThrow, "stone_throw"}, {K::Boulder, "boulder"}, {K::PotShot, "pot_shot"},
                               {K::Borehole, "borehole"},   {K::Cavity, "cavity"}};
    return n;
}
const Names<WoodInput::Kind>& woodKinds() {
    static const Names<WoodInput::Kind> n = {{WoodInput::Kind::Log, "log"}, {WoodInput::Kind::Beam, "beam"}, {WoodInput::Kind::Noncontact, "noncontact"}};
    return n;
}
const Names<SteelInput::Kind>& steelKinds() {
    using K = SteelInput::Kind;
    static const Names<K> n = {{K::Sheet, "sheet"}, {K::Figured, "figured"}, {K::Pipe, "pipe"}, {K::Rod, "rod"}, {K::Cable, "cable"}};
    return n;
}
const Names<WaterSteel>& waters() {
    static const Names<WaterSteel> n = {{WaterSteel::None, "none"},           {WaterSteel::BothSides, "both_sides"},
                                        {WaterSteel::ChargeSide, "charge_side"}, {WaterSteel::OppositeSide, "opposite_side"},
                                        {WaterSteel::WoodenBar, "wooden_bar"}};
    return n;
}
const Names<SteelPart::Role>& roles() {
    using R = SteelPart::Role;
    static const Names<R> n = {{R::Other, "other"}, {R::TopFlange, "top_flange"}, {R::TopAngles, "top_angles"}, {R::Web, "web"},
                               {R::BottomAngles, "bottom_angles"}, {R::BottomFlange, "bottom_flange"}};
    return n;
}
const Names<MasonryInput::Kind>& masonryKinds() {
    using K = MasonryInput::Kind;
    static const Names<K> n = {{K::Concentrated, "concentrated"}, {K::Elongated, "elongated"}, {K::Shpur, "shpur"}, {K::Noncontact, "noncontact"}};
    return n;
}
const Names<CraterInput::Kind>& craterKinds() {
    static const Names<CraterInput::Kind> n = {{CraterInput::Kind::Concentrated, "concentrated"}, {CraterInput::Kind::Elongated, "elongated"}};
    return n;
}
const Names<ExternalInput::Kind>& externalKinds() {
    static const Names<ExternalInput::Kind> n = {{ExternalInput::Kind::Concentrated, "concentrated"},
                                                 {ExternalInput::Kind::Elongated, "elongated"}};
    return n;
}
const Names<CraterInput::Given>& givens() {
    using G = CraterInput::Given;
    static const Names<G> n = {{G::NH, "n_h"}, {G::RN, "r_n"}, {G::RH, "r_h"}, {G::PN, "p_n"}, {G::CH, "charge_h"}};
    return n;
}

template <class E>
const char* key(const Names<E>& names, E e) {
    for (const auto& p : names)
        if (p.first == e) return p.second;
    return "?";
}

template <class E>
E fromKey(const Names<E>& names, const string& k, const string& what) {
    for (const auto& p : names)
        if (k == p.second) return p.first;
    throw DocumentError("Неизвестное значение «" + k + "» в поле «" + what + "»");
}

// ---- reading helpers: missing fields keep the default ---------------------------------------

void get(const Value& o, const char* k, double& v) {
    if (const Value* x = o.find(k)) v = x->asNumber();
}
void get(const Value& o, const char* k, int& v) {
    if (const Value* x = o.find(k)) v = x->asInt();
}
void get(const Value& o, const char* k, bool& v) {
    if (const Value* x = o.find(k)) v = x->asBool();
}
void get(const Value& o, const char* k, string& v) {
    if (const Value* x = o.find(k)) v = x->asString();
}
template <class E>
void getEnum(const Value& o, const char* k, E& v, const Names<E>& names) {
    if (const Value* x = o.find(k)) v = fromKey(names, x->asString(), k);
}

// ---- soil input --------------------------------------------------------------------------

Value soilToJson(const SoilInput& s) {
    Value o = Value::object();
    o.set("soil", s.soil); o.set("K", s.K); o.set("frozen", s.frozen); o.set("frozen_depth", s.frozenDepth);
    Value layers = Value::array();
    for (const SoilLayer& l : s.upper) {
        Value x = Value::object();
        x.set("soil", l.soil); x.set("K", l.K); x.set("thickness", l.thickness);
        layers.push(x);
    }
    o.set("upper", layers);
    return o;
}

SoilInput soilFromJson(const Value* o) {
    SoilInput s;
    if (!o) return s;
    get(*o, "soil", s.soil);
    get(*o, "K", s.K);
    get(*o, "frozen", s.frozen);
    get(*o, "frozen_depth", s.frozenDepth);
    if (const Value* l = o->find("upper"))
        for (const Value& x : l->items()) {
            SoilLayer layer;
            get(x, "soil", layer.soil);
            get(x, "K", layer.K);
            get(x, "thickness", layer.thickness);
            s.upper.push_back(layer);
        }
    return s;
}

// ---- inputs ------------------------------------------------------------------------------

Value inputToJson(const ChargesProject& p) {
    using K = ChargesProject::Kind;
    Value o = Value::object();
    switch (p.kind) {
        case K::Wood: {
            const WoodInput& w = p.wood;
            o.set("kind", key(woodKinds(), w.kind)); o.set("species", w.species); o.set("wet", w.wet); o.set("diameter", w.diameter);
            o.set("width", w.width); o.set("thickness", w.thickness); o.set("r", w.r); o.set("support_length", w.supportLength);
            o.set("support_height", w.supportHeight); o.set("underwater", w.underwater); o.set("depth", w.depth); o.set("elements", w.elements);
            break;
        }
        case K::Steel: {
            const SteelInput& s = p.steel;
            o.set("kind", key(steelKinds(), s.kind)); o.set("width", s.width); o.set("thickness", s.thickness);
            Value parts = Value::array();
            for (const SteelPart& sp : s.parts) {
                Value x = Value::object();
                x.set("name", sp.name); x.set("thickness", sp.thickness); x.set("area", sp.area); x.set("role", key(roles(), sp.role));
                parts.push(x);
            }
            o.set("parts", parts); o.set("concentrated", s.concentrated); o.set("diameter", s.diameter); o.set("wall", s.wall);
            o.set("armour", s.armour); o.set("water", key(waters(), s.water)); o.set("elements", s.elements);
            break;
        }
        case K::Masonry: {
            const MasonryInput& m = p.masonry;
            o.set("kind", key(masonryKinds(), m.kind)); o.set("material", m.material); o.set("placement", m.placement); o.set("tamped", m.tamped);
            o.set("thickness", m.thickness); o.set("width", m.width); o.set("length", m.length); o.set("hole", m.hole); o.set("lining", m.lining);
            o.set("r", m.r); o.set("shpur_depth", m.shpurDepth); o.set("shpur_rows", m.shpurRows); o.set("underwater", m.underwater);
            o.set("depth", m.depth); o.set("elements", m.elements);
            break;
        }
        case K::Crater: {
            const CraterInput& c = p.crater;
            o.set("kind", key(craterKinds(), c.kind)); o.set("given", key(givens(), c.given)); o.set("soil", soilToJson(c.soil));
            o.set("n", c.n); o.set("h", c.h); o.set("r", c.r); o.set("p", c.p); o.set("charge", c.charge); o.set("a_row", c.aRow); o.set("a", c.a);
            o.set("length", c.length); o.set("m_row", c.mRow); o.set("stones", c.stones);
            break;
        }
        case K::External: {
            const ExternalInput& e = p.external;
            o.set("kind", key(externalKinds(), e.kind)); o.set("soil", soilToJson(e.soil)); o.set("r", e.r); o.set("a_row", e.aRow);
            o.set("a", e.a); o.set("length", e.length);
            break;
        }
        case K::Camouflet:
            o.set("soil", soilToJson(p.camouflet.soil)); o.set("charge", p.camouflet.charge); o.set("h", p.camouflet.h);
            o.set("m_row", p.camouflet.mRow);
            break;
        case K::StoneThrow: o.set("volume", p.stoneVolume); break;
        case K::Boulder:
            o.set("rock", soilToJson(p.boulder.rock)); o.set("volume", p.boulder.volume); o.set("height", p.boulder.height); o.set("q", p.boulder.q);
            break;
        case K::PotShot:
            o.set("charge", p.potShot.charge); o.set("m_row", p.potShot.mRow); o.set("m", p.potShot.m); o.set("shots", p.potShot.shots);
            break;
        case K::Borehole:
            o.set("rock", soilToJson(p.borehole.rock)); o.set("bench_height", p.borehole.benchHeight); o.set("toe_burden", p.borehole.toeBurden);
            o.set("N", p.borehole.N); o.set("category", p.borehole.category);
            break;
        case K::Cavity:
            o.set("depth", p.cavity.depth); o.set("diameter", p.cavity.diameter); o.set("m_row", p.cavity.mRow);
            break;
    }
    return o;
}

void inputFromJson(ChargesProject& p, const Value& o) {
    using K = ChargesProject::Kind;
    switch (p.kind) {
        case K::Wood: {
            WoodInput& w = p.wood;
            getEnum(o, "kind", w.kind, woodKinds());
            get(o, "species", w.species);
            get(o, "wet", w.wet);
            get(o, "diameter", w.diameter);
            get(o, "width", w.width);
            get(o, "thickness", w.thickness);
            get(o, "r", w.r);
            get(o, "support_length", w.supportLength);
            get(o, "support_height", w.supportHeight);
            get(o, "underwater", w.underwater);
            get(o, "depth", w.depth);
            get(o, "elements", w.elements);
            break;
        }
        case K::Steel: {
            SteelInput& s = p.steel;
            getEnum(o, "kind", s.kind, steelKinds());
            get(o, "width", s.width);
            get(o, "thickness", s.thickness);
            if (const Value* parts = o.find("parts"))
                for (const Value& x : parts->items()) {
                    SteelPart sp;
                    get(x, "name", sp.name);
                    get(x, "thickness", sp.thickness);
                    get(x, "area", sp.area);
                    getEnum(x, "role", sp.role, roles());
                    s.parts.push_back(sp);
                }
            get(o, "concentrated", s.concentrated);
            get(o, "diameter", s.diameter);
            get(o, "wall", s.wall);
            get(o, "armour", s.armour);
            getEnum(o, "water", s.water, waters());
            get(o, "elements", s.elements);
            break;
        }
        case K::Masonry: {
            MasonryInput& m = p.masonry;
            getEnum(o, "kind", m.kind, masonryKinds());
            get(o, "material", m.material);
            get(o, "placement", m.placement);
            get(o, "tamped", m.tamped);
            get(o, "thickness", m.thickness);
            get(o, "width", m.width);
            get(o, "length", m.length);
            get(o, "hole", m.hole);
            get(o, "lining", m.lining);
            get(o, "r", m.r);
            get(o, "shpur_depth", m.shpurDepth);
            get(o, "shpur_rows", m.shpurRows);
            get(o, "underwater", m.underwater);
            get(o, "depth", m.depth);
            get(o, "elements", m.elements);
            break;
        }
        case K::Crater: {
            CraterInput& c = p.crater;
            getEnum(o, "kind", c.kind, craterKinds());
            getEnum(o, "given", c.given, givens());
            c.soil = soilFromJson(o.find("soil"));
            get(o, "n", c.n);
            get(o, "h", c.h);
            get(o, "r", c.r);
            get(o, "p", c.p);
            get(o, "charge", c.charge);
            get(o, "a_row", c.aRow);
            get(o, "a", c.a);
            get(o, "length", c.length);
            get(o, "m_row", c.mRow);
            get(o, "stones", c.stones);
            break;
        }
        case K::External: {
            ExternalInput& e = p.external;
            getEnum(o, "kind", e.kind, externalKinds());
            e.soil = soilFromJson(o.find("soil"));
            get(o, "r", e.r);
            get(o, "a_row", e.aRow);
            get(o, "a", e.a);
            get(o, "length", e.length);
            break;
        }
        case K::Camouflet:
            p.camouflet.soil = soilFromJson(o.find("soil"));
            get(o, "charge", p.camouflet.charge);
            get(o, "h", p.camouflet.h);
            get(o, "m_row", p.camouflet.mRow);
            break;
        case K::StoneThrow: get(o, "volume", p.stoneVolume); break;
        case K::Boulder:
            p.boulder.rock = soilFromJson(o.find("rock"));
            get(o, "volume", p.boulder.volume);
            get(o, "height", p.boulder.height);
            get(o, "q", p.boulder.q);
            break;
        case K::PotShot:
            get(o, "charge", p.potShot.charge);
            get(o, "m_row", p.potShot.mRow);
            get(o, "m", p.potShot.m);
            get(o, "shots", p.potShot.shots);
            break;
        case K::Borehole:
            p.borehole.rock = soilFromJson(o.find("rock"));
            get(o, "bench_height", p.borehole.benchHeight);
            get(o, "toe_burden", p.borehole.toeBurden);
            get(o, "N", p.borehole.N);
            get(o, "category", p.borehole.category);
            break;
        case K::Cavity:
            get(o, "depth", p.cavity.depth);
            get(o, "diameter", p.cavity.diameter);
            get(o, "m_row", p.cavity.mRow);
            break;
    }
}

}  // namespace

const char* projectKindKey(ChargesProject::Kind k) { return key(kindNames(), k); }

bool isSoilsKind(ChargesProject::Kind k) {
    using K = ChargesProject::Kind;
    return k != K::Wood && k != K::Steel && k != K::Masonry;
}

std::string saveProject(const ChargesProject& p) {
    Value root = Value::object();
    root.set("format", kFormat); root.set("tab", isSoilsKind(p.kind) ? "grunty" : "konstruktsii"); root.set("kind", projectKindKey(p.kind));
    root.set("title", p.title);
    if (!p.standardCharge.empty()) root.set("standard_charge", p.standardCharge);
    root.set("input", inputToJson(p));
    return root.dump(2) + "\n";
}

ChargesProject loadProject(const std::string& text) {
    ChargesProject p;
    try {
        const Value root = Value::parse(text);
        if (root.str("format") != kFormat) throw DocumentError("Это не файл расчёта зарядов (нет формата " + string(kFormat) + ")");
        p.kind = fromKey(kindNames(), root.str("kind"), "kind");
        p.title = root.str("title");
        p.standardCharge = root.str("standard_charge");
        if (const Value* in = root.find("input")) inputFromJson(p, *in);
    } catch (const json::Error& e) {
        throw DocumentError(string("Файл повреждён: ") + e.what());
    }
    return p;
}

}  // namespace pd
