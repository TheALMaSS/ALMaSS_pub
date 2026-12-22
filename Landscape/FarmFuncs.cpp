/**
\file
\brief
<B>Farmfuncs.cpp This file contains the source for implementing the farm events</B> \n
*/
/**
\file
 by Frank Nikolaisen & Chris J. Topping \n
 Initial version of June 2003, but under continual change. \n
 All rights reserved. \n
 \n
 Doxygen formatted comments in July 2008 \n
*/
//
// farmfuncs.cpp
//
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
#include "pesticide.h"
#define UNREFERENCED_PARAMETER(P) (P)

#include <unordered_map>
#include <set>
#include <string>
#include "ls.h"
extern CfgBool cfg_FlowerCutDDRecoveryOn;
#ifdef __SEWAGE_SLUDGE
#include "SludgeChemTable.h"
extern CfgBool  cfg_SludgeEnable;
extern CfgFloat cfg_SludgeAppRate;
extern CfgBool  cfg_SludgeOMEnable;
extern CfgFloat cfg_SludgeOMFraction;
#ifdef __SEWAGE_SLUDGE_DEBUG
/** \brief Count of sludge applications actually carried out, for the realised application rate.
	The successor crop rule refuses some scheduled events outright, so the realised rate is lower
	than the nominal SLUDGE_PROB and it is the realised one that has to be calibrated against. */
long g_sludge_applications_made = 0;
/** \brief Count of events refused because the following crop in the rotation may not receive it. */
long g_sludge_blocked_successor = 0;
/** \brief Count of days on which a scheduled spreading could not be carried out because it rained
	or the farmer's workday draw failed. These are retried the next day, so this counts days lost,
	not applications lost, and it is the reason the three outcomes cannot simply be summed into a
	number of attempts: one application may contribute several deferred days. */
long g_sludge_deferred_weather = 0;
#endif
#endif
#include "../BatchALMaSS/PopulationManager.h"
#include "../People/Farmers/Farmer.h"


using namespace std;

extern Landscape* g_landscape_ptr;
extern CfgInt l_pest_productapplic_startdate;
extern CfgInt l_pest_productapplic_enddate;
extern CfgInt l_pest_productapplic_period;
extern CfgBool cfg_OptimiseBedriftsmodelCrops;
extern CfgInt cfg_productapplicstartyear;
extern CfgInt cfg_productapplicendyear;

extern CfgBool cfg_UseSocioEconomicFarm;

#define DO_IT_PROB (l_farm_event_do_it_prob.value())
#define DO_IT_PROB_LONG (l_farm_event_do_it_prob_long.value())

static CfgInt l_farm_event_do_it_prob("FARM_EVENT_DO_IT_PROB", CFG_PRIVATE, 50);
static CfgInt l_farm_event_do_it_prob_long("FARM_EVENT_DO_IT_PROB_LONG", CFG_PRIVATE, 5);
static CfgFloat l_farm_cattle_veg_reduce("FARM_CATTLE_VEG_REDUCE", CFG_CUSTOM, 1.5);
static CfgFloat l_farm_cattle_veg_reduce2("FARM_CATTLE_VEG_REDUCE_LOW", CFG_CUSTOM, 0.50 );//1.00
CfgInt cfg_farm_cattle_grass_low("FARM_CATTLE_GRASS_LOW", CFG_CUSTOM, 4);
CfgInt cfg_farm_cattle_grass_high("FARM_CATTLE_GRASS_HIGH", CFG_CUSTOM, 15);
CfgInt cfg_farm_cattle_grazing_lvl_rot("FARM_CATTLE_GRAZING_LVL_ROT", CFG_CUSTOM, 4);
CfgInt cfg_farm_cattle_grazing_lvl_pasture("FARM_CATTLE_GRAZING_LVL_PASTURE", CFG_CUSTOM, 3);
CfgInt cfg_farm_cattle_grazing_lvl_lowyield("FARM_CATTLE_GRAZING_LVL_LOWYIELD", CFG_CUSTOM, 2);
CfgInt cfg_farm_cattle_grazing_lvl_tussocky("FARM_CATTLE_GRAZING_LVL_TUSSOCKY", CFG_CUSTOM, 1);
CfgArray_Double cfg_farm_cattle_reduce_height("FARM_CATTLE_REDUCE_HEIGHT", CFG_CUSTOM, 4, vector<double> {0.2, 0.3, 1.0, 8.0}); // Used with the new grazing code (only for DK at the moment)
static CfgFloat l_farm_pig_veg_reduce("FARM_PIG_VEG_REDUCE", CFG_CUSTOM, 0.98 );
static CfgFloat cfg_CustomInsecticidesSurvProp("CUSTOMINSECTIVIDESURVPROP", CFG_CUSTOM, 0.5,0,1.0);

// Determine whether insecticide and herbicide actually
// influences the insect population. By default they *do*
// kill off some of the little critters.
static CfgBool l_farm_insecticide_kills("FARM_INSECTICIDE_KILLS", CFG_CUSTOM, true );
static CfgBool l_farm_herbicide_kills("FARM_PESTICIDE_KILLS", CFG_CUSTOM, true );
/** \brief Fraction of the in-field insect biomass left after an insecticide spray (InsecticideTreat). It was
 * hard-coded as 0.36 (Elmegaard et al. 1999; 95% CI 0.21-0.51), which is kept as the default. */
static CfgFloat cfg_insecticide_insect_fraction("FARM_INSECTICIDE_INSECT_FRACTION", CFG_CUSTOM, 0.36, 0.0, 1.0);
/** \brief Days added to a field's insect-mortality counter by a chemical insecticide spray. The insect biomass
 * stays knocked down until the counter falls below INSECT_MORTALITY_RECOVERY_DAYS and then recovers. Default 28,
 * the value Insecticide() used to choose itself for fractions up to 0.36. */
static CfgInt cfg_insecticide_insect_days("FARM_INSECTICIDE_INSECT_DAYS", CFG_CUSTOM, 28);
/** \brief Days added by a biological spray (the fraction rule of BiocideTreat). Default 15, the value Insecticide()
 * used for fractions between 0.36 and 1. */
static CfgInt cfg_biopesticide_insect_days("FARM_BIOPESTICIDE_INSECT_DAYS", CFG_CUSTOM, 15);

/** \brief Maximum allowed average wind speed for applying pesticides */
CfgFloat cfg_pest_max_wind("PEST_MAX_WIND", CFG_CUSTOM, 4.5);
/** \brief Provided to allow configuration control of the first insecticide spray in winter wheat - this changes the day in the month */
CfgInt cfg_WW_InsecticideDay("PEST_WWINSECTONEDAY", CFG_CUSTOM, 1);
/** \brief Provided to allow configuration control of the first insecticide spray in winter wheat - this changes the month */
CfgInt cfg_WW_InsecticideMonth("PEST_WWINSECTONEMONTH", CFG_CUSTOM, 5);
/** \brief Provided to allow configuration control of the proportion of farmers doing first conventional tillage in winter wheat - this changes between 0 and 1 */
CfgFloat cfg_WW_conv_tillage_prop1("TILLAGE_WWCONVONEPROP", CFG_CUSTOM, 1.0);
/** \brief Provided to allow configuration control of the proportion of farmers doing second conventional tillage in winter wheat - this changes between 0 and 1 */
CfgFloat cfg_WW_conv_tillage_prop2("TILLAGE_WWCONVTWOPROP", CFG_CUSTOM, 1.0);
/** \brief Provided to allow configuration control of the proportion of farmers doing first non-inversion tillage in winter wheat - this changes between 0 and 1 */
CfgFloat cfg_WW_NINV_tillage_prop1("TILLAGE_WWNINVONEPROP", CFG_CUSTOM, 1.0);
/** \brief Provided to allow configuration control of the proportion of farmers doing second non-inversion tillage in winter wheat - this changes between 0 and 1 */
CfgFloat cfg_WW_NINV_tillage_prop2("TILLAGE_WWNINVTWOPROP", CFG_CUSTOM, 1.0);
/** \brief Provided to allow configuration control of the proportion of farmers doing first insecticide spray in winter wheat - this changes between 0 and 1 */
CfgFloat cfg_WW_isecticide_prop1("PEST_WWINSECTONEPROP", CFG_CUSTOM, 1.0);
/** \brief Provided to allow configuration control of the proportion of farmers doing second insecticide spray in winter wheat - this changes between 0 and 1 */
CfgFloat cfg_WW_isecticide_prop2("PEST_WWINSECTTWOPROP", CFG_CUSTOM, 1.0);
/** \brief Provided to allow configuration control of the proportion of farmers doing third insecticide spray in winter wheat - this changes between 0 and 1 */
CfgFloat cfg_WW_isecticide_prop3("PEST_WWINSECTTHREEPROP", CFG_CUSTOM, 1.0);


/** \brief Provided to allow configuration control of the first insecticide spray in spring barley crops - this changes the day in the month */
CfgInt cfg_SB_InsecticideDay("PEST_SBINSECTONEDAY", CFG_CUSTOM, 15);
/** \brief Provided to allow configuration control of the first insecticide spray in spring barley crops - this changes the month */
CfgInt cfg_SB_InsecticideMonth("PEST_SBINSECTONEMONTH", CFG_CUSTOM, 5);
/** \brief Provided to allow configuration control of the first insecticide spray in OSR - this changes the day in the month */
CfgInt cfg_OSR_InsecticideDay("PEST_OSRINSECTONEDAY", CFG_CUSTOM, 30);
/** \brief Provided to allow configuration control of the first insecticide spray in OSR - this changes the month */
CfgInt cfg_OSR_InsecticideMonth("PEST_OSRINSECTONEMONTH", CFG_CUSTOM, 4);

/** \brief Provided to allow configuration control of the first insecticide spray in cabbage crops - this changes the day in the month */
CfgInt cfg_CAB_InsecticideDay("PEST_CABINSECTONEDAY", CFG_CUSTOM, 15);
/** \brief Provided to allow configuration control of the first insecticide spray in cabbage crops - this changes the month */
CfgInt cfg_CAB_InsecticideMonth("PEST_CABINSECTONEMONTH", CFG_CUSTOM, 5);

/** \brief Provided to allow configuration control of the first insecticide spray in tulip crops - this changes the day in the month */
CfgInt cfg_TU_InsecticideDay("PEST_TUINSECTONEDAY", CFG_CUSTOM, 15);
/** \brief Provided to allow configuration control of the first insecticide spray in tulip crops - this changes the month */
CfgInt cfg_TU_InsecticideMonth("PEST_TUINSECTONEMONTH", CFG_CUSTOM, 5);

/** \brief Provided to allow configuration control of the first insecticide spray in potatoes crops - this changes the day in the month */
CfgInt cfg_POT_InsecticideDay("PEST_POTINSECTONEDAY", CFG_CUSTOM, 15);
/** \brief Provided to allow configuration control of the first insecticide spray in potatoes crops - this changes the month */
CfgInt cfg_POT_InsecticideMonth("PEST_POTINSECTONEMONTH", CFG_CUSTOM, 5);

/** \brief Provided to allow configuration control of the first insecticide spray in beet crops - this changes the day in the month */
CfgInt cfg_BE_InsecticideDay("PEST_BEINSECTONEDAY", CFG_CUSTOM, 15);
/** \brief Provided to allow configuration control of the first insecticide spray in beet crops - this changes the month */
CfgInt cfg_BE_InsecticideMonth("PEST_BEINSECTONEMONTH", CFG_CUSTOM, 5);

/** \brief Provided to allow configuration control of the first insecticide spray in orchard crops - this changes the day in the month */
CfgInt cfg_ORCH_InsecticideDay("PEST_ORCHINSECTONEDAY", CFG_CUSTOM, 15);
/** \brief Provided to allow configuration control of the first insecticide spray in orchard crops - this changes the month */
CfgInt cfg_ORCH_InsecticideMonth("PEST_ORCHINSECTONEMONTH", CFG_CUSTOM, 4);

CfgFloat cfg_biocide_reduction_val("REDUCE_BIOCIDE_EFFECT", CFG_CUSTOM, 0.0);

//declared in elements.cpp
extern CfgFloat l_el_o_cut_height;
extern CfgFloat l_el_o_cut_green;
extern CfgFloat l_el_o_cut_total;

// ----------------------------------------------------------------------------------------------------------------------------------------------

