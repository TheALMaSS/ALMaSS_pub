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
/**
\file
\brief
<B>PopulationManager.cpp This is the code file for the population manager and associated classes</B> \n
*/
/**
\file
 by Chris J. Topping and Xiaodong Duan\n
 Version of Feb. 2024 \n
 All rights reserved. \n
 \n
*/
//---------------------------------------------------------------------------
//
#include "phase_timing.h"
#include "lock_profile.h"
#include <vector>
#include <algorithm>
#include <fstream>
#include <string>
#include <numeric>
#include <random>

#include "../Landscape/ls.h"
#include "../BatchALMaSS/PopulationManager.h"
#include "AOR_Probe.h"

using namespace std;

//------------------------------------------------------------------------------

// Set static defaults
int TAnimal::m_SimulationWidth = 0;
int TAnimal::m_SimulationHeight = 0;
int TAnimal::m_DayInYear = 0;
double TAnimal::m_TemperatureToday = 0.0;
Landscape* TAnimal::m_OurLandscape = nullptr;

// Configuration parameters
CfgInt cfg_ProbeMaxAreas("PROBE_MAX_AREAS", CFG_CUSTOM, 10, 1, 16);
CfgInt cfg_ProbeTargetTypesNo("PROBE_TARGET_TYPES_NO", CFG_CUSTOM, 10, 1, 16);

static CfgStr cfg_RipleysOutput_filename("G_RIPLEYSOUTPUT_FILENAME", CFG_CUSTOM, "RipleysOutput.txt");
static CfgStr cfg_ReallyBigOutput_filename("G_REALLYBIGOUTPUT_FILENAME", CFG_CUSTOM, "ReallyBigOutput.txt");
CfgBool cfg_RipleysOutputMonthly_used("G_RIPLEYSOUTPUTMONTHLY_USED", CFG_CUSTOM, false);
CfgBool cfg_CfgRipleysOutputUsed("G_RIPLEYSOUTPUT_USED", CFG_CUSTOM, false);
CfgBool cfg_AorOutput_used("G_AOROUTPUT_USED", CFG_CUSTOM, false);
/** G_RNG_MODE 1 only: replace the daily keyed rotation of animal lists by a full keyed shuffle (much slower; see KeyedOrderAction) */
CfgBool cfg_RngFullShuffle("G_RNG_FULL_SHUFFLE", CFG_CUSTOM, false);
/** G_RNG_MODE 1 only: rotate the animal lists each day (default). false = no rotation or shuffle, as mode 0 does with
    several threads; used to tell order effects from random-number effects. Lists whose
    BeforeStepAction is a sort (1, 2) are still sorted, which mode 0 does only with one thread. G_RNG_FULL_SHUFFLE true wins.
    Species stepped several times a day (ApisRAM, RoeDeer, Goose: 144 Run calls) rotate by the same keyed amount at each
    call, because the key is the day. */
CfgBool cfg_RngRotate("G_RNG_ROTATE", CFG_CUSTOM, true);
CfgBool cfg_ReallyBigOutputUsed("G_REALLYBIGOUTPUT_USED", CFG_CUSTOM, false);
CfgBool cfg_Fixed_random_sequence("G_FIXEDRANDOMSEQUENCE", CFG_CUSTOM, false);
CfgInt cfg_AorOutput_interval("G_AORSOUTPUT_INTERVAL", CFG_CUSTOM, 1);
CfgInt cfg_AorOutput_day("G_AOROUTPUT_DAY", CFG_CUSTOM, 60);
CfgInt cfg_AorOutputFirstYear("G_AOROUTPUT_FIRSTYEAR", CFG_CUSTOM, 1);
CfgInt cfg_RipleysOutput_interval("G_RIPLEYSOUTPUT_INTERVAL", CFG_CUSTOM, 1);
CfgInt cfg_RipleysOutput_day("G_RIPLEYSOUTPUT_DAY", CFG_CUSTOM, 60);
CfgInt cfg_RipleysOutputFirstYear("G_RIPLEYSOUTPUT_FIRSTYEAR", CFG_CUSTOM, 1);
CfgInt cfg_ReallyBigOutput_interval("G_REALLYBIGOUTPUT_INTERVAL", CFG_CUSTOM, 1);
CfgInt cfg_ReallyBigOutput_day1("G_REALLYBIGOUTPUT_DAY_ONE", CFG_CUSTOM, 1);
CfgInt cfg_ReallyBigOutput_day2("G_REALLYBIGOUTPUT_DAY_TWO", CFG_CUSTOM, 91);
CfgInt cfg_ReallyBigOutput_day3("G_REALLYBIGOUTPUT_DAY_THREE", CFG_CUSTOM, 182);
CfgInt cfg_ReallyBigOutput_day4("G_REALLYBIGOUTPUT_DAY_FOUR", CFG_CUSTOM, 274);
CfgInt cfg_ReallyBigOutputFirstYear("G_REALLYBIGOUTPUT_FIRSTYEAR", CFG_CUSTOM, 1);
CfgInt cfg_FixedRandomSeed("G_FIXEDRANDOMSEED", CFG_CUSTOM, 0);

// Catastrophe config variables
CfgInt cfg_CatastropheEventStartYear("PM_CATASTROPHEEVENTSTARTYEAR", CFG_CUSTOM, 999999);
// this means unless this is altered it events will not happen
CfgInt cfg_PmEventfrequency("PM_EVENTFREQUENCY", CFG_CUSTOM, 999999); // every X years
CfgInt cfg_PmEventday("PM_EVENTDAY", CFG_CUSTOM, March); // default 1st March
CfgInt cfg_PmEventsize("PM_EVENTSIZE", CFG_CUSTOM, 100); // The percentage change in population size, 100=no change
static CfgInt cfg_DayInMonth("PRB_DAYINMONTH", CFG_CUSTOM, 1);

/** \brief The size to create the map guard.*/
CfgInt cfg_MapGuardCellSize("MAP_GUARD_CELL_SIZE", CFG_CUSTOM, 20);

extern thread_local std::mt19937 g_generator;
char g_Str[255];
extern CfgBool cfg_AOR_Population_Spatial_Distribution_On;
TTypesOfPopulation g_Species;

/** \This is the global variable to store the number of threads*/
#ifdef _OPENMP
int g_thread_count = omp_get_max_threads();
#else
int g_thread_count = 1;
#endif


//---------------------------------------------------------------------------
//                        Population Manager
//---------------------------------------------------------------------------
//---------------------------------------------------------------------------
void Probe_Data::CloseFile() const {
	if (m_MyFile != nullptr)
	{
		if (m_MyFile->is_open()) m_MyFile->close();
		delete m_MyFile;
	}
};

/**
\brief
Function to compare to TAnimal's m_Location_x
*/
class CompareX {
public:
	bool operator()(TAnimal* & A1, TAnimal* & A2) const {
		return A1->Supply_m_Location_x() < A2->Supply_m_Location_x();
	}
};

class CompareY {
public:
	bool operator()(TAnimal*& A1, TAnimal*& A2) const { return A1->Supply_m_Location_y() < A2->Supply_m_Location_y(); }
};

/**
\brief
Function to compare to TAnimal's m_CurrentStateNo to anything but -1
*/
class CompareStateAlive {
public:
	bool operator()(TAnimal* & A1) const { return A1->GetCurrentStateNo() != -1; }
};

/**
\brief
Function to compare to TAnimal's Current behavioural state
*/
/**
NB WhatState must be reimplemented by all descendents of TAnimal that use this functionality (not all do)
*/
class CompareState {
public:
	bool operator()(TAnimal* & A1, TAnimal* & A2) const { return A1->WhatState() < A2->WhatState(); }
};

/**
\brief
Function to compare to TAnimal's m_CurrentStateNo
*/
class CompareStateR {
public:
	bool operator()(TAnimal*& A1, TAnimal*& A2) const { return A1->GetCurrentStateNo() > A2->GetCurrentStateNo(); }
};

/**
\brief
Function to compare to TAnimal's m_CurrentStateNo to -1
*/
class CompareStateDead {
public:
	bool operator()(TAnimal* A1) const { return A1->GetCurrentStateNo() == -1; }
};

//---------------------------------------------------------------------------
/**
Constructor for the Population_Manager_Base class
*/
Population_Manager_Base::Population_Manager_Base(Landscape* L) {
	// Keep a pointer to the landscape this population is in
	m_TheLandscape = L;
	// Set the simulation bounds
	SimH = m_TheLandscape->SupplySimAreaHeight();
	SimW = m_TheLandscape->SupplySimAreaWidth();
	SimHH = m_TheLandscape->SupplySimAreaHeight() / 2;
	SimWH = m_TheLandscape->SupplySimAreaWidth() / 2;
	TAnimal::SetSimulationHeight(SimH);
	TAnimal::SetSimulationWidth(SimW);
	TAnimal::SetOurLandscape(L);
}
//---------------------------------------------------------------------------

