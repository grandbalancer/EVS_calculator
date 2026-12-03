#include "pd/recognize.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <set>

namespace pd {

namespace {

// Series-parallel decomposition tree.
struct Sp {
    enum Kind { Leaf, Series, Parallel } kind = Leaf;
    int element = -1;       // Leaf
    std::vector<int> kids;  // Series, Parallel (flattened: no child of the same kind)
};

struct Edge {
    int u, v, sp;
    bool alive = true;
};

class Reducer {
public:
    std::vector<Sp> pool;
    std::vector<Edge> edges;

    int leaf(int element) {
        Sp s;
        s.element = element;
        pool.push_back(s);
        return static_cast<int>(pool.size()) - 1;
    }

    int combine(Sp::Kind kind, int x, int y) {
        Sp s;
        s.kind = kind;
        for (int k : {x, y}) {
            if (pool[k].kind == kind)
                s.kids.insert(s.kids.end(), pool[k].kids.begin(), pool[k].kids.end());
            else
                s.kids.push_back(k);
        }
        pool.push_back(s);
        return static_cast<int>(pool.size()) - 1;
    }

    void leaves(int sp, std::vector<int>& out) const {
        if (pool[sp].kind == Sp::Leaf)
            out.push_back(pool[sp].element);
        else
            for (int k : pool[sp].kids) leaves(k, out);
    }

