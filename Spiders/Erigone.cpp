/**
 * @file Erigone.cpp
 * @brief Species-specific implementation for Erigone atra (black money spider)
 *
 * @details
 * Implements Erigone atra-specific farm-event mortality/dispersal
 * responses, drought mortality, and the seasonal clutch-size pattern.
 * Generic development, dispersal, and density-dependence mechanics are
 * inherited unchanged from Spider_BaseClasses.h/.cpp.
 *
 * @see Erigone.h for class declarations and attribute documentation
 * @see Spider_BaseClasses.h for base class architecture
 * @see Erigone_Population_Manager.h for population-level coordination
 *
 * @author Christopher John Topping, Aarhus University
 * @date 5th May 2020 (this version)
 */

// Version of 5th May 2020
// Last modified by Chris Topping 8th July 2026
/*
*******************************************************************************************************
Copyright (c) 2020, Christopher John Topping, Aarhus University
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
//---------------------------------------------------------------------------


#include <iostream>
#include <fstream>
#include "../Landscape/ls.h"
#include "../BatchALMaSS/MovementMap.h"
#include "../BatchALMaSS/PopulationManager.h"
#include "../BatchALMaSS/PositionMap.h"
#include "../Spiders/Spider_BaseClasses.h"
#include "../Spiders/Erigone.h"
#include "../Spiders/Erigone_Population_Manager.h"

//---------------------------------------------------------------------------
//                         SPIDER CONSTANTS
//---------------------------------------------------------------------------

/** @brief External flag controlling detailed output generation (shared across species implementations) */
extern CfgBool cfg_ReallyBigOutputUsed;
/** @brief External biocide mortality reduction factor (0.0-1.0), applied multiplicatively to insecticide mortality for reduced-impact product scenarios */
extern CfgFloat cfg_biocide_reduction_val;

/**
 * @name Drought-related parameters
 * @details Vegetation-biomass class boundaries used by Erigone_Juvenile::CalcDrought()
 * and Erigone_Female::CalcDrought() to classify the current location into
 * low/medium/high biomass bands for drought-score lookup.
 * @{
 */
static CfgFloat cfg_Erig_mediumplantbiomass("ERIGONE_MEDIUMPLANTBIOMASS", CFG_CUSTOM, 100.0);
static CfgFloat cfg_Erig_lowplantbiomass("ERIGONE_LOWPLANTBIOMASS", CFG_CUSTOM, 10.0);
/** @brief Extra background mortality (per 1000) applied in poor-quality habitat, independent of the farm-event system */
static CfgInt cfg_Erig_ExtraBadHabMortality("ERIGONE_EXTRABADHABMORTALITY", CFG_CUSTOM, 500);
/** @} */

// Parameter config variables that need to beused to set static attribute values 

//==================================================================================================
// FARM-EVENT MORTALITY AND DISPERSAL PARAMETERS (per 1000)
//==================================================================================================
// Grouped by triggering operation category. Values are calibrated ALMaSS
// framework parameters; see the Formal Model paper for the general
// justification of the parameterisation approach.

/**
 * @name Fire-related mortality
 * @{
 */
/** @brief Adult mortality from fire-based management (flammebehandling, stubble/top burning) */
static CfgInt cfg_Erig_Adult_FireMort( "ERIGONE_ADULT_FIREMORT", CFG_CUSTOM, 500 );
/** @brief Juvenile mortality from fire-based management */
static CfgInt cfg_Erig_Juv_FireMort( "ERIGONE_JUVENILE_FIREMORT", CFG_CUSTOM, 500 );
/** @brief Egg sac mortality from fire-based management */
static CfgInt cfg_Erig_Egg_FireMort( "ERIGONE_EGG_FIREMORT", CFG_CUSTOM, 500 );
/** @} */

/**
 * @name Grazing-related mortality and forced dispersal
 * @{
 */
