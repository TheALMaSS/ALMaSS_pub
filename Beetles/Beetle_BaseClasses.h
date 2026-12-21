/*
// Last modified by Chris Topping 6 July 2026
* * * * * * * * * ** * * * * * * * * ** * * * * * * * * ** * * * * * * * * ** * * * * * * * * ****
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
* * * * * * * * * ** * * * * * * * * ** * * * * * * * * ** * * * * * * * * ** * * * * * * * * *****

//Version modified 10th April 2023 by C.J.Topping
*/

/**
 * @file Beetle_BaseClasses.h
 * @brief Shared base classes for all ALMaSS ground-beetle and ladybird models.
 *
 * Declares the life-stage class hierarchy (egg list, larva, pupa, adult), the
 * common behavioural state machine, and the population manager from which the
 * species realisations (Bembidion, Poecilus, Ladybird) inherit. The intent is
 * that this header carries only genus-general structure and mechanism; any
 * value that is species-specific should be set by the derived species class.
 *
 * @warning Some parameter defaults that historically originate from
 *          Bembidion lampros still reside in the base implementation
 *          (Beetle_BaseClasses.cpp). They are documented there as fallbacks
 *          and flagged for the planned move to per-species defaults.
 * @note Comments only follow the MIDox dual-audience convention: the header
 *       documents the interface, the .cpp documents the implementation.
 */
#ifndef Beetle_BaseH
#define Beetle_BaseH


#include <Landscape/ls.h>
#include <unordered_set>

#include <iostream>
#include <memory>
#include <vector>
#include <forward_list>

#include "../BatchALMaSS/PopulationManager.h"
#include "../BatchALMaSS/MovementMap.h"
#include "../BatchALMaSS/PositionMap.h"
#include "Beetle_toletov.h"
#include "../Collembola/CollembolaPreyLink.h"
#include "BatchALMaSS/ALMaSS_Setup.h"
#include <Eigen/Eigen/Dense>

// Forward Declarations
class Landscape;
class Population_Manager;
class Beetle_Population_Manager;
class Ladybird_Base;
class Beetle_Base;

/**
 * \brief One beetle egg: its location and, with keyed random numbers (G_RNG_MODE 1), its identity.
 *
 * m_rng_id is 0 in G_RNG_MODE 0 and is never read there. In mode 1 it is the identity of the individual from the day
 * the egg is laid: a child id of the laying female (or a keyed fallback, see Beetle_Egg_List::NewEggRngId). The egg's
 * own draws (daily and farm-event mortality, extreme temperatures) come from streams keyed by it, and the larva that
 * hatches from the egg keeps it as its identity, so neither depends on which thread holds the egg.
 */
class BeetleEgg : public APoint {
public:
	uint64_t m_rng_id{ 0 };
	BeetleEgg(const int a_x, const int a_y, const uint64_t a_rng_id) : APoint(a_x, a_y), m_rng_id(a_rng_id) {}
};
/** \brief This is the container type used to represent the eggs laid on a given day */
using TListOfEggs = std::vector<std::forward_list<BeetleEgg>>;
extern int g_thread_count;

// ------------------- Start Enumerations -------------------
/** \brief The enumeration lists all beetle behavioural states used by all the beetle species */
enum TTypesOfBeetleState : unsigned {
	tobs_Initiation = 0,
	// Egg, larvae and pupae
	tobs_Developing,
	// Egg
	// Larva
	tobs_NextStage,
	// Pupa
	tobs_Emerging,
	// Adult
	tobs_Foraging,
	tobs_Aggregating,
	tobs_Hibernating,
	tobs_Dispersing,
	// Destroy (all)
	tobs_BDying,
	tobs_Destroy
}; // TTypesOfBeetleState enum

/**
* \brief The enumeration lists all beetle life stages modelled
* Beetles are holometabolites (have complete metamorphosis)
*/
enum BeetleObjects: unsigned {
	bob_Egg = 0,
	bob_Larva1,
	bob_Larva2,
	bob_Larva3,
	bob_Pupa,
	bob_Adult,
	bob_foobar
}; // BeetleObjects enum
//------------------- EndEnumerations -------------------

// ------------------------------------------------------------------------------------------
//                             Start PointDirection                          
/// ------------------------------------------------------------------------------------------
/** \brief An extended point structure for movement with direction */
class PointDirection {
public:
	int m_x;
	int m_y;
	unsigned m_direction;

	PointDirection(const int a_x, const int a_y, const unsigned a_dir) {
		m_x = a_x;
		m_y = a_y;
		m_direction = a_dir;
	}

	PointDirection() {
		// Default constructor
		m_x = -1;
		m_y = -1;
		m_direction = -1;
	}
};

// -------------------- End PointDirection class --------------------                          

// ------------------------------------------------------------------------------------------
//                          Start struct_Beetle                          
// ------------------------------------------------------------------------------------------
/** \brief A data class for Beetle data
 *
 * This class is used by Population Manager when creating new beetle objects
 * */
class Struct_Beetle {
public:
	int m_x{0};
	int m_y{ 0 };
	Landscape* m_l {nullptr};
	Beetle_Population_Manager* m_bpm{ nullptr };
	/** \brief used to pass species specific parameters if needed */
	int m_UserDefined{ 0 };
	/** \brief G_RNG_MODE 1: identity for the new individual (0 = let Population_Manager::PushIndividual assign one) */
	uint64_t m_rng_id{ 0 };
	/** \brief Sewage-sludge dose carried into the next life stage (larva -> larva/pupa -> adult); zero otherwise */
	CollembolaPreyLink::Dose m_sludge_dose{};
	Struct_Beetle(const int a_x, const int a_y, Landscape* a_l, Beetle_Population_Manager* a_bpm) {
		m_x = a_x;
		m_y = a_y;
		m_l = a_l;
		m_bpm = a_bpm;
	}
};

// -------------------- End struct_Beetle class --------------------                         

// ------------------------------------------------------------------------------------------
//                          Start Beetle_Base                          
// ------------------------------------------------------------------------------------------
/**
 * @class Beetle_Base
 * @brief Common base for every beetle life-stage object.
 *
 * Holds the state shared by all life stages of a beetle individual: current
 * behavioural state, link to the population manager, life-stage identity, and
 * the per-location density bookkeeping used by density-dependent processes.
 * The concrete life stages (egg list, larva, pupa, adult) derive from this
 * class and supply the stage-specific BeginStep()/Step() behaviour.
 *
 * @note Pure-virtual BeginStep() and Step() force every derived stage to define
 *       its own daily scheduling.
 * @see Beetle_Egg_List, Beetle_Larvae, Beetle_Pupae, Beetle_Adult
 * @see Beetle_Population_Manager For population-level coordination.
 */
class Beetle_Base : public TAnimal {
public:
	/** \brief Current behavioural state (read-only, for outputs). */
	TTypesOfBeetleState GetBState() const { return m_CurrentBState; }
	/**\brief A list of pointers to the specific map for a beetle lifestage */
	static vector<SimplePositionMapInt*> m_BeetleMaps;
	//static SimplePositionMapInt* m_BeetleEggMapsInt;
protected:
	// + + + + + + + + + + Start Attributes + + + + + + + + + +
	/** \brief  Current behavioural state */
	TTypesOfBeetleState m_CurrentBState{ tobs_Initiation };
	/** \brief  Pointer to the population manager */
	Beetle_Population_Manager* m_OurPopulation{ nullptr };
	/** \brief Current body burden of pesticide */
	double m_BodyBurden{ -1.0 };
	/** \brief Sludge burden from soil (larvae, pupae) or Collembola prey (adults); CollembolaPreyLink, sludge build only */
	CollembolaPreyLink::Dose m_sludge_dose;
public:
	/** \brief The sewage-sludge dose, read when this beetle moves into its next life stage */
	const CollembolaPreyLink::Dose& SupplySludgeDose() const { return m_sludge_dose; }
	/** \brief Sets the dose carried over from the previous life stage (after Init(), which resets it) */
	void SetSludgeDose(const CollembolaPreyLink::Dose& a_dose) { m_sludge_dose = a_dose; }
protected:
	/** \brief Collembola prey link at the end of the day: sludge dose (soil contact if a_soil, else
	diet) and the daily output. a_stage: 1 larva, 2 pupa, 3 adult. No-op unless the link is on and
	this is a link predator (Bembidion). */
	void PreyLinkEndStep(int a_stage, bool a_soil);
public:
	/** \brief Which predator of the Collembola prey link this is; pred_none unless overridden (Bembidion) */
	virtual int PreyLinkPredator() const { return CollembolaPreyLink::pred_none; }
protected:
	/** \brief Current effect probability */
	double m_CurrentPppEffectProb{ -1.0 };
	/** \brief This is a useful parameter holding the beetle type (this includes larval stages)*/
	unsigned m_Lifestage{ 0 };
	/**  \brief Day degree constant, the target to reach before next stage */
	static vector<double> m_DevelopmentConstants;