/**
Constructor for the Population_Manager class
*/
Population_Manager::Population_Manager(Landscape* a_l_ptr, int a_numberLifeStages) : Population_Manager_Base(a_l_ptr) {
	// create N empty arrays
	TheSubArraysIterators.resize(a_numberLifeStages);
	TheSubArrayPreviousIndex.resize(a_numberLifeStages);
	TheSubArrayThreadIndex.resize(a_numberLifeStages);
	TheSubArrays.resize(a_numberLifeStages);
	TheSubArraysSizes.resize(a_numberLifeStages);
	m_LifeStageOrderVec.resize(a_numberLifeStages);
	for (int i = 0; i < a_numberLifeStages; i++)
	{
		TheSubArrayPreviousIndex[i] = -1;
		TheSubArrayThreadIndex[i] = -1;
		TheSubArrays[i].resize(g_thread_count);
		TheSubArraysSizes[i].resize(g_thread_count);
		for (int j = 0; j < g_thread_count; j++){ 
			TheSubArrays[i][j] = new forward_list<TAnimal*>;
			TheSubArraysSizes[i][j] = 0;
		}
		m_LifeStageOrderVec[i] = i;
	}
	m_rng_parallel_count.assign(g_thread_count, { 0xFFFFFFFFu, 0 });

	m_not_finished_flag_vec.resize(a_numberLifeStages);
	for (int i = 0; i < a_numberLifeStages; i++)
	{
		m_not_finished_flag_vec[i].resize(g_thread_count);
		std::fill(m_not_finished_flag_vec[i].begin(), m_not_finished_flag_vec[i].end(), true);
	}

	BeforeStepActions.resize(a_numberLifeStages);
	m_LiveArraySize = new unsigned[a_numberLifeStages];
	for (int i = 0; i < a_numberLifeStages; i++)
	{
		// Set default BeforeStepActions
		BeforeStepActions[i] = 0;
		m_ListNames[i] = "Unknown";
		m_LiveArraySize[i] = 0;
	}
	// modify this if they need to in descendent classes
	StateNamesLength = 0; // initialise this variable.
	LamdaClear();
#ifdef __LAMBDA_RECORD
    ofstream fout("LambdaGridOuput.txt", ios_base::out);  // open for writing
    fout.close();
    LamdaClear();
#endif
	if (cfg_RipleysOutputMonthly_used.value()) { OpenTheMonthlyRipleysOutputProbe(); }
	// Ensure the GUI pointer is NULL in case we are not in GUI mode
	m_SeasonNumber = 0; // Ensure that we start in season number 0. Season number is incremented at day in year 183

	//initialise map guard thing
	if(g_Species == TTypesOfPopulation::TOP_ApisRAM){
		cfg_MapGuardCellSize.set(1);
	}
	// Osmia: a finer guard cell scales far better (bees cluster; the coarse 20x20 lock serialises them).
	// Measured ~4.5x faster at size 2 vs the generic default of 20, behaviour-neutral. Apply the Osmia
	// default only when MAP_GUARD_CELL_SIZE is still at the compiled default (20) -- i.e. the user hasn't
	// chosen another value. (Edge case: a user who explicitly writes "= 20" for an Osmia run also gets 2;
	// that is harmless -- 2 is just faster and behaviour-neutral -- and the config system does not record
	// per-key "was set in file" for plain int reads, so value-equality is the reliable signal here.)
	else if(g_Species == TTypesOfPopulation::TOP_Osmia && cfg_MapGuardCellSize.value() == 20){
		cfg_MapGuardCellSize.set(2);
	}
	m_guard_cell_size = cfg_MapGuardCellSize.value();
	m_guard_cell_height_num = SimH / m_guard_cell_size;
	m_guard_cell_width_num = SimW / m_guard_cell_size;


	// Flat, contiguous grid of guard locks (row-major y*width+x). One resize, no per-cell heap alloc.
	m_MapGuard.resize((size_t)m_guard_cell_height_num * m_guard_cell_width_num);
	for(size_t i = 0; i < m_MapGuard.size(); i++){
		omp_init_nest_lock(&m_MapGuard[i]);
	}

	m_is_paralleled = false; //by default it is not paralleled
	m_max_step_in_a_day = 0; //by default it is 0 for species using day as time step
	m_step_counter_in_an_hour = -1; //by default it is -1 for species10 mins as time step
	m_hour_in_a_day = 0;
}
//---------------------------------------------------------------------------

/**
Destructor for the Population_Manager class
*/
Population_Manager::~Population_Manager(void) {
	// clean-up // no need to delete members of the array
	if (cfg_CfgRipleysOutputUsed.value()) { CloseTheRipleysOutputProbe(); }
	if (cfg_RipleysOutputMonthly_used.value()) { CloseTheMonthlyRipleysOutputProbe(); }
	if (cfg_ReallyBigOutputUsed.value()) { CloseTheReallyBigOutputProbe(); }
	if (cfg_AorOutput_used.value()) delete m_AOR_Probe;
	for (int i = 0; i < TheSubArrays.size(); i++)
	{
		for (int j = 0; j < TheSubArrays[i].size(); j++){
			for (auto it = TheSubArrays[i][j]->begin(); it != TheSubArrays[i][j]->end(); ++it){
				if(*it != nullptr)
					delete *it;
			}
			if(TheSubArrays[i][j] != nullptr)
				delete TheSubArrays[i][j];
		}
	}


	for(size_t i = 0; i < m_MapGuard.size(); i++){
		omp_destroy_nest_lock(&m_MapGuard[i]);
	}
	m_MapGuard.clear();

	delete [] m_LiveArraySize;
}

void Population_Manager::SetNoProbesAndSpeciesSpecificFunctions(int a_pn) {
	// This function relies on the fact that g_Species has been set already
	m_NoProbes = a_pn;
	m_TheLandscape->SetSpeciesFunctions(g_Species);
}

void Population_Manager::OpenTheAOROutputProbe(const string& a_AORFilename) {
	m_AORProbeFileName = a_AORFilename;
	m_AOR_Probe = new AOR_Probe(this, m_TheLandscape, a_AORFilename);
}
//-----------------------------------------------------------------------------

/**
Debug function used to log whatever is needed - this is just a place to write whatever is needed at the time - so contents vary
*/
void Population_Manager::LOG(const char* fname) {
	FILE* PFile = fopen(fname, "w");
	if (!PFile)
	{
		m_TheLandscape->Warn("PopulationManager::LOG - Could not open file ", fname);
		exit(1);
	}
	AnimalPosition AP;
	for (unsigned listindex = 0; listindex < TheSubArrays.size(); listindex++)
	{
#ifndef __BCB__
		fprintf(PFile, "%s :\n", m_ListNames[listindex]);
#else
    fprintf( PFile, "%s :\n", m_ListNames[ listindex ].c_str() );
#endif
		for (unsigned j = 0; j < m_LiveArraySize[listindex]; j++)
		{
			AP = SupplyAnimalPtr(listindex, j)->SupplyPosition();
			fprintf(PFile, "%i %i %i\n", j, AP.m_x, AP.m_y);
		}
	}
	fclose(PFile);
}

//-----------------------------------------------------------------------------

/**
Can be used in descendent classes
*/
void Population_Manager::DoFirst() {
}

//---------------------------------------------------------------------------

/**
Can be used in descendent classes
*/
void Population_Manager::DoBefore() {
}

//---------------------------------------------------------------------------