LE* Farm::SetFunctionData(LE* a_field, double a_insecteffect, double a_vegreduc, int a_tramlinetime, FarmToDo a_treatment)
{
	/**
	* Sets the standard data needed for most FarmFuncs.
	* In the case that something else is needed and there is a UM then also returns a pointer to the UM LE
	* so that further actions can be undertaken by the calling farm fuction.
	*
	* a_insecteffect is a fraction by which the current population size is multiplied - so 1.0 means no change and 0.1 means reduction by 90%.
	* a_vegezero indicates whether to remove vegetation.
	* a_treatment is whatever is being done e.g. autumn_plough
	*/
	LE* um = nullptr;
	// The trace below is for debugging checks
#ifdef FMDEBUG
	a_field->Trace(a_treatment);
#endif
	// Record the event for this field, so other objects can find out it has happened
	a_field->SetLastTreatment(a_treatment);
	// Apply mortality to the insects present, in this case 90%. This only affects the general insect model, any ALMaSS model species need to take their specific action.
	a_field->InsectMortality(a_insecteffect);
	// Reduce the vegetation
	if (a_vegreduc != 1.0)
		if (a_vegreduc == 0.0) a_field->ZeroVeg(); else a_field->ReduceVeg(a_vegreduc);
	// if the operation opens the tramlines record this
	if (a_tramlinetime > 0) a_field->SetTramlinesDecay(a_tramlinetime);
	// If the field has a field margin, then do all this to the field margin too. In events that don't occur on an unsprayed margin, e.g. insecticide, then is part is skipped.
	int pref = a_field->GetUnsprayedMarginPolyRef();
	if (pref != -1) {
		// Must have an unsprayed margin so need to pass the information on to it
		um = g_landscape_ptr->SupplyLEPointer(pref);
		um->SetLastTreatment(a_treatment);
		um->InsectMortality(a_insecteffect);
		if (a_vegreduc != 1.0)
			if (a_vegreduc == 0.0) um->ZeroVeg(); else um->ReduceVeg(a_vegreduc);
		if (a_tramlinetime > 0) um->SetTramlinesDecay(a_tramlinetime);
	}
	CalculateTreatmentCosts(a_treatment, a_field);
	return um;
}

void Farm::SetFunctionDataNoUM(LE* a_field, double a_insecteffect, double a_vegreduc, int a_tramlinetime, FarmToDo a_treatment)
{
	/**
	* Sets the standard data needed for most FarmFuncs for when any UM should be ignored
	* a_insecteffect is a fraction by which the current population size is multiplied - so 1.0 means no change and 0.1 means reduction by 90%.
	* a_vegezero indicates whether to remove vegetation.
	* a_treatment is whatever is being done e.g. autumn_plough
	*/
	// The trace below is for debugging checks
	a_field->Trace(a_treatment);
	// Record the event for this field, so other objects can find out it has happened
	a_field->SetLastTreatment(a_treatment);
	// Apply mortality to the insects present, in this case 90%. This only affects the general insect model, any ALMaSS model species need to take their specific action.
	a_field->InsectMortality(a_insecteffect);
	// Reduce the vegetation
	if (a_vegreduc != 1.0)
		if (a_vegreduc == 0.0) a_field->ZeroVeg(); else a_field->ReduceVeg(a_vegreduc);
	// if the operation opens the tramlines record this
	if (a_tramlinetime > 0) a_field->SetTramlinesDecay(a_tramlinetime);
	CalculateTreatmentCosts(a_treatment, a_field);
}

/**
\brief
Carry out a ploughing event in the autumn on a_field
*/
bool Farm::AutumnPlough(LE* a_field, double /*a_user*/, int a_days)
{
	// LE is a pointer to the field element
	// a_user is a pointer to the farm
	// a_days is the end of the operation time - today
	// if a_days <0 then the time to do it is passed
	// the line below reads 'plough if last day possible OR if not raining and pass a probability test
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		// Set the data for this, in this case 90% insect mortality and remove all veg, not tramline open time, the treatment is autumn plough
		SetFunctionData(a_field, 0.1, 0.0, 0, autumn_plough);
		a_field->SetCurveNumber(tov_NoGrowth); // We do not want any growth after ploughing
		return true;      // completed
	}
	return false;       // not completed
}

/**
\brief
Carry out a stubble ploughing event on a_field. This is similar to normal plough but shallow (normally 6-8cm, is special cases up to 12-15cm).
Done as a part of after-harvest treatments (instead of stubble cultivation)
*/
bool Farm::StubblePlough(LE *a_field, double /*a_user*/, int a_days)
{
	if( (0 >= a_days) || (g_weather->GetRainPeriod(g_date->Date(), 3) < 0.1 && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.1, 0.0,  0,stubble_plough); // the third parameter of 0.0 creates a call to ZeroVeg
		a_field->SetCurveNumber(tov_NoGrowth); // We do not want any growth after ploughing
		return true;      // completed
	}
	return false;       // not completed
}

/**
\brief
Carry out a stubble cultivation event on a_field. This is non-inversion type of cultivation which can be done instead of autumn plough (on a depth up to 40 cm even, if necessary)
*/
bool Farm::StubbleCultivatorHeavy(LE *a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = stubble_cultivator_heavy;
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 3) < 0.1) && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.1, 0.0,  0,stubble_cultivator_heavy);
		return true;      // completed
	}
	return false;       // not completed
}

/**
\brief
Carry out a heavy cultivation event on a_field. This is non-inversion type of cultivation which can be done after fertilizers application on spring for a spring crop
*/
bool Farm::HeavyCultivatorAggregate(LE *a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.1, 0.0,  0,heavy_cultivator_aggregate);
		return true;      // completed
	}
	return false;       // not completed
}

/**
\brief
Nothing to do today on a_field
*/
bool Farm::SleepAllDay( LE *a_field, double /*a_user*/, int a_days)
{
	if (0 >= a_days) {
		SetFunctionData(a_field, 1.0, 1.0, 0, sleep_all_day);
		return true;
	}
	return false;
}

/**
\brief
Carry out a harrow event in the autumn on a_field.
*/
bool Farm::AutumnHarrow( LE *a_field, double /*a_user*/, int a_days )
{
  if ( (0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		/** \brief carries out standard setting of data and deals with possible unsprayed margins, returns a pointer to UM or nullptr */
	  SetFunctionData(a_field, 0.1, 0.0,  0,autumn_harrow);
		return true;
	}
	return false;
}

/**
\brief
Carry out a roll event in the autumn on a_field. Usually preceeded by a harrow or plough event, therefore does nothing to vegetation which has already been removed. Can also follow sow.
*/
bool Farm::AutumnRoll( LE *a_field, double /*a_user*/, int a_days )
{
  if ( (0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.9, 1.0, 0, autumn_roll);
		return true;
	}
	return false;
}

/**
\brief
Carry out preseeding cultivation on a_field (tilling set including cultivator and string roller to compact soil)
*/
bool Farm::PreseedingCultivator(LE *a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.1, 0.0,  0,preseeding_cultivator);
		return true;
	}
	return false;
}

/**
\brief
Carry out preseeding cultivation together with sow on a_field (tilling and sowing set including cultivator and string roller to compact soil)
*/
bool Farm::PreseedingCultivatorSow(LE *a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 0.1, 1.0,  0,preseeding_cultivator_sow);
		a_field->SetGrowthPhase(sow); // as with AutumnSow treatment
		a_field->SetLastSownVeg(a_field->GetVegType()); // as with AutumnSow treatment
		//start the flowering period.
		if(a_field->GetPollenNectarCurveRef()<0){
			a_field->CalculateFlowerResourceForCropSow(a_field->GetVegType());
		}
		if (um != nullptr) {
			um->SetGrowthPhase(sow);
			um->SetLastSownVeg(a_field->GetVegType());
			//start the flowering period.
			if(um->GetPollenNectarCurveRef()<0){
				um->CalculateFlowerResourceForCropSow(um->GetVegType());
			}
		}
		return true;
	}
	return false;
}

/**
\brief
Carry out a sowing event in the autumn on a_field
*/
bool Farm::AutumnSow(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 1.0, 1.0, 0, autumn_sow);
		a_field->SetGrowthPhase(sow); // as with AutumnSow treatment
		a_field->SetLastSownVeg(a_field->GetVegType()); // as with AutumnSow treatment
		//start the flowering period.
		if(a_field->GetPollenNectarCurveRef()<0){
			a_field->CalculateFlowerResourceForCropSow(a_field->GetVegType());
		}
		if (um != nullptr) {
			um->SetGrowthPhase(sow);
			um->SetLastSownVeg(a_field->GetVegType());
			//start the flowering period.
			if(um->GetPollenNectarCurveRef()<0){
				um->CalculateFlowerResourceForCropSow(um->GetVegType());
			}
		}
		return true;
	}
	return false;
}

/**
\brief
Carry out a ploughing event in the winter on a_field
*/
bool Farm::WinterPlough( LE *a_field, double /*a_user*/, int a_days )
{
    if ( (0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.1, 0.0, 0, winter_plough);
		a_field->SetCurveNumber(tov_NoGrowth); // We do not want any growth after ploughing
		return true;
	}
	return false;
}

/**
\brief
Carry out a deep ploughing event on a_field. Is a plowing to a depth greater than ordinary ploughing (which rarely exceeds 20 cm), can be up to more than 50 cm in depth. Used e.g. to improve water retention.
*/
bool Farm::DeepPlough( LE *a_field, double /*a_user*/, int a_days )
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.1, 0.0,  0,deep_ploughing);
		a_field->SetCurveNumber(tov_NoGrowth); // We do not want any growth after ploughing
		return true;
	}
	return false;
}

/**
\brief
Carry out a ploughing event in the spring on a_field
*/
bool Farm::SpringPlough( LE *a_field, double /*a_user*/, int a_days )
{
	if ((a_days <= 0) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.1, 0.0,  0,spring_plough);
		a_field->SetCurveNumber(tov_NoGrowth); // We do not want any growth after ploughing
		return true;
	}
	return false;
}

/**
\brief
Physical/mechanical weed control in the between-row area using a rotary mower cutter
*/
bool Farm::Mowing(LE* a_field, double /*a_user*/, int a_days) {
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		a_field->Trace(mow);
		a_field->SetLastTreatment(mow);
		// 30% insect mortality
		a_field->InsectMortality(0.7);
		// remove vegetation partly
		a_field->ReduceVeg(0.8);
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1) {
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->SetLastTreatment(mow);
			um->InsectMortality(0.7);
			um->ReduceVeg(0.8);
		}
		return true;
	}
	return false;
}

/**
\brief
Carry out a harrow event in the spring on a_field
*/
bool Farm::SpringHarrow( LE *a_field, double /*a_user*/, int a_days )
{
  if ( (0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.1, 0.0, 0, spring_harrow);
		return true;
	}
	return false;
}

/**
\brief
Carry out a shallow harrow event on a_field, e.g., after grass cutting event
*/
bool Farm::ShallowHarrow(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.7, 0.8, 0, shallow_harrow);
		return true;
	}
	return false;
}

/**
\brief
Carry out a roll event in the spring on a_field. Usually preceeded by a harrow or plough event, therefore does nothing to vegetation which has already been removed. Can also follow sow.
*/
bool Farm::SpringRoll( LE *a_field, double /*a_user*/, int a_days )
{
  if ( (0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.9, 1.0, 0, spring_roll);
		return true;
	}
	return false;
}

/**
\brief
Carry out a sowing event in the spring on a_field
*/
bool Farm::SpringSow(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 1.0, 1.0, 0, spring_sow);
		a_field->SetGrowthPhase(sow);
		a_field->SetLastSownVeg(a_field->GetVegType());
		//start the flowering period.
		if(a_field->GetPollenNectarCurveRef()<0){
			a_field->CalculateFlowerResourceForCropSow(a_field->GetVegType());
		}
		if (um != nullptr)
		{
			um->SetGrowthPhase(sow);
			um->SetLastSownVeg(um->GetVegType());
			//start the flowering period.
			if(um->GetPollenNectarCurveRef()<0){
				um->CalculateFlowerResourceForCropSow(um->GetVegType());
			}
		}
		return true;
	}
	return false;
}

