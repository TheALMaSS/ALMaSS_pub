/*
*******************************************************************************************************
Copyright (c) 2011, Christopher John Topping, Aarhus University
All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided
that the following conditions are met:

Redistributions of source code must retain the above copyright notice, this list of conditions and the
following disclaimer.
Redistributions in binary form must reproduce the above copyright notice, this list of conditions and
the following disclaimer in the documentation and/or other materials provided with the distribution.
Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS
BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
********************************************************************************************************
*/
//

#include "lock_profile.h"
#include "phase_timing.h"
#include "CrashHandler.h"
#include "RunSetup.h"

#include "../Landscape/pesticide.h"

using namespace std;

#include "assert.h"
#include <cstdlib>
#include <cstring>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <iostream>
#include <fstream>
#include <time.h>
#include <cmath>
#include <vector>
#include <list>
#include <string>
#include <sstream>
#include <numeric>
#pragma warning(push)
#pragma warning(disable : 4100)
#pragma warning(disable : 4127)
#pragma warning(disable : 4244)
#pragma warning(disable : 4267)
#pragma warning(pop)
#include "../BatchALMaSS/ALMaSS_Setup.h"
#include "../ALMaSSDefines.h"
#include "../Landscape/ls.h"
#include "../BatchALMaSS/MovementMap.h"
#include "../BatchALMaSS/BinaryMapBase.h"
#include "../BatchALMaSS/PopulationManager.h"
#include "../Beetles/Beetle_BaseClasses.h"
#include "../Beetles/Bembidion_All.h"
#include "../Vole/GeneticMaterial.h"
#include "../Skylark/skylarks_all.h"
#include "../Vole/vole_all.h"
#include "../Vole/VolePopulationManager.h"
#include "../Vole/Predators.h"
#include "../Hare/Hare_All.h"
#include "../Spiders/Spider_BaseClasses.h"
#include "../Spiders/Erigone.h"
#include "../Spiders/Erigone_Population_Manager.h"
#include "../BatchALMaSS/CurveClasses.h"
#include "../Osmia/Osmia.h"
#include "../Osmia/Osmia_Population_Manager.h"
#include "../SubPopulation/SubPopulation.h"
#include "../SubPopulation/SubPopulation_Population_Manager.h"
#include "../Collembola/Collembola.h"
#include "../Collembola/Collembola_Population_Manager.h"
#include "../Collembola/CollembolaPreyLink.h"
#include <filesystem>
//#include <cfenv>

#define _CRT_SECURE_NO_DEPRECATE

const double g_randmaxp = RAND_MAX + 1.0;

static CfgInt cfg_DayInMonth("PRB_DAYINMONTH", CFG_CUSTOM, 1);
static CfgBool cfg_UseEasyPop("VOLE_USEEASYPOP", CFG_CUSTOM, false);
static CfgBool cfg_VoleCatastrophe_on("VOLE_CATASTROPHE_ON", CFG_CUSTOM, false);
static CfgInt cfg_VoleCatastrophe_interval("VOLE_CATASTROPHE_I", CFG_CUSTOM, 365 * 5);
static CfgInt cfg_VoleCatastrophe_mortality("VOLE_CATASTROPHE_M", CFG_CUSTOM, 90);
CfgStr cfg_AORProbeName("AOR_PROBE_NAME", CFG_CUSTOM, "AOR_Probe.txt");
CfgStr cfg_ProbeName("PROBE_NAME", CFG_CUSTOM, "Probe.res");
CfgBool cfg_OldProbeNames("OLDSTYLEPROBENAMES", CFG_CUSTOM, true); // if true will write Prob.res and AOR_Probe as before, if false-- adds the species name
CfgInt cfg_SimulationNoProbes("SIMULATION_NO_PROBES", CFG_CUSTOM, 0);
CfgArray_Str cfg_SimulationProbeFiles("SIMULATION_PROBE_FILES", CFG_CUSTOM, 0, {});
CfgStr cfg_SimulationResultsDir("SIMULATION_RESULTS_DIR", CFG_CUSTOM, "");
CfgInt cfg_SimulationYearsToRun("SIMULATION_YEARS_TO_RUN", CFG_CUSTOM, 10);
CfgInt cfg_SimulationSpecies("SIMULATION_SPECIES", CFG_CUSTOM, 0);
CfgInt cfg_SimulationNoPredProbes("SIMULATION_NO_PRED_PROBES", CFG_CUSTOM, 0);
CfgArray_Str cfg_SimulationPredProbeFiles("SIMULATION_PRED_PROBE_FILES", CFG_CUSTOM, 0, {});
CfgStr cfg_SimulationPredResultsDir("SIMULATION_PRED_RESULTS_DIR", CFG_CUSTOM, "");
extern CfgBool cfg_dumpvegjan;
extern CfgStr cfg_dumpvegjanfile;
extern CfgBool cfg_dumpvegjune;
extern CfgStr cfg_dumpvegjunefile;
static CfgInt cfg_tracelevel("G_TRACELEVEL", CFG_CUSTOM, 4);
extern CfgBool cfg_AorOutput_used;

