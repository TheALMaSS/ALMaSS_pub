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

// ------------------------------------------------------------------------------------------

/**
 * @file Bembidion_All.cpp
 * @brief Implementation of the Bembidion lampros model (see Bembidion_All.h).
 *
 * Defines the species parameter overrides and the method bodies that specialise
 * the generic beetle base classes for Bembidion: pupal mortality, overwintering
 * mortality, dormancy transitions, egg production and farm-event responses.
 */
#include "Bembidion_All.h"

extern double g_speedy_Divides[2001];
extern CfgBool cfg_RipleysOutput_used;
extern CfgBool cfg_ReallyBigOutput_used;
extern CfgInt cfg_pm_EventFrequency;
extern CfgInt cfg_pm_EventSize;
extern CfgInt cfg_Beetlestartnos;
extern CfgInt cfg_BeetleInCropRef;
extern CfgInt cfg_BeetleTotalNoEggs;
extern CfgInt cfg_BeetleLarvalStagesNum;
extern CfgFloat cfg_biocide_reduction_val;
extern CfgInt cfg_BeetleHibernationEndDay;

/**
 * \brief Daily temperature-related larval mortality table (3 larval stages x 7
 *        temperature categories), flattened row-major.
 *
 * For each larval stage, the daily mortality probability in each temperature
 * band; the band is the temperature category set in DayDegreeCalculations.
 * \note Bembidion lampros-specific values; source/calibration basis to be
 *       confirmed against the model documentation.
 */
static CfgArray_Double cfg_BembidionLarvalDailyTemperatureMort("BEMBIDION_LARVALDAILYTEMPERATUREMORT", CFG_CUSTOM, 3 * 7, vector<double>{
	0.0855, 0.0855, 0.1036, 0.0563, 0.0515, 0.0657, 0.0957,
		0.0626, 0.0626, 0.0940, 0.0529, 0.0492, 0.0633, 0.0933,
		0.0631, 0.0631, 0.0545, 0.0268, 0.0236, 0.0295, 0.0595
});
/** \brief The number of temperature categories used by the larval mortality table. */
static CfgInt cfg_BembidionLarvalMortCategories("BEMBIDION_LARVALMORTCATEGORIES", CFG_CUSTOM, 7);
/**
 * \brief Per-stage inflection temperature (deg C) for Bembidion development.
 *
 * Supplies the real values {12.0 x 5, 9999...} that override the neutral base
 * sentinel cfg_BeetleDevelopmentInflectionPoints. This is the species-side half
 * of the intended pattern: a neutral default in the base, set explicitly here.
 */
static CfgArray_Double cfg_BembidionDevelopmentInflectionPoints("BEMBIDION_DEVELOPMENTINFLECTIONPOINTS", CFG_CUSTOM, 10, vector<double>{12.0, 12.0, 12.0, 12.0, 12.0, 9999, 9999, 9999, 9999, 9999}); // 12 is the base for all Bembidion stages
/** \brief Per-stage development targets (day-degrees) for Bembidion lampros, set in code
 *         (previously the Bembidion-derived base-class default). */
static CfgArray_Double cfg_BembidionDevelopmentConstants("BEMBIDION_DEVELOPMENTCONSTANTS", CFG_CUSTOM, 10, vector<double>{178.58, 101.4, 107.4, 190.4, 147.7, 0, 0, 0, 0, 0});
/** \brief Per-stage development thresholds (deg C) for Bembidion lampros, set in code. */
static CfgArray_Double cfg_BembidionDevelopmentThresholds("BEMBIDION_DEVELOPMENTTHRESHOLDS", CFG_CUSTOM, 10, vector<double>{5.0, 5.0, 5.0, 5.0, 5.0, 99999, 99999, 99999, 99999, 99999});
/** \brief Temperature (deg C) above which Bembidion adults lay eggs, set in code. */
static CfgFloat cfg_BembidionAdultEggLayingThreshold("BEMBIDION_ADULT_EGG_LAYING_THRESHOLD", CFG_CUSTOM, 6);
/** \brief Eggs per female per day per deg C above the egg-laying threshold (Bembidion), set in code. */
static CfgFloat cfg_BembidionEggProductionSlope("BEMBIDION_EGGPRODUCTIONSLOPE", CFG_CUSTOM, 0.6);