	/* - - - - - - - - - - Static members used for parameter input - - - - - - - - - -*/
	/* Using these for model parameters is optional, but SHOULD be done in cases of time/memory - sensitive parameters.*/

	/**\brief Probabilty of adult movement by distance to be defined by the probability type and parameters*/
	static std::unique_ptr<probability_distribution> m_Move_distribution;
	/**\brief the list of tovs that are suitable for hibernation */
	static TTovList m_BeetleSuitableForHibernation;
	/**\brief the list of toles that the beetles are allowed to reproduce upon */
	static TToleList m_BeetleReproductionLandscape;
	/**\brief the list of toles that the beetles are allowed to reproduce upon but that yield half of normal fertility (a general mechanism; used, e.g., by Bembidion) */
	static TToleList m_BeetleHalfReproductionLandscape;
	/** \brief Day degrees required before dispersal */
	static int m_DispersalDayDegrees; // DK/PL = 8; NL = 48
	/** \brief The depth of the surrounding cells for density dependence calculations in adults */
	static int m_DDepRange;
	/** \brief The number of tries allowed to find a short range legal move */
	static int m_MaxShortRangeAttempts;
	/* - - - - - - - - - - End Static Members for parameters - - - - - - - - - -*/
	/**\brief Set the soiltemperature category used for calculating mortality steps */
	static int m_TodaysTempCategory;

	// + + + + + + + + + + End Attributes + + + + + + + + + +

	/** \brief Init for a beetle object */
	virtual void Init(Beetle_Population_Manager* a_bpm_ptr);
	/**\brief the farming event mortality. This is the function that is used for all the beetles. It calls methods that are re-defined by object and by method. */
	bool OnFarmEvent(FarmToDo event) override;
	/** Replaces the base class CheckManagement for beetles. Checks for response to management at a the current */
	virtual bool CheckManagementBeetle() {
		FarmToDo event;
		int i = 0;
		while ((event = static_cast<FarmToDo>(m_OurLandscape->SupplyLastTreatment(m_Location_x, m_Location_y, &i))) !=
			sleep_all_day) {
			return OnFarmEvent(event);
		}
		return false;
	}

	/** \brief Basic movement for beetle */
	//virtual void Move();
	/** \brief Temp related mortality-- originally 0 for a standard beetle*/
	virtual double TempRelatedMortality() { return 0; }
	/**\brief range at which density dependent mortality is applied - base class does not override, but others might need to*/
	virtual int GetDDepthRange() const { return m_DDepRange; }
	/**\brief The function that calculates the cumulative probability for the movement direction. It calls the movement factor method and processes ints result to adjust "p" (by reference) */
	//void getHopProbabilities(double(&p)[8], int);
	/**\brief  Moves the beetle 1m in any direction depending on whether the move is allowed */
	void Beetle_1M_Move(int a_dist);
	/** \brief If true, a short move into a guard cell held by another thread is cancelled (the beetle stays).
	 * Off for carabids (unchanged behaviour); ladybirds turn it on because they change aphid cells where they are. */
	virtual bool StayIfGuardBusy() const { return false; }
	/** \brief The virtual method: by default all locations are allowed */
	virtual bool IsLocationAllowed(int x, int y) { return true; }
	/**\brief returns the length of the short range hop  */
	virtual double GetShortRangeDistance() const { return 1; }
	/**\brief function that calculates the factor that is taken into account when considering the movement of the individual */
	virtual double MovementFactor(int x, int y, int x1, int y1) { return 0.0; }
	/**\brief Checks daily mortality returns true on death, default, no death */
	virtual bool DailyMortality() { return false; }
	/**\brief method returns the rate of the background mortality*/
	virtual double GetDailyMortalityRate() const { return 0; }
	/* - - - - - - - - - - Start functions with forced override - - - - - - - - - -*/
	/** \brief Handle pesticide events code for the beetle */
	virtual void InternalPesticideHandlingAndResponse() {
	}

	/* - - - - - - - - - - End functions with forced override - - - - - - - - - -*/

public:
	/** \brief Beetle_Base Constructor */
	Beetle_Base(int a_x, int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr);
	/** \brief ReInit for object pool */
	virtual void ReInit(int a_x, int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr);
	/** \brief  BeginStep - pure virtual function: *has* to be implemented in the derived classes*/
	void BeginStep() override = 0;
	/** \brief  Step - pure virtual function: *has* to be implemented in the derived classes*/
	void Step() override = 0;
	/** \brief Used to force a beetle state (e.g. at start of the simulation) */
	virtual void SetState(const TTypesOfBeetleState a_state) { m_CurrentBState = a_state; }
	/** \brief  Common state Die */
	virtual void StDie();
	/** \brief  For experimental purposes */
	void CopyMyself(int a_beetle); // NOLINT(clang-diagnostic-overloaded-virtual)
	/**\brief The density dependent mortality calculation (cannibalism) defaults to none */
	virtual bool GetDensityDependentMortality() { return false; }
	/**\brief Kills the beetle - this version forces the beetle to re-enter the Step code and call st_Dying*/
	void KillAndRemoveFromMap();
	/** \brief The method increases the number of beetles in this specific location by one. Used when called by a beetle of different lifestage than the one incremented */
	void IncDensity(int a_x, int a_y, int a_lifestage) {
		//if(a_lifestage == 0){
		//	m_BeetleEggMapsInt->IncMapValue(a_x, a_y);
		//	return;
		//}
		m_BeetleMaps[a_lifestage]->IncMapValue(a_x, a_y);
	}
	/** \brief The method decreases the number of beetles in this specific location by one */
	void DecDensity(int a_x, int a_y) {
		//if(m_Lifestage == 0){
		//	m_BeetleEggMapsInt->DecMapValue(a_x, a_y);
		//	return;
		//}
		m_BeetleMaps[static_cast<int>(m_Lifestage)]->DecMapValue(a_x, a_y);
	}
	/** \brief The method decreases the number of beetles in this specific location by one */
	void KillOneInMap(int a_x, int a_y,int a_lifestage) {
		//if(a_lifestage == 0){
		//	m_BeetleEggMapsInt->DecMapValue(a_x, a_y);
		//	return nullptr;
		//}
		m_BeetleMaps[a_lifestage]->DecMapValue(a_x, a_y);
	}
	/** \brief The method increases the number of beetles in this specific location by one */
	void IncDensity(const int a_x, const int a_y) {
		//if(static_cast<int>(m_Lifestage) == 0){
		//	m_BeetleEggMapsInt->IncMapValue(a_x, a_y);
		//	return;
		//}
		m_BeetleMaps[static_cast<int>(m_Lifestage)]->IncMapValue(a_x, a_y);
	}
	/** \brief The method decreases the number of beetles in this specific location by one. Used when called by a beetle of different lifestage than the one dying */
	void DecDensity(const int a_x, const int a_y, const int a_lifestage) {
		//if(static_cast<int>(a_lifestage) == 0){
		//	m_BeetleEggMapsInt->DecMapValue(a_x, a_y);
		//	return;
		//}
		m_BeetleMaps[a_lifestage]->DecMapValue(a_x, a_y);
	}
	/** \brief The method to return the number of beetles in this specific location */
	int GetDensity(int a_x, int a_y) const;
	/** \brief The method to return the number of beetles in this specific location for a given stage */
	static int GetDensityStage(int a_x, int a_y, unsigned a_stage);
	/** \brief The method to return the number of beetles in this specific location with a range */
	int GetDensityRange(int a_x, int a_y, int a_range) const;
	/** \brief The method to return the number of beetles in this specific location, summing multiple stages */
	static int GetDensityStages(int a_x, int a_y, int a_numberstageStart, int a_numberstangeEnd);
	/** \brief The method to return the number of beetles in this specific location with a range */
	int GetDensityRangeEdge(int a_x, int a_y, int a_range) const;
	/** \brief The method to return the number of beetles in this specific location with a range, summing multiple stages */
	static int GetDensityRangeStages(int a_x, int a_y, int a_range, int a_numberstageStart, int a_numberstangeEnd);
	/**\brief the method returns the larvae development constant to be used in day degrees calculation */
	virtual double GetDevelopmentConstants(const int a_i) const { return m_DevelopmentConstants[a_i]; }
	/* - - - - - - - - - - Start Setting Static Members - - - - - - - - - -*/
	/**  \brief Set the day degree constant */
	static void SetDevelopmentConstants(const std::vector<double>& a_value) { m_DevelopmentConstants = a_value; }
	/** \brief Read-only access to the shared development constants (used for parameter validation). */
	static const vector<double>& GetDevelopmentConstantsVec() { return m_DevelopmentConstants; }
	/**\brief Set the soil temperature category used for calculating mortality steps */
	static void SetTodaysTempCategory(int a_category) {	m_TodaysTempCategory = a_category; }
	/**\brief Set the movement distribution */
	static void SetMoveDistribution(const string& a_type_str, const string& a_args_str);
	/**\brief Set the list of tovs that are suitable for hibernation */
	static void SetBeetleSuitableForHibernation(const TTovList& a_list) { m_BeetleSuitableForHibernation = a_list; }
	/**\brief Set the list of toles that the beetles are allowed to reproduce upon */
	static void SetBeetleReproductionLandscape(const TToleList& a_list) { m_BeetleReproductionLandscape = a_list; }
	/**\brief Set the list of toles that the beetles are allowed to reproduce upon but that yield half of normal fertility (a general mechanism; used, e.g., by Bembidion) */
	static void SetBeetleHalfReproductionLandscape(const TToleList& a_list) {
		m_BeetleHalfReproductionLandscape = a_list;
	}
	/** \brief Set the day degrees required before dispersal */
	static void SetDispersalDayDegrees(const int a_value) { m_DispersalDayDegrees = a_value; }
	/** \brief Set maximum steps for short range attempts */
	static void SetMaxShortRangeAttempts(const int a_value) { m_MaxShortRangeAttempts = a_value; }
	/** \brief  Set density-dependent range parameter */
	static void SetDDepRange(const int a_value) { m_DDepRange = a_value; }
	/** \brief  Size the lifestage map */
	static void SizeBeetleMap(const int a_value) {
		m_BeetleMaps.resize(a_value);
	}
	/** \brief  Set lifestage map */
	static void SetBeetleMap(const int a_value, SimplePositionMapInt* a_map_ptr) {
		m_BeetleMaps[a_value] = a_map_ptr;
	}
	/** \brief The function that draws the random number and checks in which interval in the probabilities vector are we
    * This would be the direction the beetle will take */
	static int ChooseDirection(const double(&a_probabilities)[8]) {
		const double number = g_rand_uni_fnc(); //between 0 and 1
		for (int i = 0; i < 8; i++) {
			if (a_probabilities[i] >= number) {
				return i;
			}
		}
		// random number max is 1, probabilities vector should have 1 at some place, if not, throw an error
		g_msg->Warn(WARN_BUG, " Ladybird_Base::ShortHopDirection: ", "Wrong probabilities array received");
		exit(-1);
	}
	/** \brief  Return the beetle state as an integer */
	int WhatState() override { return int(m_CurrentBState); }

