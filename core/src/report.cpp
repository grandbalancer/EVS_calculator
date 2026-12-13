#include "pd/report.h"

#include "pd/circuit.h"
#include "pd/evs_drawing.h"
#include "pd/recognize.h"

#include <cmath>
#include <sstream>

namespace pd {

using std::string;

namespace {

string esc(const string& t) {
    string out;
    for (char ch : t) {
        switch (ch) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += ch;
        }
    }
    return out;
}

string num(double v, int d = 3) { return formatNumber(v, d); }
string cm(double m) { return num(m * 100, 2) + " см"; }
string mm(double m) { return num(m * 1000, 1) + " мм"; }
string met(double m) { return num(m, 2) + " м"; }
string kg(double v) { return num(v, 3) + " кг"; }

template <class T>
string rowLabel(const Table<T>& table, const string& id, const string& key) {
    const T* r = table.find(id);
    if (!r) return key;
    for (const json::Value& row : r->json["rows"].items())
        if (row.str("key") == key) return row.str("label", key);
    return key;
}

void common(Report& rep, const std::vector<string>& errors, const std::vector<string>& warnings, const CalcTrace& trace) {
    rep.errors = errors;
    rep.warnings = warnings;
    rep.steps = trace.steps;
    rep.records = trace.records;
}

string blocks(const BlockSet& b) { return b.text() + " = " + kg(b.mass); }

void structResults(Report& rep, const StructResult& r) {
    if (!r.ok) return;
    rep.results.push_back({"Расчётная масса одного заряда", kg(r.charge)});
    rep.results.push_back({"Принятый заряд", blocks(r.accepted)});
    if (r.chargesPerElement * r.elements > 1) {
        rep.results.push_back({"Зарядов на элемент", std::to_string(r.chargesPerElement)});
        rep.results.push_back({"Элементов", std::to_string(r.elements)});
        rep.results.push_back({"Общий расход (расчётный)", kg(r.total)});
        rep.results.push_back({"Общий расход (принятый)", kg(r.acceptedTotal)});
    }
    if (r.radius > 0) rep.results.push_back({"Расчётный радиус разрушения R", met(r.radius)});
    if (r.spacing > 0) rep.results.push_back({"Шаг зарядов", met(r.spacing)});
    if (r.shpurDepth > 0) rep.results.push_back({"Глубина шпура", met(r.shpurDepth)});
}

const char* waterText(WaterSteel w) {
    switch (w) {
        case WaterSteel::None: return "в воздухе";
        case WaterSteel::BothSides: return "вода с обеих сторон";
        case WaterSteel::ChargeSide: return "вода со стороны заряда";
        case WaterSteel::OppositeSide: return "вода с противоположной стороны";
        case WaterSteel::WoodenBar: return "брусок или пустая коробка с обратной стороны";
    }
    return "";
}

void soilInputs(Report& rep, const Catalog& c, const SoilInput& s) {
    rep.inputs.push_back({"Грунт (табл. 23)", rowLabel(c.soils(), "k_soil", s.soil)});
    rep.inputs.push_back({"Удельный расход K", s.K > 0 ? num(s.K) + " кг/м³" : "середина диапазона"});
    if (s.frozen)
        rep.inputs.push_back({"Мёрзлый грунт", s.frozenDepth > 0 ? "слой " + met(s.frozenDepth) : "на всю глубину"});
    for (const SoilLayer& l : s.upper)
        rep.inputs.push_back({"Верхний слой", rowLabel(c.soils(), "k_soil", l.soil) + ", " + met(l.thickness) +
                                                  (l.K > 0 ? ", K = " + num(l.K) : "")});
}

void soilResults(Report& rep, const SoilResult& r, bool elongated) {
    if (!r.ok) return;
    rep.results.push_back({"Расчётный удельный расход K", num(r.K) + " кг/м³"});
    if (r.h > 0) rep.results.push_back({"Линия наименьшего сопротивления h", met(r.h)});
    rep.results.push_back({"Показатель действия взрыва n", num(r.n)});
    if (r.M > 0) rep.results.push_back({elongated ? "Функция Mу" : "Функция M", num(r.M)});
    rep.results.push_back({elongated ? "Погонная масса заряда Cу" : "Масса заряда C", elongated ? num(r.charge) + " кг/м" : kg(r.charge)});
    if (elongated && r.total != r.charge) rep.results.push_back({"Полная масса заряда", kg(r.total)});
    if (r.accepted.mass > 0) rep.results.push_back({"Принятый заряд", blocks(r.accepted)});
    if (r.r > 0) rep.results.push_back({elongated ? "Половина ширины рва r" : "Радиус воронки r", met(r.r)});
    if (r.p > 0) rep.results.push_back({"Видимая глубина p", met(r.p)});
    if (r.length > 0) rep.results.push_back({"Длина рва поверху", met(r.length)});
    if (r.bankHeight > 0) rep.results.push_back({"Высота вала t", met(r.bankHeight)});
    if (r.bankRadiusMax > 0)
        rep.results.push_back({"Радиус внешней границы вала l", met(r.bankRadiusMin) + " … " + met(r.bankRadiusMax)});
    if (r.throwDistance > 0) {
        rep.results.push_back({"Дальность разлёта отдельных кусков L", met(r.throwDistance)});
        rep.results.push_back({"То же при сильном ветре по ветру", "до " + met(r.throwWindMax)});
    }
    if (r.destruction > 0) rep.results.push_back({"Радиус зоны разрушения R", met(r.destruction)});
    if (r.seismicMasonry > 0) {
        rep.results.push_back({"Зона опасного сотрясения: дерево, кирпич, бут", met(r.seismicMasonry)});
        rep.results.push_back({"Зона опасного сотрясения: железобетон", met(r.seismicRc)});
    }
    if (r.displacementMax > 0) rep.results.push_back({"Радиус зоны вытеснения", met(r.displacementMin) + " … " + met(r.displacementMax)});
    if (r.criticalDepth > 0) rep.results.push_back({"Критическая глубина для этого заряда", met(r.criticalDepth)});
    if (r.coverHeight > 0) rep.results.push_back({"Высота навала грунта, чтобы не было воронки", met(r.coverHeight)});
}

}  // namespace