/**
This is the main scheduling method for the population manager. \n
Note the structure of Shuffle_or_Sort(), DoFirst(), BeginStep, DoBefore(), Step looping until all are finished, DoAfter(), EndStep, DoLast(). \n
*/
void Population_Manager::Run(int NoTSteps) {
	/**
	Can do multiple time-steps here inside one landscape time-step (a day). This is used in the roe deer model to provide 10 minute behavioural time-steps.
	*/
	for (int t_steps = 0; t_steps < NoTSteps; t_steps++)
	{
		const unsigned size1 = SupplyListIndexSize();
		/**
		* It is necessary to remove any dead animals before the timestep starts. It is possible that animals are killed after their population manager Run method has been executed.
		* This is the case with geese and hunters. Checking death first prevents this becomming a problem.
		*/
		//this is not needed as the dead animals are removed after they are dead XD
		//for (unsigned listindex = 0; listindex < size1; listindex++)
		//{
			// Must check each object in the list for m_CurrentStateNo==-1
		//	m_LiveArraySize[listindex] = PartitionLiveDead(listindex);
		//}


		// G_RNG_MODE 1: decide today's ordering for each list (see KeyedOrderAction). A rotation is done inside the
		// step-done reset pass below, which visits every animal anyway, so it costs almost nothing.
		const bool rng_mode1 = (g_get_rng_mode_fnc() == 1);
		std::vector<int> order_action(size1, 3);
		if (rng_mode1)
			for (unsigned listindex = 0; listindex < size1; listindex++)
				order_action[listindex] = KeyedOrderAction(listindex); // not gated on m_LiveArraySize: some managers never update it

		// begin step actions ...
		// set all stepdone to false.... is this really necessary??
		for (int listindex = 0; listindex < size1; listindex++)
		{
			#pragma omp parallel
			{
			int thread_id = omp_get_thread_num();
			if (rng_mode1 && order_action[listindex] == 0) {
				// Reset plus keyed rotation: the list starts at a random position k today and wraps around, so every
				// animal is equally likely to go first, while memory is still visited in the same sequence.
				std::forward_list<TAnimal*>* list = TheSubArrays[listindex][thread_id];
				const uint64_t order_entity = RngListEntity(listindex);
				const int n = TheSubArraysSizes[listindex][thread_id];
				int k = (n > 1) ? KeyedStream(RngDomain::AnimalOrder, order_entity, g_rng_step_fnc(), static_cast<uint32_t>(thread_id)).below(n) : 0;
				auto it_k = list->end();
				auto tail = list->before_begin();
				int i = 0;
				for (auto it = list->begin(); it != list->end(); ++it, ++i) {
					(*it)->SetStepDone(false);
					if (i == k) it_k = it;
					tail = it;
				}
				if (i != n) {
					// The cached size is stale (some managers, e.g. Partridge, Rabbit, Hunters, never update it): draw k from
					// the true length and find that node with a second walk. Managers with correct sizes never get here.
					k = (i > 1) ? KeyedStream(RngDomain::AnimalOrder, order_entity, g_rng_step_fnc(), static_cast<uint32_t>(thread_id)).below(i) : 0;
					it_k = list->begin();
					for (int j = 0; j < k; ++j) ++it_k;
				}
				// Move [begin, k) behind the last animal (no-op for k == 0).
				if (k > 0) list->splice_after(tail, *list, list->before_begin(), it_k);
			}
			else {
				for(auto it = TheSubArrays[listindex][thread_id]->begin(); it != TheSubArrays[listindex][thread_id]->end(); ++it){
					(*it)->SetStepDone(false);
				}
			}
			}
		}
		if (rng_mode1) {
			// Sorting, and the full shuffle if G_RNG_FULL_SHUFFLE asks for it; rotations were done above.
			for (unsigned listindex = 0; listindex < size1; listindex++)
			{
				switch (order_action[listindex]) {
				case 1: SortX(listindex); break;
				case 2: SortY(listindex); break;
				case 4: KeyedShuffle(listindex); break;
				default: break;
				}
			}
		}
		//Only do this when single thread is used
		else if(g_thread_count<=1){
			for (unsigned listindex = 0; listindex < size1; listindex++)
			{
				// Call the Shuffle/Sort procedures
				if(m_LiveArraySize[listindex] > 1)
					Shuffle_or_Sort(listindex);
			}
		}

		//Rest the fast read support variables for supply animal ptr
		for (unsigned listindex = 0; listindex < size1; listindex++)
		{
			TheSubArrayPreviousIndex[listindex] = 0;
			TheSubArrayThreadIndex[listindex] = 0;
			TheSubArraysIterators[listindex] = TheSubArrays[listindex][0]->begin();

			//let's find the first non-empty subarray
			for (int j = 0; j < TheSubArraysSizes[listindex].size(); j++){
				if(TheSubArraysSizes[listindex][j] > 0){
					TheSubArrayThreadIndex[listindex] = j;
					TheSubArraysIterators[listindex] = TheSubArrays[listindex][j]->begin();
					break;
				}
			}
		}

		const int day = m_TheLandscape->SupplyDayInYear();
		const int year = m_TheLandscape->SupplyYearNumber();

		// Set the static variables for TAnimal (speed optimisation)
		TAnimal::SetDayInYear(day);
		TAnimal::SetTempToday(m_TheLandscape->SupplyTemp());
		RunStepMethods();
		
		// Need to check if Ripleys Statistic needs to be saved
		if (cfg_CfgRipleysOutputUsed.value())
		{
			const int Year = m_TheLandscape->SupplyYearNumber();
			if (Year >= cfg_RipleysOutputFirstYear.value())
			{
				if (Year % cfg_RipleysOutput_interval.value() == 0)
				{
					if (cfg_RipleysOutput_day.value() == day)
					{
						TheRipleysOutputProbe(RipleysOutputPrb); // Do the Ripley Probe
					}
				}
			}
		}
		// Need to check if AOR output needs to be saved
		if (cfg_AorOutput_used.value())
		{
			if (year >= cfg_AorOutputFirstYear.value())
			{
				if (year % cfg_AorOutput_interval.value() == 0)
				{
					if(cfg_AOR_Population_Spatial_Distribution_On.value()){ // store the distribution of the population
						if (cfg_AorOutput_day.value() == day){ m_AOR_Probe->SetAOR(true); }
						else { m_AOR_Probe->SetAOR(false); }
						TheAOROutputProbe();
					}
					if (cfg_AorOutput_day.value() == day && !cfg_AOR_Population_Spatial_Distribution_On.value())
					{
						// Only do the AOR Probe
						m_AOR_Probe->SetAOR(true);
						TheAOROutputProbe();
					}
				}
			}
		}
		// Need to check if Monthly Ripleys Statistic needs to be saved
		if (cfg_RipleysOutputMonthly_used.value())
		{
			if (m_TheLandscape->SupplyDayInMonth() == 1)
			{
				if (year >= cfg_RipleysOutputFirstYear.value())
				{
					if (year % cfg_RipleysOutput_interval.value() == 0)
					{
						int month = m_TheLandscape->SupplyMonth();
						// Do the Ripley Probe
						switch (month)
						{
						case 1:
							TheRipleysOutputProbe(RipleysOutputPrb1);
							break;
						case 2:
							TheRipleysOutputProbe(RipleysOutputPrb2);
							break;
						case 3:
							TheRipleysOutputProbe(RipleysOutputPrb3);
							break;
						case 4:
							TheRipleysOutputProbe(RipleysOutputPrb4);
							break;
						case 5:
							TheRipleysOutputProbe(RipleysOutputPrb5);
							break;
						case 6:
							TheRipleysOutputProbe(RipleysOutputPrb6);
							break;
						case 7:
							TheRipleysOutputProbe(RipleysOutputPrb7);
							break;
						case 8:
							TheRipleysOutputProbe(RipleysOutputPrb8);
							break;
						case 9:
							TheRipleysOutputProbe(RipleysOutputPrb9);
							break;
						case 10:
							TheRipleysOutputProbe(RipleysOutputPrb10);
							break;
						case 11:
							TheRipleysOutputProbe(RipleysOutputPrb11);
							break;
						case 12:
							TheRipleysOutputProbe(RipleysOutputPrb12);
							break;
						default:
							g_msg->Warn("Population_Manager::Run ", "Wrong month");
							exit(-1);
						}
					}
				}
			}
		}
		// Need to check if Really Big Probe needs to be saved
		if (cfg_ReallyBigOutputUsed.value())
		{
			if (year >= cfg_ReallyBigOutputFirstYear.value())
			{
				if (year % cfg_ReallyBigOutput_interval.value() == 0)
				{
					if (cfg_ReallyBigOutput_day1.value() == day || cfg_ReallyBigOutput_day2.value() == day ||
						cfg_ReallyBigOutput_day3.value() == day || cfg_ReallyBigOutput_day4.value() == day ||
						cfg_ReallyBigOutput_day1.value() == -1)
					{
						// Do the Ripley Probe
						TheReallyBigOutputProbe();
					}
				}
			}
		}
	} // End of time step loop
}
//---------------------------------------------------------------------------

void Population_Manager::RunStepMethods() {
	// G_RNG_MODE 1: mark each individual while it is stepped, so its draws come from its own keyed stream (mode 0: no-op)
	const bool rng_agents = (g_get_rng_mode_fnc() == 1);
	//int size2;
	//const int size1 = SupplyListIndexSize();
	{ PHASE_TIMER(PH_DoFirst); DoFirst(); }
	// call the begin-step-method of all objects
	{ PHASE_TIMER(PH_BeginStep);
	//for (int listindex = 0; listindex < size1; listindex++)
	for (auto& listindex : m_LifeStageOrderVec)
	{
		//size2 = GetLiveArraySize(listindex);
		#pragma omp parallel
		{
			int thread_id = omp_get_thread_num();
			auto prev_it = TheSubArrays[listindex][thread_id]->before_begin();
			for(auto it = TheSubArrays[listindex][thread_id]->begin(); it != TheSubArrays[listindex][thread_id]->end();){
				int loc_x_cell = 0;
				int loc_y_cell = 0;
				if(m_is_paralleled) //only set the guard map  if multiple threads are used
				{
					int loc_x = (*it)->Supply_m_Location_x();
					int loc_y = (*it)->Supply_m_Location_y();
					int loc_x_cell = loc_x / m_guard_cell_size;
					int loc_y_cell = loc_y / m_guard_cell_size;
					(*it)->SetGuardMapIndex(loc_x_cell, loc_y_cell);
					omp_set_nest_lock(guardAt(loc_x_cell, loc_y_cell));
				}
				if (rng_agents) g_rng_set_agent_fnc((*it)->RngState()); // G_RNG_MODE 1: its draws come from its own keyed stream
				(*it)->BeginStep();
				if (rng_agents) g_rng_set_agent_fnc(nullptr);
				if(m_is_paralleled){
					loc_x_cell = (*it)->SupplyGuardCellX();
					loc_y_cell = (*it)->SupplyGuardCellY();
					omp_unset_nest_lock(guardAt(loc_x_cell, loc_y_cell));
				}
				//check if the object is still alive
				if((*it)->GetCurrentStateNo()>=0){
					prev_it = it;
					++it;
				}
				//dead object, remove it from the list
				else{
					delete *it;
					it = TheSubArrays[listindex][thread_id]->erase_after(prev_it);
					TheSubArraysSizes[listindex][thread_id]--;
					#pragma omp atomic
					m_LiveArraySize[listindex]--;
				}
			}
		}
	}
	} // end PH_BeginStep

	{ PHASE_TIMER(PH_DoBefore); DoBefore(); }

	// call the step-method of all objects
	bool not_finished_flag = true;
	for (auto& listindex : m_LifeStageOrderVec){
		std::fill(m_not_finished_flag_vec[listindex].begin(), m_not_finished_flag_vec[listindex].end(), true); //reset the flag
	}
	{ PHASE_TIMER(PH_StepLoop);
	do{
		for (auto& listindex : m_LifeStageOrderVec)
		{
			//size2 = GetLiveArraySize(listindex);
			//cout<<"Parallel starts..."<<end
			//std::fill(m_not_finished_flag_vec[listindex].begin(), m_not_finished_flag_vec[listindex].end(), true); //reset the flag

			#pragma omp parallel
			{
				int thread_id = omp_get_thread_num();
				//if(m_not_finished_flag_vec[listindex][thread_id]){
				m_not_finished_flag_vec[listindex][thread_id] = false;
				//cout<<" thread_id: "<<thread_id<<endl;
				//cout<<"listindex: "<<listindex<<" thread_id: "<<thread_id<<" j: "<<j<<endl;
				auto prev_it = TheSubArrays[listindex][thread_id]->before_begin();
				for(auto it = TheSubArrays[listindex][thread_id]->begin(); it != TheSubArrays[listindex][thread_id]->end();){
					int loc_x_cell = 0;
					int loc_y_cell = 0;
					// Fix 1: the day's Step is a multi-pass state machine (do..while below). An animal that
					// has already finished its day (m_StepDone) would only be re-locked and re-Stepped to
					// immediately no-op (Step() early-returns on StepDone). Skip it entirely -- this removes
					// the vast majority of guard-lock acquisitions (measured ~4e9 -> mostly finished animals).
					// A StepDone-alive animal never dies in a later pass (KillThis sets state<0 AND StepDone
					// together, and Step() no-ops once done; nothing sets state<0 outside Step), so it is safe
					// to skip its removal check here. MUST advance prev_it in lockstep (forward_list cursor
					// for erase_after), exactly as the alive branch does.
					if ((*it)->GetStepDone()){
						prev_it = it;
						++it;
						continue;
					}
					if(m_is_paralleled){ //only set the guard map  if multiple threads are used
					//let's check the guard map
						int loc_x = (*it)->Supply_m_Location_x();
						int loc_y = (*it)->Supply_m_Location_y();
						loc_x_cell = loc_x / m_guard_cell_size;
						loc_y_cell = loc_y / m_guard_cell_size;
						(*it)->SetGuardMapIndex(loc_x_cell, loc_y_cell);
						{ LP_WAIT(LPK_Guard); omp_set_nest_lock(guardAt(loc_x_cell, loc_y_cell)); }
					}
					if (rng_agents) g_rng_set_agent_fnc((*it)->RngState()); // G_RNG_MODE 1: its draws come from its own keyed stream
					(*it)->Step();
					if (rng_agents) g_rng_set_agent_fnc(nullptr);
					//check if the step is done
					if (!m_not_finished_flag_vec[listindex][thread_id] && !(*it)->GetStepDone()){ //only change the not_finished flag if it is not already set to true			
						m_not_finished_flag_vec[listindex][thread_id] = true;
					}
					//only update the position if multiple threads are used
					if(m_is_paralleled){
						loc_x_cell = (*it)->SupplyGuardCellX();
						loc_y_cell = (*it)->SupplyGuardCellY();
						omp_unset_nest_lock(guardAt(loc_x_cell, loc_y_cell));
					}
					//check if the object is still alive
					if((*it)->GetCurrentStateNo()>=0){
						prev_it = it;
						++it;
					}
					//dead object, remove it from the list
					else{
						delete *it;
						it = TheSubArrays[listindex][thread_id]->erase_after(prev_it);
						TheSubArraysSizes[listindex][thread_id]--;
						#pragma omp atomic
						m_LiveArraySize[listindex] --;
					}
				}
				//}
			}
			DoSpecialBetweenLifeStages(listindex);
			//cout<<"Parallel ends!!!"<<endl;
		} // for listindex
		not_finished_flag = false;
		for (auto& listindex : m_LifeStageOrderVec)
		{
			for (int j = 0; j < g_thread_count; j++){
				if(m_not_finished_flag_vec[listindex][j]){
					not_finished_flag = true;
					break;
				}
			}
			if(not_finished_flag) break;
		}

	}while(not_finished_flag);
	} // end PH_StepLoop
	{ PHASE_TIMER(PH_DoAfter); DoAfter(); }

	// check whether there is empty subarray, if yes, refill it
	for (auto& listindex : m_LifeStageOrderVec)
	{
		CheckEmptySubArray(listindex);
	}

	// call the end-step-method of all objects
	{ PHASE_TIMER(PH_EndStep);
	for (auto& listindex : m_LifeStageOrderVec)
	{
		//size2 = GetLiveArraySize(listindex);
		#pragma omp parallel
		{
			int thread_id = omp_get_thread_num();
			auto prev_it = TheSubArrays[listindex][thread_id]->before_begin();
			for(auto it = TheSubArrays[listindex][thread_id]->begin(); it != TheSubArrays[listindex][thread_id]->end();){
				int loc_x_cell = 0;
				int loc_y_cell = 0;
				if(m_is_paralleled){ //only set the guard map  if multiple threads are used
					int loc_x = (*it)->Supply_m_Location_x();
					int loc_y = (*it)->Supply_m_Location_y();
					loc_x_cell = loc_x / m_guard_cell_size;
					loc_y_cell = loc_y / m_guard_cell_size;
					(*it)->SetGuardMapIndex(loc_x_cell, loc_y_cell);
					omp_set_nest_lock(guardAt(loc_x_cell, loc_y_cell));
				}
				if (rng_agents) g_rng_set_agent_fnc((*it)->RngState()); // G_RNG_MODE 1: its draws come from its own keyed stream
				(*it)->EndStep();
				if (rng_agents) g_rng_set_agent_fnc(nullptr);
				if(m_is_paralleled){
					loc_x_cell = (*it)->SupplyGuardCellX();
					loc_y_cell = (*it)->SupplyGuardCellY();
					omp_unset_nest_lock(guardAt(loc_x_cell, loc_y_cell));
				}
				//check if the object is still alive
				if((*it)->GetCurrentStateNo()>=0){
					prev_it = it;
					++it;
				}
				//dead object, remove it from the list
				else{
					delete *it;
					it = TheSubArrays[listindex][thread_id]->erase_after(prev_it);
					TheSubArraysSizes[listindex][thread_id]--;
					#pragma omp atomic
					m_LiveArraySize[listindex]--;
				}
			}
		}
	}
	} // end PH_EndStep
	// ----------------
	// end of this step actions
	// For each animal list

	{ PHASE_TIMER(PH_DoLast); DoLast(); }
}
//---------------------------------------------------------------------------