	/* - - - - - - - - - - Start Static Member Access - - - - - - - - - -*/
	// This section is where a static member needs to be accessed to get its value from outside the class as well as within.
	/* - - - - - - - - - - End Static Member Access - - - - - - - - - -*/

	/* - - - - - - - - - - Start public functions with forced override - - - - - - - - - -*/
	/* ----------
	* Below we have mortality and other functions that return values that might be specific to a life stage, hence they should be here but
	* must be overriden later if used
	*------------ */
	/** \brief Mortality by Strigling: similar for all forms-- should use base class method**/
	virtual double GetStriglingMortality() const { return 0; }
	/**\brief the method overrides the method that returns the mortality due to soil cultivation*/
	virtual double GetSoilCultivationMortality() const { return 0; }
	/** \brief Mortality from non-inversion tillage (heavy stubble cultivator, heavy cultivator, shallow harrow). Unless set
	 * (BEETLE_*NONINVSOILMORT) it is the soil cultivation (plough) value, as it always was. */
	virtual double GetNonInversionSoilMortality() const { return GetSoilCultivationMortality(); }
	/**\brief the method overrides the method that returns the mortality due to insecticide application */
	virtual double GetInsecticideApplication() const { return 0; }
	/**\brief the method overrides the method that returns the mortality due to harvest */
	virtual double GetHarvestMortality() const { return 0; }
	/* - - - - - - - - - - End public functions with forced override - - - - - - - - - -*/
};

// -------------------- End Beetle_Base class --------------------                         

// ------------------------------------------------------------------------------------------
//                          Start Beetle_Egg_List                          
// ------------------------------------------------------------------------------------------
/**
\brief
The class describing the beetle Egg_List objects
*/
class Beetle_Egg_List : public Beetle_Base {
	/** The egg list is an optimisation to reduce memory and time to run
	   it means that there are only 365 of them possible and that each on contains
	   all the eggs laid on that day. The only real problem is that there is no longer a link from parent to
	   offspring - so this version cannot be used with genetics without adding the genes to the APoint struct.\n
	*/
public:
	/** \brief Egg_List class constructor */
	Beetle_Egg_List(int today, Beetle_Population_Manager* a_bpm_ptr, Landscape* L);
	~Beetle_Egg_List() {
		delete[] m_EggNumberArray;
	}
	/** \brief Egg_List class Step code */
	void Step() override;
	/** \brief Egg_List class BeginStep code */
	void BeginStep() override;
	/** \brief Add an egg to the list */
	void AddEgg(const int x, const int y) {
		const BeetleEgg E(x, y, g_get_rng_mode_fnc() == 1 ? NewEggRngId(x, y) : 0);
		m_EggList[omp_get_thread_num()].push_front(E);
		m_EggNumberArray[omp_get_thread_num()]++;
		#pragma omp atomic
		m_EggNumber++;
		IncDensity(x, y);
	}

	TListOfEggs* GetEggPointList() { return &m_EggList; }

	/** \brief The function to assign eggs to distribute evenly to threads. */
	void DistributeEggs();

	/** \brief Empty the egg list */
	void Clear() { 
		int max_thread_num = g_thread_count;
		for(int i = 0; i < max_thread_num; i++) {
			m_EggList[i].clear();
			m_EggNumberArray[i] = 0;
		}
		m_EggNumber = 0;

	}
	TListOfEggs* GetEggList() { return &m_EggList; }
	/**\brief supplies the x-coordinate of a specific egg in the list */
	void Supply_m_Location(const int i, int& a_x, int& a_y) const {
		int max_thread_num = g_thread_count;
		int number = 0;
		int thread_found = 0;
		for(int j = 0; j < max_thread_num; j++) {
			int temp_number = m_EggNumberArray[j];
			number += temp_number;
			if(number >= i) {
				thread_found = j;
				number = i - (number - temp_number); 
				break;
			}
		}
		auto l_point = m_EggList[thread_found].begin();
		std::advance(l_point, number);
		a_x = (*l_point).m_x; 
		a_y = (*l_point).m_y;
	}
	/** \brief Returns the total egg population size for a day */
	int SupplyEggNumber() const {
		return m_EggNumber;
	}

	/* - - - - - - - - - - Start Setting Static Members - - - - - - - - - -*/
	/**   \brief  Set egg soil mortality parameter */
	static void SetEgg_SoilCultivationMortality(const double a_value) { m_Egg_SoilCultivationMortality = a_value; }
	static void SetEgg_NonInvSoilMortality(const double a_value) { m_Egg_NonInvSoilMortality = a_value; }
	/**   \brief  Set Larval insecticide mortality parameter */
	static void SetEgg_InsecticideApplication(const double a_value) { m_Egg_InsecticideApplication = a_value; }
	/**  \brief Set the daily fixed mortality probability */
	static void SetDailyEggMort(const double a_value) { m_DailyEggMort = a_value; }
	/**   \brief  Set mechanical weeding mortality parameter */
	static void SetEgg_StriglingMort(const double a_value) { m_Egg_StriglingMort = a_value; }
	/**   \brief  Set harvest mortality parameter */
	static void SetEgg_HarvestMort(const double a_value) { m_Egg_HarvestMort = a_value; }
	/** Set body burden elimination rate for egg */
	static void SetEggPppElimRate(const double a_rate) { m_BeetleEggPPPElimRate = a_rate; }
	/** Set body PPP threshold */
	static void SetEggPppThreshold(const double a_thresh) { m_BeetleEPPPThreshold = a_thresh; }
	/** Set body PPP effect probability */
	static void SetEggPppEffectProb(const double a_conc) { m_BeetleEPPPEffectProb = a_conc; }
	/** Set  PPP effect decay */
	static void SetEggPppEffectProbDecay(const double a_decay) { m_BeetleEPPPEffectProbDecay = a_decay; }
	/* - - - - - - - - - - End Setting Static Members - - - - - - - - - -*/

	/* - - - - - - - - - - Start Static Member Access - - - - - - - - - -*/
	// This section is where a static member needs to be accessed to get its value from outside
	// the class as well as within.
	/* - - - - - - - - - - End Static Member Access - - - - - - - - - -*/