/**
\brief
Carry out a sowing event with start fertilizer in the spring on a_field
*/
bool Farm::SpringSowWithFerti(LE *a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 1.0, 1.0, 0, spring_sow_with_ferti);
		a_field->SetGrowthPhase(sow);
		a_field->SetLastSownVeg(a_field->GetVegType());
		//start the flowering period.
		if(a_field->GetPollenNectarCurveRef()<0){
			a_field->CalculateFlowerResourceForCropSow(a_field->GetVegType());
		}
		if (um != nullptr)
		{
			um->SetGrowthPhase(sow);
			um->SetLastSownVeg(um->GetVegType());
			//start the flowering period.
			if (um->GetPollenNectarCurveRef() < 0) {
				um->CalculateFlowerResourceForCropSow(um->GetVegType());
			}
		}
		return true;
	}
	return false;
}

/**
\brief
Removing weak, sick, or poorly located suckers/shoots (done to make more room for healthy shoots)
*/
bool Farm::Suckering(LE* a_field, double a_user, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		a_field->Trace(suckering);
		a_field->SetLastTreatment(suckering);
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1) {
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->SetLastTreatment(suckering);
		}
		return true;

	}
	return false;
}


/**
\brief
Carry out a sowing event with start fertilizer in the autumn on a_field
*/
// Is it identical to AutumnSow?
bool Farm::AutumnSowWithFerti(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 1.0, 1.0, 0, autumn_sow_with_ferti);
		a_field->SetGrowthPhase(sow);
		a_field->SetLastSownVeg(a_field->GetVegType());
		//start the flowering period.
		if(a_field->GetPollenNectarCurveRef()<0){
			a_field->CalculateFlowerResourceForCropSow(a_field->GetVegType());
		}
		if (um != nullptr)
		{
			um->SetGrowthPhase(sow);
			um->SetLastSownVeg(um->GetVegType());
			//start the flowering period.
			if(um->GetPollenNectarCurveRef()<0){
				um->CalculateFlowerResourceForCropSow(um->GetVegType());
			}
		}
		return true;
	}
	return false;
}


/**
\brief
Apply NPKS fertilizer, on a_field owned by an arable farmer
*/
bool Farm::FP_NPKS(LE* a_field, double /*a_user*/, int a_days)
{
	return this->NPKS(a_field, 0.0, a_days);
}


/**
\brief
Apply NPK fertilizer, on a_field owned by an arable farmer
*/
bool Farm::FP_NPK(LE* a_field, double /*a_user*/, int a_days)
{
	return this->NPK(a_field, 0.0, a_days);
}

/**
\brief
Apply PKS fertilizer to a_field owned by an arable farmer
*/
bool Farm::FP_PKS(LE* a_field, double /*a_user*/, int a_days)
{
	return this->PKS(a_field, 0.0, a_days);
}

/**
\brief
Apply PK fertilizer, on a_field owned by an arable farmer
*/
bool Farm::FP_PK(LE* a_field, double /*a_user*/, int a_days)
{
	return this->PK(a_field, 0.0, a_days);
}

/**
\brief
Apply P fertilizer, on a_field owned by an arable farmer
*/
bool Farm::FP_P(LE* a_field, double /*a_user*/, int a_days)
{
	return this->P(a_field, 0.0, a_days);
}

/**
\brief
Apply N fertilizer, on a_field owned by an arable farmer
*/
bool Farm::FP_N(LE* a_field, double /*a_user*/, int a_days)
{
	return this->N(a_field, 0.0, a_days);
}

/**
\brief
Apply N fertilizer, on a_field. Different behaviour if the farm is arable or stock.
*/
bool Farm::N(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_n : fp_n;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply N fertilizer, on a_field owned by a stock farmer
*/
bool Farm::FA_N(LE* a_field, double /*a_user*/, int a_days)
{
	return this->N(a_field, 0.0, a_days);
}

/**
\brief
Apply K fertilizer, on a_field owned by an arable farmer
*/
bool Farm::FP_K(LE* a_field, double /*a_user*/, int a_days)
{
	return this->K(a_field, 0.0, a_days);
}


/**
\brief
Apply NS fertilizer, on a_field owned by an arable farmer
*/
bool Farm::FP_NS(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, fp_ns);
		return true;
	}
	return false;
}

/**
\brief
Apply NC fertilizer, on a_field owned by an arable farmer
*/
/**
\brief
Apply NC on a_field.

NC, NS and liquid NH3 are the only fertilizers without an fa_ trace code, so unlike PKS or Slurry
they cannot record a different treatment on stock farms. Adding the missing codes would renumber
the FarmToDo enum, which other code indexes into, so these simply forward to the arable-traced
functions and both farm types record the fp_ code.
*/
bool Farm::NC(LE* a_field, double a_user, int a_days)
{
	return FP_NC(a_field, a_user, a_days);
}

/**
\brief
Apply NS on a_field. See the note on Farm::NC().
*/
bool Farm::NS(LE* a_field, double a_user, int a_days)
{
	return FP_NS(a_field, a_user, a_days);
}

/**
\brief
Apply liquid NH3 on a_field. See the note on Farm::NC().
*/
bool Farm::LiquidNH3(LE* a_field, double a_user, int a_days)
{
	return FP_LiquidNH3(a_field, a_user, a_days);
}

bool Farm::FP_NC(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, fp_nc);
		return true;
	}
	return false;
}

/**
\brief
Apply NK fertilizer, on a_field owned by an arable farmer
*/
bool Farm::FP_NK(LE* a_field, double /*a_user*/, int a_days)
{
	return this->NK(a_field, 0.0, a_days);
}

/**
\brief
Apply NK fertilizer, on a_field.
*/
bool Farm::NK(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_nk : fa_nk;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply NK fertilizer, on a_field owned by an stock farmer
*/
bool Farm::FA_NK(LE* a_field, double /*a_user*/, int a_days)
{
	return this->NK(a_field, 0.0, a_days);
}


/**
\brief
Apply SK fertilizer, on a_field owned by an arable farmer
*/
bool Farm::FP_SK(LE* a_field, double /*a_user*/, int a_days)
{
	return this->SK(a_field, 0.0, a_days);
}

/**
\brief
Apply liquid ammonia fertilizer to a_field owned by an arable farmer
*/
bool Farm::FP_LiquidNH3(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, fp_liquidNH3);
		return true;
	}
	return false;
}

/**
\brief
Apply slurry to a_field. Different behaviour if the farm is arable or stock.
*/
bool Farm::Slurry(LE* a_field, double /*a_user*/, int a_days)
{
	if (this->IsStockFarmer()) {
		if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
			SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, fa_slurry);
			return true;
		}
		return false;
	}
	else {
		if ((0 >= a_days) || ((g_weather->GetTemp() > 0) &&
			!g_weather->Raining() && DoIt(DO_IT_PROB)))
		{
			SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, fp_slurry);
			return true;
		}
		return false;
	}
}

/**
\brief
Apply slurry to a_field owned by an arable farmer
*/
bool Farm::FP_Slurry(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Slurry(a_field, 0.0, a_days);
}

/**
\brief
Apply Manganse Sulphate to a_field. Different behaviour whether the farm is arable or stock.
*/
bool Farm::ManganeseSulphate(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_manganesesulphate : fp_manganesesulphate;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply Manganse Sulphate to a_field owned by an arable farmer
*/
bool Farm::FP_ManganeseSulphate(LE* a_field, double /*a_user*/, int a_days)
{
	return this->ManganeseSulphate(a_field, 0.0, a_days);
}

/**
\brief
Apply soluble Boron to a_field. Different behaviour whether the farm is arable or stock.
*/
bool Farm::Boron(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_boron : fp_boron;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply soluble Boron to a_field owned by an arable farmer
*/
bool Farm::FP_Boron(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Boron(a_field, 0.0, a_days);
}

/**
\brief
Apply soluble Boron to a_field owned by a stock farmer
*/
bool Farm::FA_Boron(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Boron(a_field, 0.0, a_days);
}

/**
\brief
Apply Ammonium Sulphate to a_field owned by an arable farmer
*/
bool Farm::FP_AmmoniumSulphate(LE* a_field, double /*a_user*/, int a_days)
{
	return this->AmmoniumSulphate(a_field, 0.0, a_days);
}

/**
\brief
Apply Ammonium Sulphate to a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::AmmoniumSulphate(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_ammoniumsulphate : fp_ammoniumsulphate;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Spread manure on a_field owned by an arable farmer
*/
bool Farm::FP_Manure(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Manure(a_field, 0.0, a_days);
}

/**
\brief
Spread manure on a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::Manure(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_manure : fp_manure;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Spread green manure on a_field owned by an arable farmer
*/
bool Farm::FP_GreenManure(LE* a_field, double /*a_user*/, int a_days)
{
	return this->GreenManure(a_field, 0.0, a_days);
}

/**
\brief
Spread green manure on a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::GreenManure(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_greenmanure : fp_greenmanure;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Spread sewege on a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::Sludge(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_sludge : fp_sludge;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
#ifdef __SEWAGE_SLUDGE
		// Deposit the chemical load carried by the sludge. The existing enum and event are reused
		// unchanged, so every species model's handling of fa_sludge/fp_sludge as a disturbance keeps
		// working exactly as before; this only adds the contaminant the event was previously silent
		// about. The deposit is a plain multiplication with no assumption in it: a concentration in
		// the sludge, mg/kg dw, times an application rate in kg dw/m2, giving mg/m2 on the element.
		if (cfg_SludgeEnable.value() && SludgeChemTable::IsLoaded()) {
			const double rate = cfg_SludgeAppRate.value();
			const int n = SludgeChemTable::Count();
			for (int c = 0; c < n; ++c)
				a_field->AddSludge(c, SludgeChemTable::ConcInSludge(c) * rate);
			a_field->RecordSludgeApplication(g_date->Date());
			// Sludge is a soil improver as well as a contaminant vector: the same application
			// delivers organic matter that feeds the microbes and fungi Collembola eat. Kept
			// behind its own switch so a contaminant-only run stays exactly reproducible.
			if (cfg_SludgeOMEnable.value())
				a_field->AddSludgeOM(rate * cfg_SludgeOMFraction.value());
#ifdef __SEWAGE_SLUDGE_DEBUG
			g_sludge_applications_made++;
#endif
		}
#endif
		return true;
	}
#if defined(__SEWAGE_SLUDGE) && defined(__SEWAGE_SLUDGE_DEBUG)
	// Only count the deferral when the module is actually running, so the counter means the same
	// thing as the other two and is not inflated by the ordinary fa_/fp_sludge events of a run with
	// the module switched off.
	if (cfg_SludgeEnable.value() && SludgeChemTable::IsLoaded()) g_sludge_deferred_weather++;
#endif
	return false;
}

/**
\brief
Spread sewege on a_field owned by an arable farmer
*/
bool Farm::FP_Sludge(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Sludge(a_field, 0.0, a_days);
}

/**
\brief
RSM (ammonium nitrate solution) applied on a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::RSM(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_rsm : fp_rsm;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
RSM (ammonium nitrate solution) applied on a_field owned by an arable farmer
*/
bool Farm::FP_RSM(LE* a_field, double /*a_user*/, int a_days)
{
	return this->RSM(a_field, 0.0, a_days);
}

/**
\brief
Calcium applied on a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::Calcium(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_calcium : fp_calcium;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Calcium applied on a_field owned by an arable farmer
*/
bool Farm::FP_Calcium(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Calcium(a_field, 0.0, a_days);
}

/**
\brief
Apply NPKS fertilizer, on a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::NPKS(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_npks : fp_npks;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply NPKS fertilizer, on a_field owned by a stock farmer
*/
bool Farm::FA_NPKS(LE* a_field, double /*a_user*/, int a_days)
{
	return this->NPKS(a_field, 0.0, a_days);
}

/**
\brief
Apply NPK fertilizer to a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::NPK(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_npk : fp_npk;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply NPK fertilizer to a_field owned by an stock farmer
*/
bool Farm::FA_NPK(LE* a_field, double /*a_user*/, int a_days)
{
	return this->NPK(a_field, 0.0, a_days);
}

/**
\brief
Apply PKS fertilizer to a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::PKS(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_pks : fp_pks;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply PKS fertilizer to a_field owned by an stock farmer
*/
bool Farm::FA_PKS(LE* a_field, double /*a_user*/, int a_days)
{
	return this->PKS(a_field, 0.0, a_days);
}

/**
\brief
Apply PK fertilizer to a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::PK(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_pk : fp_pk;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply PK fertilizer to a_field owned by an stock farmer
*/
bool Farm::FA_PK(LE* a_field, double /*a_user*/, int a_days)
{
	return this->PK(a_field, 0.0, a_days);
}

/**
\brief
Apply P fertilizer, on a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::P(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_p : fp_p;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply P fertilizer, on a_field owned by stock farmer
*/
bool Farm::FA_P(LE* a_field, double /*a_user*/, int a_days)
{
	return this->P(a_field, 0.0, a_days);
}

/**
\brief
Apply K fertilizer, on a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::K(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_k : fp_k;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply K fertilizer, on a_field owned by stock farmer
*/
bool Farm::FA_K(LE* a_field, double /*a_user*/, int a_days)
{
	return this->K(a_field, 0.0, a_days);
}

/**
\brief
Apply SK fertilizer, on a_field. Different behaviour whether it is a stock farm or not.
*/
bool Farm::SK(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_sk : fp_sk;
		SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, type);
		return true;
	}
	return false;
}