/** Returns true if and only if all objects have finished the current step */
bool Population_Manager::StepFinished(void) {
	for (int listindex = 0; listindex < TheSubArrays.size(); listindex++)
	{
		for (int j=0; j < TheSubArrays[listindex].size(); j++){
			for (auto it = TheSubArrays[listindex][j]->begin(); it != TheSubArrays[listindex][j]->end(); ++it){
				if (!(*it)->GetStepDone()) return false;
			}
		}
	}
	return true;
}
//---------------------------------------------------------------------------

/**
Can be used in descendent classes
*/
void Population_Manager::DoAfter() {
	//TODO: Add your source code here
}

//---------------------------------------------------------------------------
/**
Collects some data to describe the number of animals in each state at the end of the day
*/
void Population_Manager::DoLast() {
	//TODO: Add your source code here
}
//---------------------------------------------------------------------------

void Population_Manager::DisplayLocations() {
	/**
	* Used to update the graphics when control is not returned to the ALMaSS_GUI between timesteps.
	*/
}
//---------------------------------------------------------------------------

/**
Default probe file input
*/

int Population_Manager_Base::ProbeFileInput(char* p_Filename, int p_ProbeNo) {

	int data = 0;
	int data2 = 0;
	char S[255];
	FILE* PFile = fopen(p_Filename, "r");
	if (!PFile)
	{
		m_TheLandscape->Warn("Population Manager - cannot open Probe File ", p_Filename);
		exit(1);
	}
	// Every read must succeed: a probe file that ends early or holds a value that is not a number stops the run.
	auto bad_file = [&]() {
		m_TheLandscape->Warn("Population Manager - probe file ends early or has a value that is not a number: ", p_Filename);
		exit(1);
	};
	auto skip_line = [&]() { if (!fgets(S, 255, PFile)) bad_file(); };
	auto read_int = [&](const char* a_format, int& a_value) { if (fscanf(PFile, a_format, &a_value) != 1) bad_file(); };
	skip_line(); // dummy line
	skip_line(); // dummy line
	read_int("%d\n", data); // Reporting interval
	TheProbe[p_ProbeNo]->m_ReportInterval = data;
	skip_line(); // dummy line
	read_int("%d\n", data); // Write to file
	if (data == 0) TheProbe[p_ProbeNo]->m_FileRecord = false;
	else TheProbe[p_ProbeNo]->m_FileRecord = true;
	skip_line(); // dummy line
	for (int i = 0; i < cfg_ProbeTargetTypesNo.value(); i++)
	{
		read_int("%d", data);
		if (data > 0) TheProbe[p_ProbeNo]->m_TargetTypes[i] = true;
		else TheProbe[p_ProbeNo]->m_TargetTypes[i] = false;
	}

	skip_line(); // dummy line
	skip_line(); // dummy line
	read_int("%d", data);
	TheProbe[p_ProbeNo]->m_NoAreas = data;
	skip_line(); // dummy line
	skip_line(); // dummy line
	read_int("%d", data2); // No References areas
	skip_line(); // dummy line
	skip_line(); // dummy line
	read_int("%d", data); // Type reference for probe
	if (data == 1) TheProbe[p_ProbeNo]->m_NoEleTypes = data2;
	else TheProbe[p_ProbeNo]->m_NoEleTypes = 0;
	if (data == 2) TheProbe[p_ProbeNo]->m_NoVegTypes = data2;
	else TheProbe[p_ProbeNo]->m_NoVegTypes = 0;
	if (data == 3) TheProbe[p_ProbeNo]->m_NoFarms = data2;
	else TheProbe[p_ProbeNo]->m_NoFarms = 0;
	skip_line(); // dummy line
	skip_line(); // dummy line
	// Now read in the areas data
	TheProbe[p_ProbeNo]->m_FullLandscapeProbe = false; // Default to full landscape

	for (int i = 0; i < cfg_ProbeMaxAreas.value(); i++)
	{
		// any -1 value in coords will result in using the full landscape
		read_int("%d", data);
		if (data == -1) TheProbe[p_ProbeNo]->m_FullLandscapeProbe = true;
		TheProbe[p_ProbeNo]->m_Rect[i].m_x1 = data;
		read_int("%d", data);
		if (data == -1) TheProbe[p_ProbeNo]->m_FullLandscapeProbe = true;
		TheProbe[p_ProbeNo]->m_Rect[i].m_y1 = data;
		read_int("%d", data);
		if (data == -1) TheProbe[p_ProbeNo]->m_FullLandscapeProbe = true;
		TheProbe[p_ProbeNo]->m_Rect[i].m_x2 = data;
		read_int("%d", data);
		if (data == -1) TheProbe[p_ProbeNo]->m_FullLandscapeProbe = true;
		TheProbe[p_ProbeNo]->m_Rect[i].m_y2 = data;
	}
	skip_line(); // dummy line
	skip_line(); // dummy line
	if (TheProbe[p_ProbeNo]->m_NoVegTypes > 0)
	{
		for (int i = 0; i < 25; i++)
		{
			read_int("%d", data);
			if (data != 999) TheProbe[p_ProbeNo]->m_RefVeg[i] = m_TheLandscape->TranslateVegTypes(data);
		}
	}
	else if (TheProbe[p_ProbeNo]->m_NoFarms > 0)
	{
		for (int i = 0; i < 25; i++)
		{
			read_int("%d", data);
			if (data != 999) TheProbe[p_ProbeNo]->m_RefFarms[i] = data;
		}
	}
	else
	{
		for (int i = 0; i < 25; i++)
		{
			read_int("%d", data);
			if (data != 999) TheProbe[p_ProbeNo]->m_RefEle[i] = m_TheLandscape->TranslateEleTypes(data);
		}
	}
	fclose(PFile);
	return data2; // number of data references
}

