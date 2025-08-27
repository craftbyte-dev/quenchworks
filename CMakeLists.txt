cmake_minimum_required(VERSION 3.25)

project(quenchworks
  VERSION 0.4.0
  DESCRIPTION "Heat treatment planning for steels"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(QUENCHWORKS_BUILD_TESTS "Build the test suite" ${PROJECT_IS_TOP_LEVEL})
option(QUENCHWORKS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

include(cmake/Warnings.cmake)
include(cmake/Coverage.cmake)
include(cmake/Sanitizers.cmake)
include(GNUInstallDirs)

add_library(quenchworks_core
  src/aging.cpp
  src/anneal.cpp
  src/atmosphere.cpp
  src/austemper.cpp
  src/band.cpp
  src/basket.cpp
  src/carburize.cpp
  src/composition.cpp
  src/cooling.cpp
  src/critical.cpp
  src/csv.cpp
  src/distortion.cpp
  src/furnace.cpp
  src/grades.cpp
  src/grain.cpp
  src/hardenability.cpp
  src/hardness.cpp
  src/induction.cpp
  src/ini.cpp
  src/job.cpp
  src/jominy.cpp
  src/json.cpp
  src/kinetics.cpp
  src/martensite.cpp
  src/nitride.cpp
  src/planner.cpp
  src/profile.cpp
  src/purge.cpp
  src/quench.cpp
  src/relief.cpp
  src/report.cpp
  src/select.cpp
  src/stats.cpp
  src/survey.cpp
  src/svg.cpp
  src/tempering.cpp
  src/text.cpp
  src/toolsteel.cpp
  src/traverse.cpp
  src/treat.cpp
  src/treat_steps.cpp
  src/units.cpp)
add_library(quenchworks::core ALIAS quenchworks_core)
configure_file(cmake/templates/version.hpp.in
  ${PROJECT_BINARY_DIR}/generated/quenchworks/version.hpp @ONLY)
target_include_directories(quenchworks_core PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(quenchworks_core PUBLIC cxx_std_20)
quenchworks_warnings(quenchworks_core)
quenchworks_coverage(quenchworks_core)
quenchworks_sanitize(quenchworks_core)

add_library(quenchworks_cli
  src/cli/args.cpp
  src/cli/case_commands.cpp
  src/cli/cli.cpp
  src/cli/common.cpp
  src/cli/explain_commands.cpp
  src/cli/furnace_commands.cpp
  src/cli/grain_commands.cpp
  src/cli/hardening_commands.cpp
  src/cli/job_commands.cpp
  src/cli/kinetics_commands.cpp
  src/cli/reference_commands.cpp
  src/cli/section_commands.cpp
  src/cli/steel_commands.cpp
  src/cli/surface_commands.cpp
  src/cli/temper_commands.cpp)
add_library(quenchworks::cli ALIAS quenchworks_cli)
target_link_libraries(quenchworks_cli PUBLIC quenchworks::core)
quenchworks_warnings(quenchworks_cli)
quenchworks_coverage(quenchworks_cli)
quenchworks_sanitize(quenchworks_cli)

add_executable(quenchworks src/cli/main.cpp)
target_link_libraries(quenchworks PRIVATE quenchworks::cli)
quenchworks_warnings(quenchworks)
quenchworks_coverage(quenchworks)
quenchworks_sanitize(quenchworks)

install(TARGETS quenchworks RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS quenchworks_core EXPORT quenchworksTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/quenchworks DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES ${PROJECT_BINARY_DIR}/generated/quenchworks/version.hpp
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/quenchworks)
install(EXPORT quenchworksTargets NAMESPACE quenchworks::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/quenchworks)
install(FILES cmake/quenchworksConfig.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/quenchworks)

if(QUENCHWORKS_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