const char* statusText(Status s) {
    switch (s) {
        case Status::Verified: return "проверено пользователем";
        case Status::Checked: return "сверено по второму источнику, ждёт проверки пользователя";
        case Status::Transcribed: return "переписано из книги, ждёт сверки";
        case Status::Conflict: return "спорное: источники расходятся или в книге опечатка";
        case Status::Derived: return "вычислено из данных книг";
    }
    return "";
}

std::string recordName(const Catalog& c, const std::string& id) {
    if (const Record* r = c.structures().find(id)) return r->name;
    if (const Record* r = c.soils().find(id)) return r->name;
    if (const Record* r = c.charges().find(id)) return r->name;
    if (const MethodRule* r = c.method().find(id)) return r->name;
    if (const Wire* r = c.wires().find(id)) return r->name;
    if (const Detonator* r = c.detonators().find(id)) return r->name;
    if (const CurrentSource* r = c.sources().find(id)) return r->name;
    if (const Book* r = c.books().find(id)) return r->name;
    return "";
}

std::string toHtml(const Catalog& catalog, const Report& rep, ReportImages images) {
    std::ostringstream o;
    o << "<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\"><title>" << esc(rep.title) << "</title></head><body>\n";
    o << "<h1>" << esc(rep.title) << "</h1>\n";
    auto table = [&](const char* title, const std::vector<ReportItem>& items) {
        if (items.empty()) return;
        o << "<h2>" << title << "</h2>\n<table border=\"1\" cellspacing=\"0\" cellpadding=\"4\">\n";
        for (const ReportItem& i : items) o << "<tr><td>" << esc(i.label) << "</td><td><b>" << esc(i.value) << "</b></td></tr>\n";
        o << "</table>\n";
    };
    auto list = [&](const char* title, const std::vector<string>& items, const char* color) {
        if (items.empty()) return;
        o << "<h2>" << title << "</h2>\n<ul>\n";
        for (const string& s : items) o << "<li><font color=\"" << color << "\">" << esc(s) << "</font></li>\n";
        o << "</ul>\n";
    };
    table("Исходные данные", rep.inputs);
    list("Ошибки", rep.errors, "#b3261e");
    table("Результат", rep.results);
    list("Предупреждения", rep.warnings, "#8a5a00");
    for (std::size_t i = 0; i < rep.drawings.size(); ++i) {
        const Drawing& d = rep.drawings[i];
        if (d.views.empty()) continue;
        o << "<h2>Схема</h2>\n";
        if (images == ReportImages::InlineSvg) {
            o << toSvg(d) << "\n";
        } else {
            o << "<p><img src=\"drawing:" << i << "\" width=\"" << 440 * d.views.size() << "\" height=\"" << 360 + 16 * d.notes.size() + 40
              << "\"></p>\n";
        }
    }
    if (!rep.steps.empty()) {
        o << "<h2>Ход решения</h2>\n<table border=\"1\" cellspacing=\"0\" cellpadding=\"3\">\n"
          << "<tr><th>№</th><th>Величина</th><th>Формула</th><th>Подстановка</th><th>Результат</th><th>Источник</th></tr>\n";
        int k = 0;
        for (const CalcStep& s : rep.steps) {
            string value = s.passed ? (*s.passed ? "выполнено" : "не выполнено") : num(s.value) + (s.unit.empty() ? "" : " " + s.unit);
            string refs;
            for (const SourceRef& r : s.refs) refs += (refs.empty() ? "" : "; ") + r.text();
            o << "<tr><td>" << ++k << "</td><td>" << esc(s.title) << (s.note.empty() ? "" : "<br><i>" + esc(s.note) + "</i>") << "</td><td>"
              << esc(s.formula) << "</td><td>" << esc(s.substitution) << "</td><td><b>" << esc(value) << "</b></td><td>" << esc(refs)
              << "</td></tr>\n";
        }
        o << "</table>\n";
    }
    std::vector<ReportItem> unverified;
    for (const auto& kv : rep.records)
        if (kv.second != Status::Verified) {
            const string name = recordName(catalog, kv.first);
            unverified.push_back({name.empty() ? kv.first : name, statusText(kv.second)});
        }
    if (!unverified.empty()) {
        o << "<h2>Данные, ещё не проверенные пользователем</h2>\n<table border=\"1\" cellspacing=\"0\" cellpadding=\"3\">\n";
        for (const ReportItem& i : unverified) {
            const bool conflict = i.value.rfind("спорное", 0) == 0;
            o << "<tr><td>" << esc(i.label) << "</td><td>" << (conflict ? "<font color=\"#b3261e\">" : "") << esc(i.value)
              << (conflict ? "</font>" : "") << "</td></tr>\n";
        }
        o << "</table>\n";
    }
    if (!rep.notes.empty()) {
        o << "<p>";
        for (const string& n : rep.notes) o << esc(n) << "<br>\n";
        o << "</p>\n";
    }
    o << "</body></html>\n";
    return o.str();
}