//-----------------------------------------------------------------------------

/**
Special probe
*/
void Population_Manager::LamdaDumpOutput() {
	ofstream fout("LambdaGridOuput.txt", ios_base::app); // open for writing
	for (int i = 0; i < 257; i++)
	{
		for (int j = 0; j < 257; j++) { fout << lamdagrid[0][i][j] << "\t" << lamdagrid[1][i][j] << endl; }
	}
	//fout << "NEXT" << endl;
	fout.close();
}
//-----------------------------------------------------------------------------

/**
Special pesticide related probe. Overidden in descendent classes
*/
void Population_Manager::ImpactedProbe() {
}
//-----------------------------------------------------------------------------

/**
Default data probe. Rarely used in actuality but always available
*/
unsigned Population_Manager::Probe(int ListIndex, Probe_Data* p_TheProbe) {
	// Counts through the list and goes through each area to see if the animal
	// is standing there and if the farm, veg or element conditions are met
	AnimalPosition Sp;
	long NumberSk = 0;
	// Four possibilities
	// either NoVegTypes or NoElementTypes or NoFarmTypes is >0 or all==0
	int temp_thread_num = g_thread_count;
	if (p_TheProbe->m_NoFarms != 0)
	{
		#ifndef _MSC_VER
		#pragma omp parallel for reduction(+:NumberSk)
		#endif
		for (int thread_id=0; thread_id<temp_thread_num; thread_id++){
			for(auto it = TheSubArrays[ListIndex][thread_id]->begin(); it != TheSubArrays[ListIndex][thread_id]->end(); ++it){
				if((*it)->GetCurrentStateNo() < 0){
					continue;	
				}
				Sp = (*it)->SupplyPosition();
				unsigned Farm = (*it)->SupplyFarmOwnerRef();
				for (int i = 0; i < p_TheProbe->m_NoAreas; i++)
				{
					if ((p_TheProbe->m_FullLandscapeProbe) || (Sp.m_x >= p_TheProbe->m_Rect[i].m_x1 && Sp.m_y >= p_TheProbe->m_Rect[i].m_y1 && Sp.
						m_x <= p_TheProbe->m_Rect[i].m_x2 && Sp.m_y <= p_TheProbe->m_Rect[i].m_y2))
						for (int k = 0; k < p_TheProbe->m_NoFarms; k++)
						{
							if (p_TheProbe->m_RefFarms[k] == Farm) NumberSk++; // it is in the square so increment number
						}
				}
			}
		}
	}
	else if (p_TheProbe->m_NoEleTypes != 0)
	{
		#ifndef _MSC_VER
		#pragma omp parallel for reduction(+:NumberSk)
		#endif
		for (int thread_id=0; thread_id<temp_thread_num; thread_id++){
			for(auto it = TheSubArrays[ListIndex][thread_id]->begin(); it != TheSubArrays[ListIndex][thread_id]->end(); ++it){
				if((*it)->GetCurrentStateNo() < 0){
					continue;	
				}
				Sp = (*it)->SupplyPosition();
				for (unsigned i = 0; i < p_TheProbe->m_NoAreas; i++)
				{
				if ((p_TheProbe->m_FullLandscapeProbe) || (Sp.m_x >= p_TheProbe->m_Rect[i].m_x1 && Sp.m_y >= p_TheProbe->m_Rect[i].m_y1 && Sp.
					m_x <= p_TheProbe->m_Rect[i].m_x2 && Sp.m_y <= p_TheProbe->m_Rect[i].m_y2))
					for (unsigned k = 0; k < p_TheProbe->m_NoEleTypes; k++)
					{
						if (p_TheProbe->m_RefEle[k] == Sp.m_EleType) NumberSk++;
						// it is in the square so increment number
					}
				}
			}
		}
	}
	else
	{
		if (p_TheProbe->m_NoVegTypes != 0)
		{
			#ifndef _MSC_VER
			#pragma omp parallel for reduction(+:NumberSk)
			#endif
			for (int thread_id=0; thread_id<temp_thread_num; thread_id++){
				for(auto it = TheSubArrays[ListIndex][thread_id]->begin(); it != TheSubArrays[ListIndex][thread_id]->end(); ++it){
					if((*it)->GetCurrentStateNo() < 0){
						continue;	
					}
					Sp = (*it)->SupplyPosition();
					for (unsigned i = 0; i < p_TheProbe->m_NoAreas; i++)
					{
						if ((p_TheProbe->m_FullLandscapeProbe) || (Sp.m_x >= p_TheProbe->m_Rect[i].m_x1 && Sp.m_y >= p_TheProbe->m_Rect[i].m_y1 && Sp.
							m_x <= p_TheProbe->m_Rect[i].m_x2 && Sp.m_y <= p_TheProbe->m_Rect[i].m_y2))
						{
							for (unsigned k = 0; k < p_TheProbe->m_NoVegTypes; k++)
							{
								if (p_TheProbe->m_RefVeg[k] == Sp.m_VegType) NumberSk++;
								// it is in the square so increment number
							}
						}
					}
				}
			}
		}
		else // both must be zero
		{
			unsigned sz = static_cast<long>(GetLiveArraySize(ListIndex));

			// It is worth checking whether we have a total dump of all individuals
			// if so don't bother with asking each where it is
			if (p_TheProbe->m_FullLandscapeProbe)   return sz; 
			// Asking for a subset - need to test them all
			#ifndef _MSC_VER
			#pragma omp parallel for reduction(+:NumberSk)
			#endif
			for (int thread_id=0; thread_id<temp_thread_num; thread_id++){
				for(auto it = TheSubArrays[ListIndex][thread_id]->begin(); it != TheSubArrays[ListIndex][thread_id]->end(); ++it){
					if((*it)->GetCurrentStateNo() < 0){
						continue;	
					}
					Sp = (*it)->SupplyPosition();
					for (unsigned i = 0; i < p_TheProbe->m_NoAreas; i++)
					{
						if (Sp.m_x >= p_TheProbe->m_Rect[i].m_x1 && Sp.m_y >= p_TheProbe->m_Rect[i].m_y1 && Sp.m_x <=
							p_TheProbe->m_Rect[i].m_x2 && Sp.m_y <= p_TheProbe->m_Rect[i].m_y2) NumberSk++;
						// it is in the square so increment number
					}
				}
			}
		}
	}
	return NumberSk;
}
//-----------------------------------------------------------------------------

/**
open the Ripley probe
*/
bool Population_Manager::OpenTheRipleysOutputProbe() {
	RipleysOutputPrb = new ofstream(cfg_RipleysOutput_filename.value());
	if (!RipleysOutputPrb)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	return true;
}

//-----------------------------------------------------------------------------
/**
open 12 ripley output probes, one for each month
*/
bool Population_Manager::OpenTheMonthlyRipleysOutputProbe() {
	RipleysOutputPrb1 = new ofstream("RipleyOutput_Jan.txt");
	if (!RipleysOutputPrb1)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb2 = new ofstream("RipleyOutput_Feb.txt");
	if (!RipleysOutputPrb2)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb3 = new ofstream("RipleyOutput_Mar.txt");
	if (!RipleysOutputPrb3)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb4 = new ofstream("RipleyOutput_Apr.txt");
	if (!RipleysOutputPrb4)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb5 = new ofstream("RipleyOutput_May.txt");
	if (!RipleysOutputPrb5)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb6 = new ofstream("RipleyOutput_Jun.txt");
	if (!RipleysOutputPrb6)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb7 = new ofstream("RipleyOutput_Jul.txt");
	if (!RipleysOutputPrb7)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb8 = new ofstream("RipleyOutput_Aug.txt");
	if (!RipleysOutputPrb8)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb9 = new ofstream("RipleyOutput_Sep.txt");
	if (!RipleysOutputPrb9)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb10 = new ofstream("RipleyOutput_Oct.txt");
	if (!RipleysOutputPrb10)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb11 = new ofstream("RipleyOutput_Nov.txt");
	if (!RipleysOutputPrb11)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	RipleysOutputPrb12 = new ofstream("RipleyOutput_Dec.txt");
	if (!RipleysOutputPrb12)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_RipleysOutput_filename.value());
		exit(1);
	}
	return true;
}

//-----------------------------------------------------------------------------

/**
open the probe
*/
bool Population_Manager::OpenTheReallyBigProbe() {
	ReallyBigOutputPrb = new ofstream(cfg_ReallyBigOutput_filename.value());
	if (!ReallyBigOutputPrb)
	{
		g_msg->Warn(WARN_FILE, "Population_Manager::OpenTheRipleysOutputProbe(): ""Unable to open probe file",
		            cfg_ReallyBigOutput_filename.value());
		exit(1);
	}
	return true;
}
//-----------------------------------------------------------------------------

/**
close the probe
*/
void Population_Manager::CloseTheRipleysOutputProbe() {
	if (cfg_RipleysOutputMonthly_used.value()) RipleysOutputPrb->close();
	RipleysOutputPrb = nullptr;
}
//-----------------------------------------------------------------------------

/**
close the monthly probes
*/
void Population_Manager::CloseTheMonthlyRipleysOutputProbe() const {
	RipleysOutputPrb1->close();
	RipleysOutputPrb2->close();
	RipleysOutputPrb3->close();
	RipleysOutputPrb4->close();
	RipleysOutputPrb5->close();
	RipleysOutputPrb6->close();
	RipleysOutputPrb7->close();
	RipleysOutputPrb8->close();
	RipleysOutputPrb9->close();
	RipleysOutputPrb10->close();
	RipleysOutputPrb11->close();
	RipleysOutputPrb12->close();
}