	/* - - - - - - - - - - Start public functions with forced override - - - - - - - - - -*/
	/* Below we have mortality and other functions that return values that might be specific to a life stage, hence they should be here and
	* are overridden from the base class
	*/
	/** \brief Mortality by Strigling: similar for all forms-- should use base class method**/
	double GetStriglingMortality() const override { return m_Egg_StriglingMort; }
	/**\brief the method overrides the method that returns the mortality due to soil cultivation*/
	double GetSoilCultivationMortality() const override { return m_Egg_SoilCultivationMortality; }
	double GetNonInversionSoilMortality() const override { return m_Egg_NonInvSoilMortality < 0 ? m_Egg_SoilCultivationMortality : m_Egg_NonInvSoilMortality; }
	/**\brief the method overrides the method that returns the mortality due to insecticide application */
	double GetInsecticideApplication() const override { return m_Egg_InsecticideApplication; }
	/**\brief the method overrides the method that returns the mortality due to harvest */
	double GetHarvestMortality() const override { return m_Egg_HarvestMort; }
	/** \brief Extreme temperature mortality, this is only used for ladybird for now.*/
	void ExtremeTempMortality(double a_threshold);
	/** \brief Death caused by cannibalism. This is only used by lady birds.*/
	void CannibalismMortality(Eigen::MatrixXi& a_death_map, int& a_kill_num);
	/* - - - - - - - - - -End public functions with forced override - - - - - - - - - -*/

protected:
	/** \brief G_RNG_MODE 1: identity of a new egg (see BeetleEgg) */
	uint64_t NewEggRngId(int a_x, int a_y) const;
	/* + + + + + + + + + + Start Attributes + + + + + + + + + + */
	/** \brief The list of eggs */
	TListOfEggs m_EggList;
	/** \brief Records the day hatched for development calculations */
	int m_DayMade;
	/* - - - - - - - - - - Start static members used for parameter input - - - - - - - - - -*/
	/**  \brief Daily fixed mortality probability */
	static double m_DailyEggMort;
	/**   \brief  The egg soil mortality parameter */
	static double m_Egg_SoilCultivationMortality;
	static double m_Egg_NonInvSoilMortality; ///< < 0: use the soil cultivation value
	/**   \brief  The egg harvest mortality parameter */
	static double m_Egg_HarvestMort;
	/**   \brief  The egg strigling mortality parameter */
	static double m_Egg_StriglingMort;
	/**   \brief  The egg insecticide mortality parameter */
	static double m_Egg_InsecticideApplication;
	/** Set PPP elimination rate */
	static double m_BeetleEggPPPElimRate;
	/** Set body PPP effect threshold */
	static double m_BeetleEPPPThreshold;
	/** Set body PPP effect probability */
	static double m_BeetleEPPPEffectProb;
	/** Set PPP decay */
	static double m_BeetleEPPPEffectProbDecay;
	/* - - - - - - - - - - End static members used for parameter input - - - - - - - - - -*/
	/* + + + + + + + + + + End Attributes + + + + + + + + + + */

	/* - - - - - - - - - - Start functions with forced override - - - - - - - - - -*/
	/** \brief Handle pesticide events code for the beetle */
	void InternalPesticideHandlingAndResponse() override;
	/* - - - - - - - - - -End functions with forced override - - - - - - - - - -*/

	/** \brief Egg_List state development */
	virtual TTypesOfBeetleState St_Develop();
	/** \brief Egg_List state hatching */
	virtual TTypesOfBeetleState St_Hatch();
	/**\brief Checks daily mortality returns true on death */
	bool DailyMortality() override;
	/** \brief Variable to record the egg number. */
	int m_EggNumber{ 0 };
	/** \brief The array store the egg number handled by each thread. */
	int* m_EggNumberArray;

};

// -------------------- End Beetle_Egg_List class --------------------                          

// ------------------------------------------------------------------------------------------
//                          Start Beetle_Larvae                           
// ------------------------------------------------------------------------------------------
/**
 * @class Beetle_Larvae
 * @brief A beetle larva, covering all larval instars.
 *
 * Implements larval development by day-degree accumulation and larval
 * mortality (temperature-related, density-dependent/cannibalism, and the
 * management-related sources shared across stages). The instar is tracked in
 * m_LarvalStage; species set the number of instars via the population manager.
 *
 * @note Virtual inheritance from Beetle_Base is used because the ladybird
 *       model (and possible future species) combine larval and other roles.
 * @see Beetle_Base, Beetle_Pupae
 */
class Beetle_Larvae : virtual public Beetle_Base { // virtual used here because of double inheritance potential in ladybird and possible future species models
public:
	/** \brief constructor for Larvae  */
	Beetle_Larvae(int a_x, int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr);
	/** \brief ReInit for object pool */
	void ReInit(int a_x, int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr) override;
	/** \brief Larvae class BeginStep code */
	void BeginStep() override;
	/** \brief Larvae Step code */
	void Step() override;
	/** \brief Larvae EndStep code */
	void EndStep() override;
	/** \brief Kill this larva */
	//virtual void KillThis() override;
	/** Get body burden elimination rate for adults */
	static double GetLarvalPPPElimRate() { return m_BeetleLarvalPPPElimRate; }
	/** Get body PPP threshold */
	static double GetLPPPThreshold() { return m_BeetleLPPPThreshold; }
	/** Get body PPP effect probability */
	static double GetLPPPEffectProb() { return m_BeetleLPPPEffectProb; }
	/** Get body PPP effect probability */
	static double GetLPPPEffectProbDecay() { return m_BeetleLPPPEffectProbDecay; }
	/**\brief The larval development calculation */
	bool getDevelopment() const;
	/**\brief The larval density dependent mortality calculation (cannibalism)*/
	bool GetDensityDependentMortality() override;

	/* - - - - - - - - - - Start Setting Static Members - - - - - - - - - -*/
	/**   \brief  Set Larval soil mortality parameter */
	static void SetLarva_SoilCultivationMortality(const double a_value) { m_Larva_SoilCultivationMortality = a_value; }
	static void SetLarva_NonInvSoilMortality(const double a_value) { m_Larva_NonInvSoilMortality = a_value; }
	/**   \brief  Set Larval insecticide mortality parameter */
	static void SetLarva_InsecticideApplication(const double a_value) { m_Larva_InsecticideApplication = a_value; }
	/** Set body burden elimination rate for larva */
	static void SetLarvalPPPElimRate(const double a_rate) { m_BeetleLarvalPPPElimRate = a_rate; }
	/** Set body PPP threshold */
	static void SetLPPPThreshold(const double a_thresh) { m_BeetleLPPPThreshold = a_thresh; }
	/** Set body PPP effect probability */
	static void SetLPPPEffectProb(const double a_conc) { m_BeetleLPPPEffectProb = a_conc; }
	/** Set  PPP effect decay */
	static void SetLPPPEffectProbDecay(const double a_decay) { m_BeetleLPPPEffectProbDecay = a_decay; }
	/**   \brief  Storage for density-dependent mortality parameter */
	static void SetLDDepMort0(const int a_value) { m_LDDepMort0 = a_value; }
	/**   \brief  Storage for density-dependent mortality parameter */
	static void SetLDDepMort1(const double a_value) { m_LDDepMort1 = a_value; }
	/**  \brief Set the daily fixed mortality probability */
	static void SetDailyLarvaMort(const double a_value) { m_DailyLarvaeMort = a_value; }
	/**  \brief Set the daily fixed mortality probability based on the larval stages and temperature */
	static void SetLarvalDailyMort(const vector<double>& a_value, const int a_numLarvalStages, const int a_catagories) {
		m_LarvalDailyTMort.resize(a_numLarvalStages);
		for (int i = 0; i < a_numLarvalStages; i++)
			for (int j = 0; j < a_catagories; j++){
				m_LarvalDailyTMort[i].push_back(a_value[i * a_catagories + j]);
			}
	}

	/**   \brief  Set mechanical weeding mortality parameter */
	static void SetLarva_StriglingMort(const double a_value) { m_Larva_StriglingMort = a_value; }
	/**   \brief  Set harvest mortality parameter */
	static void SetLarva_HarvestMort(const double a_value) { m_Larva_HarvestMort = a_value; }
	/* - - - - - - - - - - End Setting Static Members - - - - - - - - - -*/

	/* - - - - - - - - - - Start Static Member Access - - - - - - - - - -*/
	// This section is where a static member needs to be accessed to get its value from outside
	// the class as well as within.
	/* - - - - - - - - - - End Static Member Access - - - - - - - - - -*/

