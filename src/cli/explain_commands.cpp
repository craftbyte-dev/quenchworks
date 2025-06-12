#include <array>
#include <string>
#include <string_view>

#include "commands.hpp"
#include "quenchworks/cli.hpp"
#include "quenchworks/text.hpp"

namespace qw::cli {
namespace {

struct Topic {
    std::string_view name;
    std::string_view text;
};

constexpr std::array<Topic, 12> topics{{
    {"hardenability",
     "Grossmann's ideal critical diameter is the largest round bar whose centre turns to half\n"
     "martensite in a quench that takes the heat from its surface at once. ASTM A255 builds it\n"
     "from a base diameter for the carbon at grain size 7, multiplied by a factor for each of\n"
     "manganese, silicon, nickel, chromium, molybdenum, copper and vanadium, then by the boron\n"
     "factor and a correction for the grain size. It ranks steels; it does not say how a real\n"
     "quench of a real section will go, which is what Lamont's method is for."},
    {"jominy",
     "A Jominy bar is 25 mm round and 100 mm long, quenched at one end by a jet of water. Each\n"
     "point along it cooled at its own rate, so the hardness along it is the steel's hardness\n"
     "at every cooling rate at once. quenchworks predicts it by Just's 1969 regression, which\n"
     "reads well for low alloy steels and low for rich ones, and never lets the curve rise."},
    {"lamont",
     "Lamont's method reads the hardness at a point of a quenched section from the Jominy curve:\n"
     "the point shows the hardness of the place on the Jominy bar that cooled through 700 C as\n"
     "fast. quenchworks cools the section by finite volumes in its quench, finds that rate at\n"
     "each depth, and finds the Jominy distance with the same rate from its own model of the\n"
     "end quench, so the two halves of the method share their errors."},
    {"quench",
     "Grossmann's severity H is h / 2k, how fast a quench draws heat against how fast steel\n"
     "conducts it, as his table gives it for each medium and agitation. A liquid does not draw\n"
     "heat evenly: under its vapour blanket it is slow, boiling on the surface it is fastest, and\n"
     "below its boiling point convection is slow again. quenchworks shapes each liquid's curve\n"
     "around its Grossmann average, so the surface sees the boiling while the centre sees the\n"
     "average the table was measured from."},
    {"tempering",
     "A temper at one temperature and time softens a steel as much as any other with the same\n"
     "Hollomon and Jaffe parameter, T (20 + log t) with T in kelvin and t in hours. The hardness\n"
     "falls from the martensite's with the parameter along a curve set by the carbon, and\n"
     "manganese, silicon, chromium, molybdenum and vanadium hold it up as it climbs. Tool steels\n"
     "harden again as they temper, so they are read off their makers' curves instead."},
    {"kinetics",
     "The model of Li, Niebuhr, Meekisho and Atteridge gives the time for ferrite, pearlite and\n"
     "bainite to start and finish at any temperature. Along a cooling curve each reaction's\n"
     "progress is the sum of each moment's time over the time it would take held there, which\n"
     "is the additivity rule. What is left at Ms turns to martensite by Koistinen and Marburger,\n"
     "and Maynier's formulas give each phase's hardness at the rate it cooled."},
    {"carburizing",
     "Carbon spreads into austenite by Tibbetts's diffusivity, which grows with the carbon, so\n"
     "the profile is worked by finite volumes rather than by the error function. The gas hands\n"
     "carbon to the surface at a rate set by a mass transfer coefficient, and the alloy factor\n"
     "says how much more or less carbon the steel holds at the gas's activity. Each depth of the\n"
     "case then hardens as its own carbon would at the cooling the part's surface had."},
    {"potential",
     "An endothermic gas's carbon activity comes from its CO and CO2 by the Boudouard reaction,\n"
     "C + CO2 = 2 CO; the dew point gives the CO2 through the water gas shift, and an oxygen "
     "probe\n"
     "gives the activity through C + 1/2 O2 = CO. Gunnarson's relation turns the activity into\n"
     "the carbon plain austenite holds at it, which is the carbon potential."},
    {"nitriding",
     "Ammonia that has partly dissociated over the work has a nitriding potential p(NH3) /\n"
     "p(H2)^1.5. Lehrer's diagram says what forms at the surface: nitrogen in ferrite alone, the\n"
     "gamma prime nitride over its boundary, epsilon over its. The diffusion zone grows as the\n"
     "root of the time, slowed by the nitride formers that make it hard."},
    {"grain",
     "Austenite grains grow by Beck's parabolic law while the steel is hot. The aluminium nitride\n"
     "of a fine grained steel pins them until about 1000 C, and undissolved carbide pins a tool\n"
     "steel's through its own hardening range. A coarser grain hardens deeper and is less tough."},
    {"cracking",
     "What cracks a part in the quench is a quench far more severe than its steel needs: a\n"
     "steel that would harden through in oil, quenched in water, turns its skin to martensite\n"
     "first and then its core swells against it. High carbon and a late Ms add to the risk."},
    {"survey",
     "AMS 2750 sorts furnaces by how far their working zone may run from the setpoint, from\n"
     "plus or minus 3 degrees in class 1 to 28 in class 6. A uniformity survey reads sensors\n"
     "through the zone over the soak; the hottest and coldest readings decide the class. A\n"
     "system accuracy test compares the control instrument with a calibrated test instrument."},
}};

}  // namespace

int explain_command(Args& args, Streams& io) {
    std::vector<std::string> words = args.finish(0, 1);
    if (words.empty()) {
        io.out << "topics:\n";
        for (const Topic& t : topics) {
            io.out << "  " << t.name << "\n";
        }
        io.out << "\nquenchworks explain TOPIC tells how the program works it out.\n";
        return ok;
    }
    std::string want = text::lower(words[0]);
    for (const Topic& t : topics) {
        if (t.name == want) {
            io.out << t.text << "\n";
            return ok;
        }
    }
    std::vector<std::string> names;
    for (const Topic& t : topics) {
        names.emplace_back(t.name);
    }
    auto near = text::nearest(want, names);
    throw UsageError("no topic " + words[0] +
                     (near ? "; did you mean " + *near + "?" : "; quenchworks explain lists them"));
}

}  // namespace qw::cli