//-----------------------------------------------------------------------------
/**
close the probe
*/
void Population_Manager::CloseTheReallyBigOutputProbe() {
	if (ReallyBigOutputPrb != nullptr) ReallyBigOutputPrb->close();
	ReallyBigOutputPrb = nullptr;
}

//-----------------------------------------------------------------------------

/** This method must be overridden in descendent classes */
void Population_Manager::TheReallyBigOutputProbe() {
}
//-----------------------------------------------------------------------------

/**  This method must be overridden in descendent classes */
void Population_Manager::TheRipleysOutputProbe(ofstream* /* a_Prob */) {
}

//---------------------------------------------------------------------------

/**  This method must be overridden in descendent classes */
void Population_Manager::TheAOROutputProbe() {
}

//---------------------------------------------------------------------------

//-----------------------------------------------------------------------------
//                    TheArray handling functions
//----------------------
/**
Gets a random individual that is not a_me
*/
TAnimal* Population_Manager::FindIndividual(unsigned Type, TAnimal* a_me) {
	int i = static_cast<int>(GetLiveArraySize(Type) * g_rand_uni_fnc());
	int temp_thread_num = g_thread_count;

	int temp_animal_num = 0;
	for(int j=0; j<temp_thread_num; j++){
		for(auto it = TheSubArrays[Type][j]->begin(); it != TheSubArrays[Type][j]->end(); ++it){
			if(temp_animal_num >= i){
				if((*it) != a_me){
					return (*it);
				}
			}
			if(temp_animal_num == i){
				return nullptr;
			}
			temp_animal_num++;
		}
	}
	return nullptr;
}

/**
Finds the closest individual to an x,y point that is not a_me
*/
TAnimal* Population_Manager::FindClosest(int x, int y, unsigned Type, TAnimal* a_me) {

	int distance = 100000000;
	TAnimal* TA = nullptr;
	int temp_thread_num = g_thread_count;
	for(int j=0; j<temp_thread_num; j++){
		for(auto it = TheSubArrays[Type][j]->begin(); it != TheSubArrays[Type][j]->end(); ++it){
			int dx = (*it)->Supply_m_Location_x();
			int dy = (*it)->Supply_m_Location_y();
			dx = dx - x;
			dx *= dx;
			dy = dy - y;
			dy *= dy;
			int d = dx + dy;
			if (d < distance)
			{
				if ((*it) != a_me)
				{
					if ((*it)->GetCurrentStateNo() != -1)
					{
						TA = (*it);
						distance = d;
					}
				}
			}
		}
	}
	return TA;
}

/**
Sort TheSubArrays w.r.t. the m_Location_x attribute
*/
void Population_Manager::SortX(unsigned Type) {
	int temp_thread_num = g_thread_count;
	// sub-lists are independent: sort them in parallel (same order as serially; 28 Nov 2026)
	#pragma omp parallel for schedule(dynamic, 1)
	for(int i=0; i<temp_thread_num; i++){
		TheSubArrays[Type][i]->sort([](TAnimal* A1, TAnimal*A2) { return A1->Supply_m_Location_x() < A2->Supply_m_Location_x(); } );
	}
}

//-----------------------------------------------------------------------------

/**
Sort TheSubArrays w.r.t. the m_Location_y attribute
*/
void Population_Manager::SortY(unsigned Type) {
	int temp_thread_num = g_thread_count;
	// sub-lists are independent: sort them in parallel (same order as serially; 28 Nov 2026)
	#pragma omp parallel for schedule(dynamic, 1)
	for(int i=0; i<temp_thread_num; i++){
		TheSubArrays[Type][i]->sort([](TAnimal* A1, TAnimal*A2) { return A1->Supply_m_Location_y() < A2->Supply_m_Location_y(); } );
	}
}

//-----------------------------------------------------------------------------

/**
Sort TheSubArrays w.r.t. the current state attribute
*/
void Population_Manager::SortState(unsigned Type) {
	int temp_thread_num = g_thread_count;
	for(int i=0; i<temp_thread_num; i++){
		TheSubArrays[Type][i]->sort([](TAnimal* A1, TAnimal*A2) { return A1->WhatState() < A2->WhatState(); } );
	}
}

//-----------------------------------------------------------------------------

/**
Sort TheSubArrays w.r.t. the current state attribute in reverse order
*/
void Population_Manager::SortStateR(unsigned Type) {
	int temp_thread_num = g_thread_count;
	for(int i=0; i<temp_thread_num; i++){
		TheSubArrays[Type][i]->sort([](TAnimal* A1, TAnimal*A2) { return A1->GetCurrentStateNo() > A2->GetCurrentStateNo(); } );
	}
}

/**
Delete the animals in the array
*/
unsigned Population_Manager::PartitionLiveDead(unsigned Type) {
	m_LiveArraySize[Type] = 0;
	for (int j=0; j < TheSubArrays[Type].size(); j++){
		//new ones were created, add them to the array
		TheSubArraysSizes[Type][j] = 0;
		auto prev_it = TheSubArrays[Type][j]->before_begin();
		for (auto it = TheSubArrays[Type][j]->begin(); it != TheSubArrays[Type][j]->end();){
			//still alive
			if((*it)->GetCurrentStateNo()>=0){
				m_LiveArraySize[Type]++;
				TheSubArraysSizes[Type][j] += 1;
				prev_it = it;
				++it; //only increment if not deleted
			}
			else{
				delete *it;
				it = TheSubArrays[Type][j]->erase_after(prev_it);
			}
		}
	}

	return m_LiveArraySize[Type];
}


void Population_Manager::CheckEmptySubArray(unsigned Type){
	if(m_LiveArraySize[Type] < 2 * g_thread_count || g_thread_count < 2){
		return;
	}
	//let's check on average how many animals are in each thread on average
	int animal_num_per_g_thread_count = m_LiveArraySize[Type] / g_thread_count;

	//initialize the vectors for the threads that need more animals and the threads that need less animals
	std::vector<int> need_more_thread_vec;
	std::vector<int> num_needed_per_thread_vec;
	std::vector<int> need_less_thread_vec;
	std::vector<int> num_can_be_removed_per_thread_vec;
	for(int i=0; i<g_thread_count; i++){
		if(TheSubArraysSizes[Type][i] < animal_num_per_g_thread_count){
			need_more_thread_vec.push_back(i);
			num_needed_per_thread_vec.push_back(animal_num_per_g_thread_count - TheSubArraysSizes[Type][i]);
		}
		else if(TheSubArraysSizes[Type][i] > animal_num_per_g_thread_count){
			need_less_thread_vec.push_back(i);
			num_can_be_removed_per_thread_vec.push_back(TheSubArraysSizes[Type][i] - animal_num_per_g_thread_count);
		}
	}

	//let's move them
	int index_needed_more = -1;
	for(auto& thread_id : need_more_thread_vec){
		index_needed_more++;
		int index_needed_less = -1;
		for(auto& thread_id2 : need_less_thread_vec){
			index_needed_less++;
			if(num_needed_per_thread_vec[index_needed_more] > 0 && num_can_be_removed_per_thread_vec[index_needed_less] > 0){
				int temp_moved_size = std::min(num_needed_per_thread_vec[index_needed_more], num_can_be_removed_per_thread_vec[index_needed_less]);
				for(int i=0; i<temp_moved_size; i++){
					TheSubArrays[Type][thread_id]->push_front(TheSubArrays[Type][thread_id2]->front());
					TheSubArrays[Type][thread_id2]->pop_front();
					TheSubArraysSizes[Type][thread_id] += 1;
					TheSubArraysSizes[Type][thread_id2] -= 1;
				}
				num_needed_per_thread_vec[index_needed_more] -= temp_moved_size;
				num_can_be_removed_per_thread_vec[index_needed_less] -= temp_moved_size;
			}
		}
	}
}


//-----------------------------------------------------------------------------

/**
	Run once through the list swapping randomly chosen elements
*/
void Population_Manager::Shuffle(unsigned Type) {
	int temp_thread_num = g_thread_count;
	for(int i=0; i<temp_thread_num; i++){
		auto it = TheSubArrays[Type][i]->begin();
		auto prev_it = TheSubArrays[Type][i]->begin();
		it++; //start from the second element
		TAnimal* temp;
		for(; it != TheSubArrays[Type][i]->end(); ++it){
			if(g_rand_uni_fnc() < 0.5){
				//swap the elements
				temp = *it;
				*it = *prev_it;
				*prev_it = temp;
			}
			prev_it = it;
		}
		//TheSubArrays[Type][i]->sort([](TAnimal* a, TAnimal*b) { return g_rand_uni_fnc()>=0.5; } );
	}
}

//-----------------------------------------------------------------------------

/**
This method is used to determine whether the array of animals should be shuffled or sorted. \n
To do nothing ensure that the BeforeStepActions[] is set appropriately // 0 = Shuffle, 1 = SortX, 2 = SortY, 3 = sortXIndex, 4 = do nothing
*/
/**
G_RNG_MODE 1 version of Shuffle_or_Sort(), applied to every thread's list (the original runs only with one thread).
Returns today's action for list Type: 0 = keyed rotation (done in the step-done reset pass), 1/2 = sort by x/y,
3 = nothing, 4 = full keyed shuffle. A shuffle request (BeforeStepActions 0, or 4 on its 1-in-500 days, decided by a
keyed draw) becomes a rotation, or a full shuffle if G_RNG_FULL_SHUFFLE is true. Measured on 2-year Erigone runs: the
full shuffle costs +26 % (1 thread) to +49 % (8 threads) run time, because the lists' nodes and animals are scattered
in memory; the rotation keeps the memory order.
*/
int Population_Manager::KeyedOrderAction(unsigned Type) {
	bool randomise = false;
	switch (BeforeStepActions[Type])
	{
	case 0:
		randomise = true;
		break;
	case 1:
		return 1;
	case 2:
		return 2;
	case 3: // Do nothing
		return 3;
	case 4:
		randomise = g_rand_uni_keyed_fnc(RngDomain::AnimalOrder, RngListEntity(Type), 0xFFFFu) < static_cast<double>(1. / 500);
		break;
	default:
		m_TheLandscape->Warn("Population_Manager::KeyedOrderAction", "- BeforeStepAction Unknown");
		exit(1);
	}
	if (!randomise) return 3;
	if (cfg_RngFullShuffle.value()) return 4;
	return cfg_RngRotate.value() ? 0 : 3;
}