// ---- builders --------------------------------------------------------------------------------

Report reportEvs(const Catalog& c, const EvsInput& in, const EvsResult& r, const Drawing* scheme) {
    Report rep;
    rep.title = "Расчёт электровзрывной сети";
    rep.inputs.push_back({"Схема", schemeName(in.scheme)});
    const Detonator* det = c.detonators().find(in.detonator);
    rep.inputs.push_back({"Электродетонатор", det ? det->name : in.detonator});
    if (in.detonators > 0) rep.inputs.push_back({in.scheme == Scheme::Mixed ? "ЭД в ветви" : "Число ЭД", std::to_string(in.detonators)});
    if (in.pairs > 0) rep.inputs.push_back({"Число пар", std::to_string(in.pairs)});
    if (in.branches > 0) rep.inputs.push_back({"Число ветвей", std::to_string(in.branches)});
    auto wire = [&](const char* what, const WireRun& w) {
        if (w.resistance) {
            rep.inputs.push_back({what, num(*w.resistance) + " Ом (задано)"});
        } else if (!w.wire.empty()) {
            const Wire* x = c.wires().find(w.wire);
            rep.inputs.push_back({what, (x ? x->name : w.wire) + ", " + met(w.length) +
                                            (w.basis == LengthBasis::Conductor ? " (длина жил)" : " (по трассе)") +
                                            (w.margin ? ", с запасом" : "")});
        }
    };
    wire("Магистральные провода", in.main);
    wire("Участковые провода", in.section);
    if (!in.source.empty()) {
        const CurrentSource* s = c.sources().find(in.source);
        rep.inputs.push_back({"Источник тока", s ? s->name : in.source});
    }
    if (r.ok) {
        rep.results.push_back({"Сопротивление магистрали rм", num(r.rMain) + " Ом"});
        rep.results.push_back({"Сопротивление участковых проводов rуч", num(r.rSection) + " Ом"});
        rep.results.push_back({"Часть сопротивления от ЭД", num(r.rDetonators) + " Ом"});
        rep.results.push_back({"Общее сопротивление сети Rобщ", num(r.R) + " Ом"});
        rep.results.push_back({"Потребный ток Iпотр", num(r.I) + " А"});
        rep.results.push_back({"Потребное напряжение Uпотр", num(r.U) + " В"});
        if (r.source) {
            const SourceCheck& s = *r.source;
            rep.results.push_back({"Источник", s.verdict == Verdict::Usable      ? "обеспечивает взрыв сети"
                                               : s.verdict == Verdict::NotUsable ? "не обеспечивает"
                                                                                  : "в книгах нет данных"});
            if (!s.why.empty()) rep.results.push_back({"Почему", s.why});
            if (s.bank)
                rep.results.push_back({"Батарея", std::to_string(s.bank->m) + " последовательно × " + std::to_string(s.bank->n) +
                                                      " параллельно = " + std::to_string(s.bank->total()) + " шт"});
            if (s.extraResistor > 0) rep.results.push_back({"Добавочное сопротивление в магистраль", num(s.extraResistor) + " Ом"});
            for (const string& n : s.notes) rep.notes.push_back(n);
        }
    }
    if (scheme) rep.drawings.push_back(*scheme);
    common(rep, r.errors, r.warnings, r.trace);
    return rep;
}