/** @brief Adult mortality from grazing */
static CfgInt cfg_Erig_Adult_GrazingMort( "ERIGONE_ADULT_GRAZINGMORT", CFG_CUSTOM, 40 );
/** @brief Juvenile mortality from grazing */
static CfgInt cfg_Erig_Juv_GrazingMort( "ERIGONE_JUVENILE_GRAZINGMORT", CFG_CUSTOM, 40 );
/** @brief Adult forced-ballooning probability from grazing */
static CfgInt cfg_Erig_Adult_GrazingBalloon( "ERIGONE_ADULT_GRAZINGBALLOON", CFG_CUSTOM, 40 );
/** @brief Juvenile forced-ballooning probability from grazing */
static CfgInt cfg_Erig_Juv_GrazingBalloon( "ERIGONE_JUVENILE_GRAZINGBALLOON", CFG_CUSTOM, 40 );
/** @brief Egg sac mortality from grazing */
static CfgInt cfg_Erig_Egg_GrazingMort( "ERIGONE_EGG_GRAZINGMORT", CFG_CUSTOM, 40 );
/** @} */

/**
 * @name Pesticide-related mortality
 * @{
 */
// PESTICIDE RESPONSES
/** @brief Adult mortality from conventional insecticide application */
static CfgInt cfg_Erig_Adult_InsecticideApplication( "ERIGONE_ADULT_INSECTICIDEAPPLICATION", CFG_CUSTOM, 900 );
/** @brief Juvenile mortality from conventional insecticide application */
static CfgInt cfg_Erig_Juvenile_InsecticideApplication( "ERIGONE_JUVENILE_INSECTICIDEAPPLICATION", CFG_CUSTOM, 900 );
/** @brief Egg sac mortality from conventional insecticide application */
static CfgInt cfg_Erig_Egg_InsecticideApplication( "ERIGONE_EGG_INSECTICIDEAPPLICATION", CFG_CUSTOM, 900 );
/** @brief Adult mortality under trial/experimental treatment (non-toxicity-specific) */
static CfgInt cfg_Erig_PesticideTrialAdultTreatmentMort( "ERIGONE_PESTICIDETRIALADULTTREATMENTMORT", CFG_CUSTOM, 900 );
/** @brief Juvenile mortality under trial/experimental treatment (non-toxicity-specific) */
static CfgInt cfg_Erig_PesticideTrialJuvenileTreatmentMort( "ERIGONE_PESTICIDETRIALJUVENILETREATMENTMORT", CFG_CUSTOM, 900 );
/** @brief Juvenile mortality under trial/experimental toxic-control treatment */
static CfgInt cfg_Erig_PesticideTrialJuvenileToxicMort( "ERIGONE_PESTICIDETRIALJUVENILETOXICMORT", CFG_CUSTOM, 900 );
/** @brief Adult mortality under trial/experimental toxic-control treatment */
static CfgInt cfg_Erig_PesticideTrialAdultToxicMort( "ERIGONE_PESTICIDETRIALADULTTOXICMORT", CFG_CUSTOM, 900 );
/** @} */
//

//
/**
 * @name Ploughing-group mortality
 * @{
 */
static CfgInt cfg_Erig_Adult_PloughMort( "ERIGONE_ADULT_PLOUGHMORT", CFG_CUSTOM, 380 );
static CfgInt cfg_Erig_Juv_PloughMort( "ERIGONE_JUV_PLOUGHMORT", CFG_CUSTOM, 380 );
static CfgInt cfg_Erig_Egg_PloughMort( "ERIGONE_EGG_PLOUGHMORT", CFG_CUSTOM, 380 );
/** @} */
/**
 * @name Harrowing/sowing/cultivation-group mortality
 * @{
 */
static CfgInt cfg_Erig_Adult_HarrowMort( "ERIGONE_ADULT_HARROWMORT", CFG_CUSTOM, 250 );
static CfgInt cfg_Erig_Juv_HarrowMort( "ERIGONE_JUV_HARROWMORT", CFG_CUSTOM, 250 );
static CfgInt cfg_Erig_Egg_HarrowMort( "ERIGONE_EGG_HARROWMORT", CFG_CUSTOM, 250 );
/** @} */
/**
 * @name Strigling (row-hoeing) mortality
 * @{
 */