/**
Full Fisher-Yates shuffle of each thread's list of life stage Type, with numbers keyed by (species, list, day, thread).
Only used when G_RNG_FULL_SHUFFLE is true: every order is equally likely, but it is slow (see KeyedOrderAction).
*/
void Population_Manager::KeyedShuffle(unsigned Type) {
	const uint64_t entity = RngListEntity(Type);
	const uint32_t step = g_rng_step_fnc();
	#pragma omp parallel for schedule(static)
	for (int i = 0; i < g_thread_count; i++) {
		std::forward_list<TAnimal*>* list = TheSubArrays[Type][i];
		std::vector<TAnimal*> order(list->begin(), list->end());
		if (order.size() < 2) continue;
		KeyedStream stream(RngDomain::AnimalOrder, entity, step, static_cast<uint32_t>(i));
		for (size_t k = order.size(); k > 1; --k) {
			const size_t j = static_cast<size_t>(stream.uni() * k);
			std::swap(order[k - 1], order[j]);
		}
		auto it = list->begin();
		for (TAnimal* a : order) *it++ = a;
	}
}

void Population_Manager::Shuffle_or_Sort(unsigned Type) {
	switch (BeforeStepActions[Type])
	{
	case 0:
		Shuffle(Type);
		break;
	case 1:
		SortX(Type);
		break;
	case 2:
		SortY(Type);
		break;
	case 3: // Do nothing
		break;
	case 4:
		if (g_rand_uni_fnc() < static_cast<double>(1. / 500)) Shuffle(Type);
		break;
	default:
		m_TheLandscape->Warn("Population_Manager::Shuffle_or_Sort", "- BeforeStepAction Unknown");
		exit(1);
	}
}

//-----------------------------------------------------------------------------
/**
Is it the first day of the month?
*/
bool Population_Manager::BeginningOfMonth() {
	if (m_TheLandscape->SupplyDayInMonth() == cfg_DayInMonth.value()) return true;
	return false;
}

//------------------------------------------------------------------------------

void Population_Manager::Catastrophe() {
	/**
	This method MUST be overidden in descendent classes if this functionality is
	does not match with the animals requirements
	*/
}
//---------------------------------------------------------------------------

/**
This method handles species specific outputs. This is one place to do it. More commonly this is done in descendent classes
*/
char* Population_Manager::SpeciesSpecificReporting(int a_species, int a_time) {
	strcpy(g_Str, "");
	if (a_species == -1) { return g_Str; }
	// Vole Model
	if (a_species == 1)
	{
		/*
  // The next lines are obselete code from genetic simulations
  float MeanNoAlleles;
	  float MeanHO;
	  float MeanHE;
	  unsigned size;
  
	  if ( m_time % ( 365 * 24 * 60 ) == 0 ) // End of year
	  {
  
	    // empty the GenStruc data
	    for ( int ProbeNo = 0; ProbeNo < ( int )m_NoProbes; ProbeNo++ ) {
	      fprintf( m_GeneticsFile, "%d ", m_time );
	      int TotalSize = 0;
	      m_AManager->AlFreq->Flush();
	      for ( unsigned listindex = 0; listindex <= 1; listindex++ ) {
	        size = 0;
	        m_AManager->TheGeneticProbe( listindex, ProbeNo, size );
	        TotalSize += size;
	      }
	      if ( TotalSize > 0 ) {
	        m_AManager->AlFreq->CalcAF();
	        m_AManager->AlFreq->CalcNoAlleles();
	        m_AManager->AlFreq->CalcHE();
	        m_AManager->AlFreq->CalcHO( TotalSize );
	      }
	      // Get the means
	      // For N alleles
	      int NA = 0;
	      float NHO = 0;
	      float NHE = 0;
	      for ( int l = 0; l < 16; l++ ) {
	        NA += m_AManager->AlFreq->SupplyNoAlleles( l );
	      }
	      MeanNoAlleles = ( float )NA / 16.0;
	      for ( int l = 0; l < 16; l++ ) {
	        NHO += m_AManager->AlFreq->SupplyHO( l );
	      }
	      MeanHO = NHO / 16.0;
	      for ( int l = 0; l < 16; l++ ) {
	        NHE += m_AManager->AlFreq->SupplyHE( l );
	      }
	      MeanHE = NHE / 16.0;
  
	      // Do some output
	      // Output is to two files, the genetics file and the AllelerequencyFile
	      fprintf( m_GeneticsFile, "%2.2f ", MeanNoAlleles );
	      fprintf( m_GeneticsFile, "%1.3f ", MeanHO );
	      fprintf( m_GeneticsFile, "%1.3f ", MeanHE );
	      for ( int l = 0; l < 16; l++ ) {
	        fprintf( m_GeneticsFile, "%04i ", m_AManager->AlFreq->SupplyNoAlleles( l ) );
	      }
	      for ( int l = 0; l < 16; l++ ) {
	        fprintf( m_GeneticsFile, "%1.3f ", m_AManager->AlFreq->SupplyHO( l ) );
	      }
	      for ( int l = 0; l < 16; l++ ) {
	        fprintf( m_GeneticsFile, "%1.3f ", m_AManager->AlFreq->SupplyHE( l ) );
	      }
	      fprintf( m_GeneticsFile, "\n" );
	      fprintf( m_AlleleFreqsFile, "%d ", m_time );
	      for ( int l = 0; l < 16; l++ ) {
	        for ( int al = 0; al < 4; al++ ) {
	          fprintf( m_AlleleFreqsFile, "%1.3f ", m_AManager->AlFreq->SupplyAF( l, al ) );
	        }
	      }
	      fprintf( m_AlleleFreqsFile, "\n" );
	    }
	    // make sure progress reaches the disk
	    fflush( m_GeneticsFile );
	    fflush( m_AlleleFreqsFile );
	  }
  
	  if ( cfg_UseEasyPop.value()) {
	    int targettime=a_time % ( 365 * 100 );
	    if ( (  targettime == 59 ) ||(targettime == 181)||(targettime ==304)||(targettime ==59+365)||(targettime ==181+365)||(targettime ==304+365)) {
	        for ( unsigned listindex = 0; listindex <= 1; listindex++ ) {
	          GeneticsResultsOutput( m_EasyPopRes, listindex);
	      }
	      fflush( m_EasyPopRes );
	    }
	  }
  */
		/* Three times a year reporting
	  if ( m_time % 365 == 60 ) ProbeReportNow( m_time );
	  if ( m_time % 365 == 152 ) ProbeReportNow( m_time );
	  if ( m_time % 365 == 273 ) ProbeReportNow( m_time ); */
		ProbeReport(a_time);
#ifdef __SpecificPesticideEffectsVinclozolinLike__
	ImpactProbeReport( a_time );
#endif
#ifdef __WithinOrchardPesticideSim__
	ImpactProbeReport( a_time );
#endif
	}
	// Skylark Model
	else if (a_species == 0)
	{
		int No;
		int a_day = a_time % 365;
		if (a_time % 365 == 364)
		{
			//Write the Breeding Attempts Probe
			int BreedingFemales, YoungOfTheYear, TotalPop, TotalFemales, TotalMales, BreedingAttempts;
			No = TheBreedingSuccessProbe(BreedingFemales, YoungOfTheYear, TotalPop, TotalFemales, TotalMales,
			                             BreedingAttempts);
			float bs = 0;
			if (BreedingFemales > 0)
			{
				bs = No / static_cast<float>(BreedingFemales);
				//bs = successful breeding attempt per attempting to breed female
			}
			BreedingSuccessProbeOutput(bs, BreedingFemales, YoungOfTheYear, TotalPop, TotalFemales, TotalMales, a_time,
			                           BreedingAttempts);
		}
		if (a_day == 152)
		{
			// Need to fill in the landscape from 1st June, it will change before
			// the count of fledgelings is needed
			m_TheLandscape->FillVegAreaData();
		}
		if (a_day == 197)
		{
			for (int ProbeNo = 0; ProbeNo < m_NoProbes; ProbeNo++)
			{
				No = TheFledgelingProbe();
				// Do some output
				FledgelingProbeOutput(No, a_time);
			}
		}
#ifdef __SKPOM
    // This is clunky but for purposes of validation we want probes throughout the year
	// First get the breeding pairs data.
	BreedingPairsOutput(a_day);
#else
		ProbeReport(a_time);
#endif
	}
	else return ProbeReport(a_time);
	return g_Str;
}
//-----------------------------------------------------------------------------

unsigned int Population_Manager::FarmAnimalCensus(unsigned int a_farm, unsigned int a_typeofanimal) {
	unsigned int No = 0;
	int temp_thread_num = g_thread_count;
	for(int i=0; i<temp_thread_num; i++){
		for(auto it = TheSubArrays[a_typeofanimal][i]->begin(); it != TheSubArrays[a_typeofanimal][i]->end(); ++it){
			if((*it)->GetCurrentStateNo() < 0){
				continue;	
			}
			if (a_farm == (*it)->SupplyFarmOwnerRef()) No++;
		}
	}
	return No;
}
//-----------------------------------------------------------------------------

char* Population_Manager::ProbeReport(int Time) {
	char str[100]; // 100 out to be enough!!
	strcpy(g_Str, "");
	for (int ProbeNo = 0; ProbeNo < m_NoProbes; ProbeNo++)
	{
		int No = 0;
		// See if we need to record/update this one
		// if time/months/years ==0 or every time
		if (TheProbe[ProbeNo]->m_ReportInterval == 3 || (TheProbe[ProbeNo]->m_ReportInterval == 2 && BeginningOfMonth())
			|| (TheProbe[ProbeNo]->m_ReportInterval == 1 && Time % 365 == 0))
		{
			// Goes through each area and sends a value to OutputForm
			unsigned Index = SupplyListIndexSize();
			for (unsigned listindex = 0; listindex < Index; listindex++)
			{
				if (TheProbe[ProbeNo]->m_TargetTypes[listindex]) No += static_cast<int>(Probe(
					listindex, TheProbe[ProbeNo]));
			}
			TheProbe[ProbeNo]->FileOutput(No, Time, ProbeNo);
			sprintf(str, " %d ", No);
			strcat(g_Str, str);
		}
	}
	return g_Str;
}
//-----------------------------------------------------------------------------