Report reportWood(const Catalog& c, const WoodInput& in, const StructResult& r, const Drawing& d) {
    using K = WoodInput::Kind;
    Report rep;
    rep.title = d.title.empty() ? "Подрывание деревянных элементов" : d.title;
    rep.inputs.push_back({"Порода (табл. 17)", rowLabel(c.structures(), "k_wood", in.species)});
    rep.inputs.push_back({"Состояние", in.wet ? "свежесрубленная, влажная, на корню" : "сухая"});
    if (in.kind == K::Beam) {
        rep.inputs.push_back({"Ширина бруса", cm(in.width)});
        rep.inputs.push_back({"Толщина в направлении взрыва", cm(in.thickness)});
    } else {
        rep.inputs.push_back({in.kind == K::Log ? "Диаметр" : "Диаметр наиболее удалённого элемента", cm(in.diameter)});
    }
    if (in.kind == K::Noncontact) {
        if (in.r > 0) rep.inputs.push_back({"Расстояние до оси наиболее удалённого элемента", met(in.r)});
        if (in.supportLength > 0) rep.inputs.push_back({"Опора B × H", met(in.supportLength) + " × " + met(in.supportHeight)});
    }
    if (in.underwater) rep.inputs.push_back({"Под водой, глубина", met(in.depth)});
    if (in.elements > 1) rep.inputs.push_back({"Элементов", std::to_string(in.elements)});
    structResults(rep, r);
    rep.drawings.push_back(d);
    rep.notes.push_back("Расчёт в тротиле; масса округлена вверх до шашек 400 и 200 г.");
    common(rep, r.errors, r.warnings, r.trace);
    return rep;
}

