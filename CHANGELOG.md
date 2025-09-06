# Changelog

## 0.5.0

- Carbonitriding with ammonia in the carburizing gas, induction hardening in job files, and a job's
  hardness worked from the transformation kinetics when it asks.
- A heat's measured end quench set against the prediction, and a bar's hardness tempered, with its
  requirements judged after the temper.
- Heat up curves drawn and written out, and quenchants, retained austenite, cooling, several jobs
  and batches as JSON.
- Every command tells what it found the same way, and surveys, traverses, probe curves,
  hardness checks and a heat's end quench can be read out as JSON.
- Property tests and fuzzing over the furnace, surface and quality models and the table commands.

## 0.4.0

- A planner that chooses the gentlest quench and the temper for a part and writes the job file,
  a route sheet for the floor, and a check of a job over every heat its grade allows.
- Austempering, nitriding and grain size and retained austenite requirements in job files, the
  grain boundary oxidation of a gas carburized skin, and low pressure carburizing.
- Quench calibration from a probe's time or its logged curve, polymer concentration, a furnace's
  power and the cost of its heat, quench tanks through a shift, purging, and basket loading.
- 17-4 PH age hardening, hardness statistics with Cp and Cpk, tables of tempered hardness and of
  hardness equivalents, and ten more grades.
- Tables for a spreadsheet, more JSON documents and drawings, and plain accounts of each method.
- Every table heading follows the units shown; two had said Celsius in Fahrenheit.
- Presets for the usual builds and a clang-tidy setup.

## 0.3.0

- Tool steels hardened and tempered by their makers' data, with secondary hardening, in the
  temper command and in jobs.
- Austempering and martempering in salt, stress relief by Larson and Miller, and normalizing,
  annealing and spheroidizing with the hardness each leaves.
- Nitriding in job files, the transfer from furnace to quench, the risk of quench cracking and the
  growth on hardening, and the temper that puts a part that came out too hard right.
- Grade selection by price and every heat, grades side by side, and jobs written up in Markdown.
- AMS 2750 temperature uniformity surveys and system accuracy tests, microhardness traverses,
  and hardness test pieces with the cylinder correction.
- A Jominy curve no longer rises a hair between whole millimetres where Just's regression turns,
  which property tests over random steels found.

## 0.2.0

- Carburizing: Tibbetts's diffusivity with a gas that hands carbon over at its own pace, case
  hardness and effective case depth, Harris's rule, a boost and diffuse planner, the carbon
  potential of endothermic gas from its dew point, CO2 or an oxygen probe, and [carburize] stages
  in job files with a case depth to check.
- Transformation kinetics by Li and others: TTT and CCT tables, phases along any cooling path by
  the additivity rule, Maynier's hardness, and a bar's hardness worked from them.
- Austenite grain growth with pinning, worked through every job; decarburization and scale;
  furnace heat up by radiation; quench tank sizing; gas nitriding by Lehrer's diagram; induction
  hardening by frequency and power.
- SVG drawings of Jominy curves, bands, cooling curves and the TTT diagram.
- Retained austenite is now counted at room temperature after a warm bath, which it had not been.
- The overview lists the commands in groups.

## 0.1.0

The first release.

- Steel compositions, a library of carbon, alloy, carburizing, spring, bearing, tool and stainless
  grades, and checks of a heat's certificate against its grade.
- Critical temperatures by Andrews, Grossmann's ideal critical diameter by ASTM A255, hardenability
  bands, and Jominy curves by Just's regression.
- Quenchants by Grossmann's severity with boiling curves for the liquids, finite volume cooling of
  bars and plates, and the hardness through a section by Lamont's method.
- Martensite and retained austenite, tempering by Hollomon and Jaffe's parameter with warnings for
  the embrittlement ranges, and hardness conversions by ASTM E140.
- Job files and the check command, with four example jobs.