// ------------------------------------------------------------------------------------------
//                                              BEMBIDION EGG
// ------------------------------------------------------------------------------------------
Bembidion_Egg_List::Bembidion_Egg_List(int a_today, Bembidion_Population_Manager* a_bpm_ptr, Landscape* a_l_ptr) : Beetle_Egg_List(
	a_today, static_cast<Beetle_Population_Manager*>(a_bpm_ptr), a_l_ptr) {
}
// ------------------------------------------------------------------------------------------
//                                              BEMBIDION LARVA1
// ------------------------------------------------------------------------------------------
Bembidion_Larvae1::Bembidion_Larvae1(int a_x, int a_y, Landscape* a_l_ptr,Bembidion_Population_Manager* a_bpm_ptr) : Beetle_Base(
	a_x, a_y, a_l_ptr, static_cast<Beetle_Population_Manager*>(a_bpm_ptr)),
	Beetle_Larvae(a_x, a_y, a_l_ptr, static_cast<Beetle_Population_Manager*>(a_bpm_ptr)) {
	m_Lifestage = bob_Larva1;
	m_LarvalStage = 0;
}
//----------
void Bembidion_Larvae1::ReInit(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr) {
	Beetle_Larvae::ReInit(a_x, a_y, a_l_ptr, a_bpm_ptr);
	//m_Lifestage = bob_Larva1; // @note disabled; m_Lifestage is expected to be correct from object-pool reuse. Flagged for review.
	m_LarvalStage = 0;
}
// ------------------------------------------------------------------------------------------
//                                              BEMBIDION LARVA2
// ------------------------------------------------------------------------------------------
Bembidion_Larvae2::Bembidion_Larvae2(int a_x, int a_y, Landscape* a_l_ptr,Bembidion_Population_Manager* a_bpm_ptr) : Beetle_Base(
	a_x, a_y, a_l_ptr, static_cast<Beetle_Population_Manager*>(a_bpm_ptr)),
	Bembidion_Larvae1(a_x, a_y, a_l_ptr, a_bpm_ptr) {
	m_Lifestage = bob_Larva2;
	m_LarvalStage = 1;
}
//----------
void Bembidion_Larvae2::ReInit(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr) {
	Bembidion_Larvae1::ReInit(a_x, a_y, a_l_ptr, a_bpm_ptr);
	m_Lifestage = bob_Larva2;
	m_LarvalStage = 1;
}
// ------------------------------------------------------------------------------------------
//                                              BEMBIDION LARVA3
// ------------------------------------------------------------------------------------------
Bembidion_Larvae3::Bembidion_Larvae3(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr) : Beetle_Base(
	a_x, a_y, a_l_ptr, static_cast<Beetle_Population_Manager*>(a_bpm_ptr)),	Bembidion_Larvae2(a_x, a_y, a_l_ptr, a_bpm_ptr) {
	m_Lifestage = bob_Larva3;
	m_LarvalStage = 2;
}
//----------
void Bembidion_Larvae3::ReInit(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr) {
	Bembidion_Larvae2::ReInit(a_x, a_y, a_l_ptr, a_bpm_ptr);
	m_Lifestage = bob_Larva3;
	m_LarvalStage = 2;
}
// ------------------------------------------------------------------------------------------
//                                              BEMBIDION PUPA
// ------------------------------------------------------------------------------------------
Bembidion_Pupae::Bembidion_Pupae(int a_x, int a_y, Landscape* a_l_ptr, Bembidion_Population_Manager* a_bpm_ptr)
: Beetle_Base(a_x, a_y, a_l_ptr, static_cast<Beetle_Population_Manager*>(a_bpm_ptr)), Beetle_Pupae( a_x, a_y, a_l_ptr, static_cast<Beetle_Population_Manager*>(a_bpm_ptr)) {
}