Report reportSteel(const Catalog&, const SteelInput& in, const StructResult& r, const Drawing& d) {
    using K = SteelInput::Kind;
    Report rep;
    rep.title = d.title.empty() ? "Подрывание стальных элементов" : d.title;
    switch (in.kind) {
        case K::Sheet:
            rep.inputs.push_back({"Ширина листа", cm(in.width)});
            rep.inputs.push_back({"Расчётная толщина", cm(in.thickness)});
            break;
        case K::Figured:
            for (const SteelPart& p : in.parts)
                rep.inputs.push_back({"Часть «" + p.name + "»", "толщина " + cm(p.thickness) + ", площадь " + num(p.area * 1e4, 2) + " см²"});
            rep.inputs.push_back({"Заряд", in.concentrated ? "сосредоточенные во внутренних углах" : "фигурный"});
            break;
        case K::Pipe:
            rep.inputs.push_back({"Наружный диаметр", cm(in.diameter)});
            rep.inputs.push_back({"Толщина стенки", cm(in.wall)});
            break;
        case K::Rod:
        case K::Cable:
            rep.inputs.push_back({in.kind == K::Rod ? "Диаметр стержня" : "Диаметр троса", cm(in.diameter)});
            break;
    }
    if (in.armour) rep.inputs.push_back({"Броня", "да"});
    rep.inputs.push_back({"Условия", waterText(in.water)});
    if (in.elements > 1) rep.inputs.push_back({"Элементов", std::to_string(in.elements)});
    structResults(rep, r);
    rep.drawings.push_back(d);
    rep.notes.push_back("Расчёт в тротиле; масса округлена вверх до шашек 400 и 200 г.");
    common(rep, r.errors, r.warnings, r.trace);
    return rep;
}

Report reportMasonry(const Catalog& c, const MasonryInput& in, const StructResult& r, const Drawing& d) {
    using K = MasonryInput::Kind;
    Report rep;
    rep.title = d.title.empty() ? "Подрывание кладки, бетона и железобетона" : d.title;
    rep.inputs.push_back({"Материал (табл. 19)", rowLabel(c.structures(), "a_material", in.material)});
    if (in.kind != K::Shpur && in.kind != K::Noncontact)
        rep.inputs.push_back({"Расположение (табл. 20)", rowLabel(c.structures(), "b_tamping", in.placement) +
                                                             (in.tamped ? ", с забивкой" : ", без забивки")});
    rep.inputs.push_back({in.kind == K::Noncontact ? "Толщина элемента h" : "Толщина H", met(in.thickness)});
    if (in.width > 0) rep.inputs.push_back({"Ширина элемента", met(in.width)});
    if (in.length > 0) rep.inputs.push_back({in.kind == K::Elongated ? "Длина заряда l" : "Длина стены", met(in.length)});
    if (in.kind == K::Noncontact) rep.inputs.push_back({"Расстояние до оси элемента r", met(in.r)});
    if (in.kind == K::Shpur && in.shpurRows > 1) rep.inputs.push_back({"Рядов шпуров", std::to_string(in.shpurRows)});
    if (in.hole) rep.inputs.push_back({"Пробить отверстие", "да"});
    if (in.lining) rep.inputs.push_back({"Противооткольная одежда", "да"});
    if (in.underwater) rep.inputs.push_back({"Под водой, глубина", met(in.depth)});
    if (in.elements > 1) rep.inputs.push_back({"Элементов", std::to_string(in.elements)});
    structResults(rep, r);
    rep.drawings.push_back(d);
    rep.notes.push_back(in.kind == K::Shpur ? "Расчёт в тротиле; масса округлена вверх до буровых шашек 75 г."
                                            : "Расчёт в тротиле; масса округлена вверх до шашек 400 и 200 г и ящиков 25 кг.");
    common(rep, r.errors, r.warnings, r.trace);
    return rep;
}

