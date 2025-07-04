#include "quenchworks/planner.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "quenchworks/critical.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/toolsteel.hpp"
#include "quenchworks/treat.hpp"

namespace qw::planner {
namespace {

struct Option {
    const char* medium;
    const char* agitation;
};

// gentlest first
constexpr std::array<Option, 12> quenches{{
    {"air", "none"},
    {"oil", "none"},
    {"oil", "moderate"},
    {"oil", "good"},
    {"fast oil", "good"},
    {"fast oil", "strong"},
    {"polymer", "moderate"},
    {"polymer", "strong"},
    {"water", "none"},
    {"water", "moderate"},
    {"water", "strong"},
    {"brine", "moderate"},
}};

std::string figure(double v, int places) {
    return text::fixed(v, places);
}

}  // namespace

std::optional<Choice> choose(const std::string& name, cooling::Shape shape, double size,
                             const Requirement& surface, const std::optional<Requirement>& core) {
    const Grade& g = grade(name);
    Job base{};
    base.name = "a plan for " + std::string(g.name);
    base.grade = std::string(g.name);
    base.composition = g.nominal();
    base.grain = g.grain;
    base.shape = shape;
    base.size = size;
    auto tool = toolsteel::find(g.name);
    Critical c = critical(base.composition);
    base.austenitize = tool ? (tool->low + tool->high) / 2 : c.austenitize_low() + 15;
    base.soak = soak_for(size);
    base.soak_given = false;
    double want =
        std::isinf(surface.most) ? surface.least + 20 : (surface.least + surface.most) / 2;
    for (const Option& o : quenches) {
        Job job = base;
        job.quench = make_quench(o.medium, o.agitation);
        if (tool && std::string_view(o.medium) == "air" &&
            std::string_view(tool->quench).substr(0, 3) != "air") {
            continue;
        }
        Treated quenched = treat(job);
        if (quenched.cracking.risk == distortion::Risk::high) {
            continue;
        }
        if (quenched.surface() < surface.least) {
            continue;
        }
        // the temper that brings the surface to the middle of its range
        double lo = 150;
        double hi = std::min(c.ac1 - 30, 700.0);
        for (int i = 0; i < 40; ++i) {
            double mid = (lo + hi) / 2;
            job.tempers = {{mid, 7200}};
            (treat(job).surface() > want ? lo : hi) = mid;
        }
        job.tempers = {{std::round((lo + hi) / 2 / 5) * 5, 7200}};
        Treated done = treat(job);
        if (!surface.met(done.surface())) {
            continue;
        }
        if (core && !core->met(done.centre())) {
            continue;
        }
        job.surface = surface;
        job.core = core;
        return Choice{job, done.surface(), done.centre()};
    }
    return std::nullopt;
}

std::string write(const Job& job) {
    std::string out = "[job]\nname = " + job.name + "\n\n[steel]\n";
    out += job.grade.empty() ? "analysis = " + job.composition.str() + "\n"
                             : "grade = " + job.grade + "\n";
    out += "\n[part]\nshape = " + std::string(cooling::label(job.shape)) +
           "\nsize = " + figure(job.size * 1000, 1) + " mm\n";
    out += "\n[austenitize]\ntemperature = " + figure(job.austenitize, 0) +
           " C\ntime = " + figure(job.soak / 60, 0) + " min\n";
    out += "\n[quench]\nmedium = " + std::string(job.quench.medium->name) +
           "\nagitation = " + std::string(label(job.quench.agitation)) +
           "\nbath = " + figure(job.quench.bath, 0) + " C\n";
    for (const Temper& t : job.tempers) {
        out += "\n[temper]\ntemperature = " + figure(t.celsius, 0) +
               " C\ntime = " + figure(t.seconds / 60, 0) + " min\n";
    }
    if (job.surface || job.core) {
        out += "\n[require]\n";
        if (job.surface) {
            out += "surface = " + job.surface->str() + "\n";
        }
        if (job.core) {
            out += "core = " + job.core->str() + "\n";
        }
    }
    return out;
}

}  // namespace qw::planner
