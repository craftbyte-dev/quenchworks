#include "quenchworks/cooling.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cooling {
namespace {

constexpr double density = 7850;

// Solves a tridiagonal system in place by Thomas's algorithm: a below, b on and c above the
// diagonal, d the right side, which becomes the answer.
void thomas(std::vector<double>& a, std::vector<double>& b, std::vector<double>& c,
            std::vector<double>& d) {
    std::size_t n = d.size();
    for (std::size_t i = 1; i < n; ++i) {
        double m = a[i] / b[i - 1];
        b[i] -= m * c[i - 1];
        d[i] -= m * d[i - 1];
    }
    d[n - 1] /= b[n - 1];
    for (std::size_t i = n - 1; i-- > 0;) {
        d[i] = (d[i] - c[i] * d[i + 1]) / b[i];
    }
}

Run solve(Shape shape, double size, const std::function<double(double)>& coefficient, double start,
          double bath, double end, int nodes,
          double seconds = std::numeric_limits<double>::infinity());

}  // namespace

std::string_view label(Shape s) {
    return s == Shape::round ? "round" : "plate";
}

std::optional<Shape> shape_named(std::string_view word) {
    std::string w = text::lower(text::trim(word));
    if (w == "round" || w == "bar") {
        return Shape::round;
    }
    if (w == "plate" || w == "slab") {
        return Shape::plate;
    }
    return std::nullopt;
}

double conductivity(double t) {
    return std::max(45 - 0.0225 * std::max(t, 0.0), 25.0);
}

double heat_capacity(double t) {
    return density * std::min(470 + 0.25 * std::max(t, 0.0), 650.0);
}

std::size_t Run::node_at(double fraction) const {
    double f = std::clamp(fraction, 0.0, 1.0);
    return static_cast<std::size_t>(std::lround(f * static_cast<double>(surface())));
}

double Run::time_to(std::size_t node, double celsius) const {
    if (temps.front()[node] <= celsius) {
        return 0;
    }
    for (std::size_t m = 1; m < times.size(); ++m) {
        double a = temps[m - 1][node];
        double b = temps[m][node];
        if (b <= celsius) {
            double f = (a - celsius) / (a - b);
            return times[m - 1] + f * (times[m] - times[m - 1]);
        }
    }
    return -1;
}

double Run::reached(std::size_t node, double celsius) const {
    if (temps.front()[node] >= celsius) {
        return 0;
    }
    for (std::size_t m = 1; m < times.size(); ++m) {
        double a = temps[m - 1][node];
        double b = temps[m][node];
        if (b >= celsius) {
            double f = (celsius - a) / (b - a);
            return times[m - 1] + f * (times[m] - times[m - 1]);
        }
    }
    return -1;
}

double Run::rate_at(std::size_t node, double celsius) const {
    for (std::size_t m = 1; m < times.size(); ++m) {
        double a = temps[m - 1][node];
        double b = temps[m][node];
        if (a > celsius && b <= celsius) {
            return (a - b) / (times[m] - times[m - 1]);
        }
    }
    return 0;
}

double Run::t85(std::size_t node) const {
    double at8 = time_to(node, 800);
    double at5 = time_to(node, 500);
    if (at5 < 0 || at8 < 0) {
        return -1;
    }
    return at5 - at8;
}

double Run::temperature(std::size_t node, double seconds) const {
    if (seconds <= times.front()) {
        return temps.front()[node];
    }
    for (std::size_t m = 1; m < times.size(); ++m) {
        if (seconds <= times[m]) {
            double f = (seconds - times[m - 1]) / (times[m] - times[m - 1]);
            return temps[m - 1][node] + f * (temps[m][node] - temps[m - 1][node]);
        }
    }
    return temps.back()[node];
}

Run cool(Shape shape, double size, double h, double start, double bath, double end, int nodes) {
    if (!(h > 0)) {
        throw InputError("a quench draws some heat from the surface");
    }
    return cool(shape, size, [h](double) { return h; }, start, bath, end, nodes);
}

Run cool(Shape shape, double size, const std::function<double(double)>& coefficient, double start,
         double bath, double end, int nodes) {
    if (!(start > end && end > bath)) {
        throw InputError("a quench starts hotter than it ends, and ends hotter than its bath");
    }
    return solve(shape, size, coefficient, start, bath, end, nodes);
}

Run cool_for(Shape shape, double size, double h, double start, double ambient, double seconds,
             int nodes) {
    if (!(seconds > 0)) {
        throw InputError("a transfer takes some time");
    }
    if (!(start > ambient) || !(h > 0)) {
        throw InputError("a part carried through the air is hotter than it and loses heat to it");
    }
    return solve(shape, size, [h](double) { return h; }, start, ambient, ambient, nodes, seconds);
}