Report reportCrater(const Catalog& c, const CraterInput& in, const SoilResult& r, const Drawing& d) {
    using G = CraterInput::Given;
    const bool el = in.kind == CraterInput::Kind::Elongated;
    Report rep;
    rep.title = d.title.empty() ? (el ? "Ров удлинённым зарядом" : "Воронка сосредоточенным зарядом") : d.title;
    soilInputs(rep, c, in.soil);
    switch (in.given) {
        case G::NH: rep.inputs.push_back({"Задано", "n = " + num(in.n) + ", h = " + met(in.h)}); break;
        case G::RN: rep.inputs.push_back({"Задано", "r = " + met(in.r) + ", n = " + num(in.n)}); break;
        case G::RH: rep.inputs.push_back({"Задано", "r = " + met(in.r) + ", h = " + met(in.h)}); break;
        case G::PN: rep.inputs.push_back({"Задано", "p = " + met(in.p) + ", n = " + num(in.n)}); break;
        case G::CH:
            rep.inputs.push_back({"Задано", (el ? "Cу = " + num(in.charge) + " кг/м" : "C = " + kg(in.charge)) + ", h = " + met(in.h)});
            break;
    }
    rep.inputs.push_back({"Коэффициент a (ст. 162)", rowLabel(c.soils(), "a_soil", in.aRow) + (in.a > 0 ? ", a = " + num(in.a) : "")});
    if (el && in.length > 0) rep.inputs.push_back({"Длина заряда l₀", met(in.length)});
    if (in.stones) rep.inputs.push_back({"Камни в грунте", "да"});
    soilResults(rep, r, el);
    rep.drawings.push_back(d);
    rep.notes.push_back("Расчёт в тротиле (ВВ нормальной мощности).");
    common(rep, r.errors, r.warnings, r.trace);
    return rep;
}

Report reportExternal(const Catalog& c, const ExternalInput& in, const SoilResult& r, const Drawing& d) {
    const bool el = in.kind == ExternalInput::Kind::Elongated;
    Report rep;
    rep.title = d.title.empty() ? "Наружный заряд на грунте" : d.title;
    soilInputs(rep, c, in.soil);
    rep.inputs.push_back({el ? "Половина ширины рва r" : "Радиус воронки r", met(in.r)});
    if (el && in.length > 0) rep.inputs.push_back({"Длина заряда l₀", met(in.length)});
    soilResults(rep, r, el);
    rep.drawings.push_back(d);
    rep.notes.push_back("Расчёт в тротиле (ВВ нормальной мощности).");
    common(rep, r.errors, r.warnings, r.trace);
    return rep;
}

Report reportCamouflet(const Catalog& c, const CamoufletInput& in, const SoilResult& r, const Drawing& d) {
    Report rep;
    rep.title = "Камуфлет";
    soilInputs(rep, c, in.soil);
    rep.inputs.push_back({"Масса заряда C", kg(in.charge)});
    rep.inputs.push_back({"Глубина заряда h", met(in.h)});
    if (!in.mRow.empty()) rep.inputs.push_back({"Порода для зоны вытеснения (табл. 26)", rowLabel(c.soils(), "m_camouflet", in.mRow)});
    soilResults(rep, r, false);
    rep.drawings.push_back(d);
    rep.notes.push_back("Расчёт в тротиле (ВВ нормальной мощности).");
    common(rep, r.errors, r.warnings, r.trace);
    return rep;
}

Report reportWork(const std::string& title, std::vector<ReportItem> inputs, const WorkResult& r) {
    Report rep;
    rep.title = title;
    rep.inputs = std::move(inputs);
    if (r.ok) {
        if (r.charge > 0) rep.results.push_back({"Масса заряда", kg(r.charge)});
        if (r.chargeMax > 0) rep.results.push_back({"Масса заряда по диапазону книги", kg(r.chargeMin) + " … " + kg(r.chargeMax)});
        if (r.accepted.mass > 0) rep.results.push_back({"Принятый заряд", blocks(r.accepted)});
        for (std::size_t i = 0; i < r.portions.size() && r.portions.size() > 1; ++i)
            rep.results.push_back({"Прострел " + std::to_string(i + 1), kg(r.portions[i])});
        if (r.length > 0) rep.results.push_back({"Длина", r.lengthMax > 0 ? met(r.length) + " … " + met(r.lengthMax) : met(r.length)});
        if (r.diameter > 0) rep.results.push_back({"Диаметр", mm(r.diameter) + " … " + mm(r.diameterMax)});
        // Spacings differ in meaning between the works; they are in the solution trace.
        if (r.overdrill > 0) rep.results.push_back({"Перебур", met(r.overdrill)});
        if (r.stemming > 0) rep.results.push_back({"Забойка не менее", met(r.stemming)});
    }
    rep.notes.push_back("Расчёт в тротиле (ВВ нормальной мощности).");
    common(rep, r.errors, r.warnings, r.trace);
    return rep;
}