/**
 * \brief Daily mortality probability for a pupa at a given temperature (per cent).
 *
 * Converts a temperature-dependent whole-stage survival relationship into a
 * per-day mortality chance by dividing total stage mortality across the stage
 * duration. Three temperature regimes apply (<13, 13-22, >=23 deg C), each with
 * its own linear expression.
 *
 * \param a_temp2 Daily temperature (deg C); floored at 1 to bound the lookup.
 * \param a_lengthOfStageAtTemp Pupal stage duration at this temperature (days).
 * \return Mortality probability for a single day, as a percentage.
 * \note Division by stage length uses the g_speedy_Divides reciprocal lookup
 *       (multiply-by-reciprocal), not direct division.
 * \todo Confirm the biological basis for the 13 and 23 deg C breakpoints.
 * \references Boye Jensen, L. (1990). Effects of temperature on the development of
 *             the immature stages of Bembidion lampros (Coleoptera: Carabidae).
 *             Entomophaga, 35, 277-281.
 */
double Bembidion_Pupae::calcDailyMortChance(int a_temp2, const double a_lengthOfStageAtTemp) {
	if (a_temp2 < 1) a_temp2 = 1;
	if (a_temp2 < 13)
	{
		// Get the mortality per day
		// Equation modified from Boye Jensen 1990
		return (100 - (-7.1429 + 1.42857 * a_temp2)) * g_speedy_Divides[static_cast<int>(a_lengthOfStageAtTemp)];
	}
	if (a_temp2 < 23)
	{
		// Get the mortality per day
		// Equation modified from Boye Jensen 1990
		return (100 - (-74.623 + 7.26415 * a_temp2)) * g_speedy_Divides[static_cast<int>(a_lengthOfStageAtTemp)];
	}
	// temp>=23
	// Get the mortality per day
	// Equation modified from Boye Jensen 1990
	return 20.0 * g_speedy_Divides[static_cast<int>(a_lengthOfStageAtTemp)];
}
// ------------------------------------------------------------------------------------------
//                                              BEMBIDION ADULT
// ------------------------------------------------------------------------------------------
Bembidion_Adult::Bembidion_Adult(int a_x, int a_y, Landscape* a_l_ptr,
                                 Bembidion_Population_Manager* a_bpm_ptr) :Beetle_Base(a_x, a_y, a_l_ptr, static_cast<Beetle_Population_Manager*>(a_bpm_ptr)), Beetle_Adult(
	a_x, a_y, a_l_ptr, static_cast<Beetle_Population_Manager*>(a_bpm_ptr)) {
}
//----------
/**
 * \brief Overwintering mortality test, applied once at the end of hibernation.
 *
 * Survival is a piecewise-linear function of the accumulated negative degree-days
 * experienced over winter (m_negDegrees), with breakpoints at -40, -80 and -107;
 * mortality is capped at roughly 90 per cent. Called once as dispersal begins,
 * since adults are immobile through winter.
 *
 * \return true if the beetle dies overwinter, false otherwise.
 * \note The coefficients are a Bembidion lampros overwintering calibration; the
 *       source/derivation should be confirmed against the model documentation.
 */
bool Bembidion_Adult::WinterMort() const {
	// Beetles are immobile during winter so only call this once at the
	// end of overwintering
	double mortchance = 0.1; // max 90% mortality
	if (m_negDegrees > -40) { mortchance = 0.94925 + m_negDegrees * 0.00426; }
	else if (m_negDegrees > -80) { mortchance = 1.16913 + m_negDegrees * 0.01149; }
	else if (m_negDegrees > -107) { mortchance = 0.6665 + m_negDegrees * 0.00528; }
	if (g_random_fnc(1000) < (1 - mortchance) * 1000) return true; // die
	return false;
}
//----------

/**
 * \brief Bembidion dormancy check: die if spent, else possibly start aggregating.
 *
 * Differs from Beetle_Adult::CheckDormancy by killing adults that have laid all
 * their eggs (m_EggCounter < 0) and any surviving last-year adults once
 * aggregation begins.
 */
