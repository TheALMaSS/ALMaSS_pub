// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
/**
 * \file RunSetup.cpp
 * \brief Start-up helpers shared by almass_cmd and almass_imgui. See RunSetup.h.
 */

#include "../Landscape/ls.h"
#include "PopulationManager.h"
#include "RunSetup.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <system_error>

#if defined(_WIN32)
#include <io.h>
#include <stdio.h>
#else
#include <unistd.h>
#endif

#ifdef _OPENMP
#include <omp.h>
#endif

extern int g_thread_count;

/** \brief Number of threads for the animals; 0 = the same as the landscape. Species that run on one thread ignore it. */
static CfgInt cfg_SimulationThreads("SIMULATION_THREADS", CFG_CUSTOM, 0);

namespace fs = std::filesystem;

namespace {

int g_landscapeThreads = 1;
int g_speciesThreads = 1;

std::string Trim(const std::string& a_text)
{
	size_t begin = 0, end = a_text.size();
	while (begin < end && std::isspace(static_cast<unsigned char>(a_text[begin]))) ++begin;
	while (end > begin && std::isspace(static_cast<unsigned char>(a_text[end - 1]))) --end;
	return a_text.substr(begin, end - begin);
}

bool IsInteractiveTerminal()
{
#if defined(_WIN32)
	return _isatty(_fileno(stdin)) != 0;
#else
	return isatty(STDIN_FILENO) != 0;
#endif
}

/** \brief Species whose code runs on one thread only. */
bool RunsOnOneThread(TTypesOfPopulation a_species)
{
	switch (a_species) {
	case TOP_Skylark:
	case TOP_Vole:
	case TOP_Hare:
	case TOP_Partridge:
	case TOP_Goose:
	case TOP_RoeDeer:
	case TOP_Rabbit:
	case TOP_Newt:
	case TOP_PoecilusCupreus:
		return true;
	default:
		return false;
	}
}

void SetOpenMPThreads(int a_threads)
{
#ifdef _OPENMP
	omp_set_num_threads(a_threads);
#else
	(void)a_threads;
#endif
}

} // namespace

namespace RunSetup {

bool FileExists(const std::string& a_path)
{
	std::error_code error;
	return !a_path.empty() && fs::is_regular_file(a_path, error);
}

std::string CurrentFolder()
{
	std::error_code error;
	const fs::path folder = fs::current_path(error);
	return error ? std::string(".") : folder.string();
}

bool ChangeRunFolder(const std::string& a_folder, std::string& a_error)
{
	std::error_code error;
	if (!fs::is_directory(a_folder, error)) {
		a_error = "Not a folder: " + a_folder;
		return false;
	}
	fs::current_path(a_folder, error);
	if (error) {
		a_error = "Cannot open the folder " + a_folder + " (" + error.message() + ")";
		return false;
	}
	return true;
}

std::vector<std::string> ListConfigFiles(const std::string& a_folder)
{
	std::vector<std::string> names;
	std::error_code error;
	for (fs::directory_iterator it(a_folder, error), end; !error && it != end; it.increment(error)) {
		std::error_code fileError;
		if (it->is_regular_file(fileError) && it->path().extension() == ".cfg") names.push_back(it->path().filename().string());
	}
	std::sort(names.begin(), names.end());
	return names;
}

std::vector<std::string> ListSubFolders(const std::string& a_folder)
{
	std::vector<std::string> names;
	std::error_code error;
	for (fs::directory_iterator it(a_folder, error), end; !error && it != end; it.increment(error)) {
		std::error_code folderError;
		const std::string name = it->path().filename().string();
		if (it->is_directory(folderError) && !name.empty() && name[0] != '.') names.push_back(name);
	}
	std::sort(names.begin(), names.end());
	return names;
}

bool ChooseConfigInTerminal(std::string& a_configFile)
{
	if (!IsInteractiveTerminal()) return false;

	std::cout << "\nThe configuration file " << a_configFile << " was not found in " << CurrentFolder() << ".\n"
			  << "Choose the run folder (the folder with the input files) and a configuration file.\n"
			  << "Type q to quit.\n";
	std::string line;
	for (;;) {
		std::cout << "\nRun folder [" << CurrentFolder() << "]: " << std::flush;
		if (!std::getline(std::cin, line)) return false;
		line = Trim(line);
		if (line == "q" || line == "Q") return false;
		if (!line.empty()) {
			std::string error;
			if (!ChangeRunFolder(line, error)) {
				std::cout << error << "\n";
				continue;
			}
		}
		const std::vector<std::string> configs = ListConfigFiles(CurrentFolder());
		if (configs.empty()) {
			std::cout << "There are no .cfg files in " << CurrentFolder() << ". Please choose another folder.\n";
			continue;
		}
		std::cout << "Configuration files in " << CurrentFolder() << ":\n";
		for (size_t i = 0; i < configs.size(); ++i) std::cout << "  " << (i + 1) << ") " << configs[i] << "\n";
		for (;;) {
			std::cout << "Configuration file (number or name; Enter = choose another folder): " << std::flush;
			if (!std::getline(std::cin, line)) return false;
			line = Trim(line);
			if (line == "q" || line == "Q") return false;
			if (line.empty()) break;
			const bool isNumber = std::all_of(line.begin(), line.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
			if (isNumber) {
				const size_t choice = static_cast<size_t>(std::stoul(line));
				if (choice >= 1 && choice <= configs.size()) {
					a_configFile = configs[choice - 1];
					return true;
				}
			}
			else if (FileExists(line)) {
				a_configFile = line;
				return true;
			}
			std::cout << "Not found: " << line << "\n";
		}
	}
}

void InitThreads()
{
#ifdef _OPENMP
	omp_set_dynamic(0);  // teams must have exactly the requested size: each thread owns one animal list
	g_landscapeThreads = std::max(1, omp_get_max_threads());
#else
	g_landscapeThreads = 1;
#endif
	g_speciesThreads = g_landscapeThreads;
	g_thread_count = g_speciesThreads;
}

void SetupThreadsForSpecies(TTypesOfPopulation a_species)
{
	const int requested = cfg_SimulationThreads.value();
	if (RunsOnOneThread(a_species)) {
		g_speciesThreads = 1;
		if (requested > 1)
			std::cout << "Note: this species runs on one thread; SIMULATION_THREADS = " << requested << " is not used.\n";
	}
	else if (requested > 0) {
		g_speciesThreads = std::min(requested, g_landscapeThreads);
		if (requested > g_landscapeThreads)
			std::cout << "Note: SIMULATION_THREADS = " << requested << " is more than the " << g_landscapeThreads
					  << " threads available (OMP_NUM_THREADS); using " << g_landscapeThreads << ".\n";
	}
	else {
		g_speciesThreads = g_landscapeThreads;
	}
	g_thread_count = g_speciesThreads;
	std::cout << "Threads: landscape " << g_landscapeThreads << ", animals " << g_speciesThreads << "\n";
}

int LandscapeThreads()
{
	return g_landscapeThreads;
}

int SpeciesThreads()
{
	return g_speciesThreads;
}

void UseLandscapeThreads()
{
	SetOpenMPThreads(g_landscapeThreads);
}

void UseSpeciesThreads()
{
	SetOpenMPThreads(g_speciesThreads);
}

} // namespace RunSetup
