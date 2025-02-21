#include "quenchworks/cooling.hpp"

#include <algorithm>
#include <cmath>

#include "quenchworks/error.hpp"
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

}  // namespace

std::string_view label(Shape s) {
    return s == Shape::round ? "round" : "plate";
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
    if (!(size > 0 && size < 2)) {
        throw InputError("a section is more than nothing and less than 2 m through");
    }
    if (!(h > 0)) {
        throw InputError("a quench draws some heat from the surface");
    }
    if (!(start > end && end > bath)) {
        throw InputError("a quench starts hotter than it ends, and ends hotter than its bath");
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
    for (int step = 0; step < 200000 && t[0] > end; ++step) {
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
    }
    if (t[0] > end) {
        throw ProcessError("the section had not cooled to its end temperature after 200000 steps");
    }
    return run;
}

}  // namespace qw::cooling