extern PopulationManagerList g_PopulationManagerList;
extern CfgBool cfg_CollembolaPreyOn;
extern CfgBool cfg_CollembolaPreyWithBembidion;

//---------------------------------------------------------------------------

void RunTheSim();
void CloseDownSim();
void SetOutputFiles();
void GetProbeInput_ini(std::shared_ptr<Population_Manager_Base>, std::string filename);
bool CreatePopulationManager();
Landscape* CreateLandscape();
//void SpeciesSpecificReporting();
//void SpeciesSpecificActions();
//bool BeginningOfMonth();
//void DumpVegAreaData( int a_day );
//void PredProbeReportDay0( int a_time );
//void ProbeReport( int a_time );
//void ImpactProbeReport( int a_time );

//-----------------------------------------------------------------------------

// Globals
Landscape* g_ALandscape;
std::shared_ptr<Population_Manager_Base> g_AManager;
std::shared_ptr<TPredator_Population_Manager> g_PredatorManager;
int g_torun;
char* g_files[100];
char* g_Predfiles[100];
char g_ResultsDir[255];
char g_PredResultsDir[255];
int g_time = 0;
int g_Year;
int g_Steps;
int g_NoProbes;
unsigned g_NoOfPredProbes;
PopulationManagerList g_PopulationManagerList;
ALMaSS_MathFuncs g_AlmassMathFuncs;

extern TTypesOfPopulation g_Species;

//-----------------------------------------------------------------------------------------


//------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------

// int boost_random010000(int /* a_range */) {
//unsigned result=*g_chance010000++;
//return result;
// }
//------------------------------------------------------------------------------

void delay(int secs)
{
	time_t start_time, cur_time;
	time(&start_time);
	do {
		time(&cur_time);
	} while ((cur_time - start_time) < secs);
}
//------------------------------------------------------------------------------

/*
#if (defined __UNIX) | ( defined __BORLANDC__)
void FloatToDouble(double &d, float f) {
	d = f;
}
#else
void FloatToDouble(double &d, float f) {
    char * num = 0;
    num = new char[_CVTBUFSIZE];
    errno_t err = _gcvt_s(num, _CVTBUFSIZE,f,8);
    if (err!=0) {
      assert(0);
    }
    d = atof(num);
	delete [] num;
}
#endif
*/
//------------------------------------------------------------------------------