char* Population_Manager::ProbeReportTimed(int Time) {
	char str[100]; // 100 ought to be enough!!
	strcpy(g_Str, "");
	for (int ProbeNo = 0; ProbeNo < m_NoProbes; ProbeNo++)
	{
		int No = 0;
		unsigned Index = SupplyListIndexSize();
		for (unsigned listindex = 0; listindex < Index; listindex++)
		{
			if (TheProbe[ProbeNo]->m_TargetTypes[listindex]) No += static_cast<int>(
				Probe(listindex, TheProbe[ProbeNo]));
		}
		TheProbe[ProbeNo]->FileOutput(No, Time, ProbeNo);
		sprintf(str, " %d ", No);
		strcat(g_Str, str);
	}
	return g_Str;
}
//-----------------------------------------------------------------------------

/**
Special probe
*/
void Population_Manager::ImpactProbeReport(int a_Time) {
	for (int ProbeNo = 0; ProbeNo < 1; ProbeNo++)
	{
		// See if we need to record/update this one
		// if time/months/years ==0 or every time
		if (TheProbe[ProbeNo]->m_ReportInterval == 3 || (TheProbe[ProbeNo]->m_ReportInterval == 2 && BeginningOfMonth())
			|| (TheProbe[ProbeNo]->m_ReportInterval == 1 && a_Time % 365 == 0)) { ImpactedProbe(); }
	}
}

//-----------------------------------------------------------------------------

//-----------------End of TheArray handling functions

//-----------------------------------------------------------------------------
//------------------------------------------------------------------------------

/**
Provides the location of an animal in terms of x,y,elementtype and vegetation type
*/
AnimalPosition TAnimal::SupplyPosition() const {
	AnimalPosition AnP;
	AnP.m_x = m_Location_x;
	AnP.m_y = m_Location_y;
	AnP.m_EleType = m_OurLandscape->SupplyElementType(m_Location_x, m_Location_y);
	AnP.m_VegType = m_OurLandscape->SupplyVegType(m_Location_x, m_Location_y);
	return AnP;
}

//-----------------------------------------------------------------------------

/**
Provides the farmer reference for the location of a TAnimal
*/
unsigned TAnimal::SupplyFarmOwnerRef() const { return m_OurLandscape->SupplyFarmOwner(m_Location_x, m_Location_y); }
//-----------------------------------------------------------------------------
/**

TAnimal Constructor
*/
TAnimal::TAnimal(int x, int y, Landscape* L) {
	m_OurLandscape = L;
	m_Location_x = x;
	m_Location_y = y;
	m_guard_cell_x = m_Location_x/cfg_MapGuardCellSize.value();
	m_guard_cell_y = m_Location_y/cfg_MapGuardCellSize.value();
	// Pesticide host wiring moved to TAnimalToxicity ctor (bee species only).
}
//-----------------------------------------------------------------------------
/**

TAnimal Constructor2
*/
TAnimal::TAnimal(int x, int y) {
	m_Location_x = x;
	m_Location_y = y;
	m_guard_cell_x = m_Location_x/cfg_MapGuardCellSize.value();
	m_guard_cell_y = m_Location_y/cfg_MapGuardCellSize.value();
	// Pesticide host wiring moved to TAnimalToxicity ctor (bee species only).
}
//-----------------------------------------------------------------------------

/**
TALMaSSObject Constructor
*/
TALMaSSObject::TALMaSSObject() {
#ifdef __CJTDebug_5
  AmAlive = 0xDEADC0DE;
#endif
	m_StepDone = false;
	m_CurrentStateNo = 0;
}

//-----------------------------------------------------------------------------

/**
Checks to see if there has been a management event at the TAnimals' x,y location. If so calls an event handler to handle the management event.
*/
void TAnimal::CheckManagement(void) {
	FarmToDo event;
	int i = 0;
	while ((event = static_cast<FarmToDo>(m_OurLandscape->SupplyLastTreatment(m_Location_x, m_Location_y, &i))) !=
		sleep_all_day) { if (OnFarmEvent(event)) break; }
}

//-----------------------------------------------------------------------------

/**
Checks to see if there has been a management event at the x,y location. If so calls an event handler to handle the management event.
*/
void TAnimal::CheckManagementXY(int a_x, int a_y) {
	FarmToDo event;
	int i = 0;
	while ((event = static_cast<FarmToDo>(m_OurLandscape->SupplyLastTreatment(a_x, a_y, &i))) != sleep_all_day)
	{
		OnFarmEvent(event);
	}
}

//-----------------------------------------------------------------------------

void TALMaSSObject::OnArrayBoundsError() { exit(1); }

//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
//           probe_data
//-----------------------------------------------------------------------------

/**
Basic output function of the default probe data file. \n
This just counts numbers in specified areas
*/
void Probe_Data::FileOutput(int No, int time, int ProbeNo) const {
	if (m_FileRecord)
	{
		if (ProbeNo == 0)
		{
			// First probe so write the time and a new line
			*m_MyFile << endl;
			*m_MyFile << time << '\t' << No;
		}
		else *m_MyFile << '\t' << No;
	}
	(*m_MyFile).flush();
}
//-----------------------------------------------------------------------------

void Probe_Data::FileAppendOutput(int No, int time) const {
	m_MyFile->open(m_MyFileName, ios::app);
	if (!m_MyFile->is_open())
	{
		g_msg->Warn(static_cast<MapErrorState>(0), "Cannot open file for append: ", m_MyFileName);
		exit(1);
	}
	if (m_FileRecord) { *m_MyFile << time << '\t' << No << endl; }
	m_MyFile->close();
}
//-----------------------------------------------------------------------------

/**
Constructor for probe_data
*/
Probe_Data::Probe_Data(): m_MyFile(nullptr), m_Time(0), m_MyFileName{}, m_FileRecord(false),
                          m_FullLandscapeProbe(false), m_ReportInterval(0), m_NoAreas(0), m_Rect{}, m_NoEleTypes(0),
                          m_NoVegTypes(0), m_NoFarms(0), m_RefVeg{}, m_RefEle{}, m_RefFarms{}, m_TargetTypes{} {
}

//-----------------------------------------------------------------------------

/**
Opens the default probe data output file
*/
ofstream* Probe_Data::OpenFile(const string& a_Nme) {
	m_MyFile = new ofstream(a_Nme);
	if (!m_MyFile->is_open())
	{
		g_msg->Warn(static_cast<MapErrorState>(0), "probe_data::OpenFile - Cannot open file: ", a_Nme);
		exit(1);
	}
	return m_MyFile;
}
//-----------------------------------------------------------------------------

/**
Sets the filename for the default probe data output
*/
void Probe_Data::SetFile(ofstream* F) { m_MyFile = F; }

void Population_Manager::PushIndividual(const unsigned a_listindex, TAnimal* a_individual_ptr) {
	int temp_thread_num = omp_get_thread_num();
	// G_RNG_MODE 1: give the newcomer a stable identity unless species code already did. Born while another individual
	// is being stepped: child of that individual (hash of parent and its birth count). Otherwise (start-up, manager
	// code): a founder index. Founders created inside a parallel region get thread-dependent indices; species that do
	// this need to number their founders themselves (SetRngIdFounder).
	if (g_get_rng_mode_fnc() == 1 && a_individual_ptr->GetRngId() == 0) {
		RngAgentState* parent = g_rng_get_agent_fnc();
		if (parent != nullptr) a_individual_ptr->RngState()->id = g_rng_child_id_fnc(parent);
		else if (omp_in_parallel() && temp_thread_num < static_cast<int>(m_rng_parallel_count.size())) {
			// Created in a parallel region outside any individual's step (e.g. beetle larvae hatching from the per-thread
			// egg lists, founders placed per thread): the shared counter would follow thread timing, so number them per
			// (step, thread) instead. Each thread works through its own share in a fixed order, so this repeats at a fixed
			// thread count (not across thread counts; that needs species code, e.g. an id carried by each egg).
			auto& c = m_rng_parallel_count[temp_thread_num];
			const uint32_t step = g_rng_step_fnc();
			if (c.first != step) { c.first = step; c.second = 0; }
			const uint64_t index = (static_cast<uint64_t>(step) << 40) ^ (static_cast<uint64_t>(temp_thread_num) << 32) ^ c.second++;
			a_individual_ptr->SetRngIdFounder((static_cast<uint32_t>(m_population_type) + 1u) | 0x8000u, index);
		}
		else a_individual_ptr->SetRngIdFounder(static_cast<uint32_t>(m_population_type) + 1u, m_rng_founder_count++);
		// Another manager of the same species (e.g. colony 3 of an apiary): its founders get their own identities, and so
		// do their descendants, whose ids come from their parents. Manager 0 keeps exactly the ids above.
		if (parent == nullptr && m_rng_instance != 0)
			a_individual_ptr->RngState()->id = almass_rng::mix64(a_individual_ptr->GetRngId() ^ almass_rng::mix64(0x494E5354ull + m_rng_instance)); // "INST"
	}
	//cout<<"Pushing individual to list index: "<<a_listindex<<" and thread number: "<<temp_thread_num<<endl;
	TheSubArrays[a_listindex][temp_thread_num]->push_front(a_individual_ptr);
}
//-----------------------------------------------------------------------------

int PopulationManagerList::SupplyActivePopulationsCount() {
	return std::accumulate(m_populationarray.begin(), m_populationarray.end(), 0);
}
//-----------------------------------------------------------------------------
