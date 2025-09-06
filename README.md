# quenchworks

Heat treatment planning for steels, from the command line or as a C++20 library. Give it a grade
or a mill certificate and a part, and it works out what the steel will harden to, how the part
cools in its quench, what a temper leaves, and what in the plan falls short of the drawing.

```
$ quenchworks check examples/pinion-shafts.ini
pinion shafts, order 4471
4140 0.41C 0.88Mn 0.24Si 0.98Cr 0.21Mo 0.012P 0.018S, a 45.0 mm round bar
austenitize 845 C for 2.0 h; quench oil, good, at 60 C; temper 2.0 h at 540 C

depth mm  quenched HRC  tempered HRC
     0.0          47.1          31.3
     ...
```

## What it works out

- **Critical temperatures** by Andrews: Ac1, Ac3 or Acm, Bs, Ms, and the range to harden from.
- **Hardenability** as Grossmann's ideal critical diameter by ASTM A255, with boron and grain size,
  and the hardenability band a grade's chemistry allows.
- **Jominy curves** by Just's regression.
- **Cooling** of a round bar or a plate by finite volumes, each liquid quench following its vapour,
  boiling and convection stages around Grossmann's severity, and the hardness through the section
  by Lamont's method.
- **Martensite** and retained austenite by Koistinen and Marburger, with the carbon a steel over its
  eutectoid actually dissolves.
- **Tempering** by Hollomon and Jaffe's parameter, the hardness a temper leaves, the temper for a
  hardness, and warnings for the embrittlement ranges.
- **Hardness conversions** between HRC, HV, HB, HRA and HRB by ASTM E140.
- **Carburizing** by Tibbetts's diffusivity, with boost and diffuse planning and atmosphere
  control, and **nitriding** and **induction hardening**.
- **Transformation kinetics** by Li, Niebuhr, Meekisho and Atteridge, with Maynier's hardness.
- **The furnace**: grain growth, decarburization, heat up and quench tank sizing.

## Commands

| command | what it does |
| --- | --- |
| `grades`, `grade`, `compare` | the steels it knows, one in full, and several side by side |
| `select` | the cheapest grade whose every heat hardens a section's core |
| `critical` | critical temperatures and the hardening range |
| `hardenability` | the ideal critical diameter, factor by factor |
| `jominy`, `band` | the end quench curve, and a grade's band with a heat placed in it |
| `quenchants`, `cool` | quench severities, and how a section cools |
| `calibrate` | a quench's coefficient and severity from a probe's measured cooling |
| `bar` | the hardness through a quenched bar or plate |
| `retained` | martensite and retained austenite after a quench and a cold treatment |
| `temper` | the hardness a temper leaves, or the temper for a hardness |
| `relieve`, `anneal` | stress relief, and normalizing, annealing and spheroidizing |
| `austemper` | an austemper or martemper in a salt bath |
| `age` | the H conditions of 17-4 PH, and an aging read between them |
| `stats` | a column of hardness readings summed up, with Cp and Cpk against a range |
| `hardness`, `testpiece` | a reading on every scale, and whether its test piece will do |
| `ttt`, `cct` | transformation diagrams, and the phases and hardness at steady rates |
| `carburize`, `cycle`, `harris` | a carburized case, a boost and diffuse plan, Harris's rule |
| `potential` | an atmosphere's carbon potential from its dew point, CO2 or probe |
| `nitride`, `induction` | a nitrided case, and induction hardening |
| `heatup`, `tank` | furnace heat up, and quench tank sizing |
| `load` | how many round parts a basket holds with room for the quench, and their mass |
| `purge` | the time to purge a furnace, its carrier flow, and when endothermic gas may go in |
| `grain`, `decarburize` | austenite grain growth, and decarburization and scale |
| `survey`, `sat` | AMS 2750 temperature uniformity surveys and system accuracy tests |
| `plan` | the quench and temper that bring a grade's part to the hardness wanted, as a job file |
| `check`, `report` | a whole job file worked through, exiting 3 when anything falls short, and written up |
| `traveler` | a job as a route sheet for the shop floor, a box to tick at each step |
| `batch` | whether several jobs can share one furnace load |
| `traverse` | a microhardness traverse read for its case depth |
| `explain` | how the program works each thing out, in plain words |

Every command takes `--help`, and most take `--json` and `--us` for Fahrenheit and inches.
The charts are drawn with `--svg FILE`.

## Job files

A job is an ini file:

```ini
[steel]
grade = 4140
analysis = 0.41C 0.88Mn 0.24Si 0.98Cr 0.21Mo   ; the heat's certificate, if it is known

[part]
shape = round          ; or plate
size = 45 mm           ; diameter or thickness

[austenitize]
temperature = 845 C
time = 2 h             ; an hour each 25 mm unless given

[quench]
medium = oil           ; quenchworks quenchants lists them
agitation = good

[temper]               ; as many as are done
temperature = 540 C
time = 2 h

[require]
surface = 28-36 HRC
core = 24 HRC          ; at least
```

## Examples

The `examples` folder holds jobs to try and tables to read:

- `pinion-shafts.ini`: 4140 shafts hardened and tempered through.
- `trailer-axle.ini`: a 1045 axle whose core falls short, to show a job that does.
- `leaf-spring.ini`, `bearing-races.ini`, `blanking-die.ini`: a spring, a bearing chilled and
  tempered twice, and a D2 die hardened by its makers' data.
- `ring-gear.ini`, `carbonitrided-pins.ini`: a carburized gear and carbonitrided pins.
- `spindle-nitrided.ini`, `axle-induction.ini`, `austempered-clips.ini`: a nitrided spindle, an
  induction hardened axle and austempered clips.
- `furnace-4-survey.csv`, `ring-gear-traverse.csv`, `shaft-hardness-checks.csv`,
  `heat-4471-jominy.csv`, `oil-probe-curve.csv`: a uniformity survey, a microhardness traverse, a
  lot's hardness checks, a heat's end quench, and a probe's cooling curve.

## Building

CMake 3.25 and a C++20 compiler. The tests use Catch2 3.8, fetched at configure time.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

The presets in `CMakePresets.json` give the usual builds: `cmake --preset dev` for a debug build
with warnings as errors, `sanitize` for the address and undefined behaviour sanitizers,
`coverage` for gcovr, and `release`; `ctest --preset dev` runs the tests.

`cmake --install build` installs the program, the library and its headers; another project then
links it with `find_package(quenchworks)` and `quenchworks::quenchworks_core`.

## How far to trust it

The methods are the published regressions and charts a heat treater would use by hand, and they
carry the same limits: A255 and Just's regression are fitted to low alloy steels, the tempering
model to the trends of Grange, Hribal and Porter, and Lamont's method to round bars. Tool steels
are listed so their critical temperatures and chemistry can be read, but go by the maker's data
for their hardening and tempering.
