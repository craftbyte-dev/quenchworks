#pragma once

#include <istream>
#include <ostream>
#include <string>
#include <string_view>

#include "args.hpp"
#include "quenchworks/composition.hpp"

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

/// The steel from a grade named as the first word, or from --analysis, at --grain, the grade's
/// own fine grain size unless given, or 7 for an analysis. --analysis with a grade gives that
/// heat's certificate for the grade.
Steel load_steel(Args& args);

int band_command(Args& args, Streams& io);
int critical_command(Args& args, Streams& io);
int grade_command(Args& args, Streams& io);
int grades_command(Args& args, Streams& io);
int hardenability_command(Args& args, Streams& io);
int hardness_command(Args& args, Streams& io);
int jominy_command(Args& args, Streams& io);
int quenchants_command(Args& args, Streams& io);

}  // namespace qw::cli