int main(int argc, char* argv[])
{
	RunSetup::InitThreads();
	Eigen::setNbThreads(RunSetup::LandscapeThreads());
	//feenableexcept(FE_INVALID);
#ifdef _DEBUG
#if 0
	// Get the current state of the flag
	// and store it in a temporary variable
	int tmpFlag = _CrtSetDbgFlag( _CRTDBG_REPORT_FLAG );

	// Turn On (OR) - Keep freed memory blocks in the
	// heap's linked list and mark them as freed
	tmpFlag |= _CRTDBG_DELAY_FREE_MEM_DF;

	// Turn Off (AND) - prevent _CrtCheckMemory from
	// being called at every allocation request
	tmpFlag &= ~_CRTDBG_CHECK_ALWAYS_DF;
	// Set the new state for the flag
	_CrtSetDbgFlag( tmpFlag );
#endif
#endif

	CrashHandler_Install(argc, argv);

	// almass_cmd [configuration file [error file]]; without them TIALMaSSConfig.cfg and ErrorFile.txt in the current folder
	std::string ConfigurationFile = argc > 1 ? argv[1] : RunSetup::kDefaultConfigFile;
	std::string ErrorFileName = argc > 2 ? argv[2] : RunSetup::kDefaultErrorFile;
	if (!RunSetup::FileExists(ConfigurationFile)) {
		// From a terminal the user can choose the run folder and configuration file; a batch job stops here.
		if (!RunSetup::ChooseConfigInTerminal(ConfigurationFile)) {
			cerr << "ALMaSS: configuration file not found: " << ConfigurationFile << " (in " << RunSetup::CurrentFolder() << ")\n"
				 << "Usage: almass_cmd [configuration file [error file]]\n"
				 << "Without arguments ALMaSS uses " << RunSetup::kDefaultConfigFile << " and " << RunSetup::kDefaultErrorFile
				 << " in the current folder.\n";
			return 1;
		}
	}
	cout << "Running with config file: " << ConfigurationFile << "\n";
	cout << "Error file: " << ErrorFileName << "\n";
	cout << "Run folder: " << RunSetup::CurrentFolder() << "\n";

	// Must come first. Used by the configurator below.
	g_msg = CreateErrorMsg();
	g_msg->SetFilename(ErrorFileName);
	g_msg->SetWarnLevel(WARN_MSG);
	g_cfg->ReadSymbols(ConfigurationFile.c_str());
	// Configurator instantiation is automatic.
	g_cfg = CreateConfigurator();

	//g_cfg->DumpAllSymbolsAndExit( "allsymbols.cfg" );
	// Load batch settings from cfg
	g_NoProbes = cfg_SimulationNoProbes.value();
	{
		auto probefiles = cfg_SimulationProbeFiles.value();
		for (int i = 0; i < g_NoProbes; i++) {
			g_files[i] = new char[255];
			strncpy(g_files[i], probefiles[i].c_str(), 254);
			g_files[i][254] = '\0';
		}
	}
	{
		std::string rdir = cfg_SimulationResultsDir.value();
		if (rdir.empty()) rdir = std::filesystem::current_path().string();
		// g_ResultsDir is concatenated directly with the AOR/Probe file name
		// (no separator inserted downstream), so make sure it ends with one.
		// Accept either separator so existing cfg values keep working, and use
		// the platform's preferred separator when appending (Windows-safe).
		if (!rdir.empty() && rdir.back() != '/' && rdir.back() != '\\') {
			rdir += static_cast<char>(std::filesystem::path::preferred_separator);
		}
		strncpy(g_ResultsDir, rdir.c_str(), 254);
		g_ResultsDir[254] = '\0';
	}
	g_torun = cfg_SimulationYearsToRun.value() * 365;
	g_Species = TTypesOfPopulation(cfg_SimulationSpecies.value());
	// This release contains seven species models; the SIMULATION_SPECIES numbers of all models are unchanged.
	switch (g_Species) {
	case TOP_NoSpecies: case TOP_Skylark: case TOP_Vole: case TOP_Erigone: case TOP_Bembidion:
	case TOP_Hare: case TOP_Osmia: case TOP_Collembola:
		break;
	default:
		cerr << "SIMULATION_SPECIES " << int(g_Species) << " is not part of this release of ALMaSS. Available: -1 (landscape only), "
			"0 skylark, 1 field vole, 2 Erigone atra, 3 Bembidion lampros, 4 brown hare, 10 Osmia bicornis, 17 Collembola." << endl;
		exit(1);
	}
	RunSetup::SetupThreadsForSpecies(g_Species);
	if (g_Species == TOP_Vole) {
		g_NoOfPredProbes = cfg_SimulationNoPredProbes.value();
		auto predfiles = cfg_SimulationPredProbeFiles.value();
		for (int i = 0; i < (int)g_NoOfPredProbes; i++) {
			g_Predfiles[i] = new char[255];
			strncpy(g_Predfiles[i], predfiles[i].c_str(), 254);
			g_Predfiles[i][254] = '\0';
		}
		{
			std::string pdir = cfg_SimulationPredResultsDir.value();
			if (pdir.empty()) pdir = std::filesystem::current_path().string();
			strncpy(g_PredResultsDir, pdir.c_str(), 254);
			g_PredResultsDir[254] = '\0';
		}
	}
	switch (g_Species) {
		case TOP_NoSpecies:    cout << "Running Landscape only, animal species not selected" << endl; break;
		case TOP_Skylark:      cout << "Running Skylarks" << endl; break;
		case TOP_Vole:         cout << "Running Voles" << endl; break;
		case TOP_Erigone:      cout << "Running Erigone" << endl; break;
		case TOP_Bembidion:    cout << "Running Bembidon" << endl; break;
		case TOP_PoecilusCupreus: cout << "Running Poecilus" << endl; break;
		case TOP_Hare:         cout << "Running Hares" << endl; break;
		case TOP_Partridge:    cout << "Running Partridges" << endl; break;
		case TOP_Goose:        cout << "Running Goose Management" << endl; break;
		case TOP_RoeDeer:      cout << "Running Roe Deer" << endl; break;
		case TOP_Rabbit:       cout << "Running Rabbits" << endl; break;
		case TOP_Newt:         cout << "Running Newts" << endl; break;
		case TOP_Osmia:        cout << "Running Osmia" << endl; break;
		case TOP_ApisRAM:      cout << "Running Honey Bee" << endl; break;
		case TOP_Oedothorax:   cout << "Running Oedothorax" << endl; break;
		case TOP_Aphid:        cout << "Running Aphid" << endl; break;
		case TOP_Ladybird:     cout << "Running Ladybird" << endl; break;
		case TOP_Collembola:    cout << "Running Collembola" << endl; break;
		default:               cout << "Running unknown species " << g_Species << endl; break;
	}

	g_init_random_seed_fnc();

	g_date = CreateCalendar();
	cout << "Created Calendar Object" << endl;

	g_weather = CreateWeather();
	cout << "Created Weather Object " << endl;

	g_letype = CreateLETypeClass();
	cout << "Created LE_TypeClass Object" << endl;

	g_crops = CreatePlantGrowthData();
	cout << "Created PlantGrowthData Object " << endl;

	g_nectarpollen = CreateFlowerResourceData();
	cout << "Created FlowerResourceData Object" << endl;
	cout << "Creating Landscape Object ..." << endl;

	g_ALandscape = new Landscape();
	cout << "Landscape Object Done" << endl;

	/* Now latitude and longitude given, or using DK as default. Calculate daylength */
	g_date->CreateDaylength(g_ALandscape->SupplyLatitude(), g_ALandscape->SupplyLongitude(), g_ALandscape->SupplyTimezone());

    if (l_pest_enable_pesticide_engine.value()) {
	    g_ALandscape->InitPesticideEngine();
	    // With the engine on, a spray is recorded as a product treatment and handed to the engine; the simple
	    // effects of the spray event (the fixed mortality of beetles and spiders after an insecticide, the
	    // reduction of field insects and of weeds) are not applied. In the default build only Osmia bicornis
	    // responds to the residues, so for any other species the sprays then have no effect at all.
	    if (g_Species != TOP_Osmia && g_Species != TOP_NoSpecies) {
		    const char* msg = "PEST_ENABLE_PESTICIDE_ENGINE is true, but in the default build only Osmia bicornis "
			    "responds to pesticide residues. For this species the sprays now have no effect: the simple "
			    "responses to the spray event are switched off with the engine on. See README.md, section Pesticides.";
		    g_msg->Warn(WARN_FILE, msg, "");
		    cerr << "Warning: " << msg << endl;
	    }
    }

	g_ALandscape->SetThePopManagerList(&g_PopulationManagerList);
	RunSetup::UseSpeciesThreads();
	if (!CreatePopulationManager())
		return false;
	else if (g_Species != -1) {
		cout << "Population Manager Created" << endl; // Now got to get the probe files read in
	}
	/* Landscape module is still operating with raw pointers (therefore we give the reference to g_PopulationManagerList):
     * this will be changed in the next stage of operation
     * However the pointers inside the g_PopulationManagerList are smart, this is not a problem, since all reference operations on the
     * smart pointers are the same as on the raw ones
     * */

	RunSetup::UseLandscapeThreads();
	g_ALandscape->RunHiddenYear();
	SetOutputFiles();
	// Ready to go
	RunTheSim();
	CloseDownSim();

	return 0;
}
//------------------------------------------------------------------------------

