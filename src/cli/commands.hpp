#pragma once

#include <istream>
#include <ostream>
#include <string>
#include <string_view>

#include "args.hpp"
#include "quenchworks/composition.hpp"
#include "quenchworks/cooling.hpp"
#include "quenchworks/json.hpp"
#include "quenchworks/quench.hpp"

namespace qw::cli {

/// The streams a command reads from and writes to.
struct Streams {
    std::istream& in;
    std::ostream& out;
};

/// A command of the quenchworks program.
struct Command {
    std::string_view name;
    std::string_view summary;
    std::string_view usage;
    /// What it prints and what its options do, shown by --help.
    std::string_view details;
    int (*run)(Args&, Streams&);
};

/// The steel a command works on, as the command line names it.
struct Steel {
    /// The grade's name, or "the analysis given" for one typed in.
    std::string name;
    Composition composition;
    /// The ASTM grain size it is taken at.
    double grain;
};

/// A JSON object that says what wrote it, for every document a command prints. Quantities in
/// documents are SI with temperatures in degrees Celsius, and each key names its unit.
json::Value document(const std::string& kind);

/// Writes a file as given, an InputError naming it if it cannot be written.
void save(const std::string& path, const std::string& text);

/// An analysis as a JSON object of element and percent, carbon always and the rest when present.
json::Value analysis(const Composition& k);

/// The steel from a grade named as the first word, or from --analysis, at --grain, the grade's
/// own fine grain size unless given, or 7 for an analysis. --analysis with a grade gives that
/// heat's certificate for the grade.
Steel load_steel(Args& args);

/// A section and the quench it is cooled in.
struct Section {
    cooling::Shape shape;
    /// The bar's diameter or the plate's thickness, metres.
    double size;
    Quench quench;
    /// The heat transfer coefficient used, W/m2K.
    double h;
    /// Where it is quenched from, degrees Celsius.
    double start;
    /// The quench in words.
    std::string described;
    /// Whether the coefficient was given outright and holds through the quench, rather than
    /// following the medium's boiling curve.
    bool constant = false;
};

/// The section from --shape, round unless given, and --size, quenched from --from, 850 C unless
/// given, in --quench at --agitation, oil at moderate unless given, with its bath at --bath; or
/// with a coefficient --h given outright.
Section load_section(Args& args);

/// Prints what was found, one to a line with `bullet` before each, after a blank line unless
/// `space` is false and after `heading` when there is one, and gives the status: findings when
/// anything was found, ok when nothing was.
int tell(const std::vector<std::string>& found, std::ostream& out, std::string_view bullet = "",
         std::string_view heading = "", bool space = true);

/// A thin depth to the places it is read to: hundredths of a millimetre, or ten thousandths of
/// an inch in US units, without its unit.
std::string thin(double metres);

/// A hardness in HRC to a tenth, or "<20" under the scale, for a table.
std::string hrc_figure(double hrc);

/// The shape --shape names, round unless given; a UsageError for any other word.
cooling::Shape shape_option(Args& args);

/// Cools a section in its quench until its centre is down to `end`.
cooling::Run cool_section(const Section& s, double end);

int age_command(Args& args, Streams& io);
int anneal_command(Args& args, Streams& io);
int austemper_command(Args& args, Streams& io);
int band_command(Args& args, Streams& io);
int bar_command(Args& args, Streams& io);
int batch_command(Args& args, Streams& io);
int calibrate_command(Args& args, Streams& io);
int carburize_command(Args& args, Streams& io);
int cct_command(Args& args, Streams& io);
int check_command(Args& args, Streams& io);
int compare_command(Args& args, Streams& io);
int cool_command(Args& args, Streams& io);
int critical_command(Args& args, Streams& io);
int cycle_command(Args& args, Streams& io);
int decarburize_command(Args& args, Streams& io);
int explain_command(Args& args, Streams& io);
int grade_command(Args& args, Streams& io);
int grades_command(Args& args, Streams& io);
int grain_command(Args& args, Streams& io);
int hardenability_command(Args& args, Streams& io);
int hardness_command(Args& args, Streams& io);
int harris_command(Args& args, Streams& io);
int heatup_command(Args& args, Streams& io);
int induction_command(Args& args, Streams& io);
int jominy_command(Args& args, Streams& io);
int load_command(Args& args, Streams& io);
int nitride_command(Args& args, Streams& io);
int plan_command(Args& args, Streams& io);
int potential_command(Args& args, Streams& io);
int purge_command(Args& args, Streams& io);
int quenchants_command(Args& args, Streams& io);
int relieve_command(Args& args, Streams& io);
int report_command(Args& args, Streams& io);
int retained_command(Args& args, Streams& io);
int sat_command(Args& args, Streams& io);
int select_command(Args& args, Streams& io);
int stats_command(Args& args, Streams& io);
int survey_command(Args& args, Streams& io);
int tank_command(Args& args, Streams& io);
int temper_command(Args& args, Streams& io);
int testpiece_command(Args& args, Streams& io);
int traveler_command(Args& args, Streams& io);
int traverse_command(Args& args, Streams& io);
int ttt_command(Args& args, Streams& io);

}  // namespace qw::cli
