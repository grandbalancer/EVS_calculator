#include "pd/network.h"

#include <stdexcept>

namespace pd {

double elementResistance(const Catalog& catalog, const NetElement& e, const ResistanceOptions& options) {
    if (e.resistance) return *e.resistance;
    switch (e.kind) {
        case ElementKind::Resistor:
            throw CatalogError("resistor without a resistance");
        case ElementKind::Detonator: {
            const Detonator* d = catalog.detonators().find(e.ref);
            if (!d) throw CatalogError("no detonator \"" + e.ref + "\"");
            return d->requireParam("r_calc").value();
        }
        case ElementKind::Gzu:
            return catalog.ruleValue("gzu", "r_coil");
        case ElementKind::Wire: {
            const Wire* w = catalog.wires().find(e.ref);
            if (!w) throw CatalogError("no wire \"" + e.ref + "\"");
            const bool margin = e.role == WireRole::Main ? options.marginMain : options.marginSection;
            const double k =
                margin ? (options.marginFactor ? *options.marginFactor : catalog.ruleValue("line_margin", "default_factor"))
                       : 1.0;
            return e.length * k * w->conductorOhmPerMeter();
        }
    }
    return 0;
}

namespace {

// Total conductor length of a wire run: a route counts both conductors (docs/data_digest.md, section 1).
double conductorLength(const WireRun& run) {
    return run.basis == LengthBasis::Route ? 2 * run.length : run.length;
}

class Builder {
public:
    Builder(Network& net, const EvsInput& in) : net_(net), in_(in) {}

    // Adds 'pieces' equal pieces of a run between consecutive nodes of 'chain'.
    void piece(int a, int b, const WireRun& run, WireRole role, int pieces) {
        NetElement e;
        e.a = a;
        e.b = b;
        e.role = role;
        if (run.resistance) {
            e.kind = ElementKind::Resistor;
            e.resistance = *run.resistance / pieces;
        } else if (run.wire.empty()) {
            e.kind = ElementKind::Resistor;
            e.resistance = 0.0;
        } else {
            e.kind = ElementKind::Wire;
            e.ref = run.wire;
            e.length = conductorLength(run) / pieces;
        }
        net_.add(e);
    }

    void detonator(int a, int b) {
        NetElement e;
        e.kind = ElementKind::Detonator;
        e.ref = in_.detonator;
        e.a = a;
        e.b = b;
        net_.add(e);
    }

    void gzu(int a, int b) {
        NetElement e;
        e.kind = ElementKind::Gzu;
        e.a = a;
        e.b = b;
        net_.add(e);
    }

    // A chain from 'from' to 'to': section piece, then each unit and a section piece after it.
    // unit(a, b) adds the elements of one link (detonator, pair, detonator with ГЗУ).
    template <class Unit>
    void chain(int from, int to, int units, const WireRun& section, Unit unit) {
        const int pieces = units + 1;
        int cur = net_.addNode();
        piece(from, cur, section, WireRole::Section, pieces);
        for (int i = 0; i < units; ++i) {
            int next = net_.addNode();
            unit(cur, next);
            cur = next;
            int after = i + 1 == units ? to : net_.addNode();
            piece(cur, after, section, WireRole::Section, pieces);
            cur = after;
        }
    }

private:
    Network& net_;
    const EvsInput& in_;
};

}  // namespace

StandardNetwork buildStandardNetwork(const Catalog& catalog, const EvsInput& in) {
    (void)catalog;
    StandardNetwork out;
    Network& net = out.network;
    out.options.marginMain = in.main.margin;
    out.options.marginSection = in.section.margin;
    out.options.marginFactor = in.marginFactor;

    net.plus = net.addNode();
    net.minus = net.addNode();
    const int A = net.addNode();  // end of the main line, "+" side
    const int B = net.addNode();  // end of the main line, "-" side
    Builder b(net, in);
    b.piece(net.plus, A, in.main, WireRole::Main, 2);
    b.piece(B, net.minus, in.main, WireRole::Main, 2);

    switch (in.scheme) {
        case Scheme::Series:
            b.chain(A, B, in.detonators, in.section, [&](int x, int y) { b.detonator(x, y); });
            break;
        case Scheme::SeriesGzu:
            b.chain(A, B, in.detonators, in.section, [&](int x, int y) {
                const int mid = net.addNode();
                b.gzu(x, mid);
                b.detonator(mid, y);
            });
            break;
        case Scheme::Pairs:
            b.chain(A, B, in.pairs, in.section, [&](int x, int y) {
                b.detonator(x, y);
                b.detonator(x, y);
            });
            break;
        case Scheme::Parallel:
        case Scheme::Mixed: {
            const int m = in.scheme == Scheme::Parallel ? 1 : in.detonators;
            for (int i = 0; i < in.branches; ++i)
                b.chain(A, B, m, in.section, [&](int x, int y) { b.detonator(x, y); });
            break;
        }
    }
    return out;
}

}  // namespace pd