/**
\brief
Apply SK fertilizer, on a_field owned by an stock farmer
*/
bool Farm::FA_SK(LE* a_field, double /*a_user*/, int a_days)
{
	return this->SK(a_field, 0.0, a_days);
}

/**
\brief
Spready slurry on a_field owned by an stock farmer
*/

bool Farm::FA_Slurry(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Slurry(a_field, 0.0, a_days);
}

/**
\brief
Apply ammonium sulphate to a_field owned by an stock farmer
*/
bool Farm::FA_AmmoniumSulphate(LE* a_field, double /*a_user*/, int a_days)
{
	return this->AmmoniumSulphate(a_field, 0.0, a_days);
}

/**
\brief
Apply manganese sulphate to a_field owned by an stock farmer
*/
bool Farm::FA_ManganeseSulphate(LE* a_field, double /*a_user*/, int a_days)
{
	return this->ManganeseSulphate(a_field, 0.0, a_days);
}


/**
\brief
Spread manure on a_field owned by an stock farmer
*/
bool Farm::FA_Manure(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Manure(a_field, 0.0, a_days);
}


/**
\brief
Spread green manure on a_field owned by an stock farmer
*/
bool Farm::FA_GreenManure(LE* a_field, double /*a_user*/, int a_days)
{
	return this->GreenManure(a_field, 0.0, a_days);
}


/**
\brief
Spread sewege sludge on a_field owned by an stock farmer
*/
bool Farm::FA_Sludge(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Sludge(a_field, 0.0, a_days);
}

/**
\brief
RSM (ammonium nitrate solution) applied on a_field owned by a stock farmer
*/
bool Farm::FA_RSM(LE* a_field, double /*a_user*/, int a_days)
{
	return this->RSM(a_field, 0.0, a_days);
}

/**
\brief
Calcium applied on a_field owned by a stock farmer
*/
bool Farm::FA_Calcium(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Calcium(a_field, 0.0, a_days);
}


/**
\brief
Carry out a harrowing between crop rows on a_field. A weeding event that removes weeds and not main crop.
*/
bool Farm::RowCultivation(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) && (g_weather->GetRainPeriod(g_date->Date(), 3) < 0.1))
	{
		// Too much rain, just give up and claim we did it.
		CalculateTreatmentCosts(row_cultivation, a_field);
		return true;
	}

	if ((0 >= a_days) ||
		((g_weather->GetRainPeriod(g_date->Date(), 3) < 0.1) && DoIt(DO_IT_PROB))
		) {
		LE* um = SetFunctionData(a_field, 0.25, 0.9, EL_TRAMLINE_DECAYTIME, row_cultivation);
		a_field->ReduceWeedBiomass(0.1);
		if (um != nullptr) {
			um->ReduceWeedBiomass(0.1);
		}
		return true;
	}
	return false;
}

/**
\brief
Carry out a mechanical weeding on a_field
*/
bool Farm::Strigling(LE* a_field, double /*a_user*/, int a_days)
{
	// Force strigling if it has not been done already!!!  This happens regardless of weather as of 26/10/2005
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 3) < 0.1) && DoIt(DO_IT_PROB))
		) {
		LE* um = SetFunctionData(a_field, 0.7, 0.9, EL_TRAMLINE_DECAYTIME, strigling);
		a_field->ReduceWeedBiomass(0.05);
		a_field->SetHerbicideDelay(EL_STRIGLING_DELAYTIME); // this delays regrowth of weed for a while
		if (um != nullptr) {
			um->ReduceWeedBiomass(0.05);
			um->SetHerbicideDelay(EL_STRIGLING_DELAYTIME);
		}
		return true;
	}
	return false;
}

/**
\brief
Carry out a mechanical weeding followed by sowing on a_field
*/
bool Farm::StriglingSow( LE *a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 3) < 0.1) && DoIt(DO_IT_PROB)))
	{
		LE* um = SetFunctionData(a_field, 0.7, 1.0, EL_TRAMLINE_DECAYTIME, strigling_sow);
		a_field->SetHerbicideDelay(EL_STRIGLING_DELAYTIME); // this delays regrowth of weed for a while
		a_field->SetGrowthPhase(sow);
		a_field->SetLastSownVeg(a_field->GetVegType());
		//start the flowering period.
		if (a_field->GetPollenNectarCurveRef() < 0) {
			a_field->CalculateFlowerResourceForCropSow(a_field->GetVegType());
		}
		if (um != nullptr) {
			um->SetHerbicideDelay(EL_STRIGLING_DELAYTIME);
			um->SetGrowthPhase(sow);
			um->SetLastSownVeg(a_field->GetVegType());
			//start the flowering period.
			if (um->GetPollenNectarCurveRef() < 0) {
				um->CalculateFlowerResourceForCropSow(um->GetVegType());
			}
		}
		return true;
	}
	return false;
}

/**
\brief
Carry out a mechanical weeding on a_field followed by hilling up (probably on potatoes)
*/
bool Farm::StriglingHill(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 0.75, 1.0, EL_TRAMLINE_DECAYTIME, strigling_hill);
		a_field->ReduceWeedBiomass(0.25);
		a_field->SetHerbicideDelay(EL_STRIGLING_DELAYTIME); // this delays regrowth of weed for a while
		if (um != nullptr) {
			um->ReduceWeedBiomass(0.25);
			um->SetHerbicideDelay(EL_STRIGLING_DELAYTIME); // this delays regrowth of weed for a while
		}
		return true;
	}
	return false;
}


/**
\brief
Do hilling up on a_field, probably of potatoes
*/
bool Farm::HillingUp(LE* a_field, double /*a_user*/, int a_days)
{
  if ( (0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.75, 0.25, EL_TRAMLINE_DECAYTIME, hilling_up);
		return true;
	}
	return false;
}

/**
\brief
Do bed forming up on a_field, probably of carrots
*/
bool Farm::BedForming(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.9, 0.0, EL_TRAMLINE_DECAYTIME, bed_forming);
		return true;
	}
	return false;
}

/**
\brief
Carry out a single watering event on a_field
*/
bool Farm::Water(LE* a_field, double /*a_user*/, int a_days)
{
	/* Turn on this code to avoid watering on heavy soils
	int soiltype = a_field->GetSoilType();
	if ( soiltype < 1 || soiltype > 4 )
	  return true;
  */
	// Rain satisfies the immediate need, so complete the one-off operation without
	// recording or applying irrigation.
	if (g_weather->Raining()) return true;
	if ( (0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 5) < 0.1)) && DoIt(DO_IT_PROB)) {
		LE* um = SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, water);
		a_field->ApplyIrrigation();
		if (um != nullptr) um->ApplyIrrigation();
		return true;
	}
	return false;
}

/**
\brief
Cut the crop on a_field and leave it lying to dry. In pracsis a harvest but the dead biomass is left on the field and only picked up later.
*/
bool Farm::Swathing(LE* a_field, double /*a_user*/, int a_days)
{
  if ( (0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 0.5, 1.0, 0, swathing);
		a_field->SetGrowthPhase(harvest1);
		a_field->ResetDigestibility();
		if (um != nullptr) {
			um->SetGrowthPhase(harvest1);
			um->ResetDigestibility();
		}
		return true;
	}
	return false;
}

/**
\brief
Cut the top of the crop and leave it on the field (10% reduction).
*/
bool Farm::Topping(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 0.5, 0.9, 0, topping);
		// Topping cuts the flowering plants too (set-aside in May-June), so with degree-day flower regrowth
		// it counts as a cut for flowers.
		if (cfg_FlowerCutDDRecoveryOn.value()) {
			a_field->SetCutForFlowerResource();
			if (um != nullptr) um->SetCutForFlowerResource();
		}
		return true;
	}
	return false;
}

/**
\brief
Carry out a harvest on a_field
*/
bool Farm::Harvest(LE* a_field, double /*a_user*/, int a_days)
{
	//5 days good weather before
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 5) < 0.1) && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 0.4, 1.0, 0, harvest);
		a_field->SetGrowthPhase(harvest1);
		a_field->PollenNectarReset();
		a_field->SetFlowerHarvestDate(); // a clover ley that follows regrows its flowers as after a cut
		// Are we a cereal crop? If so we need to have some spilled grain
		double someseed = 0.0;
		double somemaize = 0.0;
		if (dynamic_cast<VegElement*>(a_field)->IsMatureCereal()) {
			someseed = m_OurManager->GetSpilledGrain(DrawUniform());
			a_field->SetStubble(true);
		}
		else if (dynamic_cast<VegElement*>(a_field)->IsMaize()) {
			// Maize in stubble
			a_field->SetStubble(true);
			somemaize = m_OurManager->GetSpilledMaize(DrawUniform());
		}
		a_field->SetBirdSeed(someseed);
		a_field->SetBirdMaize(somemaize);
		if (um != nullptr) {
			um->SetGrowthPhase(harvest1);
			um->PollenNectarReset();
			um->SetFlowerHarvestDate();
			um->SetBirdSeed(someseed);
			um->SetBirdMaize(somemaize);
			if ((somemaize > 0) || (someseed > 0)) um->SetStubble(true);
		}
		// Calculate economics
		if (m_OurManager->GetUseSocioEconomicFarmers()) Harvested(a_field->GetCropType(), a_field->GetVegBiomass() * a_field->GetArea());
		return true;
	}
	return false;
}


/**
\brief
Carry out a harvest on a_field (only differs in the DoIt chance cf harvest)
*/
bool Farm::HarvestLong(LE* a_field, double /*a_user*/, int a_days)
{
	//5 days good weather before
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 5)<0.1) && DoIt(DO_IT_PROB_LONG))
		) {
		LE* um = SetFunctionData(a_field, 0.4, 1.0, 0, harvest);
		a_field->SetGrowthPhase(harvest1);
		a_field->PollenNectarReset();
		a_field->SetFlowerHarvestDate(); // a clover ley that follows regrows its flowers as after a cut
		// Are we a cereal crop? If so we need to have some spilled grain
		double someseed = 0.0;
		double somemaize = 0.0;
		if (dynamic_cast<VegElement*>(a_field)->IsMatureCereal()) {
			someseed = m_OurManager->GetSpilledGrain(DrawUniform());
			a_field->SetStubble(true);
		}
		else if (dynamic_cast<VegElement*>(a_field)->IsMaize()) {
			// Maize in stubble
			a_field->SetStubble(true);
			somemaize = m_OurManager->GetSpilledMaize(DrawUniform());
		}
		a_field->SetBirdSeed(someseed);
		a_field->SetBirdMaize(somemaize);
		if (um != nullptr) {
			um->SetGrowthPhase(harvest1);
			um->PollenNectarReset();
			um->SetFlowerHarvestDate();
			um->SetBirdSeed(someseed);
			um->SetBirdMaize(somemaize);
			if ((somemaize > 0) || (someseed > 0)) um->SetStubble(true);
		}
		// Calculate economics
		if (m_OurManager->GetUseSocioEconomicFarmers()) Harvested(a_field->GetCropType(), a_field->GetVegBiomass() * a_field->GetArea());
		return true;
	}
	return false;
}


/**
\brief
Carry out straw chopping on a_field
*/
bool Farm::StrawChopping( LE *a_field, double /*a_user*/, int a_days )
{
  if ( (0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(),5)<0.1) && DoIt(DO_IT_PROB))
		) {
		SetFunctionData(a_field, 0.4, 1.0, 0, straw_chopping);
		return true;
	}
	return false;
}

/**
\brief
Carry out hay turning on a_field
*/
bool Farm::HayTurning( LE *a_field, double /*a_user*/, int a_days )
{
  if ( (0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(),5)<0.1) && DoIt(DO_IT_PROB))
		) {
		SetFunctionData(a_field, 1.0, 1.0, 0, hay_turning);
		return true;
	}
	return false;
}