static CfgInt cfg_Erig_Adult_StriglingMort( "ERIGONE_ADULT_STRIGLINGMORT", CFG_CUSTOM, 370 );
static CfgInt cfg_Erig_Juv_StriglingMort( "ERIGONE_JUVENILE_STRIGLINGMORT", CFG_CUSTOM, 370 );
static CfgInt cfg_Erig_Egg_StriglingMort( "ERIGONE_EGG_STRIGLINGMORT", CFG_CUSTOM, 370 );
/** @} */
/**
 * @name Harvest/mowing-group mortality and forced dispersal
 * @details Includes the "topping" and "manual_harvest" operations (see
 * class-level note on the earlier, incomplete circulating version of this
 * file).
 * @{
 */
static CfgInt cfg_Erig_Adult_HarvestMort( "ERIGONE_ADULT_HARVESTMORT", CFG_CUSTOM, 240 );
static CfgInt cfg_Erig_Adult_HarvestBalloon( "ERIGONE_ADULT_HARVESTBALLOON", CFG_CUSTOM, 320 );
static CfgInt cfg_Erig_Juv_HarvestMort( "ERIGONE_JUVENILE_HARVESTMORT", CFG_CUSTOM, 240 );
static CfgInt cfg_Erig_Juv_HarvestBalloon( "ERIGONE_JUVENILE_HARVESTBALLOON", CFG_CUSTOM, 320 );
static CfgInt cfg_Erig_Egg_HarvestMort( "ERIGONE_EGG_HARVESTMORT", CFG_CUSTOM, 240 );
/** @} */

/**
 * @brief Monthly egg-sac clutch size lookup table (index 0 unused; 1=January...12=December)
 * @details Reproduction restricted to March-September (indices 3-9). See
 * Erigone_Female::CalculateEggsPerEggSac() for usage.
 */
const int ErigoneEggsPerSac[13] = { 0, 0, 0, 7, 4, 5, 4, 6, 5, 5, 0, 0, 0};

//---------------------------------------------------------------------------------------------------------------------------------------
//----------------------------------------- START class Erigone_Egg ---------------------------------------------------------------------
//---------------------------------------------------------------------------------------------------------------------------------------
// See Erigone.h for full class documentation. Development, density-dependent
// hatching mortality, and daily background mortality are all inherited unchanged
// from Spider_Egg; only the farm-event response is overridden here.

/** @brief Constructor; delegates entirely to the Spider_Egg base class constructor */
Erigone_Egg::Erigone_Egg( int x, int y, Landscape * L, Erigone_Population_Manager * SpPM, int Eggs ) : Spider_Egg(x, y, L, SpPM, Eggs) {

}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Applies Erigone egg sac mortality in response to a farm management event
 * @param event The farm management event occurring at the egg sac's location
 * @return true always (egg sac death is signalled via m_CurrentSpState = tosps_Dying)
 * @details Groups: harrowing/sowing/cultivation (ERIGONE_EGG_HARROWMORT),
 * ploughing (ERIGONE_EGG_PLOUGHMORT), strigling (ERIGONE_EGG_STRIGLINGMORT),
 * grazing (ERIGONE_EGG_GRAZINGMORT), harvest/mowing including topping and
 * manual_harvest (ERIGONE_EGG_HARVESTMORT), fire (ERIGONE_EGG_FIREMORT),
 * insecticide (ERIGONE_EGG_INSECTICIDEAPPLICATION), trial toxic-control
 * (shares ERIGONE_PESTICIDETRIALADULTTOXICMORT), reduced-impact biocide
 * (ERIGONE_EGG_INSECTICIDEAPPLICATION scaled by 1-cfg_biocide_reduction_val),
 * and non-mortality events (fertilisers, most herbicides/fungicides).
 */