Run heat(Shape shape, double size, const std::function<double(double)>& coefficient, double start,
         double furnace, double end, int nodes) {
    if (!(start < end && end < furnace)) {
        throw InputError("a part heats from colder than it ends, and ends colder than its furnace");
    }
    return solve(shape, size, coefficient, start, furnace, end, nodes);
}

namespace {

Run solve(Shape shape, double size, const std::function<double(double)>& coefficient, double start,
          double bath, double end, int nodes, double seconds) {
    bool heating = bath > start;
    if (!(size > 0 && size < 2)) {
        throw InputError("a section is more than nothing and less than 2 m through");
    }
    if (nodes < 5) {
        throw InputError("a section needs at least five nodes");
    }
    auto n = static_cast<std::size_t>(nodes);
    double half = size / 2;
    double dr = half / static_cast<double>(n - 1);
    bool round = shape == Shape::round;

    Run run;
    run.shape = shape;
    run.size = size;
    for (std::size_t i = 0; i < n; ++i) {
        run.positions.push_back(dr * static_cast<double>(i));
    }
    // each node's share of the section and the faces between nodes, per metre of a bar or per
    // square metre of a plate
    std::vector<double> volume(n);
    std::vector<double> face(n - 1);
    for (std::size_t i = 0; i < n; ++i) {
        double r = run.positions[i];
        double inner = i == 0 ? 0 : r - dr / 2;
        double outer = i == n - 1 ? half : r + dr / 2;
        volume[i] = round ? units::pi * (outer * outer - inner * inner) : outer - inner;
        if (i + 1 < n) {
            face[i] = round ? 2 * units::pi * (r + dr / 2) : 1;
        }
    }
    double skin = round ? 2 * units::pi * half : 1;

    std::vector<double> t(n, start);
    run.times.push_back(0);
    run.temps.push_back(t);
    double now = 0;
    double dt = 1e-3;
    std::vector<double> a(n);
    std::vector<double> b(n);
    std::vector<double> c(n);
    std::vector<double> d(n);
    auto unfinished = [&] { return heating ? t[0] < end : t[0] > end; };
    for (int step = 0; step < 200000 && unfinished() && now < seconds; ++step) {
        for (std::size_t i = 0; i < n; ++i) {
            double cap = heat_capacity(t[i]) * volume[i] / dt;
            a[i] = 0;
            c[i] = 0;
            b[i] = cap;
            d[i] = cap * t[i];
            if (i > 0) {
                double g = conductivity((t[i] + t[i - 1]) / 2) * face[i - 1] / dr;
                a[i] = -g;
                b[i] += g;
            }
            if (i + 1 < n) {
                double g = conductivity((t[i] + t[i + 1]) / 2) * face[i] / dr;
                c[i] = -g;
                b[i] += g;
            }
        }
        double h = coefficient(t[n - 1]);
        if (!(h > 0)) {
            throw InputError("a quench draws some heat from the surface");
        }
        b[n - 1] += h * skin;
        d[n - 1] += h * skin * bath;
        thomas(a, b, c, d);
        double biggest = 0;
        for (std::size_t i = 0; i < n; ++i) {
            biggest = std::max(biggest, std::abs(d[i] - t[i]));
        }
        t = d;
        now += dt;
        run.times.push_back(now);
        run.temps.push_back(t);
        // a step that moves no node more than about 3 degrees keeps each passage of a
        // temperature well resolved
        dt = std::clamp(dt * 3 / std::max(biggest, 1e-6), dt / 2, std::min(dt * 1.5, 10.0));
        dt = std::min(dt, std::max(seconds - now, 1e-6));
    }
    if (unfinished() && now < seconds) {
        throw ProcessError("the section had not come to its end temperature after 200000 steps");
    }
    return run;
}

}  // namespace

double fit_coefficient(Shape shape, double size, double start, double bath, double from, double to,
                       double seconds, double where) {
    if (!(start >= from && from > to && to > bath)) {
        throw InputError(
            "a measured cooling runs down from where the quench starts to over the bath");
    }
    if (!(seconds > 0)) {
        throw InputError("a measured cooling takes some time");
    }
    auto took = [&](double h) {
        Run run = cool(shape, size, h, start, bath, std::max(to - 1, bath + 1));
        std::size_t node = run.node_at(where);
        double t0 = run.time_to(node, from);
        double t1 = run.time_to(node, to);
        return t1 < 0 ? 1e12 : t1 - t0;
    };
    double lo = std::log(10.0);
    double hi = std::log(100000.0);
    if (took(std::exp(hi)) > seconds || took(std::exp(lo)) < seconds) {
        throw ProcessError("no steady quench from 10 to 100000 W/m2K gives that time");
    }
    for (int i = 0; i < 40; ++i) {
        double mid = (lo + hi) / 2;
        // a stronger quench is quicker
        (took(std::exp(mid)) > seconds ? lo : hi) = mid;
    }
    return std::exp((lo + hi) / 2);
}