/**
\brief
Carry out hay bailing on a_field
*/
bool Farm::HayBailing( LE *a_field, double /*a_user*/, int a_days )
{
	FarmToDo treatment = hay_bailing;
  if ( (0 >= a_days) ||
       ((g_weather->GetRainPeriod(g_date->Date(),5)<0.1) && DoIt(DO_IT_PROB))
		) {
		SetFunctionData(a_field, 1.0, 1.0, 0, hay_bailing);
		return true;
	}
	return false;
}

/**
\brief
Carry out stubble harrowing on a_field
*/
bool Farm::StubbleHarrowing( LE *a_field, double /*a_user*/, int a_days )
{
  if ( (0 >= a_days) ||
       ((g_weather->GetRainPeriod(g_date->Date(),3)<0.1) && DoIt(DO_IT_PROB))
		) {
		SetFunctionData(a_field, 0.25, 0.0, 0, stubble_harrowing);
		return true;
	}
	return false;
}

/**
\brief
Carry out a harrow event in the winter on a_field
*/
bool Farm::WinterHarrow(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 0.1, 0.0, 0, winter_harrow);
		return true;
	}
	return false;
}

/**
\brief
Burn stubble on a_field
*/
bool Farm::BurnStrawStubble(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) && (g_weather->GetRainPeriod(g_date->Date(), 3) > 0.1))
	{
		return true;
	}
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 3) < 0.1)
		&& DoIt(DO_IT_PROB)))
	{
		SetFunctionData(a_field, 0.4, 0.2, 0, burn_straw_stubble);
		return true;
	}
	return false;
}

/**
\brief
Burn tops of e.g. potatoes on a_field
*/
bool Farm::BurnTop(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) && (g_weather->GetRainPeriod(g_date->Date(), 3) > 0.1))
	{
		return true;
	}
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 3) < 0.1)
		&& DoIt(DO_IT_PROB)))
	{
		SetFunctionData(a_field, 0.4, 0.2, 0, burn_top);
		return true;
	}
	return false;
}

/**
\brief
Carry out hay cutting on a_field
*/
bool Farm::CutToHay(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 5) < 0.1)
		&& DoIt(DO_IT_PROB)))
	{
		LE* um = SetFunctionData(a_field, 0.4, 1.0, 0, cut_to_hay);
		a_field->SetGrowthPhase(harvest1);
		a_field->ResetDigestibility();
		a_field->SetCutForFlowerResource();
		if (um != nullptr) {
			um->SetGrowthPhase(harvest1);
			um->ResetDigestibility();
			um->SetCutForFlowerResource();
		}
		return true;
	}
	return false;
}

/**
\brief
Carry out weed topping on a_field. This cuts off only the top of the vegetation.
*/
bool Farm::CutWeeds(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB)))
	{
		SetFunctionData(a_field, 0.8, 0.8, 0, cut_weeds);
		a_field->SetCutForFlowerResource();
		return true;
	}
	return false;
}

/**
\brief
Cut vegetation for silage on a_field
*/
bool Farm::CutToSilage( LE *a_field, double /*a_user*/, int a_days )
{
    if ( (0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 0.4, 1.0, 0, cut_to_silage);
		a_field->SetGrowthPhase(harvest1);
		a_field->ResetDigestibility();
		a_field->SetCutForFlowerResource();
		if (um != nullptr) {
			um->SetGrowthPhase(harvest1);
			um->ResetDigestibility();
			a_field->SetCutForFlowerResource();
		}
		return true;
	}
	return false;
}

/**
\brief
Cut vegetation on orchard crop. //based on cut to silage - values from cutting function of orchard
*/
bool Farm::CutOrch(LE* a_field, double /* a_user */, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 0.4, 1.0, 0, mow);
		a_field->SetGrowthPhase(harvest1);
		a_field->SetMownDecay(12); // 12 days of not suitable
		// Mowing the orchard floor leaves the tree blossom (the orchard's flowers), so no SetCutForFlowerResource.
		if (um != nullptr) {
			um->SetGrowthPhase(harvest1);
			um->SetMownDecay(12); // 12 days of not suitable
		}
		return true;
	}
	return false;
}



/**
\brief
Flower cutting applied on a_field  (used for tulips. It is not the flowers that are of interest to the farmers but the bulbs)
*/
bool Farm::FlowerCutting(LE * a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		/*LE* um = SetFunctionData(a_field, 0.5, 0.8, EL_TRAMLINE_DECAYTIME, flower_cutting);
		a_field->SetVegHeight(35);
		if (um != nullptr) {
			um->SetVegHeight(35);*/
		SetFunctionData(a_field, 0.5, 0.8, EL_TRAMLINE_DECAYTIME, flower_cutting);
		return true;
	}
	return false;
}

/**
\brief
Carry out a bulb harvest on a_field (used for tulips)
*/
bool Farm::BulbHarvest(LE *a_field, double /*a_user*/, int a_days)
{
	//5 days good weather before
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 5) < 0.1) && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 0.3, 1.0, EL_TRAMLINE_DECAYTIME, bulb_harvest);
		a_field->SetGrowthPhase(harvest1);
		if (um != nullptr) {
			um->SetGrowthPhase(harvest1);
		}
		return true;
	}
	return false;
}

/**
\brief
Straw covering applied on a_field
*/
bool Farm::StrawCovering(LE * a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, 0, straw_covering);
		return true;
	}
	return false;
}

/**
\brief
Straw covering removed on a_field
*/
bool Farm::StrawRemoval(LE * a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, 0, straw_removal);
		return true;
	}
	return false;
}

/**
\brief
Fiber covering applied on a_field
*/
bool Farm::FiberCovering(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, 0, fiber_covering);
		return true;
	}
	return false;
}

/**
\brief
Fiber covering removed from a_field
*/
bool Farm::FiberRemoval(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, 0, fiber_removal);
		return true;
	}
	return false;
}

/**
\brief
Harvest bush fruit on a_field - no tramlines since fruits are picked by hand, the bush stays on field with same vegetation height, thus suspects same % insects
*/
bool Farm::HarvestBushFruit(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 5) < 0.1) && DoIt(DO_IT_PROB)))
	{
		LE* um = SetFunctionData(a_field, 1.0, 1.0, 0, harvest_bushfruit);
		a_field->SetGrowthPhase(harvest1);
		if (um != nullptr) {
			um->SetGrowthPhase(harvest1);
		}
		return true;
	}
	return false;
}

/**
\brief
Harvest bush fruit on a_field - tramlines since fruits are picked by machine, the bush stays on field with same vegetation height, thus suspects same % insects
*/
bool Farm::HarvestBF_Machine(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = harvest_bushfruit;
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 5) < 0.1)
		&& DoIt(DO_IT_PROB)))
	{
		LE* um = SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, treatment);
		a_field->SetGrowthPhase(harvest1);
		if (um != nullptr) {
			um->SetGrowthPhase(harvest1);
		}
		return true;
	}
	return false;
}

/**
\brief
Start an irrigation period on a_field today. During the period, managed watering removes
the vegetation-growth penalty caused by a soil-water deficit.
*/
bool Farm::IrrigationStart(LE *a_field, double /*a_user*/, int a_days)
{
	/**
	* This is the main initiate irrigation method and as such is called at the moment irrigation is started.
	*/
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 5) < 0.1) && DoIt(DO_IT_PROB)))
	{
		LE* um = nullptr;
		if (!g_weather->Raining()) {
			um = SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, water);
			a_field->ApplyIrrigation();
			if (um != nullptr) um->ApplyIrrigation();
		} else {
			const int pref = a_field->GetUnsprayedMarginPolyRef();
			if (pref != -1) um = g_landscape_ptr->SupplyLEPointer(pref);
		}
		a_field->ToggleIrrigation();
		if (um != nullptr) {
			um->ToggleIrrigation();
		}
		return true;
	}
	return false;
}

/**
\brief
Generate an irrigation event during an active irrigation period. Rain suppresses the
watering operation; the period ends by toggling irrigation off at its existing end condition.
*/
bool Farm::Irrigation(LE *a_field, double /*a_user*/, int a_days, int a_max)
{
	if (!g_weather->Raining())
	{
		LE* um = SetFunctionData(a_field, 1.0, 1.0, EL_TRAMLINE_DECAYTIME, water);
		a_field->ApplyIrrigation();
		if (um != nullptr) um->ApplyIrrigation();
	}
	if ((g_date->DayInYear() > a_max) || (0 >= a_days)) // todo these two conditions look like they are checking the same thing?
	{
		a_field->ToggleIrrigation();
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1) {
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			if (um != nullptr) {
				um->ToggleIrrigation();
			}
		}
		return true; // Only returns true when finsihed irrigation
	}
	return false;
}

/**
\brief
HarvestShoots applied on a_field (e.g. asparagus) - details needs to be added (e.g., impact on biomass, influence/impacts in species code)!
*/
bool Farm::HarvestShoots(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		LE* um = SetFunctionData(a_field, 1.0, 1.0, 0, harvestshoots);
		double reduc = 0.98;
		if (l_pest_enable_pesticide_engine.value()) {
			if (reduc > 0 && reduc < 1) {
				g_landscape_ptr->SupplyPesticideEngine().ApplyReduction(a_field->GetMapIndex(), reduc, true);
			}
		}
		a_field->SetVegParameters(a_field->GetVegHeight(), a_field->GetLATotal() * reduc, a_field->GetLAGreen() * reduc, a_field->GetWeedBiomass());
		if (um != nullptr) {
			if (l_pest_enable_pesticide_engine.value()) {
				if (reduc > 0 && reduc < 1) {
					g_landscape_ptr->SupplyPesticideEngine().ApplyReduction(um->GetMapIndex(), reduc, true);
				}
			}
			um->SetVegParameters(um->GetVegHeight(), um->GetLATotal() * reduc, um->GetLAGreen() * reduc, um->GetWeedBiomass());
		}
		return true;
	}
	return false;
}

/**
\brief
Manual harvesting applied on a_field (legumes harvested by hand, e.g. peas) - suggest it removes 30% of vegetation (LAI/biomass) with no effect on height and weeds
*/
bool Farm::ManualHarvest(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		double reduc = 0.7;
		LE* um = SetFunctionData(a_field, 1.0, 1.0, 0, manual_harvest);
		if (l_pest_enable_pesticide_engine.value()) {
			if (reduc > 0 && reduc < 1) {
				g_landscape_ptr->SupplyPesticideEngine().ApplyReduction(a_field->GetMapIndex(), reduc, true);
			}
		}
		a_field->SetVegParameters(a_field->GetVegHeight(), a_field->GetLATotal() * reduc, a_field->GetLAGreen() * reduc, a_field->GetWeedBiomass());
		a_field->SetGrowthPhase(harvest2);
		if (um != nullptr) {
			if (l_pest_enable_pesticide_engine.value()) {
				if (reduc > 0 && reduc < 1) {
					g_landscape_ptr->SupplyPesticideEngine().ApplyReduction(um->GetMapIndex(), reduc, true);
				}
			}
			um->SetVegParameters(um->GetVegHeight(), um->GetLATotal() * reduc, um->GetLAGreen() * reduc, um->GetWeedBiomass());
			um->SetGrowthPhase(harvest2);
		}
		return true;
	}
	return false;
}


/**
\brief
Pruning applied on a_field - details needs to be added (e.g., impact on biomass, influence/impacts in species code)!
*/
bool Farm::Pruning(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, 0, pruning);
		return true;
	}
	return false;
}

/**
\brief
Shredding (destruction of the pruning residues with a shredders using hammer mower) applied on a_field - details needs to be added (e.g., impact on biomass, influence/impacts in species code)!
*/
bool Farm::Shredding(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, 0, shredding);
		return true;
	}
	return false;
}

/**
\brief
LeafThinning (leaf removal to increase areation and sun exposure of fruits, e.g., grapes) applied on a_field - details needs to be added (e.g., impact on biomass, influence/impacts in species code)!
*/
bool Farm::LeafThinning(LE* a_field, double a_user, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, 0, pruning);
		return true;
	}
	return false;
}

/**
\brief
GreenHarvest (remove of excess production that may affect the desired quality of the fruits, e.g., grapes) applied on a_field - details needs to be added (e.g., impact on biomass, influence/impacts in species code)!
*/
bool Farm::GreenHarvest(LE* a_field, double a_user, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, 0, green_harvest);
		return true;
	}
	return false;
}


