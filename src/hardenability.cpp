#include "quenchworks/hardenability.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"

namespace qw {
namespace {

constexpr double inch = 0.0254;

struct Line {
    Element element;
    double most;  // the end of the range A255 fits it over
};

constexpr std::array<Line, 7> lines{{
    {Element::Mn, 1.95},
    {Element::Si, 2.0},
    {Element::Ni, 2.0},
    {Element::Cr, 1.75},
    {Element::Mo, 0.55},
    {Element::Cu, 0.55},
    {Element::V, 0.20},
}};

}  // namespace

double carbon_base(double c) {
    if (!(c > 0)) {
        throw InputError("hardenability needs some carbon");
    }
    double in;
    if (c <= 0.39) {
        in = 0.54 * c;
    } else if (c <= 0.55) {
        in = 0.171 + 0.001 * c + 0.265 * c * c;
    } else if (c <= 0.65) {
        in = 0.115 + 0.268 * c - 0.038 * c * c;
    } else if (c <= 0.75) {
        in = 0.143 + 0.2 * c;
    } else {
        // the last line is fitted to 0.90%; past it the eutectoid carbide holds the rest
        double t = std::min(c, 0.90);
        in = 0.062 + 0.409 * t - 0.135 * t * t;
    }
    return in * inch;
}

double multiplying_factor(Element e, double p) {
    switch (e) {
        case Element::Mn:
            return p <= 1.20 ? 3.3333 * p + 1 : 5.10 * p - 1.12;
        case Element::Si:
            return 1 + 0.7 * p;
        case Element::Ni:
            return 1 + 0.363 * p;
        case Element::Cr:
            return 1 + 2.16 * p;
        case Element::Mo:
            return 1 + 3.0 * p;
        case Element::Cu:
            return 1 + 0.365 * p;
        case Element::V:
            return 1 + 1.73 * p;
        default:
            return 1;
    }
}

Hardenability ideal_diameter(const Composition& k, double grain_size) {
    if (!(grain_size >= 1 && grain_size <= 12)) {
        throw InputError("an ASTM grain size runs from 1 to 12, not " + text::fixed(grain_size, 1));
    }
    Hardenability h{};
    double c = k.carbon();
    h.base = carbon_base(c);
    if (c > 0.90) {
        h.notes.push_back("carbon over 0.90% is taken at 0.90%, where A255's base ends");
    }
    double product = h.base;
    for (const Line& line : lines) {
        double p = k[line.element];
        if (p <= 0) {
            continue;
        }
        if (p > line.most) {
            h.notes.push_back(std::string(symbol(line.element)) + " over " +
                              text::fixed(line.most, 2) + "% is taken at " +
                              text::fixed(line.most, 2) + "%");
            p = line.most;
        }
        double f = multiplying_factor(line.element, p);
        h.factors.emplace_back(line.element, f);
        product *= f;
    }
    h.boron = 1;
    if (k[Element::B] >= effective_boron && c < 0.9) {
        h.boron = 1 + 1.5 * (0.9 - c);
    }
    // Grossmann's base diameters for grain sizes 5 to 8 fall by close to a tenth for each
    // number finer
    h.grain = std::exp(-0.09 * (grain_size - 7));
    h.di = product * h.boron * h.grain;
    return h;
}

}  // namespace qw
