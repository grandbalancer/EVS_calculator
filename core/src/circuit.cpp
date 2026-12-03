#include "pd/circuit.h"

#include <cmath>
#include <queue>

namespace pd {

namespace {

// Zero-length wires and zero resistors are modelled as 1 мкОм: keeps the matrix regular and
// still shows a short circuit (resistance far below any wire or detonator).
constexpr double kMinR = 1e-6;
constexpr double kShortR = 1e-3;
constexpr double kNoCurrent = 1e-9;

// Solves A x = b in place (dense, partial pivoting). Returns false if the matrix is singular.
bool gaussSolve(std::vector<std::vector<double>>& A, std::vector<double>& b) {
    const std::size_t n = b.size();
    for (std::size_t c = 0; c < n; ++c) {
        std::size_t p = c;
        for (std::size_t r = c + 1; r < n; ++r)
            if (std::fabs(A[r][c]) > std::fabs(A[p][c])) p = r;
        if (std::fabs(A[p][c]) < 1e-300) return false;
        std::swap(A[p], A[c]);
        std::swap(b[p], b[c]);
        for (std::size_t r = c + 1; r < n; ++r) {
            const double f = A[r][c] / A[c][c];
            if (f == 0) continue;
            for (std::size_t k = c; k < n; ++k) A[r][k] -= f * A[c][k];
            b[r] -= f * b[c];
        }
    }
    for (std::size_t c = n; c-- > 0;) {
        double s = b[c];
        for (std::size_t k = c + 1; k < n; ++k) s -= A[c][k] * b[k];
        b[c] = s / A[c][c];
    }
    return true;
}

}  // namespace

CircuitResult solveCircuit(const Catalog& catalog, const Network& net, const ResistanceOptions& options) {
    CircuitResult res;
    const int N = net.nodeCount;
    if (net.plus < 0 || net.minus < 0 || net.plus >= N || net.minus >= N || net.plus == net.minus) {
        res.errors.push_back("Источник тока не подключён к сети");
        return res;
    }
    res.flows.resize(net.elements.size());
    for (std::size_t i = 0; i < net.elements.size(); ++i) {
        const NetElement& e = net.elements[i];
        if (e.a < 0 || e.b < 0 || e.a >= N || e.b >= N) {
            res.errors.push_back("Элемент " + std::to_string(i + 1) + " подключён к несуществующему узлу");
            return res;
        }
        try {
            res.flows[i].resistance = elementResistance(catalog, e, options);
        } catch (const CatalogError& err) {
            res.errors.push_back("Элемент " + std::to_string(i + 1) + ": " + err.what());
            return res;
        }
        if (res.flows[i].resistance < 0) {
            res.errors.push_back("Элемент " + std::to_string(i + 1) + ": отрицательное сопротивление");
            return res;
        }
        if (e.kind == ElementKind::Detonator) ++res.detonatorCount;
    }

    // Part of the network reachable from the "+" terminal.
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
            if (!reached[w]) {
                reached[w] = true;
                q.push(w);
            }
        }
    }
    if (!reached[net.minus]) {
        res.errors.push_back("Цепь разомкнута: нет пути тока от одного зажима источника к другому");
        return res;
    }

    // Unknowns: potentials of reached nodes except "-" (ground). 1 А enters at "+".
    std::vector<int> index(N, -1);
    int n = 0;
    for (int v = 0; v < N; ++v)
        if (reached[v] && v != net.minus) index[v] = n++;
    std::vector<std::vector<double>> G(n, std::vector<double>(n, 0.0));
    std::vector<double> I(n, 0.0);
    for (std::size_t i = 0; i < net.elements.size(); ++i) {
        const NetElement& e = net.elements[i];
        if (!reached[e.a] || e.a == e.b) continue;
        const double g = 1.0 / std::max(res.flows[i].resistance, kMinR);
        const int a = index[e.a], b = index[e.b];
        if (a >= 0) G[a][a] += g;
        if (b >= 0) G[b][b] += g;
        if (a >= 0 && b >= 0) {
            G[a][b] -= g;
            G[b][a] -= g;
        }
    }
    I[index[net.plus]] = 1.0;
    if (!gaussSolve(G, I)) {
        res.errors.push_back("Не удалось рассчитать цепь");
        return res;
    }
    auto potential = [&](int v) { return index[v] >= 0 ? I[index[v]] : 0.0; };
    res.R = potential(net.plus);

    for (std::size_t i = 0; i < net.elements.size(); ++i) {
        const NetElement& e = net.elements[i];
        ElementFlow& f = res.flows[i];
        f.connected = reached[e.a];
        if (!f.connected) continue;
        f.voltagePerAmp = potential(e.a) - potential(e.b);
        f.currentPerAmp = f.voltagePerAmp / std::max(f.resistance, kMinR);
    }

    if (res.R < kShortR) {
        res.errors.push_back("Короткое замыкание: зажимы источника соединены накоротко");
        return res;
    }

    int dead = 0;
    for (std::size_t i = 0; i < net.elements.size(); ++i) {
        if (net.elements[i].kind != ElementKind::Detonator) continue;
        const double share = res.flows[i].connected ? std::fabs(res.flows[i].currentPerAmp) : 0.0;
        if (share < kNoCurrent) ++dead;
        if (res.weakestDetonator < 0 || share < res.weakestShare) {
            res.weakestDetonator = static_cast<int>(i);
            res.weakestShare = share;
        }
    }
    if (res.detonatorCount == 0) res.warnings.push_back("В сети нет электродетонаторов");
    if (dead > 0)
        res.warnings.push_back("Через " + std::to_string(dead) +
                               " ЭД ток не проходит (не подключены, в тупиковой ветви или замкнуты накоротко)");
    res.ok = true;
    return res;
}

}  // namespace pd