/**
\brief
FruitHarvest (harvest of the mature fruits, e.g., grapes) applied on a_field
- details needs to be added (e.g., impact on biomass, influence/impacts in species code)!
*/
bool Farm::FruitHarvest(LE* a_field, double a_user, int a_days)
{
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		SetFunctionData(a_field, 1.0, 1.0, 0, harvest);
		return true;
	}
	return false;
}

/**
\brief
Apply Cu fertilizer, on a_field owned by plant farmer (orchard)
*/
bool Farm::FP_Cu(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Cu(a_field, 0.0, a_days);
}

/**
\brief
Apply Cu fertilizer, on a_field. Different behaviour if the farm is arable or stock.
*/
bool Farm::Cu(LE* a_field, double /*a_user*/, int a_days)
{
	if (a_days <= 0 || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		FarmToDo type = IsStockFarmer() ? fa_cu : fp_cu;
		SetFunctionData(a_field, 1.0, 1.0, 0, type);
		return true;
	}
	return false;
}

/**
\brief
Apply Cu fertilizer, on a_field owned by stock farmer (orchard)
*/
bool Farm::FA_Cu(LE* a_field, double /*a_user*/, int a_days)
{
	return this->Cu(a_field, 0.0, a_days);
}

/**
\brief
Manual weeding on a_field - no tramlines since weeding by hand, the bush stays on field with same vegetation height, thus suspects same % insects
*/
bool Farm::ManualWeeding(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || ((g_weather->GetRainPeriod(g_date->Date(), 5) < 0.1)
		&& DoIt(DO_IT_PROB)))
	{
		LE* um = SetFunctionData(a_field, 1.0, 0.95, 0, manual_weeding);
		a_field->ReduceWeedBiomass(0.05);
		if (um != nullptr) {
			um->ReduceWeedBiomass(0.05);
		}
		return true;
	}
	return false;
}


/******************************************************************************************************************************************/
/************************** BELOW HERE WE HAVE THOSE FUNCTIONS THAT ARE NOT APPLIED TO UNSPRAYED MARGINS **********************************/
/******************************************************************************************************************************************/

/** Pesticide and similar in this next section ********************************************************************************************/

/** \brief Farm types whose sprays have no effect, for no-pesticide scenarios (for example
 * regenerative farming without pesticides).
 *
 * A comma separated list of farm type codes (the integer value of TTypesOfFarm, as in the farm reference file),
 * e.g. "51,52,53". A spray on a farm of a listed type still waits for its weather and DoIt check, so the plan's
 * timing and the random draws are the same as without the list, and the operation counts as done for the plan
 * (field_history conditions are unaffected). No spray pass is made: no event for the animals, no insect or weed
 * reduction, no pesticide record, no pesticide engine application, no treatment cost and (by default) no tramlines
 * from the pass. Fertiliser, manure and every other pass are untouched, including the tramlines they open.
 * Empty (the default): every farm sprays as usual.
 */
static CfgStr cfg_NoPesticideFarmTypes("REGEN_NO_PESTICIDE_FARMTYPES", CFG_CUSTOM, "");
/** \brief Whether a suppressed spray (REGEN_NO_PESTICIDE_FARMTYPES) still opens the tramlines, as if the sprayer had
 * driven the field. Default false: a farm without pesticides does not drive the sprayer, so only its other passes,
 * fertiliser in particular, open tramlines. True treats tramlines as permanent wheel tracks. Only skylark reads
 * tramlines. */
static CfgBool cfg_NoPesticideTramlines("REGEN_NO_PESTICIDE_TRAMLINES", CFG_CUSTOM, false);

bool Farm::SprayEffectsSuppressed() const
{
	// Parsed once, on the first spray of the run; the config is read before the simulation starts.
	static const std::set<int> s_types = [] {
		std::set<int> types;
		const std::string list = cfg_NoPesticideFarmTypes.value();
		size_t pos = 0;
		while (pos < list.size()) {
			size_t comma = list.find(',', pos);
			if (comma == std::string::npos) comma = list.size();
			std::string entry = list.substr(pos, comma - pos);
			pos = comma + 1;
			size_t b = entry.find_first_not_of(" \t");
			size_t e = entry.find_last_not_of(" \t");
			if (b == std::string::npos) continue;
			entry = entry.substr(b, e - b + 1);
			try {
				types.insert(std::stoi(entry));
			}
			catch (const std::exception&) {
				g_msg->Warn(WARN_FILE, "REGEN_NO_PESTICIDE_FARMTYPES entry is not a farm type code - ", entry);
				exit(1);
			}
		}
		return types;
	}();
	return !s_types.empty() && s_types.count(static_cast<int>(m_farmtype)) > 0;
}

/** \brief A suppressed spray (REGEN_NO_PESTICIDE_FARMTYPES): no spray pass is made and nothing happens on the field,
 * unless REGEN_NO_PESTICIDE_TRAMLINES is true: then the tramlines open as after a spray pass, on the days the spray
 * would have opened them (a_pass: the spray's own field-signal and weather tests). Returns true: the operation counts
 * as done for the plan. */
bool Farm::SuppressedSprayPass(LE* a_field, bool a_pass) const
{
	if (a_pass && cfg_NoPesticideTramlines.value()) a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
	return true;
}