TTypesOfBeetleState Bembidion_Adult::CheckDormancy() {
	if (m_EggCounter < 0) return tobs_BDying;
	if (m_DayInYear < m_StartAggregatingDay) return m_CurrentBState;
	// We are post start aggregating date...
	if (g_random_fnc(100) < GetStartAggregationDayProb())
	{
		// Stop laying eggs now
		if (m_CanReproduce_bool)
		{
			// must be from last year so kill it
			return tobs_BDying;
		}
		return tobs_Aggregating; // start aggregating
	}
	return m_CurrentBState;
}
//----------

/**
Accumulates day degrees from the beginning of the year and starts dispersal when
the sum exceeds a threshold or at the beginning of March.\n
At the end of hibernation the beetle is allowed to reproduce via the m_CanReproduce_bool attribute.\n
*/
TTypesOfBeetleState Bembidion_Adult::St_Hibernate() {
	/**
	 * \brief This is the function that describes possibilities of moving to other stage after the hibernation.
	 * Currently (as in Bembidion) the only possibilities are:
	 * 0 Hibernation
	 * 1 Dispersal
	 * 2 Death
	 * However generally it can include checks for different types of behaviour.
	 *
	 * **/
	if (m_DayInYear == 0) m_HibernateDegrees = 0;
	if (m_TemperatureToday > m_AdultDispersalThreshold) m_HibernateDegrees += m_TemperatureToday - m_AdultDispersalThreshold;
	if (CheckForDispersal())
	{
		// If we pass the check for dispersal then we need to decide if we died over winter 
		// This can be done now because we have the winter temperatures experienced (although it could be done when entering by 
		// looking forward it time instead.
		if (WinterMort()) return tobs_BDying;
		// die  - a once only test - must be overridden in the descendent classes (pure virtual in the base class)
		m_CanReproduce_bool = true; //Can only reproduce after hibernating else too young
		m_EggCounter = cfg_BeetleTotalNoEggs.value(); // start the egg production counter
		return tobs_Dispersing; // dispersing
	}
	if (m_DayInYear > cfg_BeetleHibernationEndDay.value() && m_DayInYear < m_StartAggregatingDay) return tobs_BDying; //too late to wake up, die
	return m_CurrentBState; // still hibernating
}

// ------------------------------------------------------------------------------------------
//                                              BEMBIDION POPULATION MANAGER
// ------------------------------------------------------------------------------------------
/**
 * \brief 
 * \param a_l_ptr is a pointer to the landscape 
 */