	/* - - - - - - - - - - Start public functions with forced override - - - - - - - - - -*/
	/** \brief Mortality by mechanical weeding - method override specific to larvae*/
	double GetStriglingMortality() const override { return m_Larva_StriglingMort; }
	/**\brief The method overrides the base class method that returns the mortality due to soil cultivation*/
	double GetSoilCultivationMortality() const override { return m_Larva_SoilCultivationMortality; }
	double GetNonInversionSoilMortality() const override { return m_Larva_NonInvSoilMortality < 0 ? m_Larva_SoilCultivationMortality : m_Larva_NonInvSoilMortality; }
	/**\brief The method overrides the base class method that returns the mortality due to insecticide application */
	double GetInsecticideApplication() const override { return m_Larva_InsecticideApplication; }
	/**\brief The method overrides the base class method that returns the mortality due to harvest */
	double GetHarvestMortality() const override { return m_Larva_HarvestMort; }
	/* - - - - - - - - - - End public functions with forced override - - - - - - - - - -*/

protected:
	/* + + + + + + + + + + Start Attributes + + + + + + + + + + */
	/** \brief Record larvae day degrees */
	double m_AgeDegrees = {0};
	/** Records the day hatched for development calculations */
	int m_DayMade = { 0 };
	/** \brief Current larval growth stage (1-3), used as a small speed hack */
	int m_LarvalStage = {0};

	/* - - - - - - - - - - Start static members used for parameter input - - - - - - - - - -*/
	/**  \brief Daily fixed mortality probability */
	static double m_DailyLarvaeMort;
	/**  \brief Daily fixed mortality probability based on three larval stages and temperature */
	static std::vector<std::vector<double>> m_LarvalDailyTMort;
	/**   \brief  Storage for density-dependent mortality parameter */
	static int m_LDDepMort0; // Must be range 1-8
	/**   \brief  Storage for density-dependent mortality parameter */
	static double m_LDDepMort1; // 0-100
	/**   \brief  The larva soil mortality parameter */
	static double m_Larva_SoilCultivationMortality;
	static double m_Larva_NonInvSoilMortality; ///< < 0: use the soil cultivation value
	/**   \brief  The larva harvest mortality parameter */
	static double m_Larva_HarvestMort;
	/**   \brief  The larva strigling mortality parameter */
	static double m_Larva_StriglingMort;
	/**   \brief  The larva insecticide mortality parameter */
	static double m_Larva_InsecticideApplication;
	/** \brief the daily elimination rate for pesticides */
	static double m_BeetleLarvalPPPElimRate;
	/** \brief PPP effects threshold */
	static double m_BeetleLPPPThreshold;
	/** \brief Effect probability on threshold exceedance */
	static double m_BeetleLPPPEffectProb;
	/** \brief Effect probability on threshold exceedance */
	static double m_BeetleLPPPEffectProbDecay;
	/* - - - - - - - - - -End static members used for parameter input - - - - - - - - - -*/
	/* + + + + + + + + + + End Attributes + + + + + + + + + + */

	/* - - - - - - - - - - Start protected functions with forced override - - - - - - - - - -*/
	/** \brief Handle pesticide events code for the beetle */
	void InternalPesticideHandlingAndResponse() override;
	/* - - - - - - - - - -End protected functions with forced override - - - - - - - - - -*/

	/* ------------------ Start get functions not necessarily needing override -  - - - - - - - - - -*/
	/**\brief the method returns the larval stage (instar) number */
	int getLarvalStage() const { return m_LarvalStage; }
	/** \brief returns temp-related daily mortality rate **/
	static double GetLarvaTDailyMortality(const int a_st, const int a_t) { return m_LarvalDailyTMort[a_st][a_t]; }
	/* ------------------ End get functions not necessarily needing override -  --------------------*/

	/** \brief Larvae state development */
	virtual TTypesOfBeetleState St_Develop();
	/** \brief Larvae state pupation */
	virtual TTypesOfBeetleState St_NextStage();
	/** \brief Determine larval temperature related mortality */
	double TempRelatedMortality() const {
		/**
		The idea here is that we calculate how long a larvae would expect to be
		at a temperature (based on today's temp). We also calculate the background mortality expected at that temperature
		then divide the total mortality by the number of days then apply that mortality today
		The solution used here is to calculate a set of development and daily
		mort for e.g. 5 degree intervals then choose the closest.
		The addition of m_DailyLarvaeMort depends on whether the background mortality is calculated or not, if so this should be zero
		*/
		return m_LarvalDailyTMort[m_LarvalStage][m_TodaysTempCategory] + m_DailyLarvaeMort;
	};
};

// -------------------- End Beetle_Larvae class --------------------                          

// ------------------------------------------------------------------------------------------
//                           Start Beetle_Pupae                          
// ------------------------------------------------------------------------------------------
/**
 * @class Beetle_Pupae
 * @brief A beetle pupa.
 *
 * Models the immobile pupal stage: temperature-driven development to emergence
 * and temperature-dependent pupal mortality. The development duration and the
 * per-day mortality conversion are supplied by the species class.
 *
 * @see Beetle_Larvae, Beetle_Adult
 */
class Beetle_Pupae : virtual public Beetle_Base {
public:
	/** \brief Pupae class constructor */
	Beetle_Pupae(int x, int y, Landscape* L, Beetle_Population_Manager* a_bpm_ptr);
	/** \brief ReInit for object pool */
	void ReInit(int a_x, int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr) override;
	/** \brief Pupae BeginStep code */
	void BeginStep() override;
	/** \brief Pupae Step code */
	void Step() override;
	/** \brief Pupae EndStep code */
	void EndStep() override;

	/* - - - - - - - - - - Start Setting Static Members - - - - - - - - - -*/
	/**  \brief Set the daily fixed mortality probability */
	static void SetDailyPupaeMort(const double a_value) { m_DailyPupaeMort = a_value; }
	/**  \brief Set the max age */
	static void SetPupaMaxAge(const int a_value) { m_Pupa_MaxAge = a_value; }
	/** Set body burden elimination rate for pupa */
	static void SetPupalPPPElimRate(const double a_rate) { m_BeetlePupalPPPElimRate = a_rate; }
	/** Set body PPP threshold */
	static void SetPPPPThreshold(const double a_thresh) { m_BeetlePPPPThreshold = a_thresh; }
	/** Set body PPP effect probability */
	static void SetPPPPEffectProb(const double a_conc) { m_BeetlePPPPEffectProb = a_conc; }
	/** Set body PPP effect probability */
	static void SetPPPPEffectProbDecay(const double a_decay) { m_BeetlePPPPEffectProbDecay = a_decay; }
	/**   \brief  Set Pupal soil mortality parameter */
	static void SetPupa_SoilCultivationMortality(const double a_value) { m_Pupa_SoilCultivationMortality = a_value; }
	static void SetPupa_NonInvSoilMortality(const double a_value) { m_Pupa_NonInvSoilMortality = a_value; }
	/**   \brief  Set Pupal insecticide mortality parameter */
	static void SetPupa_InsecticideApplication(const double a_value) { m_Pupa_InsecticideApplication = a_value; }
	/**   \brief  Set mechanical weeding mortality parameter */
	static void SetPupa_StriglingMort(const double a_value) { m_Pupa_StriglingMort = a_value; }
	/**   \brief  Set harvest mortality parameter */
	static void SetPupa_HarvestMort(const double a_value) { m_Pupa_HarvestMort = a_value; }
	/* - - - - - - - - - - End Setting Static Members - - - - - - - - - -*/

	/* - - - - - - - - - - Start Static Member Access - - - - - - - - - -*/
	// This section is where a static member needs to be accessed to get its value from outside
	// the class as well as within.
	/* - - - - - - - - - - End Static Member Access - - - - - - - - - -*/

	/* - - - - - - - - - - Start functions with forced override - - - - - - - - - -*/
	/** \brief Mortality by Strigling: similar for all forms-- should use base class method**/
	double GetStriglingMortality() const override { return m_Pupa_StriglingMort; }
	/**\brief the method overrides the method that returns the mortality due to soil cultivation*/
	double GetSoilCultivationMortality() const override { return m_Pupa_SoilCultivationMortality; }
	double GetNonInversionSoilMortality() const override { return m_Pupa_NonInvSoilMortality < 0 ? m_Pupa_SoilCultivationMortality : m_Pupa_NonInvSoilMortality; }
	/**\brief the method overrides the method that returns the mortality due to insecticide application */
	double GetInsecticideApplication() const override { return m_Pupa_InsecticideApplication; }
	/**\brief the method overrides the method that returns the mortality due to harvest */
	double GetHarvestMortality() const override { return m_Pupa_HarvestMort; }
	/** \brief Handle pesticide events code for the beetle */
	void InternalPesticideHandlingAndResponse() override;
	/* - - - - - - - - - - End functions with forced override - - - - - - - - - -*/

protected:
	/* + + + + + + + + + + Start Attributes + + + + + + + + + + */
	/** \brief Record pupal day degrees */
	double m_AgeDegrees;
	/** Records the day hatched for development calculations */
	int m_DayMade;
	/* - - - - - - - - - - Start static members used for parameter input - - - - - - - - - -*/
	/**  \brief Daily fixed mortality probability */
	static double m_DailyPupaeMort;
	/**  \brief the mortality due to strigling */
	static double m_Pupa_StriglingMort;
	/**  \brief the mortality due to harvest */
	static double m_Pupa_HarvestMort;
	/** \brief the daily elimination rate for pesticides */
	static double m_BeetlePupalPPPElimRate;
	/** \brief PPP effects threshold */
	static double m_BeetlePPPPThreshold;
	/** \brief Effect probability on threshold exceedance */
	static double m_BeetlePPPPEffectProb;
	/** \brief Effect probability on threshold exceedance */
	static double m_BeetlePPPPEffectProbDecay;
	/**   \brief  The Pupal soil mortality parameter */
	static double m_Pupa_SoilCultivationMortality;
	static double m_Pupa_NonInvSoilMortality; ///< < 0: use the soil cultivation value
	/**   \brief  The pupal insecticide mortality parameter */
	static double m_Pupa_InsecticideApplication;
	/**   \brief  The pupal maximum age, to prevent long survival in cold */
	static int m_Pupa_MaxAge;
	/* - - - - - - - - - -End static members used for parameter input - - - - - - - - - -*/
	/* + + + + + + + + + + End Attributes + + + + + + + + + + */