bool Erigone_Egg::OnFarmEvent(FarmToDo event) {
    switch (event) {
// Here begins Harrow mortatlity
    case autumn_harrow:
    case autumn_roll:
    case autumn_sow:
    case autumn_sow_with_ferti:
    case bed_forming:
    case spring_harrow:
    case strigling_sow:
    case spring_roll:
    case spring_sow:
    case spring_sow_with_ferti:
    case row_cultivation:
    case hilling_up:
    case summer_harrow:
    case summer_sow:
    case stubble_harrowing:
    case preseeding_cultivator:
    case preseeding_cultivator_sow:
    case shallow_harrow:
    case winter_harrow:
    case shredding:
        if (g_random_fnc(1000) < cfg_Erig_Egg_HarrowMort.value()) m_CurrentSpState = tosps_Dying;
        break;
// Here begins ploughing mortality
    case autumn_plough:
    case winter_plough:
    case deep_ploughing:
    case summer_plough:
    case spring_plough:
    case autumn_or_spring_plough:
    case heavy_cultivator_aggregate:
    case stubble_cultivator_heavy:
    case stubble_plough:
        if (g_random_fnc(1000) < cfg_Erig_Egg_PloughMort.value()) m_CurrentSpState = tosps_Dying;
        break;
// Here begins strigling mortality
    case strigling:
    case strigling_hill:
        if (g_random_fnc(1000) < cfg_Erig_Egg_StriglingMort.value()) m_CurrentSpState = tosps_Dying;
        break;
// Here begins grazing mortality
    case pigs_out:
        if (g_random_fnc(1000) < cfg_Erig_Egg_GrazingMort.value()) m_CurrentSpState = tosps_Dying;
        break;
    case cattle_out:
    case cattle_out_low:
        if (g_random_fnc(1000) < m_OurLandscape->SupplyGrazingThreshold(m_Location_x, m_Location_y, cfg_Erig_Egg_GrazingMort.value(), 1000))
            m_CurrentSpState = tosps_Dying;
        break;
// Here begins harvest mortality
    case swathing:
    case harvest:
    case green_harvest:
    case harvest_bushfruit:
    case harvestshoots:
    case topping:
    case cut_to_hay:
    case cut_to_silage:
    case straw_chopping:
    case hay_turning:
    case hay_bailing:
    case pruning:
    case cut_weeds:
    case mow:
    case bulb_harvest:
    case fiber_covering:
    case fiber_removal:
    case flower_cutting:
    case straw_covering:
    case straw_removal:
    case manual_weeding:
    case manual_harvest:
        if (g_random_fnc(1000) < cfg_Erig_Egg_HarvestMort.value()) m_CurrentSpState = tosps_Dying;
        break;
// Here begins fire mortality
    case flammebehandling:
    case burn_top:
    case burn_straw_stubble:
        if (g_random_fnc(1000) < cfg_Erig_Egg_FireMort.value()) m_CurrentSpState = tosps_Dying;
        break;
// Here begins insecticide mortality
    case syninsecticide_treat:
    case org_insecticide:
    case insecticide_treat:
        if (g_random_fnc(1000) < cfg_Erig_Egg_InsecticideApplication.value()) m_CurrentSpState = tosps_Dying;
        break;
// Here begins trial toxic mortality
    case trial_insecticidetreat:
    case trial_toxiccontrol:
        if (g_random_fnc(1000) < cfg_Erig_PesticideTrialAdultToxicMort.value()) m_CurrentSpState = tosps_Dying;
        break;
// Here begins non-mortality events
    case trial_control:
    case sleep_all_day:
    case fp_ammoniumsulphate:
    case fp_boron:
    case fp_calcium:
    case fp_cu:
    case fp_n:
    case fp_nc:
    case fp_nk:
    case fp_ns:
    case fp_npks:
    case fp_npk:
    case fp_pks:
    case fp_pk:
    case fp_k:
    case fp_p:
    case fp_rsm:
    case fp_sk:
    case fp_liquidNH3:
    case fp_slurry:
    case fp_manganesesulphate:
    case fp_manure:
    case fp_greenmanure:
    case fp_sludge:
    case fa_boron:
    case fa_calcium:
    case fa_cu:
    case fa_manganesesulphate:
    case fa_n:
    case fa_nk:
    case fa_npk:
    case fa_npks:
    case fa_pks:
    case fa_pk:
    case fa_k:
    case fa_p:
    case fa_rsm:
    case fa_sk:
    case fa_slurry:
    case fa_ammoniumsulphate:
    case fa_manure:
    case fa_greenmanure:
    case fa_sludge:
    case herbicide_treat:
    case org_fungicide:
    case org_herbicide:
    case growth_regulator:
    case fungicide_treat:
    case glyphosate:
    case product_treat:
    case molluscicide:
    case last_treatment:
    case pheromone:
    case suckering:
    case water:
        break;
    case biocide:
        if (g_random_fnc(1000) < (cfg_Erig_Egg_InsecticideApplication.value() * (1.0 - cfg_biocide_reduction_val.value()))) m_CurrentSpState = tosps_Dying;
        break;
    default:
        break;
    }
    return true;
}
//---------------------------------------------------------------------------------------------------------------------------------------

