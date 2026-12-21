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
//----------------

/**
 * @file Bembidion_All.h
 * @brief Bembidion lampros realisation of the shared beetle model.
 *
 * Declares the species classes (egg list, three larval instars, pupa, adult and
 * population manager) deriving from the Beetle_* base classes. Species-specific
 * behaviour is confined to overwintering mortality, pupal mortality, dormancy
 * and reproduction; the generic mechanism lives in the base classes.
 */
#ifndef Bembidion_allH
#define Bembidion_allH

//----------------

#include "Beetle_BaseClasses.h"

extern const char* g_simulationName;

//-------------------
// Forward Declarations

class Bembidion_Population_Manager;
class Landscape;
class MovementMap;
class SimplePositionMap;

class probability_distribution;

// ------------------------------------------------------------------------------------------
//                         Start Beetle_Base class 
// ------------------------------------------------------------------------------------------
// - - - - - - - - - - Start Static Member Access - - - - - - - - - -
// - - - - - - - - - - End Static Member Access - - - - - - - - - -
// - - - - - - - - - - Start public functions with forced override - - - - - - - - - -
// - - - - - - - - - - End public functions with forced override - - - - - - - - - -
// + + + + + + + + + + Start Attributes + + + + + + + + + +
// - - - - - - - - - - Static members used for parameter input - - - - - - - - - -
// - - - - - - - - - - End Static Member Access - - - - - - - - - -
// + + + + + + + + + + End Attributes + + + + + + + + + +
// - - - - - - - - - - Start functions with forced override - - - - - - - - - -
// - - - - - - - - - - End functions with forced override - - - - - - - - - -
// -------------------- End Beetle_Base class --------------------
// ------------------------------------------------------------------------------------------
//---------------

/**
* \brief
* The class describing the Bembidion Egg_List objects. 
* In general case this class should have only a constructor
*/
// ------------------------------------------------------------------------------------------
//                         Start Beetle_Egg_List class 
// ------------------------------------------------------------------------------------------
class Bembidion_Egg_List : public Beetle_Egg_List {
	/** The egg list is an optimisation to reduce memory and time to run
	   it means that there are only 365 of them possible and that each on contains
	   all the eggs laid on that day. The only real problem is that there is no longer a link from parent to
	   offspring - so this version cannot be used with genetics without adding the genes to the APoint struct.\n
	*/
public:
	/** \brief Egg_List class constructor */
	Bembidion_Egg_List(int a_today, Bembidion_Population_Manager* a_bpm_ptr, Landscape* a_l_ptr);
};

// -------------------- End Bembidion_Egg_List class --------------------

// ------------------------------------------------------------------------------------------
//                         Start Bembidion_Larvae1 class 
// ------------------------------------------------------------------------------------------
/** \brief Class for beetle larval stage 1, most functionality is in Beetle_Larvae */
class Bembidion_Larvae1 : public Beetle_Larvae {
public:
	/** \brief constructor for Larvae1  */
	Bembidion_Larvae1(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr);
	/** \brief ReInit for object pool */
	virtual void ReInit(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr);
	/** \brief Bembidion reads the Collembola prey link (all larval stages inherit this) */
	int PreyLinkPredator() const override { return CollembolaPreyLink::pred_Bembidion; }
};

// -------------------- End Bembidion_Larvae1 class --------------------

// ------------------------------------------------------------------------------------------
//                         Start Bembidion_Larvae2 class 
// ------------------------------------------------------------------------------------------
/** \brief Class for beetle larval stage 2, most functionality is in Beetle_Larvae */
class Bembidion_Larvae2 : public Bembidion_Larvae1 {
public:
	/** \brief constructor for Larvae2  */
	Bembidion_Larvae2(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr);
	/** \brief ReInit for object pool */
	void ReInit(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr) override;
};

// -------------------- End Bembidion_Larvae2 class --------------------

