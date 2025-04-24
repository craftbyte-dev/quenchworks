# Changelog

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
