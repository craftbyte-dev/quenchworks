#include "quenchworks/martensite.hpp"

#include <algorithm>
#include <cmath>

#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"

namespace qw::martensite {

double fraction(double ms, double celsius) {
    if (celsius >= ms) {
        return 0;
    }
    return 1 - std::exp(-0.011 * (ms - celsius));
}

double temperature_for(double ms, double share) {
    if (!(share >= 0 && share < 1)) {
        throw InputError("a share of martensite is from 0 up to but not 1");
    }
    return ms + std::log(1 - share) / 0.011;
}

double dissolved_carbon(const Composition& k, double austenitize) {
    Critical c = critical(k);
    if (austenitize < c.ac1) {
        return 0;
    }
    if (!c.hypereutectoid || austenitize >= c.acm) {
        return k.carbon();
    }
    // along the Acm line from the eutectoid at Ac1 to the steel's own carbon at its Acm
    double f = (austenitize - c.ac1) / (c.acm - c.ac1);
    return c.eutectoid + f * (k.carbon() - c.eutectoid);
}

Composition austenite(const Composition& k, double austenitize) {
    Composition a = k;
    a.set(Element::C, dissolved_carbon(k, austenitize));
    return a;
}

Outcome transform(const Composition& k, double austenitize, double quench_to, double cold) {
    Critical c = critical(k);
    if (austenitize < c.ac1) {
        throw ProcessError("at " + std::to_string(static_cast<int>(austenitize)) +
                           " C the steel is under its Ac1 and holds no austenite to harden");
    }
    Outcome o{};
    o.ms = critical(austenite(k, austenitize)).ms;
    o.quenched = fraction(o.ms, quench_to);
    o.after_cold = std::max(o.quenched, fraction(o.ms, std::min(cold, quench_to)));
    return o;
}

}  // namespace qw::martensite