//---------------------------------------------------------------------------------------------------------------------------------------
//----------------------------------------- START class Erigone_Juvenile ----------------------------------------------------------------
//---------------------------------------------------------------------------------------------------------------------------------------
// See Erigone.h for full class documentation. Development-rate scaling,
// dispersal decision logic, food-quality lookup (via the base class's
// movemap-driven CheckToleTovIndex()), and density-dependent mortality are
// all inherited from Spider_Juvenile; this section supplies the drought
// response and farm-event response specific to Erigone.

/** @brief Constructor; delegates entirely to the Spider_Juvenile base class constructor */
Erigone_Juvenile::Erigone_Juvenile( int x, int y, Landscape * L, Erigone_Population_Manager * SpPM ) :
     Spider_Juvenile( x, y, L, SpPM ) {
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Applies Erigone juvenile mortality and forced-dispersal responses to a farm management event
 * @param event The farm management event occurring at the juvenile's location
 * @return true always (survival state applied internally via m_CurrentSpState;
 * forced ballooning applied internally via m_MustBalloon)
 * @details Same event grouping as Erigone_Egg::OnFarmEvent, using the
 * juvenile-specific parameter set (ERIGONE_JUV_* / ERIGONE_JUVENILE_*),
 * plus forced-ballooning responses on dispersal-triggering harvest and
 * grazing operations (see the class documentation in Erigone.h).
 */
bool Erigone_Juvenile::OnFarmEvent( FarmToDo event ) {
  switch ( event ) {
    case sleep_all_day:
    break;
// Here begins plough mortality
    case autumn_plough:
    case winter_plough:
    case deep_ploughing:
    case spring_plough:
    case autumn_or_spring_plough:
    case summer_plough:
    case heavy_cultivator_aggregate:
    case stubble_cultivator_heavy:
    case stubble_plough:
      if ( g_random_fnc( 1000 ) < cfg_Erig_Juv_PloughMort.value() ) m_CurrentSpState = tosps_Dying;
    break;
// Here begins harrow mortality
    case autumn_harrow:
    case stubble_harrowing:
    case bed_forming:
    case autumn_roll:
    case autumn_sow:
    case summer_sow:
    case winter_harrow:
    case spring_harrow:
    case shallow_harrow:
    case summer_harrow:
    case spring_roll:
    case row_cultivation:
    case preseeding_cultivator:
    case preseeding_cultivator_sow:
    case hilling_up:
    case spring_sow:
    case autumn_sow_with_ferti:
    case shredding:
    case spring_sow_with_ferti:
    case strigling_sow:
      if ( g_random_fnc( 1000 ) < cfg_Erig_Juv_HarrowMort.value() ) m_CurrentSpState = tosps_Dying;
    break;
// Here begins strigling mortality
    case strigling:
    case strigling_hill:
      if ( g_random_fnc( 1000 ) < cfg_Erig_Juv_StriglingMort.value() ) m_CurrentSpState = tosps_Dying;
    break;
// Here begins fire mortality
    case flammebehandling:
    case burn_straw_stubble:
    case burn_top:
        if (g_random_fnc(1000) < cfg_Erig_Juv_FireMort.value()) m_CurrentSpState = tosps_Dying;
        break;
// Here begins harvest mortality
    case swathing:
    case straw_chopping:
    case flower_cutting:
    case hay_turning:
    case hay_bailing:
    case fiber_covering:
    case straw_covering:
    case bulb_harvest:
      if ( g_random_fnc( 1000 ) < cfg_Erig_Juv_HarvestMort.value() ) m_CurrentSpState = tosps_Dying;
    break;
// Here begins harvest events that cause balloning
    case harvest:
    case green_harvest:
    case harvest_bushfruit:
    case harvestshoots:
    case topping:
    case cut_to_hay:
    case cut_to_silage:
    case mow:
    case pruning:
    case manual_weeding:
    case manual_harvest:
    case fiber_removal:
    case straw_removal:
    case cut_weeds:
      if ( g_random_fnc( 1000 ) < cfg_Erig_Juv_HarvestMort.value() ) m_CurrentSpState = tosps_Dying; /*\todo How does it work when having this random test two times that result in different responses ?*/
      if ( g_random_fnc( 1000 ) < cfg_Erig_Juv_HarvestBalloon.value() ) m_MustBalloon = true;
    break;
// Here begins grazing mortality
// Here begins grazing events that cause balloning
    case cattle_out:
	case cattle_out_low:
		if (g_random_fnc(1000) < m_OurLandscape->SupplyGrazingThreshold(m_Location_x, m_Location_y, cfg_Erig_Juv_GrazingBalloon.value(), 1000))
			m_MustBalloon = true;
		break;
    case pigs_out:
      if ( g_random_fnc( 1000 ) < cfg_Erig_Juv_GrazingMort.value() ) m_CurrentSpState = tosps_Dying;
      if ( g_random_fnc( 1000 ) < cfg_Erig_Juv_GrazingBalloon.value() ) m_MustBalloon = true;
      break;
// Here begins insecticide mortality
    case org_insecticide:
    case insecticide_treat:
    case syninsecticide_treat:
        if (g_random_fnc(1000) < cfg_Erig_Juvenile_InsecticideApplication.value()) m_CurrentSpState = tosps_Dying;
        break;
// Here begins trial toxic mortality
    case trial_insecticidetreat:
    case trial_toxiccontrol:
      if ( g_random_fnc( 1000 ) < cfg_Erig_PesticideTrialJuvenileToxicMort.value() ) m_CurrentSpState = tosps_Dying;
    break;
    // Here begins non-mortality events
    case trial_control:
    case fp_ammoniumsulphate:
    case fp_boron:
    case fp_calcium:
    case fp_cu:
    case fp_n:
    case fp_nc:
    case fp_nk:
    case fp_ns:
    case fp_pks:
    case fp_rsm:
    case fp_sk:
    case fp_npks:
    case fp_npk:
    case fp_pk:
    case fp_k:
    case fp_p:
    case fp_liquidNH3:
    case fp_slurry:
    case fp_manganesesulphate:
    case fp_manure:
    case fp_greenmanure:
    case fp_sludge:
    case fa_boron:
    case fa_calcium:
    case fa_cu:
    case fa_manganesesulphate:
    case fa_n:
    case fa_nk:
    case fa_npks:
    case fa_npk:
    case fa_pks:
    case fa_rsm:
    case fa_sk:
    case fa_pk:
    case fa_k:
    case fa_p:
    case fa_slurry:
    case fa_ammoniumsulphate:
    case fa_manure:
    case fa_greenmanure:
    case fa_sludge:
    case herbicide_treat:
        break;
    case biocide:
        if (g_random_fnc(1000) < (cfg_Erig_Juvenile_InsecticideApplication.value() * (1.0 - cfg_biocide_reduction_val.value()))) m_CurrentSpState = tosps_Dying;
        break;
    case growth_regulator:
    case fungicide_treat:
    case glyphosate:
    case product_treat:
    case molluscicide:
    case last_treatment:
    case org_herbicide:
    case org_fungicide:
    case pheromone:
    case suckering:
    case water:
        break;
      // **FN**
    default:
    break;
  }
#ifdef __SpidDebug
  if (m_CurrentSpState == tosps_Dying)  m_OurPopulationManager->RecordDeath(0);
#endif
return true;
}

/**
 * @brief Classifies the current location by vegetation biomass and applies drought mortality
 * @details Three biomass classes via cfg_Erig_lowplantbiomass /
 * cfg_Erig_mediumplantbiomass boundaries; the pre-calculated daily drought
 * score (Erigone_Population_Manager::GetTodaysDroughtSc(index), set once
 * per day) is tested stochastically; on success the juvenile is killed.
 */
void Erigone_Juvenile::CalcDrought()
{
	const double biomass = m_OurLandscape->SupplyVegBiomass(m_Location_x, m_Location_y);
	int index;
    if (biomass > cfg_Erig_mediumplantbiomass.value()) index = 2; else if (biomass <= cfg_Erig_lowplantbiomass.value()) index = 0;
    else index = 1;
    if (g_rand_uni_fnc()<m_OurPopulationManager->GetTodaysDroughtSc(index))
    {
	    KillThis();
    }
}

//---------------------------------------------------------------------------------------------------------------------------------------



//---------------------------------------------------------------------------------------------------------------------------------------
//----------------------------------------- START class Erigone_Female ------------------------------------------------------------------
//---------------------------------------------------------------------------------------------------------------------------------------
// See Erigone.h for full class documentation. Reproductive day-degree
// accumulation, egg-sac production thresholds, and dispersal decision logic
// are inherited from Spider_Female; this section supplies the drought
// response, farm-event response, and monthly clutch-size lookup specific to
// Erigone.

/** @brief Constructor; delegates entirely to the Spider_Female base class constructor */
Erigone_Female::Erigone_Female( int x, int y, Landscape * L, Erigone_Population_Manager * SpPM ) : Spider_Female( x, y, L, SpPM ) {
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Classifies the current location by vegetation biomass and applies drought mortality; identical mechanism to Erigone_Juvenile::CalcDrought() */
void Erigone_Female::CalcDrought()
{
    const double biomass = m_OurLandscape->SupplyVegBiomass(m_Location_x, m_Location_y);
    int index;
    if (biomass > cfg_Erig_mediumplantbiomass.value()) index = 2; else if (biomass <= cfg_Erig_lowplantbiomass.value()) index = 0;
    else index = 1;
    if (g_rand_uni_fnc() < m_OurPopulationManager->GetTodaysDroughtSc(index))
    {
        KillThis();
    }
}

/**
 * @brief Applies Erigone adult female mortality and forced-dispersal responses to a farm management event
 * @param event The farm management event occurring at the female's location
 * @return true always (survival state applied internally via m_CurrentSpState;
 * forced ballooning applied internally via m_MustBalloon)
 * @details Uses the same event-category structure as the juvenile handler
 * with the ERIGONE_ADULT_* parameter set; the "Same as for juvenile"
 * comment in the original source reflects that the categorisation logic
 * mirrors the juvenile implementation, differing only in the specific
 * mortality/dispersal probabilities applied.
 */
bool Erigone_Female::OnFarmEvent(FarmToDo event) { //Same as for juvenile
    double val = 0.0;
    switch (event) {
    case sleep_all_day:
        break;
    case autumn_plough:
    case winter_plough:
    case deep_ploughing:
    case spring_plough:
    case autumn_or_spring_plough:
    case summer_plough:
    case heavy_cultivator_aggregate:
    case stubble_cultivator_heavy:
    case stubble_plough:
        if (g_random_fnc(1000) < cfg_Erig_Adult_PloughMort.value()) m_CurrentSpState = tosps_Dying;
        break;
        // Here begins harrow mortality
    case autumn_harrow:
    case stubble_harrowing:
    case bed_forming:
    case autumn_roll:
    case autumn_sow:
    case summer_sow:
    case winter_harrow:
    case spring_harrow:
    case shallow_harrow:
    case summer_harrow:
    case spring_roll:
    case row_cultivation:
    case preseeding_cultivator:
    case preseeding_cultivator_sow:
    case hilling_up:
    case spring_sow:
    case autumn_sow_with_ferti:
    case shredding:
    case spring_sow_with_ferti:
    case strigling_sow:
        if (g_random_fnc(1000) < cfg_Erig_Adult_HarrowMort.value()) m_CurrentSpState = tosps_Dying;
        break;
        // Here begins strigling mortality
    case strigling:
    case strigling_hill:
        if (g_random_fnc(1000) < cfg_Erig_Adult_StriglingMort.value()) m_CurrentSpState = tosps_Dying;
        break;
        // Here begins fire mortality
    case flammebehandling:
    case burn_straw_stubble:
    case burn_top:
        if (g_random_fnc(1000) < cfg_Erig_Adult_FireMort.value()) m_CurrentSpState = tosps_Dying;
        break;
        // Here begins harvest mortality
    case swathing:
    case straw_chopping:
    case flower_cutting:
    case hay_turning:
    case hay_bailing:
    case fiber_covering:
    case straw_covering:
    case bulb_harvest:
        if (g_random_fnc(1000) < cfg_Erig_Adult_HarvestMort.value()) m_CurrentSpState = tosps_Dying;
        break;
        // Here begins harvest events that cause balloning
    case harvest:
    case green_harvest:
    case harvest_bushfruit:
    case harvestshoots:
    case topping:
    case cut_to_hay:
    case cut_to_silage:
    case mow:
    case pruning:
    case manual_weeding:
    case manual_harvest:
    case fiber_removal:
    case straw_removal:
    case cut_weeds:
        if (g_random_fnc(1000) < cfg_Erig_Adult_HarvestMort.value()) m_CurrentSpState = tosps_Dying; /*\todo How does it work when having this random test two times that result in different responses ?*/
        if (g_random_fnc(1000) < cfg_Erig_Adult_HarvestBalloon.value()) m_MustBalloon = true;
        break;
        // Here begins grazing mortality
        // Here begins grazing events that cause balloning
    case cattle_out:
    case cattle_out_low:
        if (g_random_fnc(1000) < m_OurLandscape->SupplyGrazingThreshold(m_Location_x, m_Location_y, cfg_Erig_Adult_GrazingBalloon.value(), 1000))
            m_MustBalloon = true;
        break;
    case pigs_out:
        if (g_random_fnc(1000) < cfg_Erig_Adult_GrazingMort.value()) m_CurrentSpState = tosps_Dying;
        if (g_random_fnc(1000) < cfg_Erig_Adult_GrazingBalloon.value()) m_MustBalloon = true;
        break;
        // Here begins insecticide mortality
    case org_insecticide:
    case insecticide_treat:
    case syninsecticide_treat:
        if (g_random_fnc(1000) < cfg_Erig_Adult_InsecticideApplication.value()) m_CurrentSpState = tosps_Dying;
        break;
        // Here begins trial toxic mortality
    case trial_insecticidetreat:
    case trial_toxiccontrol:
        if (g_random_fnc(1000) < cfg_Erig_PesticideTrialAdultToxicMort.value()) m_CurrentSpState = tosps_Dying;
        break;
        // Here begins non-mortality events
    case trial_control:
    case fp_ammoniumsulphate:
    case fp_boron:
    case fp_calcium:
    case fp_cu:
    case fp_n:
    case fp_nc:
    case fp_nk:
    case fp_ns:
    case fp_pks:
    case fp_rsm:
    case fp_sk:
    case fp_npks:
    case fp_npk:
    case fp_pk:
    case fp_k:
    case fp_p:
    case fp_liquidNH3:
    case fp_slurry:
    case fp_manganesesulphate:
    case fp_manure:
    case fp_greenmanure:
    case fp_sludge:
    case fa_boron:
    case fa_calcium:
    case fa_cu:
    case fa_manganesesulphate:
    case fa_n:
    case fa_nk:
    case fa_npks:
    case fa_npk:
    case fa_pks:
    case fa_rsm:
    case fa_sk:
    case fa_pk:
    case fa_k:
    case fa_p:
    case fa_slurry:
        break;
    case biocide:
        val = (cfg_Erig_Adult_InsecticideApplication.value() * (1.0 - cfg_biocide_reduction_val.value()));
        if (g_random_fnc(1000) < val) m_CurrentSpState = tosps_Dying;
        break;
    case fa_ammoniumsulphate:
    case fa_manure:
    case fa_greenmanure:
    case fa_sludge:
    case herbicide_treat:
    case growth_regulator:
    case fungicide_treat:
    case glyphosate:
    case product_treat:
    case molluscicide:
    case last_treatment:
    case org_herbicide:
    case org_fungicide:
    case pheromone:
    case suckering:
    case water:
        break;
    default:
        break;
    }
    return true;
}
//---------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Determines the number of eggs in the next egg sac from the current calendar month
 * @return Integer clutch size from the ErigoneEggsPerSac[13] lookup table
 * (0 outside the March-September reproductive window)
 * @details See the ErigoneEggsPerSac table documentation above.
 */
int Erigone_Female::CalculateEggsPerEggSac() {
    return ErigoneEggsPerSac[m_OurPopulationManager->GetTodaysMonth()];
}
//---------------------------------------------------------------------------------------------------------------------------------------





