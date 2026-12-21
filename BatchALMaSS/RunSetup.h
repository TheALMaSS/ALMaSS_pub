// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#pragma once
/**
 * \file RunSetup.h
 * \brief Start-up helpers shared by almass_cmd and almass_imgui: the run folder, the configuration file and the
 * number of threads.
 *
 * Run folder and configuration file
 * - Both programs take [configuration file [error file]] on the command line. Without them they use
 *   TIALMaSSConfig.cfg and ErrorFile.txt in the current folder (the run folder).
 * - When the configuration file is not found, almass_cmd asks for the run folder and configuration file in the
 *   terminal (only when started from an interactive terminal; a batch job stops with a message instead), and
 *   almass_imgui shows a window to choose them (imgui_poc/run_setup_window.h).
 *
 * Threads
 * - The landscape (vegetation, farming, pesticide) always uses all available threads: OMP_NUM_THREADS, or all
 *   cores when it is not set.
 * - The animals use the number of threads that suits the species: species whose code runs on one thread always
 *   use one; the others use SIMULATION_THREADS from the configuration file when it is set (it can only lower the
 *   number, never raise it above the landscape's), otherwise the same number as the landscape.
 * - g_thread_count (the number of per-thread animal lists in each population manager) equals the animals' number.
 *   Each daily step switches between the two with UseLandscapeThreads() and UseSpeciesThreads().
 */

#include <string>
#include <vector>

enum TTypesOfPopulation : int;

namespace RunSetup {

const char* const kDefaultConfigFile = "TIALMaSSConfig.cfg";
const char* const kDefaultErrorFile = "ErrorFile.txt";

/** \brief True when the path names an existing regular file. */
bool FileExists(const std::string& a_path);
/** \brief The full path of the current folder. */
std::string CurrentFolder();
/** \brief Makes a_folder the current (run) folder; on failure a_error says why. */
bool ChangeRunFolder(const std::string& a_folder, std::string& a_error);
/** \brief The names of the .cfg files in a folder, sorted. */
std::vector<std::string> ListConfigFiles(const std::string& a_folder);
/** \brief The names of the sub-folders of a folder, sorted; hidden folders (starting with '.') are left out. */
std::vector<std::string> ListSubFolders(const std::string& a_folder);

/**
 * \brief almass_cmd: asks in the terminal for the run folder and configuration file when a_configFile is not found.
 * \return true with a_configFile set (relative to the new current folder), or false when not started from an
 * interactive terminal or when the user quits.
 */
bool ChooseConfigInTerminal(std::string& a_configFile);

/** \brief Call once at the start of main(): records the landscape's number of threads. */
void InitThreads();
/** \brief Call after the configuration is read and the species is known: sets the animals' number of threads and g_thread_count. */
void SetupThreadsForSpecies(TTypesOfPopulation a_species);
/** \brief The number of threads for the landscape. */
int LandscapeThreads();
/** \brief The number of threads for the animals of the current species. */
int SpeciesThreads();
/** \brief Following parallel regions use the landscape's number of threads. */
void UseLandscapeThreads();
/** \brief Following parallel regions use the animals' number of threads (= g_thread_count). */
void UseSpeciesThreads();

} // namespace RunSetup