Bembidion_Population_Manager::Bembidion_Population_Manager(Landscape* a_l_ptr): Beetle_Population_Manager(
	a_l_ptr, bob_foobar) {
	m_SimulationName = "Bembidion";
	m_population_type = TOP_Bembidion;
	m_DayDegs.resize(m_BeetleLarvalStagesNum + 2); // Resets the values to zero (+2 = eggs & pupae)
	Beetle_Larvae::SetLarvalDailyMort(cfg_BembidionLarvalDailyTemperatureMort.value(), cfg_BeetleLarvalStagesNum.value(), cfg_BembidionLarvalMortCategories.value());
	m_DevelopmentInflectionPoints = cfg_BembidionDevelopmentInflectionPoints.value();
	// Bembidion sets its development and reproduction parameters in code, rather than relying
	// on the (Bembidion-derived) base-class defaults, which are now invalid sentinels.
	Beetle_Base::SetDevelopmentConstants(cfg_BembidionDevelopmentConstants.value());
	m_DevelConst1 = cfg_BembidionDevelopmentThresholds.value();
	SetAdultEggLayingThreshold(cfg_BembidionAdultEggLayingThreshold.value());
	m_EggProductionSlope = cfg_BembidionEggProductionSlope.value();
	ValidateParameters();
	m_MortalityTempMax = 35;

#ifdef __BEETLEPESTICIDE1
	//PestMortLocOutputOpen();
	m_InFieldNo = 0;
	m_OffFieldNo = 0;
	m_InCropNo = 0;
	m_InCropRef = m_TheLandscape->TranslateVegTypes(cfg_BeetleInCropRef.value());
#endif
	// Create cfg_beetlestartnos adults
	int temp_thread_num = omp_get_max_threads();
	if (g_get_rng_mode_fnc() == 1) {
		// G_RNG_MODE 1: exactly cfg_Beetlestartnos founders, created one after another with positions keyed by founder
		// index (and attempt number, until the position is start habitat), so their number, positions and identities
		// (numbered in this order by PushIndividual) do not depend on the thread count. (The parallel version below
		// creates cfg_Beetlestartnos / threads + 1 per thread, positioned from each thread's own stream.)
		const uint64_t species = static_cast<uint64_t>(TOP_Bembidion) << 32;
		for (int i = 0; i < cfg_Beetlestartnos.value(); i++)
		{
			Struct_Beetle aps(-1, -1, m_TheLandscape, this);
			uint32_t attempt = 0;
			do
			{
				aps.m_x = g_random_keyed_fnc(m_TheLandscape->SupplySimAreaWidth(), RngDomain::Founder, species | static_cast<uint32_t>(i), 0, attempt);
				aps.m_y = g_random_keyed_fnc(m_TheLandscape->SupplySimAreaHeight(), RngDomain::Founder, species | static_cast<uint32_t>(i), 1, attempt);
				++attempt;
			}
			while (!IsStartHabitat(aps.m_x, aps.m_y));
			CreateObjects(bob_Adult, nullptr, nullptr, &aps, 1);
		}
	}
	else {
	int start_num_in_thread = (cfg_Beetlestartnos.value() / temp_thread_num + 1);
	#pragma omp parallel
	{
		for (int i = 0; i < start_num_in_thread; i++)
		{
			Struct_Beetle aps(-1, -1, m_TheLandscape, this);
			do
			{
				aps.m_x = g_random_fnc(m_TheLandscape->SupplySimAreaWidth());
				aps.m_y = g_random_fnc(m_TheLandscape->SupplySimAreaHeight());
			}
			while (!IsStartHabitat(aps.m_x, aps.m_y));
			CreateObjects(bob_Adult, nullptr, nullptr, &aps, 1);
		}
	}
	}

	for (int t=0; t<temp_thread_num; t++) {
        for (auto it = TheSubArrays[bob_Adult][t]->begin(); it != TheSubArrays[bob_Adult][t]->end(); ++it) {
            dynamic_cast<Bembidion_Adult*>(*it)->SetState(tobs_Hibernating);
        }
    }
}
//----------

/**
All bembidion objects that are created must be created using this method. Data on the location and other attributes
are passed in data, and the number to create in number.\n
*/
void Bembidion_Population_Manager::CreateObjects(int a_ob_type, TAnimal* /* pvo */, void* /* null */, Struct_Beetle* a_data,
                                                 int number) {
	for (int i = 0; i < number; i++)
	{
		if (a_ob_type == bob_Egg) { (*m_EList)[a_data->m_l->SupplyDayInYear()]->AddEgg(a_data->m_x, a_data->m_y); }
		if (a_ob_type == bob_Larva1)
		{
				auto* new_Larva(new Bembidion_Larvae1(a_data->m_x, a_data->m_y, a_data->m_l, this));
				// G_RNG_MODE 1: a larva hatching from an egg keeps the egg's identity (set before PushIndividual, which
				// then leaves it alone); a_data->m_rng_id is 0 in mode 0.
				if (a_data->m_rng_id != 0) new_Larva->RngState()->id = a_data->m_rng_id;
				PushIndividual(a_ob_type, new_Larva);
				IncLiveArraySize(a_ob_type);
		}
		if (a_ob_type == bob_Larva2)
		{
				auto* new_Larva(new Bembidion_Larvae2(a_data->m_x, a_data->m_y, a_data->m_l, this));
				new_Larva->SetSludgeDose(a_data->m_sludge_dose); // zero unless carried from the previous stage
				PushIndividual(a_ob_type, new_Larva);
				IncLiveArraySize(a_ob_type);
		}
		if (a_ob_type == bob_Larva3)
		{
				auto* new_Larva(new Bembidion_Larvae3(a_data->m_x, a_data->m_y, a_data->m_l, this));
				new_Larva->SetSludgeDose(a_data->m_sludge_dose); // zero unless carried from the previous stage
				PushIndividual(a_ob_type, new_Larva);
				IncLiveArraySize(a_ob_type);
		}
		if (a_ob_type == bob_Pupa)
		{
				auto* new_Pupa(new Bembidion_Pupae(a_data->m_x, a_data->m_y, a_data->m_l, this));
				new_Pupa->SetSludgeDose(a_data->m_sludge_dose); // zero unless carried from the previous stage
				PushIndividual(a_ob_type, new_Pupa);
				IncLiveArraySize(a_ob_type);
		}
		if (a_ob_type == bob_Adult)
		{
				auto* new_Adult(new Bembidion_Adult(a_data->m_x, a_data->m_y, a_data->m_l, this));
				new_Adult->SetSludgeDose(a_data->m_sludge_dose); // zero unless carried from the previous stage
				PushIndividual(a_ob_type, new_Adult);
				IncLiveArraySize(a_ob_type);
		}
	}
}
//----------

