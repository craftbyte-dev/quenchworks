#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/tempering.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/toolsteel.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {
namespace {

using units::Kind;

std::string as_hrc(double hv) {
    auto v = hardness::from_vickers(hv, hardness::Scale::hrc);
    return v ? text::fixed(*v, 1) + " HRC" : "under 20 HRC";
}

}  // namespace

int temper_command(Args& args, Streams& io) {
    auto at = args.quantity("at", Kind::temperature);
    double seconds = args.quantity("for", Kind::time).value_or(7200);
    int times = args.whole("times", 1, 4).value_or(1);
    auto from = args.number("from");
    auto wanted = args.number("hardness");
    Steel s = load_steel(args);
    if (at.has_value() == wanted.has_value()) {
        throw UsageError("give the temperature --at, or the --hardness wanted");
    }
    const Grade* named = find_grade(s.name);
    auto known = named ? toolsteel::find(named->name) : std::nullopt;
    double q_hrc =
        from.value_or(known ? known->quenched : jominy::martensite_hrc(s.composition.carbon()));
    double quenched = hardness::to_vickers({q_hrc, hardness::Scale::hrc});
    io.out << s.name << " from " << text::fixed(q_hrc, 1) << " HRC as quenched\n\n";
    const Grade* g = find_grade(s.name);
    std::optional<toolsteel::Data> data;
    if (g) {
        data = toolsteel::find(g->name);
    }
    bool tool = g && g->use == Use::tool && !data;
    if (at) {
        std::vector<tempering::Step> steps(static_cast<std::size_t>(times), {*at, seconds});
        double p = tempering::combined(steps);
        double hv = tempering::tempered(s.composition, quenched, p);
        if (data) {
            hv = hardness::to_vickers({toolsteel::tempered(*data, p), hardness::Scale::hrc});
        }
        io.out << (times > 1 ? std::to_string(times) + " tempers of " : "")
               << units::duration(seconds) << " at " << units::show(*at, Kind::temperature)
               << ": parameter " << text::fixed(p, 0) << "\n";
        io.out << "tempered to " << as_hrc(hv) << ", " << text::fixed(hv, 0) << " HV\n\n";
        text::Table t({"the same temper", "takes"});
        for (double other : {*at - 50, *at - 25, *at + 25}) {
            if (other <= 100) {
                continue;
            }
            t.row({"at " + units::show(other, Kind::temperature),
                   units::duration(tempering::time_for(p, other))});
        }
        io.out << t.str();
    } else if (data) {
        auto c = toolsteel::temperature_for(*data, *wanted);
        if (!c) {
            io.out << "no temper on " << data->grade << "'s curve brings it to "
                   << text::fixed(*wanted, 1) << " HRC\n";
            return findings;
        }
        io.out << "temper twice for 2.0 h at " << units::show(*c, Kind::temperature) << " for "
               << text::fixed(*wanted, 1)
               << " HRC, the hottest temper on the curve that leaves it that hard\n";
    } else {
        double hv = hardness::to_vickers({*wanted, hardness::Scale::hrc});
        auto p = tempering::parameter_for(s.composition, quenched, hv);
        if (!p) {
            io.out << "no temper brings it to " << text::fixed(*wanted, 1) << " HRC: it is "
                   << (hv >= quenched ? "no harder as quenched" : "softer than annealed") << "\n";
            return findings;
        }
        double c = tempering::temperature_for(*p, seconds);
        io.out << "temper " << units::duration(seconds) << " at "
               << units::show(c, Kind::temperature) << " for " << text::fixed(*wanted, 1)
               << " HRC, a parameter of " << text::fixed(*p, 0) << "\n";
        if (c > 700) {
            io.out << "that is too hot to temper at; take a softer hardness or a longer time\n";
            return findings;
        }
    }
    if (at) {
        std::vector<tempering::Step> steps(static_cast<std::size_t>(times), {*at, seconds});
        std::vector<std::string> found = tempering::cautions(s.composition, steps);
        if (!found.empty()) {
            io.out << "\n";
            for (const std::string& f : found) {
                io.out << f << "\n";
            }
            return findings;
        }
    }
    if (tool) {
        io.out << "\na tool steel hardens again as it tempers; the low alloy model does not hold "
                  "for it, so go by its maker's tempering curve\n";
    }
    if (data) {
        io.out << "\nread off the tempering curve " << data->grade << "'s makers publish\n";
    }
    return ok;
}

}  // namespace qw::cli