// ------------------------------------------------------------------------------------------
//                         Start Bembidion_Larvae3 class 
// ------------------------------------------------------------------------------------------
/** \brief Class for beetle larval stage 3, most functionality is in Beetle_Larvae */
class Bembidion_Larvae3 : public Bembidion_Larvae2 {
public:
	/** \brief constructor for Larvae3  */
	Bembidion_Larvae3(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr);
	/** \brief ReInit for object pool */
	// ReSharper disable once CppHidingFunction
	void ReInit(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr) override;
};

// -------------------- End Bembidion_Larvae3 class --------------------

// ------------------------------------------------------------------------------------------
//                         Start Bembidion_Pupae class 
// ------------------------------------------------------------------------------------------
/**
 * @class Bembidion_Pupae
 * @brief Pupal stage of Bembidion lampros.
 *
 * Adds the species-specific temperature-dependent daily pupal mortality
 * (calcDailyMortChance) on top of the generic Beetle_Pupae development.
 */
class Bembidion_Pupae final : public Beetle_Pupae {
public:
	/** \brief constructor for pupae  */
	Bembidion_Pupae(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr);
	/** \brief Temperature-dependent daily mortality probability for a pupa (per cent). */
	double calcDailyMortChance(int a_temp2, double a_lengthOfStageAtTemp) override;
	/** \brief Bembidion reads the Collembola prey link */
	int PreyLinkPredator() const override { return CollembolaPreyLink::pred_Bembidion; }
};


// -------------------- End Bembidion_Pupae class --------------------

// ------------------------------------------------------------------------------------------
//                         Start Bembidion_Adult class 
// ------------------------------------------------------------------------------------------
/**
 * @class Bembidion_Adult
 * @brief Adult stage of Bembidion lampros.
 *
 * Overrides overwintering mortality (WinterMort) and the dormancy/hibernation
 * transitions (CheckDormancy, St_Hibernate), and disables the base
 * CheckReproduction (reproduction is triggered on the hibernation exit instead).
 */
class Bembidion_Adult final : public Beetle_Adult {
public:
	/** \brief constructor for Bembidion adult  */
	Bembidion_Adult(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr);
	/** \brief Bembidion reads the Collembola prey link */
	int PreyLinkPredator() const override { return CollembolaPreyLink::pred_Bembidion; }

protected:
	/** \brief The method for calculating overwintering mortality */
	bool WinterMort() const override;
	/** \brief Override for standard beetle CheckDormancy due to death test */
	TTypesOfBeetleState CheckDormancy() override;
	/** \brief Override for state hibernate for Bembidion */
	TTypesOfBeetleState St_Hibernate() override;
	void CheckReproduction() override {
	} // This has to compile to do nothing
};

// -------------------- End Bembidion_Adult class --------------------

// ------------------------------------------------------------------------------------------
//                         Start Bembidion_Population_Manager class 
// ------------------------------------------------------------------------------------------
class Bembidion_Population_Manager final : public Beetle_Population_Manager {
public:
	/**   \brief Method to add beetles to the population */
	void CreateObjects(int a_ob_type, TAnimal* a_pvo_ptr, void* null, Struct_Beetle* a_data, int a_number) override;
	/** \brief Constructor */
	Bembidion_Population_Manager(Landscape* a_l_ptr);

protected:
	/**  \brief Figure out the maximum number of eggs that can be laid today - must be overridden in descendent classes */
	void CalculateDailyEggProduction(double a_temptoday) override;
	/** \brief Per-day pre-step actions; also clears overwintering larvae/pupae late in the year. */
	void DoFirst() override;
	/** \brief Species mortality response to farm-management events at a beetle's location. */
	bool OnFarmEvent(FarmToDo a_event, Beetle_Base* a_caller) override;
	/** \brief Adds Bembidion's egg-model parameters to the base parameter validation. */
	void ValidateParameters() const override;
	//----------
};

// -------------------- End Bembidion_Population_Manager class --------------------

#endif