void Bembidion_Population_Manager::CalculateDailyEggProduction(double a_temptoday) {
	/** 
	* Calculate the number of eggs laid today. This is based on a simple linear relationship from an egg laying threshold to a maximum
	* production of 10 eggs per day.
	*/
	int eggs = 0;
	if (a_temptoday > m_AdultEggLayingThreshold) eggs = static_cast<int>(floor(
		0.5 + (a_temptoday - m_AdultEggLayingThreshold) * m_EggProductionSlope));
	if (eggs > 10) eggs = 10; // ensure no bigger than 10
	Beetle_Adult::SetTodaysEggProduction(eggs);
}

/**
 * \brief Bembidion pre-step: base actions plus end-of-year clear-out.
 *
 * Runs Beetle_Population_Manager::DoFirst, then on day 364 removes any larvae and
 * pupae still alive, reflecting that only adults overwinter.
 */
void Bembidion_Population_Manager::DoFirst() {
	Beetle_Population_Manager::DoFirst();
	if (m_TheLandscape->SupplyDayInYear() == 364)
	{
		for (unsigned j = 0; j < GetLiveArraySize(bob_Larva1); j++) dynamic_cast<Beetle_Base*> (SupplyAnimalPtr(bob_Larva1, j))->KillAndRemoveFromMap();
		// Destroy this
		for (unsigned j = 0; j < GetLiveArraySize(bob_Pupa); j++) dynamic_cast<Beetle_Base*> (SupplyAnimalPtr(bob_Pupa, j))->KillAndRemoveFromMap();
		// Destroy this
	}
}

/**
 * \brief Returns the consequence of farm events at the current location
 * \param a_event The event of test
 * \param a_caller The object calling the test
 * \return true = dead, false = alive
 * This method must be placed in each beetle population manager and the mortality choices adjusted accordingly for the species.
 * The tests relies on parameters passed to static members and accessed through these get functions e.g. getSoilCultivationMortality.
 */
