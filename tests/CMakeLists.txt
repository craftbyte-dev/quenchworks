include(FetchContent)

FetchContent_Declare(Catch2
  URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.8.0.tar.gz
  URL_HASH SHA256=1ab2de20460d4641553addfdfe6acd4109d871d5531f8f519a52ea4926303087
  SYSTEM)
FetchContent_MakeAvailable(Catch2)

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)

add_executable(quenchworks_tests
  aging_test.cpp
  anneal_test.cpp
  atmosphere_test.cpp
  austemper_test.cpp
  band_test.cpp
  basket_test.cpp
  carburize_test.cpp
  cli_test.cpp
  composition_test.cpp
  cooling_test.cpp
  critical_test.cpp
  csv_test.cpp
  distortion_test.cpp
  edges_test.cpp
  examples_test.cpp
  furnace_test.cpp
  fuzz_test.cpp
  grades_test.cpp
  grain_test.cpp
  hardenability_test.cpp
  hardness_test.cpp
  induction_test.cpp
  ini_test.cpp
  job_test.cpp
  jominy_test.cpp
  json_test.cpp
  kinetics_test.cpp
  martensite_test.cpp
  nitride_test.cpp
  planner_test.cpp
  profile_test.cpp
  properties_more_test.cpp
  properties_test.cpp
  purge_test.cpp
  quench_test.cpp
  readme_test.cpp
  relief_test.cpp
  report_test.cpp
  select_test.cpp
  stats_test.cpp
  survey_test.cpp
  svg_test.cpp
  tempering_test.cpp
  text_test.cpp
  toolsteel_test.cpp
  traverse_test.cpp
  treat_test.cpp
  units_test.cpp)
target_link_libraries(quenchworks_tests PRIVATE quenchworks::cli Catch2::Catch2WithMain)
target_include_directories(quenchworks_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/cli)
target_compile_definitions(quenchworks_tests PRIVATE
  QUENCHWORKS_EXAMPLES="${PROJECT_SOURCE_DIR}/examples"
  QUENCHWORKS_README="${PROJECT_SOURCE_DIR}/README.md")
quenchworks_warnings(quenchworks_tests)
quenchworks_coverage(quenchworks_tests)
quenchworks_sanitize(quenchworks_tests)

catch_discover_tests(quenchworks_tests)
