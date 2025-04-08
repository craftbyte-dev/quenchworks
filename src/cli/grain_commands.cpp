#include <string>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/grain.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::cli {

using units::Kind;

int grain_command(Args& args, Streams& io) {
    auto at = args.quantity("at", Kind::temperature);
    auto time = args.quantity("for", Kind::time);
    bool fine = args.flag("fine");
    Steel s = load_steel(args);
    if (!at || !time) {
        throw UsageError("give the temperature --at and the time --for");
    }
    Composition k = s.composition;
    if (fine && !grain::fine_grained(k)) {
        // a fine grained practice is aluminium killed
        k.set(Element::Al, 0.025);
    }
    double start = grain::diameter(s.grain);
    double end = grain::grow(k, start, {{*at, *time}});
    io.out << s.name << " from ASTM " << text::fixed(s.grain, 1) << ", "
           << text::fixed(start * 1e6, 0) << " um, held " << units::duration(*time) << " at "
           << units::show(*at, Kind::temperature) << ": ASTM " << text::fixed(grain::astm(end), 1)
           << ", " << text::fixed(end * 1e6, 0) << " um\n";
    io.out << (grain::fine_grained(k) ? "fine grained, pinned up to " +
                                            units::show(grain::coarsening(k), Kind::temperature)
                                      : std::string("not fine grained; nothing pins its grains"))
           << "\n\n";
    text::Table t({"held", units::show(*at - 50, Kind::temperature),
                   units::show(*at, Kind::temperature), units::show(*at + 50, Kind::temperature)});
    for (double hours : {0.5, 1.0, 2.0, 4.0, 8.0}) {
        std::vector<std::string> row{units::duration(hours * 3600)};
        for (double c : {*at - 50, *at, *at + 50}) {
            row.push_back(text::fixed(grain::astm(grain::grow(k, start, {{c, hours * 3600}})), 1));
        }
        t.row(row);
    }
    io.out << "ASTM grain size after\n" << t.str();
    if (grain::astm(end) < 5) {
        io.out << "\nthe grain coarsens past ASTM 5; the part will be less tough\n";
        return findings;
    }
    return ok;
}

}  // namespace qw::cli
