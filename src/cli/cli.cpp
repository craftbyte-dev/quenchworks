#include "quenchworks/cli.hpp"

#include <array>
#include <string>

#include "commands.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"
#include "quenchworks/version.hpp"

namespace qw::cli {
namespace {

constexpr std::array<Command, 44> commands{{
    {"age", "age hardening 17-4 PH stainless steel", "(--condition NAME | --at TEMP [--for TIME])",
     "Gives the hardness and tensile strength 17-4 PH reaches aged at a --condition, H900 to "
     "H1150,\n"
     "or at --at for --for, four hours unless given, read between the conditions by Hollomon and\n"
     "Jaffe's parameter, and lists the conditions with the least each must meet. Exits 3 past "
     "H1150.",
     age_command},
    {"anneal", "a normalize, anneal or spheroidize: temperature, hold and hardness",
     "(GRADE | --analysis TEXT) --size LEN [--cycle normalize|full|spheroidize|subcritical] "
     "[--shape round|plate]",
     "Plans the --cycle, a full anneal unless given, for the section: the temperature from the\n"
     "steel's critical temperatures, the hold, how it is cooled, and the hardness the phases left "
     "at\n"
     "that cooling rate give. Exits 3 when a normalize leaves the section too hard to machine.",
     anneal_command},
    {"austemper", "an austemper or martemper in a salt bath",
     "(GRADE | --analysis TEXT) --size LEN [--shape round|plate] [--at TEMP] [--from TEMP] "
     "[--martemper]",
     "Quenches the section from --from, 850 C unless given, into salt at --at, 50 degrees over Ms\n"
     "unless given, follows its centre down and gives when it reaches the bath and the ferrite "
     "and\n"
     "pearlite it makes on the way, when bainite starts and ends there, the hold and the hardness "
     "of\n"
     "the bainite. With --martemper the bath is 30 degrees over Ms unless given and the part comes "
     "out\n"
     "before bainite starts. Exits 3 when the bath is outside Ms to Bs, the section too heavy, or "
     "the\n"
     "hold too long.",
     austemper_command},
    {"band", "a grade's hardenability band, and where a heat sits in it",
     "GRADE [--analysis HEAT] [--to LEN] [--step LEN] [--csv] [--svg FILE]",
     "Gives the least and most hardness along a Jominy bar that a heat of the grade may show: the\n"
     "curve of its leanest chemistry at a fine grain and of its richest at a coarse one. With the\n"
     "--analysis of a heat, adds its own curve and names each element outside the grade, exiting "
     "3\n"
     "when any is; a heat within the grade is placed in its band at 10 mm.",
     band_command},
    {"bar", "the hardness through a bar or plate as quenched",
     "(GRADE | --analysis TEXT) --size LEN [--shape round|plate] [--quench MEDIUM] [--agitation "
     "HOW] [--bath TEMP] [--h W/m2K] [--from TEMP] [--surface HRC] [--core HRC] [--method "
     "lamont|kinetics] [--temper TEMP [--temper-for TIME]] [--json] [--svg FILE]",
     "Cools the section as cool does and reads, at eleven depths from its surface to its centre, "
     "the\n"
     "hardness the steel's Jominy curve shows where the bar cooled through 700 C as fast, which "
     "is\n"
     "Lamont's method. Says how deep half martensite reaches. --surface and --core are the least\n"
     "hardness wanted there; the command exits 3 when either falls short. --method kinetics\n"
     "reads each depth's hardness from its own cooling curve through the transformation model\n"
     "instead, and adds the share of martensite.",
     bar_command},
    {"batch", "whether several jobs can share one furnace load", "JOB JOB [JOB ...] [--json]",
     "Reads two or more job files and sets their austenitizing temperatures, sections, quenches "
     "and\n"
     "tempers side by side, then says whether they can go through the furnace together: one "
     "setpoint\n"
     "within 10 degrees, one quench, all carburized or none, and tempers that agree. Gives the "
     "soak the\n"
     "heaviest section wants. Exits 3 when they cannot share a load.",
     batch_command},
    {"calibrate", "a quench's severity from a probe's measured cooling",
     "--size LEN (--took TIME | --file CURVE.csv) [--shape round|plate] [--start TEMP] [--bath "
     "TEMP] [--from TEMP] [--to TEMP] [--surface] [--json]",
     "Finds the steady coefficient under which a probe of --size, quenched from --start, 850 C "
     "unless\n"
     "given, into a bath at --bath, 40 C unless given, takes the time it --took to cool at its "
     "centre,\n"
     "or with --surface at its surface, from --from to --to, 700 to 300 C unless given. Gives it "
     "as a\n"
     "Grossmann severity and names the medium and agitation in his table it comes nearest.",
     calibrate_command},
    {"carburize", "the carbon through a carburized case, and its hardness",
     "(GRADE | --analysis TEXT) (--stage TEMP,TIME,POTENTIAL ... | --at TEMP --for TIME "
     "--potential C) [--held] [--beta M/S] [--depth LEN] [--size LEN [--shape round|plate] "
     "[--quench MEDIUM] [--agitation HOW] [--bath TEMP]] [--json]",
     "Carburizes the steel through each --stage in turn, by Tibbetts's diffusivity, the gas "
     "handing\n"
     "carbon to the surface at --beta, 1.5e-7 m/s unless given, or with --held the surface held at "
     "the\n"
     "potential. A stage with a potential of 0 diffuses without gas. Lists the carbon every\n"
     "fifteenth of --depth, 3 mm unless given, the surface carbon, where it falls to 0.40% and "
     "the\n"
     "total case. Given a part --size and its quench, adds the hardness as quenched and the "
     "austenite\n"
     "left, and the effective case depth to 550 HV.",
     carburize_command},
    {"cct", "the phases and hardness at steady cooling rates",
     "(GRADE | --analysis TEXT) [--grain N] [--from TEMP] [--csv] [--svg FILE]",
     "Cools the steel from --from, 850 C unless given, at rates from 300 down to 0.05 degrees a\n"
     "second, follows each reaction by the additivity rule, and lists the share of ferrite, "
     "pearlite,\n"
     "bainite, martensite and austenite left, and the hardness by Maynier, Jungmann and Dollet.",
     cct_command},
    {"check", "work a job file through and say what falls short",
     "JOB [JOB...] [--json] [--spread]",
     "Reads the job file, cools its part in its quench, and lists the hardness through it as "
     "quenched\n"
     "and after its tempers, Ms and the austenite retained. Then lists what wants attention: an\n"
     "austeniting temperature or soak out of line with the steel and section, a bath over its "
     "limit,\n"
     "tempers in the embrittlement ranges, austenite left untransformed, and a surface or core\n"
     "hardness outside what the job asks. Exits 3 when anything is found. Given several jobs,\n"
     "gives a line for each and then every finding.",
     check_command},
    {"compare", "grades side by side", "GRADE GRADE [GRADE ...] [--json]",
     "Sets two to six grades side by side: their use and main elements, Ac1, Ac3 or Acm, Ms, the\n"
     "temperature each is hardened from, the ideal critical diameter, the hardness 10 mm along a "
     "Jominy\n"
     "bar, the hardness two hours at 550 C leaves on full martensite, and the price against 1018.",
     compare_command},
    {"cool", "how a bar or plate cools in its quench",
     "--size LEN [--shape round|plate] [--quench MEDIUM] [--agitation HOW] [--bath TEMP] [--h "
     "W/m2K] [--from TEMP] [--json] [--svg FILE]",
     "Cools the section by finite volumes from --from, 850 C unless given, and gives at its "
     "surface,\n"
     "three quarters of the way out, half way and its centre: when it reaches 700 C, how fast it "
     "is\n"
     "cooling there, the time from 800 to 500 C, when it reaches 300 C, and the distance along a "
     "Jominy\n"
     "bar that cooled through 700 C as fast, where the bar shows the hardness that point will "
     "have.\n"
     "The quench is --quench at --agitation, oil at moderate unless given, or a coefficient --h.",
     cool_command},
    {"critical", "the temperatures at which a steel changes",
     "(GRADE | --analysis TEXT) [--grain N] [--json]",
     "Works out Ac1 and Ac3 by Andrews, or Acm for a steel over its eutectoid, where bainite and\n"
     "martensite start, and the range to austenitize it in for hardening.",
     critical_command},
    {"cycle", "a boost and diffuse cycle for a case depth",
     "(GRADE | --analysis TEXT) --case LEN [--surface C] [--level C] [--boost C | --vacuum] [--at "
     "TEMP]",
     "Plans a boost and diffuse cycle at --at, 925 C unless given, that ends with --surface "
     "carbon,\n"
     "0.80% unless given, and the carbon falling to --level, 0.40% unless given, at the --case "
     "depth.\n"
     "The boost runs at --boost, or 0.15% under what the austenite holds, and the diffuse at the\n"
     "potential that holds the surface where it is wanted. Gives each stage's time and potential.",
     cycle_command},
    {"decarburize", "how deep a furnace draws carbon out of the skin",
     "(GRADE | --analysis TEXT) --at TEMP --for TIME [--atmosphere air|C]",
     "Holds the steel --for at --at in air, or in a gas of the carbon potential --atmosphere "
     "gives,\n"
     "and lists the surface carbon, how deep it is all ferrite, where the carbon comes back to 90% "
     "and\n"
     "98% of the steel's, and in air the steel lost to scale, with the stock to grind off a side "
     "for a\n"
     "fully hard skin. Exits 3 when any of the skin is all ferrite.",
     decarburize_command},
    {"explain", "how the program works each thing out", "[TOPIC | --all | --json]",
     "With no topic, lists the topics; with one, tells in plain words how the program works it "
     "out\n"
     "and from whose methods: hardenability, jominy, lamont, quench, tempering, kinetics,\n"
     "carburizing, potential, nitriding, grain, cracking, toolsteel, austemper,\n"
     "relief, induction, statistics, purge and survey. --all gives every one.",
     explain_command},
    {"grade", "one grade's chemistry, critical temperatures and hardenability", "GRADE [--json]",
     "Prints the least and most of each element the grade's standard allows and the analysis "
     "taken\n"
     "for it, its critical temperatures, the range it is hardened from, and its ideal critical\n"
     "diameter at the grain size it is made to.",
     grade_command},
    {"grades", "the steels quenchworks knows by name", "[--use KIND] [--json]",
     "Lists each grade with its use and its main alloying elements. --use shows one kind: "
     "through,\n"
     "carburizing, nitriding, spring, bearing, tool or stainless.",
     grades_command},
    {"grain", "how the austenite grain grows at temperature",
     "(GRADE | --analysis TEXT) --at TEMP --for TIME [--grain N] [--fine] [--json]",
     "Grows the steel's grain, from its own ASTM size or --grain, through a hold --for at --at by\n"
     "Beck's parabolic law, pinned in a fine grained steel up to its coarsening temperature. "
     "--fine\n"
     "takes the steel as aluminium killed. Lists the size after half an hour to eight hours at "
     "the\n"
     "temperature and 50 degrees either side, and exits 3 when the grain coarsens past ASTM 5.",
     grain_command},
    {"hardenability", "Grossmann's ideal critical diameter by ASTM A255",
     "(GRADE | --analysis TEXT) [--grain N] [--json]",
     "Shows the carbon base diameter, the factor each alloying element multiplies it by, the\n"
     "boron and grain size factors, and the ideal critical diameter they make: the largest bar\n"
     "that hardens to half martensite at its centre in a perfect quench.",
     hardenability_command},
    {"hardness", "a hardness reading on every scale",
     "(READING [--json] | --table), a reading as 45 HRC, 450 HV10 or 300 HB",
     "Converts a reading between Rockwell C, Vickers, Brinell, Rockwell A and Rockwell B by the\n"
     "ASTM E140 tables for steel, and gives the tensile strength it stands for between 200 and 650 "
     "HV.\n"
     "A scale that does not reach the hardness says so.",
     hardness_command},
    {"harris", "Harris's rule for the time a carburized case takes",
     "(--for TIME | --case LEN) [--at TEMP]",
     "Gives the total case depth Harris's rule puts on in --for at --at, 925 C unless given, or "
     "the\n"
     "time it takes to put on a --case that deep, and the time the same case takes at the other "
     "usual\n"
     "carburizing temperatures. The rule holds for a surface kept near saturation.",
     harris_command},
    {"heatup", "how long a part takes to come up to temperature",
     "--size LEN --at TEMP [--shape round|plate] [--from TEMP] [--emissivity E] [--convection "
     "W/m2K] [--length LEN [--count N] [--power KW] [--price COST]] [--json] [--svg FILE]",
     "Heats the section in a furnace at --at from --from, 20 C unless given, by radiation from "
     "the\n"
     "walls, the steel at --emissivity, 0.8 unless given, and convection, 15 W/m2K unless given. "
     "Gives\n"
     "when the surface and the centre come within 10 degrees, the soak the shop rule wants after "
     "the\n"
     "surface, and the time in the furnace. With a --length, a plate taken as square, gives the "
     "mass of\n"
     "--count parts and the heat the load takes.",
     heatup_command},
    {"induction", "induction hardening: the frequency, the heating time and the depth",
     "(GRADE | --analysis TEXT) --case LEN [--frequency F] [--power KW/CM2] [--coil LEN] [--core "
     "HRC] [--json]",
     "Gives the frequencies that suit the --case depth, and heats the surface at --frequency, the\n"
     "middle of that band unless given, and --power kW/cm2, 1.0 unless given, until the depth "
     "reaches\n"
     "Ac3 and 100 degrees: the time, the surface's temperature and the depth over it. With a "
     "--coil\n"
     "length, the speed it scans at. Exits 3 when the frequency is outside the band or the "
     "surface\n"
     "overheats.",
     induction_command},
    {"jominy", "the end quench hardenability curve",
     "(GRADE | --analysis TEXT) [--grain N] [--to LEN] [--step LEN] [--hardness HRC] [--json] "
     "[--csv] [--svg FILE] [--file MEASURED.csv]",
     "Predicts the Jominy end quench curve by Just's regression: the hardness every --step from "
     "the\n"
     "quenched end, 2.5 mm unless given, to --to, 50 mm unless given; in US units every 1/8 in to "
     "2 in.\n"
     "Gives the hardness of martensite and of half martensite and where the curve falls to the "
     "latter.\n"
     "--hardness gives how far along the bar a hardness is held, and exits 3 when even the "
     "quenched\n"
     "end is softer.",
     jominy_command},
    {"load", "how many round parts a basket holds, and their mass",
     "--basket LxWxH --diameter LEN --length LEN [--gap LEN] [--fixture MASS] [--most MASS]",
     "Fits round parts of --diameter and --length in a basket of length, width and height, stood "
     "on\n"
     "end or laid down, whichever holds more, with --gap between them and never less than a third "
     "of\n"
     "the diameter or 5 mm for the quench to flow. Gives the count, the mass each and of the load "
     "with\n"
     "the --fixture, and exits 3 when that is over the furnace's --most.",
     load_command},
    {"nitride", "the case gas nitriding puts on",
     "(GRADE | --analysis TEXT) --for TIME (--kn KN | --dissociation PCT) [--at TEMP] [--core HRC] "
     "[--json]",
     "Nitrides the steel, tempered to --core HRC, 30 unless given, --for at --at, 525 C unless "
     "given,\n"
     "at the potential --kn or that of ammonia --dissociation percent split. Gives what Lehrer's "
     "diagram\n"
     "forms at the surface, the compound layer, the diffusion zone to within 50 HV of the core, "
     "and the\n"
     "hardness through it. Exits 3 when the steel has too few nitride formers for a hard case.",
     nitride_command},
    {"plan", "the quench and temper for a part, written as a job file",
     "GRADE --size LEN --surface RANGE [--core RANGE] [--shape round|plate] [--out FILE]",
     "Chooses how to harden and temper the grade's part: austenitized 15 degrees into its range,\n"
     "quenched in the gentlest medium that brings the --core where it is wanted without a high "
     "risk of\n"
     "cracking, and tempered two hours at the temperature that puts the --surface in the middle of "
     "its\n"
     "range. Writes the job file check reads to --out, or prints it. Exits 3 when no quench does "
     "it.",
     plan_command},
    {"potential", "the carbon potential of a carburizing atmosphere",
     "[GRADE] [--at TEMP] (--dew-point TEMP | --co2 PCT | --probe MV | --carbon C) [--carrier "
     "endo|methanol|nm40] [--co PCT] [--h2 PCT]",
     "Works out the activity of carbon in a carrier gas, 20% CO and 40% H2 unless --co and --h2 "
     "say\n"
     "otherwise, at --at, 925 C unless given, from its dew point, its CO2 in percent, or an "
     "oxygen\n"
     "probe's millivolts, and the carbon potential that stands for. Given a GRADE, adds the "
     "surface\n"
     "carbon the grade takes from it. With --carbon, gives the dew point for that potential. Exits "
     "3\n"
     "when the gas is past saturation.",
     potential_command},
    {"purge", "how long a furnace takes to purge, and when endothermic gas may go in",
     "--volume M3 --flow M3/H [--from PCT] [--to PCT] [--at TEMP]",
     "Gives how long a flow of nitrogen takes to dilute the oxygen in a well mixed chamber from\n"
     "--from to --to percent, 21 to 1 unless given, and how many volume changes that is, and the "
     "carrier\n"
     "flow five volume changes an hour wants. With --at, exits 3 when the furnace is too cool to "
     "let in\n"
     "endothermic gas, under 760 C by NFPA 86.",
     purge_command},
    {"quenchants", "the quenching media and how severely each quenches",
     "[--agitation NONE|MILD|MODERATE|GOOD|STRONG|VIOLENT] [--json]",
     "Lists Grossmann's severity H, per inch, of each medium at each agitation. With --agitation,\n"
     "lists the media at that one with the heat transfer coefficient H stands for, taking H as h / "
     "2k\n"
     "with k the conductivity of austenite, 25 W/mK, and the temperature each bath is usually held "
     "at.",
     quenchants_command},
    {"relieve", "a stress relief: its range, hold, rates and what it relieves",
     "(GRADE | --analysis TEXT) --thickness LEN [--at TEMP] [--for TIME] [--tempered-at TEMP]",
     "Gives the range the steel is stress relieved in, the hold the codes ask for the "
     "--thickness,\n"
     "the fastest it may be heated and cooled above 425 C, and the share of the residual stress a\n"
     "hold --for at --at relieves by Larson and Miller's parameter; the middle of the range and "
     "the\n"
     "codes' hold unless given. With --tempered-at, says when the relief would soften a quenched "
     "and\n"
     "tempered part. Exits 3 on anything out of line.",
     relieve_command},
    {"report", "a job written up in Markdown", "JOB [--out FILE]",
     "Works the job through as check does and writes it up in Markdown: the steel, its analysis "
     "and\n"
     "critical temperatures, the steps in order, the hardness through the part as quenched and\n"
     "finished, the case when it is carburized, and the findings. Writes it to --out, or prints "
     "it.\n"
     "Exits 3 when anything is found.",
     report_command},
    {"retained", "the martensite a quench makes and the austenite it leaves",
     "(GRADE | --analysis TEXT) [--austenitize TEMP] [--quench-to TEMP] [--cold TEMP] [--json]",
     "Works out the carbon dissolved at --austenitize, the lowest hardening temperature unless "
     "given,\n"
     "the Ms of that austenite, and by Koistinen and Marburger the share turned to martensite on\n"
     "quenching to --quench-to, 25 C unless given, and after a cold treatment at --cold. Exits 3 "
     "when\n"
     "more than 15% austenite is left, and says how cold it would take to bring it to a tenth.",
     retained_command},
    {"sat", "a system accuracy test against AMS 2750",
     "--control READING --test READING [--control-correction D] [--test-correction D] [--class N]",
     "Corrects the control instrument's reading and the test instrument's by their calibration\n"
     "corrections, in the units being shown, and gives how far the control system reads high or "
     "low\n"
     "and the tightest AMS 2750 class whose system accuracy that meets. With --class, exits 3 when "
     "it\n"
     "is not good enough for it; exits 3 too when it meets no class.",
     sat_command},
    {"select", "the cheapest grade that hardens a section's core",
     "--size LEN --core HRC [--uses KIND,KIND] [--shape round|plate] [--quench MEDIUM] "
     "[--agitation HOW] [--bath TEMP] [--from TEMP] [--json]",
     "Cools the section in its quench and weighs every grade of the --uses given, through "
     "hardening\n"
     "and spring steels unless given, by the hardness its nominal heat reaches at the surface and "
     "the\n"
     "centre, and its leanest heat at the centre. Lists them cheapest first and names the cheapest "
     "whose\n"
     "leanest heat still brings the centre to --core HRC. Exits 3 when none does.",
     select_command},
    {"stats", "hardness readings summed up, and how capable the process is",
     "FILE.csv [--column NAME] [--range RANGE] [--json]",
     "Reads a column of hardness readings, the first unless --column names one, whose heading is "
     "its\n"
     "scale, hrc, hv or hb, and gives their count, mean, standard deviation and spread. With a "
     "--range\n"
     "on the same scale, gives Cp and Cpk and how many readings fall outside, and exits 3 when any "
     "does\n"
     "or Cpk is under 1.33.",
     stats_command},
    {"survey", "a temperature uniformity survey judged against AMS 2750",
     "FILE.csv --setpoint TEMP [--from MINUTE] [--class N] [--json]",
     "Reads a survey with a time column in minutes and a column for each sensor, in the units "
     "being\n"
     "shown, and judges the readings from --from on, when the soak began: each sensor's least and\n"
     "most, the hot and cold spots, and the tightest AMS 2750 furnace class that holds them. With\n"
     "--class, exits 3 when the furnace does not meet it; exits 3 too when it meets no class.",
     survey_command},
    {"tank", "how far a load warms a quench tank, or the tank it needs",
     "--load MASS (--litres L | --rise DIFF) [--quench MEDIUM] [--from TEMP] [--bath TEMP] "
     "[--loads-per-hour N [--cooler KW]] [--json]",
     "Works out the heat a --load gives up quenched from --from, 845 C unless given, into "
     "--quench,\n"
     "oil unless given, at --bath, its usual temperature unless given, and how far that warms a "
     "tank of\n"
     "--litres, or the litres that hold the rise to --rise. Exits 3 when the bath ends over the\n"
     "temperature its medium may run at.",
     tank_command},
    {"temper", "the hardness a temper leaves, or the temper for a hardness",
     "(GRADE | --analysis TEXT) (--at TEMP | --hardness HRC | --table) [--for TIME] [--times N] "
     "[--from HRC] [--json]",
     "Tempers the steel from --from HRC as quenched, its full martensite hardness unless given. "
     "With\n"
     "--at, tempers --for, two hours unless given, --times times, and gives Hollomon and Jaffe's\n"
     "parameter, the hardness it leaves, and how long the same temper takes 25 and 50 degrees "
     "either\n"
     "side. With --hardness, gives the temperature that brings it there in --for, and exits 3 "
     "when\n"
     "none does.",
     temper_command},
    {"testpiece", "whether a hardness test piece is thick enough, and the cylinder correction",
     "READING --thickness LEN [--diameter LEN] [--load KGF]",
     "Gives how deep a Rockwell indenter goes for the reading, or a Vickers diagonal under --load "
     "kgf,\n"
     "10 unless given, with the spacing indents want, and the thinnest piece the reading is good "
     "on.\n"
     "Exits 3 when the --thickness is less. With a --diameter, gives what a Rockwell C or A "
     "reading on\n"
     "that convex cylinder is raised by to stand for a flat piece.",
     testpiece_command},
    {"traveler", "a job as a route sheet for the shop floor", "JOB",
     "Writes the job out as the steps the floor runs it by, each with a box to tick: receiving "
     "the\n"
     "steel, loading, each carburizing stage, the austenitize and soak, the quench and its delay, "
     "any\n"
     "austemper, cold treatment, tempers and nitriding, and the hardness and case checks with what "
     "to\n"
     "expect. Lists what check would find before it is run, and exits 3 when there is anything.",
     traveler_command},
    {"traverse", "a microhardness traverse read for its case depth",
     "FILE.csv [--threshold HV] [--case RANGE] [--surface RANGE] [--json] [--svg FILE]",
     "Reads a traverse with columns depth, in millimetres or with --us inches, and hv, and gives "
     "the\n"
     "surface and core hardness, the effective case depth where the hardness falls to "
     "--threshold,\n"
     "550 HV by ISO 2639 unless given, and the total case. Names readings that stand off their\n"
     "neighbours, and exits 3 for those or when the --case or --surface asked is not met.",
     traverse_command},
    {"ttt", "the isothermal transformation diagram",
     "(GRADE | --analysis TEXT) [--grain N] [--step DIFF] [--csv] [--svg FILE]",
     "Lists, every --step degrees from Ae3 down to Ms, 25 unless given, the time held there for\n"
     "ferrite and pearlite to start and pearlite to end, and for bainite to start and end, by the\n"
     "model of Li, Niebuhr, Meekisho and Atteridge (1998).",
     ttt_command},
}};

const Command* find(std::string_view name) {
    for (const Command& c : commands) {
        if (c.name == name) {
            return &c;
        }
    }
    return nullptr;
}

// the commands as the overview lists them, by what a heat treater is doing
struct Group {
    std::string_view title;
    std::array<std::string_view, 8> names;
};

constexpr std::array<Group, 6> groups{{
    {"the steel",
     {"grades", "grade", "compare", "critical", "hardenability", "jominy", "band", "select"}},
    {"quenching",
     {"quenchants", "calibrate", "cool", "bar", "retained", "ttt", "cct", "austemper"}},
    {"tempering and hardness",
     {"temper", "relieve", "anneal", "age", "hardness", "testpiece", "stats", ""}},
    {"surfaces", {"carburize", "cycle", "harris", "potential", "nitride", "induction", "", ""}},
    {"the furnace", {"heatup", "load", "tank", "purge", "grain", "decarburize", "survey", "sat"}},
    {"jobs", {"plan", "check", "report", "traveler", "batch", "traverse", "explain", ""}},
}};

void overview(std::ostream& out) {
    out << "usage: quenchworks COMMAND [OPTIONS]\n\n"
        << "Heat treatment planning for steels.\n";
    std::size_t width = 0;
    for (const Command& c : commands) {
        width = std::max(width, c.name.size());
    }
    for (const Group& g : groups) {
        out << "\n" << g.title << ":\n";
        for (std::string_view name : g.names) {
            if (name.empty()) {
                continue;
            }
            const Command* c = find(name);
            out << "  " << name << std::string(width - name.size() + 2, ' ')
                << (c ? c->summary : std::string_view("")) << "\n";
        }
    }
    out << "\nquenchworks help COMMAND shows what a command does. --us shows F and inches.\n";
}

void help(const Command& c, std::ostream& out) {
    out << "usage: quenchworks " << c.name << " " << c.usage << "\n\n"
        << c.summary << ".\n\n"
        << c.details << "\n";
}

}  // namespace

std::vector<std::string> listed_commands() {
    std::vector<std::string> out;
    for (const Group& g : groups) {
        for (std::string_view name : g.names) {
            if (!name.empty()) {
                out.emplace_back(name);
            }
        }
    }
    return out;
}

std::vector<std::string> all_commands() {
    std::vector<std::string> out;
    for (const Command& c : commands) {
        out.emplace_back(c.name);
    }
    return out;
}

int run(const std::vector<std::string>& words, std::istream& in, std::ostream& out,
        std::ostream& err) {
    if (words.empty()) {
        overview(err);
        return usage;
    }
    const std::string& name = words.front();
    if (name == "help" || name == "--help" || name == "-h") {
        if (words.size() == 1) {
            overview(out);
            return ok;
        }
        const Command* c = find(words[1]);
        if (!c) {
            err << "quenchworks: no command " << words[1] << "\n";
            return usage;
        }
        help(*c, out);
        return ok;
    }
    if (name == "--version" || name == "version") {
        if (words.size() == 2 && words[1] == "--json") {
            json::Value v = document("version");
            v.put("version", std::string(version))
                .put("commands", static_cast<int>(commands.size()));
            out << v.str();
            return ok;
        }
        out << "quenchworks " << version << "\n";
        return ok;
    }
    const Command* c = find(name);
    if (!c) {
        err << "quenchworks: no command " << name;
        if (auto near = text::nearest(name, all_commands())) {
            err << "; did you mean " << *near << "?";
        }
        err << "\n\n";
        overview(err);
        return usage;
    }
    Args args(std::vector<std::string>(words.begin() + 1, words.end()));
    Streams io{in, out};
    try {
        if (args.flag("help")) {
            help(*c, out);
            return ok;
        }
        bool us = args.flag("us");
        bool si = args.flag("si");
        if (us && si) {
            throw UsageError("give --us or --si, not both");
        }
        units::ShowIn shown(us ? units::System::us : units::System::si);
        return c->run(args, io);
    } catch (const UsageError& e) {
        err << "quenchworks " << c->name << ": " << e.what() << "\nusage: quenchworks " << c->name
            << " " << c->usage << "\n";
        return usage;
    } catch (const InputError& e) {
        err << "quenchworks " << c->name << ": " << e.what() << "\n";
        return failed;
    } catch (const ProcessError& e) {
        err << "quenchworks " << c->name << ": " << e.what() << "\n";
        return failed;
    }
}

}  // namespace qw::cli
