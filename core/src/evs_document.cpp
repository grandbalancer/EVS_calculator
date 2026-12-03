#include "pd/evs_document.h"

#include <algorithm>
#include <cmath>

namespace pd {

namespace {

const char* kFormat = "evs-network/1";

const char* kindKey(ElementKind k) {
    switch (k) {
        case ElementKind::Wire: return "wire";
        case ElementKind::Detonator: return "detonator";
        case ElementKind::Gzu: return "gzu";
        case ElementKind::Resistor: return "resistor";
    }
    return "?";
}

}  // namespace

std::string saveEvs(const EvsDocument& doc) {
    using json::Value;
    const Network& net = doc.network;
    Value root = Value::object();
    root.set("format", kFormat);
    root.set("title", doc.title);
    if (!doc.source.empty()) root.set("source", doc.source);
    if (doc.current) root.set("current", *doc.current == CurrentKind::Ac ? "ac" : "dc");

    Value margin = Value::object();
    margin.set("main", doc.options.marginMain);
    margin.set("section", doc.options.marginSection);
    if (doc.options.marginFactor) margin.set("factor", *doc.options.marginFactor);
    root.set("margin", margin);

    Value terminals = Value::object();
    terminals.set("plus", net.plus);
    terminals.set("minus", net.minus);
    root.set("terminals", terminals);

    Value nodes = Value::array();
    for (int i = 0; i < net.nodeCount; ++i) {
        const Point p = i < static_cast<int>(doc.nodes.size()) ? doc.nodes[i] : Point{};
        Value n = Value::object();
        n.set("x", p.x);
        n.set("y", p.y);
        nodes.push(n);
    }
    root.set("nodes", nodes);

    Value elements = Value::array();
    for (const NetElement& e : net.elements) {
        Value o = Value::object();
        o.set("kind", kindKey(e.kind));
        o.set("a", e.a);
        o.set("b", e.b);
        if (e.kind == ElementKind::Wire) {
            o.set("wire", e.ref);
            o.set("length", e.length);
            o.set("role", e.role == WireRole::Main ? "main" : "section");
        } else if (e.kind == ElementKind::Detonator) {
            o.set("detonator", e.ref);
        }
        if (e.resistance) o.set("resistance", *e.resistance);
        elements.push(o);
    }
    root.set("elements", elements);
    return root.dump();
}

EvsDocument loadEvs(const std::string& text) {
    EvsDocument doc;
    try {
        const json::Value root = json::Value::parse(text);
        if (root.str("format") != kFormat) throw DocumentError("Это не файл схемы ЭВС (нет формата " + std::string(kFormat) + ")");
        doc.title = root.str("title");
        doc.source = root.str("source");
        if (root.has("current")) {
            const std::string c = root["current"].asString();
            if (c != "dc" && c != "ac") throw DocumentError("Неизвестный род тока «" + c + "»");
            doc.current = c == "ac" ? CurrentKind::Ac : CurrentKind::Dc;
        }
        if (const json::Value* m = root.find("margin")) {
            doc.options.marginMain = m->has("main") && (*m)["main"].asBool();
            doc.options.marginSection = m->has("section") && (*m)["section"].asBool();
            if (m->has("factor")) {
                doc.options.marginFactor = (*m)["factor"].asNumber();
                if (*doc.options.marginFactor < 1) throw DocumentError("Коэффициент запаса длины меньше 1");
            }
        }
        Network& net = doc.network;
        for (const json::Value& n : root["nodes"].items()) {
            doc.nodes.push_back(Point{n["x"].asNumber(), n["y"].asNumber()});
            net.addNode();
        }
        auto node = [&](const json::Value& v, const std::string& what) {
            const int i = v.asInt();
            if (i < 0 || i >= net.nodeCount) throw DocumentError("Ссылка на несуществующий узел: " + what);
            return i;
        };
        net.plus = node(root["terminals"]["plus"], "зажим +");
        net.minus = node(root["terminals"]["minus"], "зажим −");
        int index = 0;
        for (const json::Value& o : root["elements"].items()) {
            ++index;
            const std::string where = "элемент " + std::to_string(index);
            NetElement e;
            const std::string kind = o["kind"].asString();
            if (kind == "wire") {
                e.kind = ElementKind::Wire;
                e.ref = o["wire"].asString();
                e.length = o["length"].asNumber();
                if (e.length < 0) throw DocumentError(where + ": отрицательная длина");
                const std::string role = o.str("role", "section");
                if (role != "main" && role != "section") throw DocumentError(where + ": роль «" + role + "»");
                e.role = role == "main" ? WireRole::Main : WireRole::Section;
            } else if (kind == "detonator") {
                e.kind = ElementKind::Detonator;
                e.ref = o["detonator"].asString();
            } else if (kind == "gzu") {
                e.kind = ElementKind::Gzu;
            } else if (kind == "resistor") {
                e.kind = ElementKind::Resistor;
                if (!o.has("resistance")) throw DocumentError(where + ": нет сопротивления");
            } else {
                throw DocumentError(where + ": неизвестный вид «" + kind + "»");
            }
            e.a = node(o["a"], where);
            e.b = node(o["b"], where);
            if (o.has("resistance")) {
                e.resistance = o["resistance"].asNumber();
                if (*e.resistance < 0) throw DocumentError(where + ": отрицательное сопротивление");
            }
            net.add(e);
        }
    } catch (const json::Error& e) {
        throw DocumentError(std::string("Файл повреждён: ") + e.what());
    }
    return doc;
}

namespace {

constexpr double kStep = 2;  // grid cells between neighbouring nodes (room for the labels)

int other(const NetElement& e, int v) {
    return e.a == v ? e.b : e.a;
}

// Nodes of one chain from A to B (A and B excluded), starting with element 'start'.
std::vector<int> walk(const Network& net, const std::vector<std::vector<int>>& adj, int A, int B, int start) {
    std::vector<int> path;
    std::vector<bool> used(net.elements.size(), false);
    int prev = A, e = start;
    for (std::size_t guard = 0; guard <= net.elements.size(); ++guard) {
        used[e] = true;
        const int cur = other(net.elements[e], prev);
        if (cur == B) return path;
        path.push_back(cur);
        int next = -1;
        for (int ei : adj[cur]) {
            if (used[ei]) continue;
            if (other(net.elements[ei], cur) == prev) {  // the second detonator of a pair
                used[ei] = true;
                continue;
            }
            next = ei;
            break;
        }
        if (next < 0) break;
        prev = cur;
        e = next;
    }
    throw DocumentError("Не удалось разложить схему");
}

}  // namespace

EvsDocument buildEvsDocument(const Catalog& catalog, const EvsInput& input) {
    const StandardNetwork sn = buildStandardNetwork(catalog, input);
    EvsDocument doc;
    doc.title = std::string("Схема: ") + schemeName(input.scheme);
    doc.network = sn.network;
    doc.options = sn.options;
    doc.source = input.source;
    doc.current = input.current;

    const Network& net = doc.network;
    std::vector<std::vector<int>> adj(net.nodeCount);
    for (std::size_t i = 0; i < net.elements.size(); ++i) {
        adj[net.elements[i].a].push_back(static_cast<int>(i));
        adj[net.elements[i].b].push_back(static_cast<int>(i));
    }
    // buildStandardNetwork: nodes 0, 1 are the terminals, 2 and 3 the ends of the main line,
    // elements 0 and 1 the two main conductors.
    const int A = 2, B = 3;
    std::vector<std::vector<int>> chains;
    for (int ei : adj[A])
        if (ei != 0) chains.push_back(walk(net, adj, A, B, ei));

    doc.nodes.assign(net.nodeCount, Point{});
    const double x0 = 3 * kStep;
    const bool branches = input.scheme == Scheme::Parallel || input.scheme == Scheme::Mixed;
    if (!branches) {
        // One chain: right along the top row, down, back along the bottom row to B.
        const std::vector<int>& c = chains.at(0);
        const double H = 2 * kStep;
        const int steps = static_cast<int>(c.size()) + 1;
        const double W = std::max(kStep, std::ceil((steps * kStep - H) / 2 / kStep) * kStep);
        const double P = 2 * W + H;
        auto at = [&](double s) {
            if (s <= W) return Point{x0 + s, 0};
            if (s <= W + H) return Point{x0 + W, s - W};
            return Point{x0 + W - (s - W - H), H};
        };
        for (std::size_t i = 0; i < c.size(); ++i) {
            const double s = std::round((i + 1) * P / steps / kStep) * kStep;
            doc.nodes[c[i]] = at(s);
        }
        doc.nodes[net.plus] = Point{0, 0};
        doc.nodes[net.minus] = Point{0, H};
        doc.nodes[A] = Point{x0, 0};
        doc.nodes[B] = Point{x0, H};
    } else {
        // Branches as columns fanning out from A (top) and B (bottom).
        std::size_t k = 0;
        for (const auto& c : chains) k = std::max(k, c.size());
        const double H = (k + 1) * kStep;
        for (std::size_t j = 0; j < chains.size(); ++j) {
            const double x = x0 + (j + 1) * 2 * kStep;
            for (std::size_t i = 0; i < chains[j].size(); ++i) doc.nodes[chains[j][i]] = Point{x, (i + 1) * kStep};
        }
        doc.nodes[net.plus] = Point{0, 0};
        doc.nodes[net.minus] = Point{0, H};
        doc.nodes[A] = Point{x0, 0};
        doc.nodes[B] = Point{x0, H};
    }
    return doc;
}

}  // namespace pd