/**
\brief
Apply herbicide to a_field
*/
bool Farm::HerbicideTreat(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = herbicide_treat;
	if (0 >= a_days) // Must do this
	{
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !(a_field->GetSignal() & LE_SIG_NO_HERBICIDE)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if (((a_field->GetSignal() & LE_SIG_NO_HERBICIDE) == 0))
		{
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			if (l_farm_herbicide_kills.value())
			{
				a_field->ReduceWeedBiomass(0.05);
			}
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
			a_field->SetHerbicideDelay(EL_HERBICIDE_DELAYTIME);
			g_landscape_ptr->CheckForPesticideRecord(a_field, herbicide);

		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	else if ((g_weather->GetWind() < cfg_pest_max_wind.value()) && (!g_weather->Raining()) && DoIt(DO_IT_PROB))
	{
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !(a_field->GetSignal() & LE_SIG_NO_HERBICIDE)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if (!(a_field->GetSignal() & LE_SIG_NO_HERBICIDE))
		{
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			if (l_farm_herbicide_kills.value())
			{
				a_field->ReduceWeedBiomass(0.05);
			}
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
			a_field->SetHerbicideDelay(EL_HERBICIDE_DELAYTIME);
			g_landscape_ptr->CheckForPesticideRecord(a_field, herbicide);
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
A herbicide that kills the standing crop
*/
bool Farm::HerbicideBurndown(LE* a_field, double a_user, int a_days)
{
	/**
	* Used where a plan destroys a catch crop with a herbicide (glyphosate) before the next crop. The herbicide is applied
	* exactly as the plan's "Herbicide" step (same random draws, same events and records), and where it actually reached
	* the field -- not suppressed by REGEN_NO_PESTICIDE_FARMTYPES and not blocked by the field's no-herbicide signal -- the
	* vegetation is then removed (ZeroVeg), as a plough or tine pass does at the other destruction branch of the plan.
	* Before this, a herbicide-destroyed catch crop went on growing until the next crop's first cultivation (a median of
	* 13 days in March in regenerative farming runs).
	*/
	const bool done = IsOrganicFarm()
		? ApplyPesticideOrganic(a_field, a_user, a_days, PesticideType::Herbicide, org_herbicide)
		: ApplyPesticide(a_field, a_user, a_days, PesticideType::Herbicide);
	if (done && !IsOrganicFarm() && !SprayEffectsSuppressed() && !(a_field->GetSignal() & LE_SIG_NO_HERBICIDE))
		a_field->ZeroVeg();
	return done;
}

/**
\brief
Apply growth regulator to a_field
*/
bool Farm::GrowthRegulator(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = growth_regulator;
	if (0 >= a_days)
	{
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !g_weather->Raining() && g_weather->GetWind() < cfg_pest_max_wind.value() && !(a_field->GetSignal() & LE_SIG_NO_GROWTH_REG)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if ((!g_weather->Raining()) && (g_weather->GetWind() < cfg_pest_max_wind.value()) && (!(a_field->GetSignal() & LE_SIG_NO_GROWTH_REG))) {
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	else if ((g_weather->GetWind() < cfg_pest_max_wind.value()) &&
		(!g_weather->Raining()) && DoIt(DO_IT_PROB)) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !(a_field->GetSignal() & LE_SIG_NO_GROWTH_REG)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if (!(a_field->GetSignal() & LE_SIG_NO_GROWTH_REG)) {
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Apply fungicide to a_field
*/
bool Farm::FungicideTreat(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = fungicide_treat;
	if (0 >= a_days)
	{
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !(a_field->GetSignal() & LE_SIG_NO_FUNGICIDE)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if (!(a_field->GetSignal() & LE_SIG_NO_FUNGICIDE))
		{
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
			g_landscape_ptr->CheckForPesticideRecord(a_field, fungicide);
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	else if ((g_weather->GetWind() < cfg_pest_max_wind.value()) &&
		(!g_weather->Raining()) && DoIt(DO_IT_PROB)) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !(a_field->GetSignal() & LE_SIG_NO_FUNGICIDE)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if (!(a_field->GetSignal() & LE_SIG_NO_FUNGICIDE)) {
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
			g_landscape_ptr->CheckForPesticideRecord(a_field, fungicide);
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}


/**
\brief
Apply insecticide to a_field
*/
bool Farm::InsecticideTreat(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = insecticide_treat;
	if (0 >= a_days)
	{
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !(a_field->GetSignal() & LE_SIG_NO_INSECTICIDE)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if ((!(a_field->GetSignal() & LE_SIG_NO_INSECTICIDE)))
		{
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			if (l_farm_insecticide_kills.value())
			{
				a_field->Insecticide(cfg_insecticide_insect_fraction.value(), cfg_insecticide_insect_days.value());
			}
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
			g_landscape_ptr->CheckForPesticideRecord(a_field, insecticide);
			a_field->SetInsecticideToday(); // background spray exposure of voles, Collembola and Osmia foragers
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	else if ((g_weather->GetWind() < cfg_pest_max_wind.value()) &&
		(!g_weather->Raining()) && DoIt(DO_IT_PROB)) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !(a_field->GetSignal() & LE_SIG_NO_INSECTICIDE)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if (!(a_field->GetSignal() & LE_SIG_NO_INSECTICIDE)) {
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			if (l_farm_insecticide_kills.value()) {
				a_field->Insecticide(cfg_insecticide_insect_fraction.value(), cfg_insecticide_insect_days.value());
			}
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
			g_landscape_ptr->CheckForPesticideRecord(a_field, insecticide);
			a_field->SetInsecticideToday(); // background spray exposure of voles, Collembola and Osmia foragers
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Apply Biocide to a_field
*/
bool Farm::BiocideTreat(LE* a_field, double /*a_user*/, int a_days)
{
	constexpr FarmToDo treatment = biocide;
	if ((0 >= a_days) || ((g_weather->GetWind() < cfg_pest_max_wind.value()) && (!g_weather->Raining()) && DoIt(DO_IT_PROB))) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, true); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		a_field->Trace(treatment);
		a_field->SetLastTreatment(treatment);
		if (l_farm_insecticide_kills.value()) {
			const double fraction = 1-(0.64*(1-cfg_biocide_reduction_val.value()));
			// The days follow the fraction, as Insecticide() chose them before it took them as an argument.
			a_field->Insecticide(fraction, fraction <= 0.36 ? cfg_insecticide_insect_days.value() : cfg_biopesticide_insect_days.value());
		}
		a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
		a_field->SetInsecticideToday(); // a biocide spray counts as an insecticide spray for the background exposure
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Biocide applied on a_field
*/
bool Farm::OrganicInsecticide(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = org_insecticide;
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, true); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		a_field->Trace(treatment);
		a_field->SetLastTreatment(treatment);
		a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
		/* LKM: Assume not applied for unsprayed margins
		*/		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Biocide applied on a_field
*/
bool Farm::OrganicHerbicide(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = org_herbicide;
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, true); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		a_field->Trace(treatment);
		a_field->SetLastTreatment(treatment);
		a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
		/* LKM: Assume not applied for unsprayed margins
		*/		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Biocide applied on a_field
*/
bool Farm::OrganicFungicide(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = org_fungicide;
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, true); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		a_field->Trace(treatment);
		a_field->SetLastTreatment(treatment);
		a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
		/* LKM: Assume not applied for unsprayed margins
		*/		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Pheromone applied on a_field - same as with org. pesticides for now
*/
bool Farm::Pheromone(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = pheromone;
	if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, true); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		a_field->Trace(treatment);
		a_field->SetLastTreatment(treatment);
		a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
		/* LKM: Assume not applied for unsprayed margins
		*/		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Apply molluscicide to a_field
*/
bool Farm::Molluscicide(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = molluscicide;
	if (0 >= a_days) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !g_weather->Raining() && g_weather->GetWind() < cfg_pest_max_wind.value() && !(a_field->GetSignal() & LE_SIG_NO_MOLLUSC)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if ((!g_weather->Raining()) && (g_weather->GetWind() < cfg_pest_max_wind.value()) &&
			(!(a_field->GetSignal() & LE_SIG_NO_MOLLUSC))) {
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
			g_landscape_ptr->CheckForPesticideRecord(a_field, insecticide);
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	else if ((0 >= a_days) || (!g_weather->Raining() && DoIt(DO_IT_PROB))) {
		if (SprayEffectsSuppressed()) return SuppressedSprayPass(a_field, !(a_field->GetSignal() & LE_SIG_NO_MOLLUSC)); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical
		if (!(a_field->GetSignal() & LE_SIG_NO_MOLLUSC)) {
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			a_field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
			g_landscape_ptr->CheckForPesticideRecord(a_field, insecticide);
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/******************************************************************************************************************************************/
/****************************************** GRAZING MANAGEMENT BELOW THIS LINE **/
/******************************************************************************************************************************************/

/**
\brief
Start a grazing event on a_field today
*/
/** \brief Regenerative farming option: rotational grazing visits by a concentrated herd.
 *
 * On farms of the types in REGEN_GRAZING_DENSITY_FARMTYPES (empty: none, the default) a field released to cattle is
 * grazed at level REGEN_GRAZING_LEVEL (0 = its own level), and its density factor k is set from
 * REGEN_GRAZING_DENSITY_K by the field's natural grazing level (1 tussocky, 2 low-yield, 3 permanent pasture, 4 ley).
 * The species then turn a per-day grazing mortality p into 1-(1-p)^k, so that a short visit carries the trampling of
 * a baseline grazing bout of k times its length (same livestock-days; Beintema & Muskens 1987; Paine et al. 1996).
 */
static CfgStr cfg_RegenGrazingFarmTypes("REGEN_GRAZING_DENSITY_FARMTYPES", CFG_CUSTOM, "");
static CfgArray_Double cfg_RegenGrazingDensityK("REGEN_GRAZING_DENSITY_K", CFG_CUSTOM, 4, vector<double>{1.0, 1.0, 1.0, 1.0});
static CfgInt cfg_RegenGrazingLevel("REGEN_GRAZING_LEVEL", CFG_CUSTOM, 0);

void Farm::ApplyRegenGrazing(LE* a_field)
{
	static const std::set<int> s_types = [] {
		std::set<int> types;
		const std::string list = cfg_RegenGrazingFarmTypes.value();
		size_t pos = 0;
		while (pos < list.size()) {
			size_t comma = list.find(',', pos);
			if (comma == std::string::npos) comma = list.size();
			std::string entry = list.substr(pos, comma - pos);
			pos = comma + 1;
			size_t b = entry.find_first_not_of(" \t");
			size_t e = entry.find_last_not_of(" \t");
			if (b == std::string::npos) continue;
			try { types.insert(std::stoi(entry.substr(b, e - b + 1))); }
			catch (const std::exception&) {
				g_msg->Warn(WARN_FILE, "REGEN_GRAZING_DENSITY_FARMTYPES entry is not a farm type code - ", entry);
				exit(1);
			}
		}
		return types;
	}();
	if (s_types.empty() || s_types.count(static_cast<int>(m_farmtype)) == 0) return;
	if (a_field->GetCattleGrazing() <= 0) return;
	const int natural = a_field->GetDefaultGrazingLevel();
	if (natural >= 1 && natural <= 4) a_field->SetGrazingDensityFactor(cfg_RegenGrazingDensityK.value(natural - 1));
	if (cfg_RegenGrazingLevel.value() > 0) a_field->SetActiveGrazingLevel(cfg_RegenGrazingLevel.value());
}

bool Farm::CattleOut(LE* a_field, double /*a_user*/, int a_days)
{
	/**
	* This is the main initiate grazing method and as such is called by all grazed field management plans at the moment cattle are put out.
	*/
	FarmToDo treatment = cattle_out;
	if ((0 >= a_days) || DoIt(DO_IT_PROB))
	{
		a_field->ToggleCattleGrazing();
		ApplyRegenGrazing(a_field);
		a_field->Trace(treatment);
		a_field->SetLastTreatment(treatment);
		// Reduce the vegetation because of grazing
		//double h=a_field->GetVegHeight();
		//double reduc = 1-(l_farm_cattle_veg_reduce.value()*((h-15)/15));
		//a_field->ReduceVeg_Extended( reduc );
		a_field->GrazeVegetation(l_farm_cattle_veg_reduce.value(), false);
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1)
		{
			// Must have an unsprayed margin so need to pass the information on to it
			// This happens if all arable fields are given unsprayed margins - they have no effect on grass unless it is sprayed with pesticides
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->ToggleCattleGrazing();
			ApplyRegenGrazing(um);
			um->SetLastTreatment(treatment);
			um->GrazeVegetation(l_farm_cattle_veg_reduce.value(), false);
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Start an intensive grazing event on a_field today. New function only used for DK at the moment (Spring 2023). Reduce the vegetation based on height reduction by certain amount instead of biomass.
*/
bool Farm::CattleOut(LE* a_field, double /*a_user*/, int a_days, bool a_should_eat)
{
	/**
	* This is the main initiate grazing method and as such is called by all grazed field management plans at the moment cattle are put out.
	*/

	FarmToDo treatment = cattle_out;
	if ((0 >= a_days) || DoIt(DO_IT_PROB))
	{
		a_field->ToggleCattleGrazing();
		ApplyRegenGrazing(a_field);
		if (a_should_eat){
			a_field->Trace(treatment);
			a_field->SetLastTreatment(treatment);
			a_field->GrazeVegetationHeight(cfg_farm_cattle_reduce_height.value(a_field->GetCattleGrazing()-1));
			int pref = a_field->GetUnsprayedMarginPolyRef();
			if (pref != -1)
			{
				// Must have an unsprayed margin so need to pass the information on to it
				//This happens if all arable fields are given unsprayed margins - they have no effect on grass unless it is sprayed with pesticides
				LE* um = g_landscape_ptr->SupplyLEPointer(pref);
				um->ToggleCattleGrazing();
				ApplyRegenGrazing(um);
				um->SetLastTreatment(treatment);
				um->GrazeVegetationHeight(cfg_farm_cattle_reduce_height.value(a_field->GetCattleGrazing()-1));
			}
			CalculateTreatmentCosts(treatment, a_field);
		}
		return true;
	}
	return false;
}

/**
\brief
Start a extensive grazing event on a_field today
*/
bool Farm::CattleOutLowGrazing(LE* a_field, double /*a_user*/, int a_days)
{
	FarmToDo treatment = cattle_out_low;
	if ((0 >= a_days) || DoIt(DO_IT_PROB)) {
		a_field->ToggleCattleGrazing();
		ApplyRegenGrazing(a_field);
		a_field->Trace(treatment);
		a_field->SetLastTreatment(treatment);
		// Reduce the vegetation because of grazing
		//double h=a_field->GetVegHeight();
		//double reduc = 1-(l_farm_cattle_veg_reduce.value()*((h-15)/15));
		//a_field->ReduceVeg_Extended( reduc );
		a_field->GrazeVegetation(l_farm_cattle_veg_reduce2.value(), false);
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1) {
			// Must have an unsprayed margin so need to pass the information on to it
			   // This happens if all arable fields are given unsprayed margins - they have no effect on grass unless it is sprayed with pesticides
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->ToggleCattleGrazing();
			ApplyRegenGrazing(um);
			um->SetLastTreatment(treatment);
			um->GrazeVegetation(l_farm_cattle_veg_reduce2.value(), false);
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Generate a 'cattle_out' event for every day the cattle are on a_field
*/
bool Farm::CattleIsOut(LE* a_field, double /*a_user*/, int a_days, int a_max)
{
	/**
	* This is the main grazing method and as such is called by all grazed field management plans each day the cattle are out.
	*/
	FarmToDo treatment = cattle_out;
	double biomass = a_field->GetVegBiomass();
	if (biomass > 100.0)
	{
		a_field->SetLastTreatment(treatment);
		a_field->Trace(treatment);
		// Reduce the vegetation because of grazing
		//double h=a_field->GetVegHeight();
		//double reduc = 1-(l_farm_cattle_veg_reduce.value()*((h-15)/15));
		//a_field->ReduceVeg_Extended( reduc );
		a_field->GrazeVegetation(l_farm_cattle_veg_reduce.value(), false);
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1)
		{
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->SetLastTreatment(treatment);
			um->GrazeVegetation(l_farm_cattle_veg_reduce.value(), false);
		}
	}
	if ((((g_date->DayInYear() > a_max) && (10 >= a_days)) && DoIt(10)) || (0 >= a_days))
	{
		a_field->ToggleCattleGrazing();
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1) {
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->ToggleCattleGrazing();
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Generate a 'cattle_out' event for every day the cattle are on a_field. New function only used for DK at the moment (Spring 2023). Reduce the vegetation based on height reduction by certain amount instead of biomass.
*/
bool Farm::CattleIsOut_new(LE* a_field, double /*a_user*/, int a_days, int a_max, bool a_should_eat)
{
	/**
	* This is the main grazing method and as such is called by all grazed field management plans each day the cattle are out.
	*/

	FarmToDo treatment = cattle_out;
	if (a_should_eat) {
		a_field->SetLastTreatment(treatment);
		a_field->Trace(treatment);
		a_field->GrazeVegetationHeight(cfg_farm_cattle_reduce_height.value(a_field->GetCattleGrazing()-1));
		a_field->SetGrowthPhase(harvest2);

		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1)
		{
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->SetLastTreatment(treatment);
			um->GrazeVegetationHeight(cfg_farm_cattle_reduce_height.value(a_field->GetCattleGrazing()-1));
			um->SetGrowthPhase(harvest2);
		}
	}
	if ((((g_date->DayInYear() > a_max) && (10 >= a_days)) && DoIt(10)) || (0 >= a_days))
	{
		a_field->ToggleCattleGrazing();
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1) {
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->ToggleCattleGrazing();
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}


/**
\brief
Generate a 'cattle_out_low' event for every day the cattle are on a_field
*/
bool Farm::CattleIsOutLow(LE* a_field, double /*a_user*/, int a_days, int a_max)
{
	FarmToDo treatment = cattle_out_low;
	// Generate a 'cattle_in_out' event for every day the cattle is on the
	// field.
	double biomass = a_field->GetVegBiomass();
	if (biomass > 100.0)
	{
		a_field->SetLastTreatment(treatment);
		a_field->Trace(treatment);
		// Reduce the vegetation because of grazing
		//double h=a_field->GetVegHeight();
		//double reduc = 1-(l_farm_cattle_veg_reduce2.value()*((h-15)/15));
		//a_field->ReduceVeg_Extended( reduc );
		a_field->GrazeVegetation(l_farm_cattle_veg_reduce2.value(), false);
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1)
		{
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->SetLastTreatment(treatment);
			um->GrazeVegetation(l_farm_cattle_veg_reduce2.value(), false);
		}
	}

	if ((((g_date->DayInYear() > a_max) && (10 >= a_days)) && DoIt(10)) || (0 >= a_days))
	{
		a_field->ToggleCattleGrazing();
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1) {
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->ToggleCattleGrazing();
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Generate a 'cattle_out_low2' event for every day the cattle are on a_field, cattle is low grazing and can stay on the field till a_max date but no more days than defined by a_max_days
a_days defines the number of days from the day the cattle is put on the field (set by a flag in the management plan)
*/
bool Farm::CattleIsOutLow2(LE* a_field, double /*a_user*/, int a_days, int a_max, int a_max_days)
{
	FarmToDo treatment = cattle_out_low;
	// Generate a 'cattle_in_out' event for every day the cattle is on the
	// field.
	double biomass = a_field->GetVegBiomass();
	if (biomass > 100.0)
	{
		a_field->SetLastTreatment(treatment);
		a_field->Trace(treatment);
		// Reduce the vegetation because of grazing
		//double h=a_field->GetVegHeight();
		//double reduc = 1-(l_farm_cattle_veg_reduce2.value()*((h-15)/15));
		//a_field->ReduceVeg_Extended( reduc );
		a_field->GrazeVegetation(l_farm_cattle_veg_reduce2.value(), false);
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1)
		{
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->SetLastTreatment(treatment);
			um->GrazeVegetation(l_farm_cattle_veg_reduce2.value(), false);
		}
	}
	if ((g_date->DayInYear() > a_max) || (a_max_days < a_days))
	{
		a_field->ToggleCattleGrazing();
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1) {
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->ToggleCattleGrazing();
		}
		CalculateTreatmentCosts(treatment, a_field);
		return true;
	}
	return false;
}

/**
\brief
Generate a 'pigs_out' event for every day the pigs are on a_field. Takes the pigs in with a certain probability or if date is reached.
*/
bool Farm::PigsAreOut(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || DoIt(DO_IT_PROB)) // Take pigs in
	{
		a_field->TogglePigGrazing();
		return true;
	}
	// Pigs are still out
	FarmToDo treatment = pigs_out;
	a_field->Trace(treatment);
	a_field->SetLastTreatment(treatment);
	// Reduce the vegetation because of grazing
	a_field->ReduceVeg(l_farm_pig_veg_reduce.value());
	// make this a function of grazing pressure
	//and field size - perhaps in a later life
	int pref = a_field->GetUnsprayedMarginPolyRef();
	if (pref != -1) {
		// Must have an unsprayed margin so need to pass the information on to it
		LE* um = g_landscape_ptr->SupplyLEPointer(pref);
		um->SetLastTreatment(treatment);
		um->ReduceVeg(l_farm_pig_veg_reduce.value());
	}
	CalculateTreatmentCosts(treatment, a_field);

	return false;
}

/**
\brief
Generate a 'pigs_out' event for every day the pigs are on a_field - not possible to take the pigs in
*/
bool Farm::PigsAreOutForced(LE* a_field, double /*a_user*/, int /*a_days*/)
{
	FarmToDo treatment = pigs_out;
	a_field->Trace(treatment);
	a_field->SetLastTreatment(treatment);
	// Reduce the vegetation because of grazing
	a_field->ReduceVeg(l_farm_pig_veg_reduce.value());
	// make this a function of grazing pressure
	//and field size - perhaps in a later life
	int pref = a_field->GetUnsprayedMarginPolyRef();
	if (pref != -1) {
		// Must have an unsprayed margin so need to pass the information on to it
		LE* um = g_landscape_ptr->SupplyLEPointer(pref);
		um->SetLastTreatment(treatment);
		um->ReduceVeg(l_farm_pig_veg_reduce.value());
	}
	CalculateTreatmentCosts(treatment, a_field); // should be there a return true?
	return false;
}

/**
\brief
Start a pig grazing event on a_field today or soon
*/
bool Farm::PigsOut(LE* a_field, double /*a_user*/, int a_days)
{
	if ((0 >= a_days) || DoIt(DO_IT_PROB)) {
		FarmToDo treatment = pigs_out;
		a_field->Trace(treatment);
		a_field->SetLastTreatment(treatment);
		a_field->TogglePigGrazing();
		int pref = a_field->GetUnsprayedMarginPolyRef();
		if (pref != -1) {
			// Must have an unsprayed margin so need to pass the information on to it
			LE* um = g_landscape_ptr->SupplyLEPointer(pref);
			um->SetLastTreatment(treatment);
			um->TogglePigGrazing();
		}
		return true;
	}
	return false;
}
// ------------------------------------------------------------------------------------------------
// NEW PESTICIDE FUNCTIONS CONNECTED TO ECAGS
// ------------------------------------------------------------------------------------------------

// Note: we assume that all seed coat pesticide is of type fungicide.
bool Farm::ApplyPesticide(LE* field, double a_user, int days, PesticideType pesticideType) {
	// Conventional entry point: traces product_treat, and when the engine is off falls back to the
	// conventional legacy treatment functions.
	return applyPesticideImpl(field, a_user, days, pesticideType, product_treat, false);
}

bool Farm::ApplyPesticideOrganic(LE* field, double a_user, int days, PesticideType pesticideType, FarmToDo a_tracecode) {
	/**
	* Organic entry point. Identical to ApplyPesticide except that it traces the ORGANIC FarmToDo code
	* (org_fungicide / org_insecticide / org_herbicide) rather than product_treat, and when the pesticide
	* engine is off it falls back to the Organic* legacy stubs rather than the conventional ones.
	*
	* Why the trace code matters: other species switch on FarmToDo in OnFarmEvent and do NOT treat the two
	* codes alike. In particular Skylark groups org_insecticide/org_fungicide/org_herbicide with
	* insecticide_treat and applies direct mortality, whereas product_treat sits in the explicit
	* "non-mortality events" group. Tracing product_treat here would therefore silently remove skylark
	* mortality from organic crops. (Vole and Hare put both codes in the same group, so they are unaffected.)
	*
	* The organic/conventional PRODUCT POOL is not selected here -- it is resolved further down by
	* getPreferredPesticide(), whose key already carries Farm::IsOrganicFarm().
	*/
	return applyPesticideImpl(field, a_user, days, pesticideType, a_tracecode, true);
}

bool Farm::applyPesticideImpl(LE* field, double /*a_user*/, int days, PesticideType pesticideType,
                              FarmToDo a_tracecode, bool a_organic) {

	// Per-application trace logging (eCAGS bring-up debug). Off by default: it prints many lines per
	// simulated day and dominates I/O/runtime. Flip to true to re-enable.
	constexpr bool pest_apply_trace = false;
	if (pest_apply_trace) cout << "ApplyPesticide(): entered\n";

	if (!l_pest_enable_pesticide_engine.value()) {
		if (pest_apply_trace) cout << "ApplyPesticide(): pesticide engine disabled\n";
		// Engine off -> reproduce exactly the pre-existing legacy behaviour for each route, so that
		// engine-off runs are unchanged by the organic rewiring.
		if (a_organic) {
			switch (pesticideType) {
			case PesticideType::Fungicide:
				return OrganicFungicide(field, 0.0, days);
			case PesticideType::Herbicide:
				return OrganicHerbicide(field, 0.0, days);
			case PesticideType::Insecticide:
				return OrganicInsecticide(field, 0.0, days);
			case PesticideType::Molluscicide:
				return Molluscicide(field, 0.0, days);
			case PesticideType::GrowthRegulator:
				return GrowthRegulator(field, 0.0, days);
			case PesticideType::SeedCoating:
				return true;
			default:
				return false;
			}
		}
		switch (pesticideType) {
		case PesticideType::Fungicide:
			return FungicideTreat(field, 0.0, days);
		case PesticideType::Herbicide:
			return HerbicideTreat(field, 0.0, days);
		case PesticideType::Insecticide:
			return InsecticideTreat(field, 0.0, days);
		case PesticideType::Molluscicide:
			return Molluscicide(field, 0.0, days);
		case PesticideType::GrowthRegulator:
			return GrowthRegulator(field, 0.0, days);
		case PesticideType::SeedCoating:
			return true;
		default:
			return false;
		}
	}

	bool do_it_now = (days <= 0);
	bool weather_is_right = ((g_weather->GetWind() < cfg_pest_max_wind.value()) && (!g_weather->Raining()));

	if (!(do_it_now || weather_is_right)) {
		if (pest_apply_trace) cout << "ApplyPesticide(): weather conditions not met\n";
		return false;
	}

	if (SprayEffectsSuppressed()) return SuppressedSprayPass(field, true); // REGEN_NO_PESTICIDE_FARMTYPES: pass driven, no chemical

	field->Trace(a_tracecode);
	field->SetLastTreatment(a_tracecode);
	field->SetTramlinesDecay(EL_TRAMLINE_DECAYTIME);
	g_landscape_ptr->CheckForPesticideRecord(field, testpesticide);
	CalculateTreatmentCosts(a_tracecode, field);

	auto cropType = GetCropTypeForPesticideApplicationFromToc(field->m_CropType);
	string cropTypeString = cropTypeToString(cropType);

	string preferredProductName =
		field->GetOwner()->getPreferredPesticide(pesticideType, cropType);

	if (pest_apply_trace) cout << "ApplyPesticide(): preferredProductName = " << preferredProductName << '\n';

	json product;

	if (preferredProductName != "") {
		product = getProductByName(preferredProductName);
	}
	else {
		if (pest_apply_trace) cout << "ApplyPesticide(): no product found for crop "
			<< cropTypeString
			<< " and pesticide type "
			<< pesticideTypeToString(pesticideType)
			<< '\n';
		return true;
	}

	if (product.is_null()) {
		cout << "ApplyPesticide(): ERROR, product is null\n";
		exit(EXIT_FAILURE);
	}

	// Record which product was applied to this element today (for the animal overspray body-burden).
	field->SetSprayProductId(getProductIndexByName(preferredProductName));

	int isGranular = product["isgranular"].get<int>();

	Pesticide::Queues::Id pestQueue = Pesticide::Queues::Spray;

	if (pesticideType == PesticideType::SeedCoating)
		pestQueue = Pesticide::Queues::SeedCoating;
	else if (isGranular > 0)
		pestQueue = Pesticide::Queues::Granular;

	// The drift pattern follows the kind of application. A spray uses the field spray-drift table, which
	// deposits the whole dose (most of it on the field itself). The dust tables chosen by crop describe only
	// the small part of a seed coating or of granules that leaves the drill; the engine adds the part that
	// stays on the field for those two queues only, so a spray must not use them. Granules have their own
	// dust table, which does not depend on the crop.
	Pesticide::DriftVectorType::Id driftVectorType = Pesticide::DriftVectorType::RautmannField;
	if (pestQueue == Pesticide::Queues::SeedCoating)
		driftVectorType = Pesticide::GetPesticideDriftVector(field->m_CropType);
	else if (pestQueue == Pesticide::Queues::Granular)
		driftVectorType = Pesticide::DriftVectorType::DustDriftGranules;

	// Only a spray puts pesticide on animals in the element (overspray flag + per-eCAG applied record read by
	// the topical exposure). Seed coating and granules enter the engine below but are not overspray.
	const bool is_spray = (pestQueue == Pesticide::Queues::Spray);
	if (is_spray) field->SetSprayedToday(true);

	for (auto& [name, value] : product["treatments"][cropTypeString].items()) {

		string AIName = name;
		double dosage = value.get<double>();

		if (pest_apply_trace) cout << "ApplyPesticide(): AI = " << AIName
			<< ", dosage = " << dosage << '\n';

		const json* AI = getAIByName(AIName);

		// An AI missing from the active-ingredients JSON (e.g. a safener such as cloquintocet-mexyl) is skipped;
		// the product's other AIs are still applied. (A return here dropped every AI listed after it.)
		if (AI == nullptr || AI->is_null()) {
			// cout << "ApplyPesticide(): ERROR, AI is null. Fetching: " << AIName << '\n';
			continue;
		}

		int eCAG = (*AI)["ecag"].get<int>();
		double toxicity = (*AI)["normalized_toxicity"].get<double>();
		double toxicLoad = toxicity * dosage;
		int mapIndex = field->GetMapIndex();
		int pestEngineIndex = g_landscape_ptr->getOrAddIndex(eCAG);

		// Record the sprayed pesticide per eCAG on the element (accumulates across the product's AIs and
		// across multiple applications the same day); read back by the animal topical/overspray exposure.
		if (is_spray) field->AddDailyPesticide(pestEngineIndex, toxicLoad);

		if (pest_apply_trace) {
			cout << "ApplyPesticide(): calling Apply with ";
			cout << "queue=" << int(pestQueue);
			cout << ", eCAG=" << eCAG;
			cout << ", pestEngine index=" << pestEngineIndex;
			cout << ", mapIndex=" << mapIndex;
			cout << ", toxicLoad=" << toxicLoad;
			cout << ", driftVectorType=" << int(driftVectorType);
			cout << '\n';
		}

		g_landscape_ptr->SupplyPesticideEngine().Apply(
			pestQueue,
			pestEngineIndex,
			mapIndex,
			toxicLoad,
			driftVectorType);

		if (pest_apply_trace) cout << "ApplyPesticide(): Applied successfully\n";
	}

	return true;
}

// ------------------------------------------------------------------------------------------------