	/** \brief Pupal state development */
	virtual TTypesOfBeetleState St_Develop();
	/** \brief Pupal state emergence */
	virtual TTypesOfBeetleState St_Emerge();
	/** \brief calculates the length of the pupal stage depending on the temperature */
	int CalcLengthOfStageAtTemp(int a_temp2) const;
	/**\brief method calculates the rate of the background mortality */
	virtual double calcDailyMortChance(int a_temp2, double a_lengthOfStageAtTemp) { return 0.0; }
	/**\brief returns daily background mortality rate */
	double GetDailyMortalityRate() const override { return m_DailyPupaeMort; }
};

//                           End Beetle_Pupae class --------------------                         

// ------------------------------------------------------------------------------------------
//                           Start Beetle_Adult                          
// ------------------------------------------------------------------------------------------
/**
 * @class Beetle_Adult
 * @brief An adult (female) beetle.
 *
 * Carries the active adult behaviours: foraging movement, aggregation,
 * hibernation/dormancy, dispersal, and reproduction. Egg production is driven
 * by temperature through the population manager; reproduction is gated by
 * habitat suitability (the reproduction-landscape lists).
 *
 * @note Only females are represented explicitly; male contribution is implicit.
 * @see Beetle_Base, Beetle_Population_Manager
 */
class Beetle_Adult : virtual public Beetle_Base {
public:
	/** Constructor */
	Beetle_Adult(int a_x, int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr);
	/** \brief ReInit for object pool */
	void ReInit(int a_x, int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr) override;
	/** \brief Adult Step */
	void Step() override;
	/** \brief Adult BeginStep */
	void BeginStep() override;
	/** \brief Adult EndStep */
	void EndStep() override;
	/**\brief set the ability to reproduce to the value given as an argument */
	void SetCanReproduce(const bool a_param) { m_CanReproduce_bool = a_param; }

	/* - - - - - - - - - - Start Setting Static Members - - - - - - - - - -*/
	/** \brief Set body PPP eliminatation rate */
	static void SetAdultPPPElimRate(const double a_rate) { m_BeetleAdultPppElimRate = a_rate; }
	/** \brief Set body PPP threshold */
	static void SetAdultPppThreshold(const double a_thresh) { m_BeetleAdultPppThreshold = a_thresh; }
	/** \brief Set body PPP effect probability */
	static void SetAdultPppEffectProb(const double a_conc) { m_BeetleAdultPppEffectProb = a_conc; }
	/** \brief Set body PPP effect probability */
	static void SetAdultPppEffectProbDecay(const double a_decay) { m_BeetleAdultPppEffectProbDecay = a_decay; }
	/** \brief  Set adult soil mortality parameter */
	static void SetAdult_SoilCultivationMortality(const double a_value) { m_AdultSoilCultivationMortality_ = a_value; }
	static void SetAdult_NonInvSoilMortality(const double a_value) { m_AdultNonInvSoilMortality_ = a_value; }
	/**   \brief  Set Insecticide mortality parameter */
	static void SetAdult_InsecticideApplication(const double a_value) { m_AdultInsecticideApplication_ = a_value; }
	/**   \brief  Set the mechanical weeding mortality parameter */
	static void SetAdult_StriglingMort(const double a_value) { m_AdultStriglingMort_ = a_value; }
	/**   \brief  Set the harvest parameter */
	static void SetAdult_HarvestMort(const double a_value) { m_AdultHarvestMort = a_value; }
	/** \brief Set the probability of hibernation in field */
	static void SetInFieldHibernateChance(const double a_value) { m_InFieldHibernateChance = a_value; }
	/** \brief Set the max move distance for dispersal */
	static void SetAdultMaxMoveDist(const int a_value) { m_AdultMaxMoveDist = a_value; }
	/** \brief Set the temperature threshold for movement */
	static void SetAdultMovementTempThreshold(const double a_value) { m_AdultMovementTempThreshold = a_value; }
	/** \brief Set the turning rate of adults */
	static void SetAdultTurnRate(const double a_value) { m_AdultTurnRate = a_value; }
	/** \brief Set the start of aggregation behaviour */
	static void SetStartAggregatingDay(const int a_value) { m_StartAggregatingDay = a_value; }
	/** \brief Set the variable that defines the chance of starting aggregating on StartAggregatingDay (note )*/
	static void SetStartAggregatingDayProb(const int a_value) { m_StartAggregatingDayProb = a_value; }
	/** \brief Set the day at which hibernation can start if in the correct habitat type */
	static void SetStopAggregationDay(const int a_value) { m_StopAggregationDay = a_value; }
	/**  \brief Set the daily fixed mortality probability */
	static void SetDailyAdultMort(const double a_value) { m_DailyAdultMort = a_value; }
	/** \brief  Storage for density-dependent mortality parameter */
	static void SetAdultDenDepMort0(const int a_value) { m_AdultDenDepMort0 = a_value; }
	/** \brief  Set density-dependent mortality parameter */
	static void SetAdultDenDepMort1(const double a_value) { m_AdultDenDepMort1 = a_value; }
	/**  \brief Set the adult dispersal temp threshold for DD calculation */
	static void SetDispersalThreshold(const double a_value) { m_AdultDispersalThreshold = a_value; }
	/** \brief  Daily temperature determined egg production */
	static void SetTodaysEggProduction(const int a_value) { m_TodaysEggProduction = a_value; }
	/** \brief Set the first date reproductive activity is possible */
	static void SetStartReproductionDay(const int a_value) { m_StartReproductionDay = a_value; }
	/** \brief Set the chance of starting activity after first possible date */
	static void SetDailyStartReproductionChance(const double a_value) { m_DailyStartReproductionChance = a_value; }
	/* - - - - - - - - - - End Setting Static Members - - - - - - - - - -*/