Measured read_curve(const std::vector<double>& seconds, const std::vector<double>& celsius,
                    double from, double to) {
    if (seconds.size() != celsius.size() || seconds.size() < 3) {
        throw InputError("a cooling curve has a temperature at each of three moments or more");
    }
    Measured m{-1, -1, 0, 0};
    for (std::size_t i = 1; i < seconds.size(); ++i) {
        double dt = seconds[i] - seconds[i - 1];
        if (!(dt > 0)) {
            throw InputError("a cooling curve's times rise one after another");
        }
        double a = celsius[i - 1];
        double b = celsius[i];
        double rate = (a - b) / dt;
        if (rate > m.fastest) {
            m.fastest = rate;
            m.fastest_at = (a + b) / 2;
        }
        auto cross = [&](double level, double& when) {
            if (when < 0 && a > level && b <= level) {
                when = seconds[i - 1] + (a - level) / (a - b) * dt;
            }
        };
        cross(from, m.from_time);
        cross(to, m.to_time);
    }
    if (m.from_time < 0 || m.to_time < 0) {
        throw InputError("the cooling curve never falls through both temperatures");
    }
    return m;
}

EndQuench end_quench(double jet) {
    constexpr std::size_t n = 201;
    constexpr double length = 0.1;
    constexpr double diameter = 0.0254;
    constexpr double air = 15;
    constexpr double room = 24;
    double dx = length / static_cast<double>(n - 1);
    std::vector<double> volume(n, dx);
    volume.front() = volume.back() = dx / 2;
    std::vector<double> t(n, 870);
    std::vector<double> prev = t;
    std::vector<double> a(n);
    std::vector<double> b(n);
    std::vector<double> c(n);
    std::vector<double> d(n);
    EndQuench out;
    for (std::size_t i = 0; i < n; ++i) {
        out.distances.push_back(dx * static_cast<double>(i));
    }
    out.rates.assign(n, 0);
    double dt = 1e-4;
    for (int step = 0; step < 200000 && t.back() > 300; ++step) {
        for (std::size_t i = 0; i < n; ++i) {
            double cap = heat_capacity(t[i]) * volume[i] / dt;
            // the air takes heat from the bar's sides, 4 / D of surface to each unit of volume
            double side = air * 4 / diameter * volume[i];
            a[i] = c[i] = 0;
            b[i] = cap + side;
            d[i] = cap * t[i] + side * room;
            if (i > 0) {
                double g = conductivity((t[i] + t[i - 1]) / 2) / dx;
                a[i] = -g;
                b[i] += g;
            }
            if (i + 1 < n) {
                double g = conductivity((t[i] + t[i + 1]) / 2) / dx;
                c[i] = -g;
                b[i] += g;
            }
        }
        b[0] += jet;
        d[0] += jet * room;
        prev = t;
        thomas(a, b, c, d);
        double biggest = 0;
        for (std::size_t i = 0; i < n; ++i) {
            biggest = std::max(biggest, std::abs(d[i] - t[i]));
            if (prev[i] > 700 && d[i] <= 700) {
                out.rates[i] = (prev[i] - d[i]) / dt;
            }
        }
        t = d;
        dt = std::clamp(dt * 3 / std::max(biggest, 1e-6), dt / 2, std::min(dt * 1.5, 10.0));
    }
    return out;
}

const EndQuench& standard_end_quench() {
    static const EndQuench worked = end_quench(15000);
    return worked;
}

double equivalent_distance(double rate) {
    const EndQuench& e = standard_end_quench();
    constexpr double nearest = 0.0015;
    constexpr double furthest = 0.080;
    // the rate falls along the bar; find the stretch it falls through
    double previous_rate = 0;
    double previous_distance = 0;
    for (std::size_t i = 0; i < e.distances.size(); ++i) {
        double d = e.distances[i];
        double r = e.rates[i];
        if (d < nearest) {
            continue;
        }
        if (d > furthest) {
            break;
        }
        if (r <= rate) {
            if (previous_rate == 0) {
                return nearest;
            }
            // rates fall roughly as a power of distance, so interpolate on logarithms
            double f = std::log(previous_rate / rate) / std::log(previous_rate / r);
            return previous_distance + f * (d - previous_distance);
        }
        previous_rate = r;
        previous_distance = d;
    }
    return furthest;
}

}  // namespace qw::cooling