bool Bembidion_Population_Manager::OnFarmEvent(FarmToDo a_event, Beetle_Base* a_caller) {
	switch (a_event)
	{
	case sleep_all_day:
		break;
	case stubble_cultivator_heavy: // non-inversion tillage: BEETLE_*NONINVSOILMORT, by default the plough value
	case heavy_cultivator_aggregate:
	case shallow_harrow:
		if (g_rand_uni_fnc() < a_caller->GetNonInversionSoilMortality()) return true;
		break;
	case autumn_plough:
	case stubble_plough: // assumed to be the same as for autumn plough
	case autumn_harrow:
	case preseeding_cultivator: // assumed to be the same as for harrow
	case preseeding_cultivator_sow: // assumed to be the same as for harrow
	case autumn_roll:
	case autumn_sow:
	case winter_plough:
	case deep_ploughing:
	case spring_plough:
	case spring_harrow:
	case autumn_or_spring_plough:
	case strigling_sow:
	case bed_forming:
	case bulb_harvest:
		if (g_rand_uni_fnc() < a_caller->GetSoilCultivationMortality()) return true;
		break;
	case harvest:
	case green_harvest:
		if (g_rand_uni_fnc() < a_caller->GetHarvestMortality()) return true;
		break;
	case strigling:
	case strigling_hill:
		if (g_rand_uni_fnc() < a_caller->GetStriglingMortality()) return true;
		break;
	case insecticide_treat:
		if (g_rand_uni_fnc() < a_caller->GetInsecticideApplication()) return true;
		break;
	// Below here are all the no mortality operations
	case spring_roll:
	case spring_sow:
	case spring_sow_with_ferti:
	case fp_npks:
	case fp_npk:
	case fp_pk:
	case fp_sk:
	case fp_k:
	case fp_p:
	case fp_liquidNH3:
	case fp_slurry:
	case fp_manganesesulphate:
	case fp_ammoniumsulphate:
	case fp_manure:
	case fp_greenmanure:
	case fp_sludge:
	case fp_rsm:
	case fp_calcium:
	case fp_boron:
	case fa_npks:
	case fa_boron:
	case fa_npk:
	case fa_cu:
	case fa_nk:
	case harvestshoots:
	case manual_weeding:
	case manual_harvest:
	case fa_pk:
	case fa_p:
	case fa_k:
	case fa_sk:
	case fa_slurry:
	case fa_ammoniumsulphate:
	case fa_manganesesulphate:
	case fa_manure:
	case fa_greenmanure:
	case fa_sludge:
	case fa_rsm:
	case fa_calcium:
	case herbicide_treat:
	case growth_regulator:
	case fungicide_treat:
	case org_insecticide:
	case org_herbicide:
	case org_fungicide:
	case fp_pks:
	case fa_pks:
	case fp_n:
	case fa_n:
	///
	case pruning:
	case shredding:
	case fiber_covering:
	case fiber_removal:
	case fp_nk:
	case fp_ns:
	case fp_nc:
	case autumn_sow_with_ferti:
	case harvest_bushfruit:
	case fp_cu:
	case hilling_up:
	case water:
	case swathing:
	case flower_cutting:
	case straw_covering:
	case straw_removal:
	case cattle_out:
	case cattle_out_low:
	case cut_to_hay:
	case cut_to_silage:
	case topping:
	case straw_chopping:
	case hay_turning:
	case hay_bailing:
	case flammebehandling:
	case stubble_harrowing:
	case burn_straw_stubble:
	case burn_top: //AHA
	case mow:
	case cut_weeds:
	case pigs_out:
	case molluscicide:
	case row_cultivation:
	case trial_control:
	case product_treat:
	case glyphosate:
	case pheromone:
		break;
// Biocide Treatment mortality
	case biocide:
		if (g_rand_uni_fnc() < (a_caller->GetInsecticideApplication())*(1.0-cfg_biocide_reduction_val.value())) return true;
		break;
	default:
		m_TheLandscape->Warn("Beetle Adult - Unknown Treatment in Daily Mortality:", std::to_string(a_event));
		exit(1);
	}
	return false;
}
//----------

//----------

void Bembidion_Population_Manager::ValidateParameters() const {
	Beetle_Population_Manager::ValidateParameters(); // development constants + thresholds
	// Bembidion also uses the base linear egg model, so its reproduction parameters must be set.
	if (m_AdultEggLayingThreshold < 0.0) {
		g_msg->Warn(WARN_BUG, "Bembidion_Population_Manager::ValidateParameters(): egg-laying threshold not set (base sentinel present).", "");
		exit(1);
	}
	if (m_EggProductionSlope < 0.0) {
		g_msg->Warn(WARN_BUG, "Bembidion_Population_Manager::ValidateParameters(): egg-production slope not set (base sentinel present).", "");
		exit(1);
	}
}