	/* - - - - - - - - - - Start public functions with forced override - - - - - - - - - -*/
	/** \brief Mortality by mechanical weeding */
	double GetStriglingMortality() const override { return m_AdultStriglingMort_; }
	/**\brief the method overrides the method that returns the mortality due to soil cultivation*/
	double GetSoilCultivationMortality() const override { return m_AdultSoilCultivationMortality_; }
	double GetNonInversionSoilMortality() const override { return m_AdultNonInvSoilMortality_ < 0 ? m_AdultSoilCultivationMortality_ : m_AdultNonInvSoilMortality_; }
	/**\brief the method overrides the method that returns the mortality due to insecticide application */
	double GetInsecticideApplication() const override { return m_AdultInsecticideApplication_; }
	/**\brief the method overrides the method that returns the mortality due to harvest */
	double GetHarvestMortality() const override { return m_AdultHarvestMort; }
	/* - - - - - - - - - - End public functions with forced override - - - - - - - - - -*/

protected:
	/* + + + + + + + + + + Start Attributes + + + + + + + + + + */
	/** \brief The number of negative day degrees experienced */
	double m_negDegrees{-1};
	/** \brief The number of day degrees experienced in the spring which may trigger dispersal*/
	double m_HibernateDegrees{-1};
	//double OldBest;
	/** \brief The last direction moved */
	unsigned int m_OldDirection{0};
	/** \brief The number of eggs produced */
	int m_EggCounter{-1};
	/* - - - - - - - - - - Start static members used for parameter input - - - - - - - - - -*/
	/** \brief The chance that a beetle might hibernate in non-grassy areas (open field) */
	static double m_InFieldHibernateChance;
	/** \brief holds the max move distance for dispersal */
	static int m_AdultMaxMoveDist;
	/** \brief holds the temperature threshold for movement */
	static double m_AdultMovementTempThreshold;
	/** \brief Turning rate of adults */
	static double m_AdultTurnRate;
	/** \brief Start of aggregation behaviour */
	static int m_StartAggregatingDay;
	/** \brief Variable that defines the chance of starting aggregating on StartAggregatingDay (note )*/
	static int m_StartAggregatingDayProb;
	/** \brief Day at which hibernation can start if in the correct habitat type */
	static int m_StopAggregationDay;
	/**  \brief Daily fixed mortality probability */
	static double m_DailyAdultMort;
	/**   \brief  Storage for density-dependent mortality parameter */
	static int m_AdultDenDepMort0; //
	/**   \brief  Storage for density-dependent mortality parameter */
	static double m_AdultDenDepMort1;
	/**   \brief  Daily temperature determined egg production */
	static int m_TodaysEggProduction;
	/**   \brief  The adult soil mortality parameter */
	static double m_AdultSoilCultivationMortality_;
	static double m_AdultNonInvSoilMortality_; ///< < 0: use the soil cultivation value
	/**   \brief  The adult harvest mortality parameter */
	static double m_AdultHarvestMort;
	/**   \brief  The adult strigling mortality parameter */
	static double m_AdultStriglingMort_;
	/**   \brief  The Insecticide mortality parameter */
	static double m_AdultInsecticideApplication_;
	/** \brief A helper attribute when simulating movement */
	vector<PointDirection> m_plList {};
	/** \brief A helper attribute when simulating movement */
	PointDirection m_plPoint;
	/** \brief the daily elimination rate for pesticides */
	static double m_BeetleAdultPppElimRate;
	/** \brief PPP effects threshold */
	static double m_BeetleAdultPppThreshold;
	/** \brief Effect probability on threshold exceedance */
	static double m_BeetleAdultPppEffectProb;
	/** \brief Effect probability for delayed effects on threshold exceedance */
	static double m_BeetleAdultPppEffectProbDecay;
	/**  \brief Adult dispersal temp threshold for DD calculation */
	static double m_AdultDispersalThreshold;
	/** \brief The first date reproductive activity is possible */
	static int m_StartReproductionDay;
	/** \brief The chance of starting activity after first possible date */
	static double m_DailyStartReproductionChance;
	/* - - - - - - - - - -End static members used for parameter input - - - - - - - - - -*/
	/* + + + + + + + + + + End Attributes + + + + + + + + + + */

	/* - - - - - - - - - - Start functions with forced override - - - - - - - - - -*/
	/** \brief Handle pesticide events code for the beetle */
	void InternalPesticideHandlingAndResponse() override;
	/**\brief the override of the function that returns the background mortality rate */
	double GetDailyMortalityRate() const override { return m_DailyAdultMort; }
	/* - - - - - - - - - -End functions with forced override - - - - - - - - - -*/

	/** \brief Initialise attribute values */
	void Init();
	/** \brief Foraging behaviour */
	virtual TTypesOfBeetleState St_Forage();
	/** \brief Aggregation behaviour */
	virtual TTypesOfBeetleState St_Aggregate();
	/** \brief Hibernation behaviour */
	virtual TTypesOfBeetleState St_Hibernate();
	/** \brief Hibernation breaking check (override likely in descendent classes) */
	virtual bool CheckDormancyExit();
	/** \brief Initiate Dispersal behaviour */
	virtual TTypesOfBeetleState St_Dispersal();
	/** \brief Determines whether its time to hibernate */
	virtual TTypesOfBeetleState CheckDormancy();
	/** \brief Starts reproduction when ready */
	virtual void CheckReproduction();
	/** \brief Daily ageing */
	virtual TTypesOfBeetleState Ageing();
	/** \brief Density-independent winter mortality  - must be overridden in the base class*/
	virtual bool WinterMort() const = 0;
	/** \brief Density-dependent mortality */
	bool DDepMort() const;
	/** \brief Moves attempting egg laying under way */
	void MoveToWithPlacesList(int a_dist);
	/** \brief Moves w.r.t. habitat quality only */
	virtual int MoveTo_Quality_Assess();
	/** \brief Moves using a stopping rule for hibernation */
	TTypesOfBeetleState MoveToNoList(int a_dist);
	/** \brief Produces the eggs */
	virtual void Reproduce(int a_x, int a_y);
	/** \brief Does reproduction if possible */
	virtual void TryToReproduce();
	/** \brief Signal reproductive readiness */
	bool m_CanReproduce_bool{false};
	/** \brief Turning returns a direction to move in next step */
	virtual void Turning() { if (g_rand_uni_fnc() < m_AdultTurnRate) TurningForced(); }
	/** \brief Turning returns a direction to move in next step */
	virtual void TurningForced() {
		// change direction
		if (g_random_fnc(2) == 1) m_OldDirection = 1 + m_OldDirection & 0x07;
		else m_OldDirection = 7 + m_OldDirection & 0x07;
	}

	/** \brief Turning returns a direction to move in next step chosen randomly from 8 possibles (0-7)*/
	void TurningRandom() { m_OldDirection = g_random_fnc(8); }
	/** \brief Inline function to get the distance moved today */
	virtual int GetDistanceToMove();
	/**  \brief Support function: Checking that the tole is suitable for hibernation**/
	virtual bool IsSuitableForHibernation(TTypesOfVegetation /*tov*/);
	/** \brief Support function: Checking if it is the reproduction landscape**/
	virtual bool IsReproductionLandscape(TTypesOfLandscapeElement tole);
	/** \brief Support function: Checking if it is the half-reproduction landscape**/
	virtual bool IsHalfReproductionLandscape(TTypesOfLandscapeElement tole);
	/**\brief returns the value of the flag that indicates the beetles that can reproduce */
	bool GetCanReproduce() const { return m_CanReproduce_bool; }
	/**\brief return the aggregation start day probability*/
	int GetStartAggregationDayProb() const;
	/**\brief the method that checks for the dispersal */
	bool CheckForDispersal();
	/**\brief the method that keeps track of the negative day degrees (negative day degrees cause mortality)*/
	void IncNegDegrees();
};

// --------------------  End Beetle_Adult class -------------------- 

// ------------------------------------------------------------------------------------------
//                       Start Beetle_Population_Manager class  
// ------------------------------------------------------------------------------------------

/**
 * @class Beetle_Population_Manager
 * @brief Population-level coordinator for a beetle species.
 *
 * Orchestrates the daily cycle for the whole population: day-degree
 * development calculations, the egg-list step, density and output bookkeeping,
 * and the temperature-category machinery used by stage mortality. Species
 * realisations derive from this class and must supply CreateObjects() and
 * CalculateDailyEggProduction(), and set their own developmental and
 * reproductive parameters.
 *
 * @note Abstract: CalculateDailyEggProduction() and OnFarmEvent() are pure
 *       virtual and must be overridden per species.
 * @see Beetle_Base
 */