bool CreatePopulationManager()
{
	// SET UP THE ANIMAL POPULATION
	// THE LANDSCAPE MUST BE SETUP BEFORE THE CALL HERE
	// Managers run in the same simulation besides the main species (joint prey-link run)
	std::vector<std::shared_ptr<Population_Manager_Base>> extra_managers;

	if (g_Species == TOP_NoSpecies) {
		g_AManager = std::make_shared<None_Population_Manager>(g_ALandscape);
		// Do not set in g_PopulationManagerList
	} else if (g_Species == TOP_Skylark) {
		g_AManager = std::make_shared<Skylark_Population_Manager>(g_ALandscape);
		g_PopulationManagerList.SetPopulation(g_AManager, TOP_Skylark);
		std::static_pointer_cast<Skylark_Population_Manager>(g_AManager)->OpenTheBreedingPairsProbe();
		std::static_pointer_cast<Skylark_Population_Manager>(g_AManager)->OpenTheBreedingSuccessProbe();
		std::static_pointer_cast<Skylark_Population_Manager>(g_AManager)->OpenTheFledgelingProbe();
	} else if (g_Species == TOP_Vole) {
		g_AManager = std::make_shared<Vole_Population_Manager>(g_ALandscape);
		g_PopulationManagerList.SetPopulation(g_AManager, TOP_Vole);
		g_PredatorManager = std::make_shared<TPredator_Population_Manager>(g_ALandscape, static_cast<Vole_Population_Manager*>(g_AManager.get()));
		g_PredatorManager->SetNoProbesAndSpeciesSpecificFunctions(g_NoOfPredProbes);
		g_PopulationManagerList.SetPopulation(g_PredatorManager, TOP_Predators);
	} else if (g_Species == TOP_Erigone) {
		g_AManager = std::make_shared<Erigone_Population_Manager>(g_ALandscape);
		g_PopulationManagerList.SetPopulation(g_AManager, TOP_Erigone);
		// Joint run for the Collembola prey link: Erigone stays the main species, so the landscape
		// keeps calculating the insect biomass its food assessment needs.
		if (cfg_CollembolaPreyOn.value() && cfg_CollembolaPreyWithBembidion.value()) {
			auto bm = std::make_shared<Bembidion_Population_Manager>(g_ALandscape);
			g_PopulationManagerList.SetPopulation(bm, TOP_Bembidion);
			extra_managers.push_back(bm);
		}

	} else if (g_Species == TOP_Bembidion) {
		g_AManager = std::make_shared<Bembidion_Population_Manager>(g_ALandscape);
		g_PopulationManagerList.SetPopulation(g_AManager, TOP_Bembidion);
		if (cfg_CollembolaPreyWithBembidion.value())
			g_msg->Warn(WARN_FILE, "COLLEMBOLA_PREY_WITH_BEMBIDION is for Erigone runs; ignored in a Bembidion run", "");

	} else if (g_Species == TOP_Hare) { // Hare
		g_AManager = std::make_shared<THare_Population_Manager>(g_ALandscape);
		g_PopulationManagerList.SetPopulation(g_AManager, TOP_Hare);

	} else if (g_Species == TOP_Osmia) {
		g_AManager = std::make_shared<Osmia_Population_Manager>(g_ALandscape);
		g_PopulationManagerList.SetPopulation(g_AManager, TOP_Osmia);
	} else if (g_Species == TOP_Collembola) {
		g_AManager = std::make_shared<Collembola_Population_Manager>(g_ALandscape);
		g_PopulationManagerList.SetPopulation(g_AManager, TOP_Collembola);
	}


	else {
		g_msg->Warn("Population_Manager::CreatePopulationManager()  Unknown species number> ", int(g_Species));
		exit(1);
	}

	// Collembola prey link: run a Collembola population alongside Erigone and/or Bembidion and let
	// them read it (one way; see Collembola/CollembolaPreyLink.h).
	if (cfg_CollembolaPreyOn.value()) {
		if (g_Species == TOP_Erigone || g_Species == TOP_Bembidion) {
			auto cm = std::make_shared<Collembola_Population_Manager>(g_ALandscape);
			g_PopulationManagerList.SetPopulation(cm, TOP_Collembola);
			CollembolaPreyLink::SetSource(cm.get());
			extra_managers.push_back(cm);
			cout << "Collembola prey link on: Collembola run alongside the predator(s)" << endl;
		}
		else
			g_msg->Warn(WARN_FILE, "COLLEMBOLA_PREY_ON needs SIMULATION_SPECIES Erigone or Bembidion; ignored", "");
	}

	g_AManager->SetNoProbesAndSpeciesSpecificFunctions(g_NoProbes);
	for (auto& m : extra_managers) m->SetNoProbesAndSpeciesSpecificFunctions(g_NoProbes);
	// With more than one species the old fixed probe names (AOR_x.txt, Probe_x.res for every
	// manager) would make all of them write the same files; prefix each with its species instead.
	if (!extra_managers.empty() && cfg_OldProbeNames.value()) {
		cfg_OldProbeNames.set(false);
		cout << "Joint run: OLDSTYLEPROBENAMES set to false, probe files are prefixed with the species name" << endl;
	}
#ifdef __FLOWERTESTING
	g_ALandscape->SetSpeciesFunctions(TOP_ApisRAM);
#endif
	return true;
}
//---------------------
void SetOutputFiles()
{
	const string resultsDir = g_ResultsDir;
	if (cfg_OldProbeNames.value()) {
		for (int i = 0; i < TOP_foobar; i++) {
			auto PM = g_PopulationManagerList.GetPopulation_smart(i);
			if (PM != nullptr) {
				if (cfg_AorOutput_used.value()) {
					PM->OpenTheAOROutputProbe(resultsDir + cfg_AORProbeName.value());
				}
				GetProbeInput_ini(PM, cfg_ProbeName.value());
			}
		}
	} else {
		for (int i = 0; i < TOP_foobar; i++) {
			auto PM = g_PopulationManagerList.GetPopulation_smart(i);
			if (PM != nullptr) {
				if (cfg_AorOutput_used.value()) {
					PM->OpenTheAOROutputProbe(resultsDir + PM->SupplySimulationName() + "_" + cfg_AORProbeName.value());
				}
				GetProbeInput_ini(PM, PM->SupplySimulationName() + "_" + cfg_ProbeName.value());
			}
		}
	}
}
//------------------------------------------------------------------------------
void GetProbeInput_ini(std::shared_ptr<Population_Manager_Base> p_PM, std::string ProbeName)
{
	ofstream* AFile = NULL;

	string NoProbes_String;


	NoProbes_String.append(g_ResultsDir);

	for (int NProbes = 0; NProbes < g_NoProbes; NProbes++) {
		// Must read the probe from a file
		p_PM->TheProbe[NProbes] = new Probe_Data;
		p_PM->ProbeFileInput((char*)g_files[NProbes], NProbes);


		NoProbes_String.append(ProbeName);
		if (NProbes == 0) {
			AFile = p_PM->TheProbe[NProbes]->OpenFile(NoProbes_String);
			if (!AFile) {
				g_msg->Warn("BatchALMSS - cannot open Probe File", "");
				exit(1);
			}
		} else
			p_PM->TheProbe[NProbes]->SetFile(AFile);
	}
	if (p_PM->SupplySimulationName() == "Vole Predator") {
		for (int NProbes = 0; NProbes < (int)g_NoOfPredProbes; NProbes++) {
			g_PredatorManager->TheProbe[NProbes] = new Probe_Data;
			g_PredatorManager->ProbeFileInput((char*)g_Predfiles[NProbes], NProbes);
			string nme = g_ResultsDir;
			nme.append("PredProbe");
			nme.append(to_string(NProbes + 1));
			nme.append(".res");
			//      strcpy( Nme, g_PredResultsDir );
			if (NProbes == 0) {
				AFile = g_PredatorManager->TheProbe[NProbes]->OpenFile(nme);
				if (!AFile) {
					g_ALandscape->Warn("BatchALMSS - cannot open Probe File", nme);
					exit(1);
				}
			} else
				g_PredatorManager->TheProbe[NProbes]->SetFile(AFile);
		}
	}
}