    // Reduces the graph between terminals s and t. Elements that carry no current
    // (dead ends, self-loops) are appended to 'dead'.
    void reduce(int nodeCount, int s, int t, std::vector<int>& dead) {
        bool changed = true;
        while (changed) {
            changed = false;
            // Self-loops and parallel edges.
            std::map<std::pair<int, int>, int> seen;
            for (std::size_t i = 0; i < edges.size(); ++i) {
                Edge& e = edges[i];
                if (!e.alive) continue;
                if (e.u == e.v) {
                    leaves(e.sp, dead);
                    e.alive = false;
                    changed = true;
                    continue;
                }
                const std::pair<int, int> key = std::minmax(e.u, e.v);
                auto it = seen.find(key);
                if (it == seen.end()) {
                    seen[key] = static_cast<int>(i);
                } else {
                    Edge& first = edges[it->second];
                    first.sp = combine(Sp::Parallel, first.sp, e.sp);
                    e.alive = false;
                    changed = true;
                }
            }
            // Dead ends (degree 1) and series nodes (degree 2). A node touched in this pass waits.
            std::vector<std::vector<int>> inc(nodeCount);
            for (std::size_t i = 0; i < edges.size(); ++i)
                if (edges[i].alive) {
                    inc[edges[i].u].push_back(static_cast<int>(i));
                    inc[edges[i].v].push_back(static_cast<int>(i));
                }
            std::vector<bool> touched(nodeCount, false);
            for (int v = 0; v < nodeCount; ++v) {
                if (v == s || v == t || touched[v]) continue;
                const std::vector<int>& es = inc[v];
                if (es.size() == 1) {
                    Edge& e = edges[es[0]];
                    const int w = e.u == v ? e.v : e.u;
                    if (touched[w]) continue;
                    leaves(e.sp, dead);
                    e.alive = false;
                    touched[v] = touched[w] = true;
                    changed = true;
                } else if (es.size() == 2) {
                    Edge& e1 = edges[es[0]];
                    Edge& e2 = edges[es[1]];
                    const int a = e1.u == v ? e1.v : e1.u;
                    const int b = e2.u == v ? e2.v : e2.u;
                    if (touched[a] || touched[b]) continue;
                    const int sp = combine(Sp::Series, e1.sp, e2.sp);
                    e1.alive = e2.alive = false;
                    edges.push_back(Edge{a, b, sp});
                    touched[v] = touched[a] = touched[b] = true;
                    changed = true;
                }
            }
        }
    }
};

bool nearlyEqual(double a, double b) {
    return std::fabs(a - b) <= 1e-9 + 1e-6 * std::max(std::fabs(a), std::fabs(b));
}

}  // namespace

Recognition recognizeScheme(const Catalog& catalog, const Network& net, const ResistanceOptions& options) {
    Recognition out;
    auto no = [&](const std::string& why) {
        out.standard = false;
        out.why = why;
        return out;
    };
    const int N = net.nodeCount;
    if (net.plus < 0 || net.minus < 0 || net.plus >= N || net.minus >= N || net.plus == net.minus)
        return no("Источник тока не подключён к сети");

    std::vector<double> r(net.elements.size());
    std::set<std::string> detTypes;
    for (std::size_t i = 0; i < net.elements.size(); ++i) {
        const NetElement& e = net.elements[i];
        if (e.a < 0 || e.b < 0 || e.a >= N || e.b >= N) return no("Элемент подключён к несуществующему узлу");
        try {
            r[i] = elementResistance(catalog, e, options);
        } catch (const CatalogError& err) {
            return no(err.what());
        }
        if (e.kind == ElementKind::Detonator) detTypes.insert(e.ref);
    }
    if (detTypes.empty()) return no("В сети нет электродетонаторов");
    if (detTypes.size() > 1)
        return no("В сети электродетонаторы разных типов, а в одной сети ЭД должны быть одного типа (РПР ст. 109)");

    // Only the part fed from the "+" terminal takes part.
    std::vector<std::vector<int>> adj(N);
    for (std::size_t i = 0; i < net.elements.size(); ++i) {
        adj[net.elements[i].a].push_back(static_cast<int>(i));
        adj[net.elements[i].b].push_back(static_cast<int>(i));
    }
    std::vector<bool> reached(N, false);
    std::queue<int> q;
    q.push(net.plus);
    reached[net.plus] = true;
    while (!q.empty()) {
        const int v = q.front();
        q.pop();
        for (int ei : adj[v]) {
            const int w = net.elements[ei].a == v ? net.elements[ei].b : net.elements[ei].a;
            if (!reached[w]) reached[w] = true, q.push(w);
        }
    }
    if (!reached[net.minus]) return no("Цепь разомкнута");

    Reducer red;
    std::vector<int> dead;
    for (std::size_t i = 0; i < net.elements.size(); ++i) {
        const NetElement& e = net.elements[i];
        if (!reached[e.a]) {
            dead.push_back(static_cast<int>(i));
            continue;
        }
        red.edges.push_back(Edge{e.a, e.b, red.leaf(static_cast<int>(i))});
    }
    red.reduce(N, net.plus, net.minus, dead);

    int deadDetonators = 0;
    for (int i : dead)
        if (net.elements[i].kind == ElementKind::Detonator) ++deadDetonators;
    if (deadDetonators > 0)
        return no("Через " + std::to_string(deadDetonators) + " ЭД ток не проходит: они не подключены или стоят в тупиковой ветви");

    std::vector<int> alive;
    for (std::size_t i = 0; i < red.edges.size(); ++i)
        if (red.edges[i].alive) alive.push_back(static_cast<int>(i));
    if (alive.size() != 1)
        return no("Сеть не сводится к последовательным и параллельным участкам (есть перемычки между ветвями)");

    const int root = red.edges[alive[0]].sp;
    const std::vector<int> top = red.pool[root].kind == Sp::Series ? red.pool[root].kids : std::vector<int>{root};

    auto kindOf = [&](int sp) { return net.elements[red.pool[sp].element].kind; };
    double rMain = 0, rSection = 0;
    int dets = 0, gzus = 0;
    bool resistor = false;
    std::vector<int> groups;
    for (int k : top) {
        const Sp& s = red.pool[k];
        if (s.kind == Sp::Parallel) {
            groups.push_back(k);
            continue;
        }
        const NetElement& e = net.elements[s.element];
        switch (e.kind) {
            case ElementKind::Wire: (e.role == WireRole::Main ? rMain : rSection) += r[s.element]; break;
            case ElementKind::Resistor:
                rMain += r[s.element];
                resistor = resistor || r[s.element] > 0;
                break;
            case ElementKind::Detonator: ++dets; break;
            case ElementKind::Gzu: ++gzus; break;
        }
    }
    if (resistor) out.notes.push_back("заданные сопротивления вне ветвей учтены в магистрали");

    EvsInput& in = out.input;
    in.detonator = *detTypes.begin();

    if (groups.empty()) {
        if (gzus != 0 && gzus != dets) return no("ГЗУ установлены не перед каждым ЭД");
        in.scheme = gzus ? Scheme::SeriesGzu : Scheme::Series;
        in.detonators = dets;
        in.main.resistance = rMain;
        in.section.resistance = rSection;
        out.standard = true;
        return out;
    }

    if (dets == 0 && gzus == 0) {
        // Pairs: every group is two detonators side by side.
        bool pairs = true;
        for (int g : groups) {
            const Sp& s = red.pool[g];
            pairs = pairs && s.kids.size() == 2 && red.pool[s.kids[0]].kind == Sp::Leaf &&
                    red.pool[s.kids[1]].kind == Sp::Leaf && kindOf(s.kids[0]) == ElementKind::Detonator &&
                    kindOf(s.kids[1]) == ElementKind::Detonator;
        }
        if (pairs) {
            in.scheme = Scheme::Pairs;
            in.pairs = static_cast<int>(groups.size());
            in.main.resistance = rMain;
            in.section.resistance = rSection;
            out.standard = true;
            return out;
        }

        // Parallel or mixed: one group of equal branches.
        if (groups.size() == 1) {
            const Sp& g = red.pool[groups[0]];
            int m = -1;
            double rb = 0;
            for (std::size_t bi = 0; bi < g.kids.size(); ++bi) {
                const Sp& br = red.pool[g.kids[bi]];
                int bm = 0;
                double brr = 0;
                const std::vector<int> parts = br.kind == Sp::Series ? br.kids : std::vector<int>{g.kids[bi]};
                for (int p : parts) {
                    if (red.pool[p].kind != Sp::Leaf || kindOf(p) == ElementKind::Gzu)
                        return no("Ветвь сложного строения: такой схемы нет в методике");
                    if (kindOf(p) == ElementKind::Detonator)
                        ++bm;
                    else
                        brr += r[red.pool[p].element];
                }
                if (bm == 0) return no("Ветвь без электродетонаторов шунтирует сеть");
                if (bi == 0) {
                    m = bm;
                    rb = brr;
                } else if (bm != m || !nearlyEqual(brr, rb)) {
                    return no("Ветви с разным числом ЭД или разным сопротивлением: по методике сеть не считается "
                              "(Учебник, лист 244)");
                }
            }
            if (rSection > 0) out.notes.push_back("участковые провода вне ветвей учтены в общей части сети (rм)");
            in.scheme = m == 1 ? Scheme::Parallel : Scheme::Mixed;
            in.branches = static_cast<int>(g.kids.size());
            in.detonators = m == 1 ? 0 : m;
            in.main.resistance = rMain + rSection;
            in.section.resistance = rb;
            out.standard = true;
            return out;
        }
    }
    return no("Схема не совпадает ни с одной схемой методики");
}

}  // namespace pd