class Beetle_Population_Manager : public Population_Manager {
public:
	/** \brief Beetle_Population_Manager Constructor */
	Beetle_Population_Manager(Landscape* a_l_ptr, int a_n);
	/** \brief Beetle_Population_Manager Destructor */
	~Beetle_Population_Manager() override;
	/**   \brief Method to add beetles to the population - it must be overridden in all descendent classes */
	virtual void CreateObjects(int /*unused*/, TAnimal* /*unused*/, void* /*unused*/, Struct_Beetle* /*unused*/, int /*unused*/) {}
	/**   \brief Does day degree development calculations here */
	void DoFirst() override;
	/**   \brief Replaces the Step function for the Egg_List */
	void DoBefore() override;
	/**   \brief Adds output adult locations to DoLast */
	void DoLast() override;
	/**   \brief Overides the Population_Manager::Probe method */
	unsigned Probe(int a_ListIndex, Probe_Data* a_TheProbe_ptr) override;
	/** \brief Get egg population size */
	int SupplyEggPopSize() const { return static_cast<int>(m_EPopSize); }
	/** \brief Get the number of eggs created on a given day */
	int SupplyDailyEggPopSize(const int day) const { return (*m_EList)[day]->SupplyEggNumber(); }
	/** \brief Get the location of an egg from a given day */
	void SupplyEggLocXY(unsigned day, int j, int& x, int& y) const;
	double SupplyDevelConst1(unsigned a_index) const { return m_DevelConst1[a_index]; }
	/** \brief Get the day degrees experienced this year for a specific day created and instar/stage */
	virtual double SupplyDayDegs(const unsigned a_stage, const int a_day) { return m_DayDegs[a_stage][a_day]; }
	/** \brief Returns the population size of the lifestage type bobType*/
	unsigned GetPopulationSize(int /*poptype*/) override;
	/** \brief Opens the AOR output file */
	void OpenTheAOROutputProbe(const string& a_AORFilename) override;
	/** \brief Used to determine mortality based on an event for any beetle class - pure virtual must be overriden */
	virtual bool OnFarmEvent(FarmToDo event, Beetle_Base* a_caller) = 0;
	/** \brief Used to determine mortality based on an event for any beetle class - not a pure virtual but must be overriden if needed */
	virtual bool OnFarmEventPupae(FarmToDo event, Beetle_Base* a_caller) { return false; }
	std::vector<Beetle_Egg_List*>* GetEggList() { return m_EList; }
	/** \brief Return the density for the given location and lifestage. */
	int GetDensity(int a_x, int a_y, unsigned int a_stage){
		return Beetle_Base::GetDensityStage(a_x, a_y, a_stage);
	}
protected:
	/* + + + + + + + + + + Start Attributes + + + + + + + + + + */
	/**  \brief  Threshold temperatures for mortalities: Step size **/
	double m_MortalityTempStep {5.0};
	/** T \brief  hreshold temperatures for mortalities: Min **/
	double m_MortalityTempMin {0.0};
	/**  \brief  Threshold temperatures for mortalities: Max **/
	double m_MortalityTempMax {25.0};
	/**  \brief  Storage for the temperature category today **/
	int m_TemperatureCategory{ 0 };
	/**  \brief  Storage for the number of temperature categories used **/
	int m_NoTemperatureCategories{ 0 };
	/**   \brief  Storage for daily day degrees for non-adult stages */
	vector<std::array<double, 365>> m_DayDegs{};
	/**\brief the list of the toles that the beetles are assigned to in the beginning of the simulation */
	TToleList m_BeetleStartHabitats;
	/**\brief The list of start habitats for the beetle */
	tBeetleToleTovs m_BeetleToleTovs;
	/** \brief the number of larval stages */
	int m_BeetleLarvalStagesNum{ 3 }; // Default three, changed in descendent classes if necessary (e.g. ladybird)
	/** \brief Testing/Output attribute holding the number of larvae produced today */
	vector<int> m_StageProductionProduction{ 0 };

	//--------------- Parameter holding members below here - - - - - - - - - -
	/**
	 * \brief Temperature threshold (deg C) above which egg laying occurs.
	 * \warning Default is currently inherited from the Bembidion-derived base
	 *          cfg value and is not re-set by every species. See the cfg default
	 *          in Beetle_BaseClasses.cpp, flagged for per-species refactor.
	 */
	double m_AdultEggLayingThreshold{};
	/**
	 * \brief Eggs per female per day per deg C above m_AdultEggLayingThreshold.
	 * \warning As with m_AdultEggLayingThreshold, the default is Bembidion-derived
	 *          and not re-set by every species. See the cfg default in
	 *          Beetle_BaseClasses.cpp, flagged for per-species refactor.
	 */
	double m_EggProductionSlope{};
	/**  \brief Day degree threshold constant for eggs to pupae */
	vector<double> m_DevelConst1{};
	/**  \brief Inflection point in day degree calculations for non-adult stages */
	vector<double> m_DevelopmentInflectionPoints{};
	/**  \brief Day degree constant above inflection point for all non-adult stages*/
	vector<double> m_AboveInflectionRates{};
	//--------------- Parameter holding members above here - - - - - - - - - -
	/* + + + + + + + + + + End Attributes + + + + + + + + + + */

	/**   \brief Method to arbitrarily alter populations size */
	void Catastrophe() override;
	/**   \brief Method to arbitrarily alter populations size restricted spatially */
	void Catastrophe2();
	/**   \brief G_RNG_MODE 1: the catastrophe draw in [0, 100) for one adult, keyed by the adult and the day */
	static int CatastropheDraw(TAnimal* a_adult);
	/**   \brief Special output functionality */
	void TheRipleysOutputProbe(ofstream* a_prb) override;
	/**   \brief Special output functionality */
	void TheReallyBigOutputProbe() override;
	/**   \brief Special output functionality */
	void TheAOROutputProbe() override;
	/** \brief Used to specify legal starting habitats for simulation start-up */
	bool IsStartHabitat(int a_x, int a_y) const;
	/** \brief Used to specify legal starting habitats for simulation start-up */
	inline bool IsStartHabitatAux(TTypesOfLandscapeElement tole) const;
	/** \brief Species specific actions to cope with response to extreme temperature, if needed */
	virtual void DoExtremeTempActions(double a_airtemp) {}
	/** \brief Species specific actions to cope with temperature related egg mortality */
	virtual void DoEggDailyMortalityActions(double a_atemptoday) {}
	/** \brief Species specific actions to cope with temperature related laval mortality */
	virtual void DoLarvalDailyMortalityActions(double a_atemptoday) {}
	/** \brief Does the day degree calculations needed for the species here */
	virtual void DayDegreeCalculations(int a_dayinyear, bool a_usehourly);
	/**  \brief Set the temperature threshold for egg laying */
	void SetAdultEggLayingThreshold(const double a_value) { m_AdultEggLayingThreshold = a_value; }
	/**  \brief Figure out the maximum number of eggs that can be laid today - must be overridden in descendent classes */
	virtual void CalculateDailyEggProduction(double a_temptoday) = 0;
	/**
	 * \brief Verify that species-specific parameters were set in code rather than left
	 *        at the base-class sentinel defaults; halts the run (Warn + exit) if not.
	 *
	 * Called at the end of parameter setup in each species population-manager constructor.
	 * The base version checks the development constants and thresholds; a species may
	 * override to add its own required parameters (e.g. Bembidion's egg parameters).
	 */
	virtual void ValidateParameters() const;

public:
	/**   \brief  To store the current population size */
	long m_EPopSize{0};
	/**   \brief Map of suitability for movement */
	MovementMap* m_MoveMap;
	/**   \brief  Replacement for TheArray[0] */
	std::vector<Beetle_Egg_List*>* m_EList{nullptr};

protected:
	/** A list of position map pointers per beetle lifestage */
	vector<SimplePositionMapInt*> m_BeetlePositionMaps[bob_foobar]{};
	/** A position map int for eggs*/
	//SimplePositionMapInt* m_EggPositionMap{nullptr};
	/**   \brief  In-field counter */
	int m_InFieldNo{};
	/**   \brief  In-crop counter */
	int m_InCropNo{};
	/**   \brief  Off-field counter */
	int m_OffFieldNo{};
	/**   \brief  In crop tole reference */
	TTypesOfVegetation m_InCropRef{};
	/**   \brief  Increments in field counter */
	void incInField() { m_InFieldNo++; }
	/**   \brief  Increments in crop counter */
	void incInCrop() { m_InCropNo++; }
	/**   \brief  Increments off field counter */
	void incOffField() { m_OffFieldNo++; }
	/** \brief Annual pesticide mortality output file open */
	static void PestMortLocOutputOpen();
	/** \brief Annual pesticide mortality locations output */
	void PestMortLocOutput();
	/** \brief Pesticide mortality output error handling */
	[[noreturn]] static void PestMortLocOutputError();

public:
	//--------------- Output Methods -----------------
	/** \brief Counts all active beetles and saves the results to a file */
	void DoBeetleActiveProbe(int a_lifestage);
	/** \brief Sets stage production record attribute */
	void SetStageProductionRecord(int a_value, int a_stage) { m_StageProductionProduction[a_stage] = a_value; }
	/** \brief Gets the stage production record attribute */
	int GetStageProductionRecord( int a_stage) const { return m_StageProductionProduction[a_stage]; }
	/** \brief  Adds to the stage production record attribute */
	void AddStageProductionRecord(int a_value, int a_stage) { m_StageProductionProduction[a_stage] += a_value; }

#ifdef __BEETLEPESTICIDE1
	/**   \brief  Records the location of a beetle killed by a test pesticide */
	void RecordPesticideMortLoc(const int a_x, const int a_y) {
		// Need to get the element type, if a field need to check the crop
		const TTypesOfLandscapeElement tole = m_TheLandscape->GetOwner_tole(a_x, a_y);
		if (tole == tole_Orchard) { incInCrop(); }
		else if (tole == tole_Field || tole == tole_UnsprayedFieldMargin)
		{
			if (m_TheLandscape->SupplyVegType(a_x, a_y) == m_InCropRef) incInCrop();
			else incInField();
		}
		else incOffField();
	}
#endif
};

// --------------------  End Beetle_Population_Manager class -------------------- 

// ------------------------------------------------------------------------------------------
//                       Start CompareEggX class 
// ------------------------------------------------------------------------------------------
/**
\brief
Function class to compare to Eggs X
*/
class CompareEggX {
public:
	bool operator()(const APoint A1, const APoint A2) const { return A1.m_x > A2.m_x; }
};

// --------------------  End CompareEggX class -------------------- 
#endif //Beetle_BaseH