//-----------------------------------------------------------------------------
void CloseDownSim()
{
	LockProfile::Report();   // no-op unless -DLOCK_PROFILE
	PhaseTiming::Report();   // no-op unless -DPHASE_TIMING
	if (g_AManager) {
		g_ALandscape->SimulationClosingActions();
		// Close the probe file
		if (g_AManager->TheProbe[0] != NULL)
			g_AManager->TheProbe[0]->CloseFile();
		// delete all probes
		for (int i = 0; i < g_NoProbes; i++)
			delete g_AManager->TheProbe[i];
	}
	/*
	 * the following delete statements will all be removed once we move to smart pointers entirely
	 * For now, we can remove the tests, since removing a null pointer has no effect
	 * */

	delete g_ALandscape;
	delete g_msg;
	delete g_crops;
	delete g_letype;
	delete g_weather;
	delete g_date;
	delete g_nectarpollen;

	for (int NProbes = 0; NProbes < g_NoProbes; NProbes++) {
		delete[] g_files[NProbes];
	}
	for (int NProbes = 0; NProbes < (int)g_NoOfPredProbes; NProbes++) {
		delete[] g_Predfiles[NProbes];
	}
}

//------------------------------------------------------------------------------

void RunTheSim()
{
	for (int i = 0; i < g_torun; i++) {
		RunSetup::UseLandscapeThreads();
		g_ALandscape->TurnTheWorld();
		RunSetup::UseSpeciesThreads();
		// Update the Date
		g_time++;
		int day = g_ALandscape->SupplyDayInMonth();
		int month = g_ALandscape->SupplyMonth();

		if ((day == 1) && (month == 1)) {
			g_Year++;
			cout << "Year; " << g_Year << '\n';
		}
		cout << g_time << '\n';

		// The vole predators (g_PredatorManager) are run with the other managers in g_PopulationManagerList below, after
		// the voles, as in the GUI. Until 2026-11 they were also run here, i.e. twice a day.
		//       if (g_Species== TOP_Ladybird) g_PopulationManagerList.GetPopulation(TOP_AphidsD)->Run(1);
		if ((g_Species == TOP_Goose) || (g_Species == TOP_RoeDeer) || (g_Species == TOP_ApisRAM)) {
			for (int tenmin = 0; tenmin < 144; tenmin++) {
				for (int p = 0; p < TOP_foobar; p++) {
					int popu_num = g_PopulationManagerList.GetPopulationManagerNum(p);
					if (popu_num < 1)
						continue;
					// Each manager in turn (was GetPopulation(p), i.e. manager 0 popu_num times). Several colonies
					// take turns within the 10 minutes, so the order is shuffled each time: no colony always meets
					// the refilled flowers first. One manager draws nothing (same random stream as before).
					std::vector<int> order(popu_num);
					std::iota(order.begin(), order.end(), 0);
					if (g_get_rng_mode_fnc() == 1) {
						// G_RNG_MODE 1: the order is keyed by (species, day, 10-minute step), so it does not depend
						// on how many numbers other code took from the thread generator
						KeyedStream order_stream(RngDomain::AnimalOrder, (static_cast<uint64_t>(p) << 16) | 0xFFFEu, g_rng_step_fnc(), static_cast<uint32_t>(tenmin));
						for (int k = popu_num - 1; k > 0; k--) std::swap(order[k], order[order_stream.below(k + 1)]);
					}
					else for (int k = popu_num - 1; k > 0; k--) std::swap(order[k], order[g_random_fnc(k + 1)]);
					for (int i : order) {
						if (g_PopulationManagerList.GetPopulation(p, i) != nullptr) {
							g_PopulationManagerList.GetPopulation(p, i)->SetStepCounterInADay(tenmin);
							g_PopulationManagerList.GetPopulation(p, i)->IncreaseStepCounterInAnHour();
							g_PopulationManagerList.GetPopulation(p, i)->Run(1);
						}
					}
				}

				if (g_date->TickMinute10())
					g_date->TickHour();
			}
		} else {
			for (int p = 0; p < TOP_foobar; p++) {
				int popu_num = g_PopulationManagerList.GetPopulationManagerNum(p);
				if (popu_num < 1)
					continue;
				for (int i = 0; i < popu_num; i++) {
					if (g_PopulationManagerList.GetPopulation(p, i) != nullptr) {
						g_PopulationManagerList.GetPopulation(p, i)->Run(1);
					}
				}
			}
		}
		//for 1 day-time step, always 0
		g_AManager->SetStepCounterInADay(0);
		for (int i = 1; i < g_PopulationManagerList.GetPopulationManagerNum(TOP_ApisRAM); i++)
			g_PopulationManagerList.GetPopulation(TOP_ApisRAM, i)->SetStepCounterInADay(0); // other colonies too
		if (g_Species != TOP_Aphid && g_Species != TOP_Collembola) {
			char str[255];
			strcpy(str, g_AManager->SpeciesSpecificReporting(g_Species, g_time));
		}
		g_ALandscape->DumpVegAreaData(g_time);

	}
}
//---------------------------------------------------------------------------

Landscape* CreateLandscape()
{
	g_ALandscape = new Landscape();
	return g_ALandscape;
}
//---------------------------------------------------------------------------