Report reportNetwork(const Catalog& c, const EvsDocument& doc) {
    const Drawing scheme = drawEvs(c, doc);
    const Recognition rec = recognizeScheme(c, doc.network, doc.options);
    Report rep;
    double needed = 0;  // Iпотр of the textbook method, А
    if (rec.standard) {
        EvsInput in = rec.input;
        in.source = doc.source;
        in.current = doc.current;
        const EvsResult er = solveEvs(c, in);
        if (er.ok) needed = er.I;
        rep = reportEvs(c, in, er, &scheme);
        rep.title = "Расчёт нарисованной сети";
        rep.notes.insert(rep.notes.begin(), string("Сеть распознана как схема методики: ") + schemeName(in.scheme) +
                                                 "; сопротивления проводов просуммированы по рисунку.");
        for (const string& n : rec.notes) rep.notes.push_back(n);
    } else {
        rep.title = "Расчёт нарисованной сети (вне методики)";
        rep.inputs.push_back({"Схема", "вне методики"});
        if (!doc.source.empty()) {
            const CurrentSource* s = c.sources().find(doc.source);
            rep.inputs.push_back({"Источник тока", s ? s->name : doc.source});
        }
        rep.warnings.push_back("Сеть не относится к схемам методики" + (rec.why.empty() ? string() : ": " + rec.why) +
                               ". По книгам вывод о безотказном взрыве для неё дать нельзя; ниже только расчёт цепи.");
        rep.drawings.push_back(scheme);
    }

    // The general circuit calculation, for every network.
    const CircuitResult cr = solveCircuit(c, doc.network, doc.options);
    for (const string& e : cr.errors) rep.errors.push_back("Расчёт цепи: " + e);
    for (const string& w : cr.warnings) rep.warnings.push_back("Расчёт цепи: " + w);
    if (cr.ok) {
        rep.results.push_back({"Сопротивление сети по расчёту цепи", num(cr.R) + " Ом"});
        rep.results.push_back({"ЭД в сети", std::to_string(cr.detonatorCount)});
        if (cr.weakestDetonator >= 0) {
            rep.results.push_back({"Наименьшая доля тока сети через один ЭД", num(cr.weakestShare * 100, 2) + " %"});
            if (needed > 0)
                rep.results.push_back({"Ток через этот ЭД при потребном токе сети", num(needed * cr.weakestShare) + " А"});
        }
        // Every detonator when there are not too many of them.
        constexpr int kListMax = 30;
        if (cr.detonatorCount > 1 && cr.detonatorCount <= kListMax) {
            int k = 0;
            for (std::size_t i = 0; i < doc.network.elements.size() && i < cr.flows.size(); ++i) {
                if (doc.network.elements[i].kind != ElementKind::Detonator) continue;
                const ElementFlow& f = cr.flows[i];
                rep.results.push_back({"ЭД № " + std::to_string(++k), f.connected ? num(std::fabs(f.currentPerAmp) * 100, 2) + " % тока сети"
                                                                                  : "не подключён к источнику"});
            }
        }
        rep.notes.push_back("Расчёт цепи — общий расчёт по законам Ома и Кирхгофа; доля тока показывает, какая часть тока сети "
                            "проходит через ЭД. ЭД пронумерованы в порядке их добавления в сеть.");
    }
    // Statuses of the data records the drawn elements use.
    for (const NetElement& e : doc.network.elements) {
        if (e.kind == ElementKind::Detonator) {
            if (const Detonator* d = c.detonators().find(e.ref)) rep.records.emplace(d->id, d->status);
        } else if (e.kind == ElementKind::Wire) {
            if (const Wire* w = c.wires().find(e.ref)) rep.records.emplace(w->id, w->status);
        }
    }
    return rep;
}

}  // namespace pd
