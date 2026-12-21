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

#include <memory>
#include <vector>

#include <iostream>
#include <random>

using namespace std;
#include "../Landscape/ls.h" // included in h file
#include "../BatchALMaSS/AOR_Probe.h"
#include "../BatchALMaSS/MovementMap.h"
#include "../BatchALMaSS/PositionMap.h"
#include "Beetle_BaseClasses.h"

/**
 * @file Beetle_BaseClasses.cpp
 * @brief Implementation of the shared beetle base classes (see Beetle_BaseClasses.h).
 *
 * Contains the configuration-parameter registry, the static-member definitions,
 * and the per-stage and population-manager method bodies. Parameter defaults are
 * defined here in code: the .cfg file is used only for experimental overrides,
 * so a value missing from this file is a defect, not something the .cfg supplies.
 *
 * @note Several developmental and reproductive defaults below originate from
 *       Bembidion lampros and are flagged for the planned move to per-species
 *       defaults (see @warning/@todo on the individual parameters).
 */
#define CATASTROPHE2 // Kills the beetles not in field following the catastrophe control configs (values 0-99 only)

extern Landscape* g_landscape_ptr;
extern thread_local std::mt19937 g_generator;
extern thread_local std::uniform_real_distribution<> g_uni_std_dist;
extern double g_speedy_Divides[2001];
extern CfgBool cfg_CfgRipleysOutputUsed;
extern CfgBool cfg_AorOutput_used;
extern CfgBool cfg_ReallyBigOutputUsed;
extern CfgInt cfg_CatastropheEventStartYear;
extern CfgInt cfg_PmEventday;
extern CfgBool cfg_RipleysOutputMonthly_used;
extern CfgInt cfg_PmEventfrequency;
extern CfgInt cfg_PmEventsize;
extern CfgInt cfg_AorOutput_interval;
extern CfgInt cfg_AorOutput_day;
extern CfgInt cfg_AorOutputFirstYear;
extern CfgInt cfg_RipleysOutput_interval;
extern CfgInt cfg_RipleysOutput_day;
extern CfgInt cfg_RipleysOutputFirstYear;
extern CfgInt cfg_ReallyBigOutput_interval;
extern CfgInt cfg_ReallyBigOutput_day1;
extern CfgInt cfg_ReallyBigOutput_day2;
extern CfgInt cfg_ReallyBigOutput_day3;
extern CfgInt cfg_ReallyBigOutput_day4;
extern CfgInt cfg_ReallyBigOutputFirstYear;
extern CfgInt cfg_MapGuardCellSize;


// Miscellaneous parameters
/**  \brief The number of beetles to start in the simulation */
CfgInt cfg_Beetlestartnos("BEETLE_STARTNO", CFG_CUSTOM, 10000);
/** \brief The number of larval stages for this species */
CfgInt cfg_BeetleLarvalStagesNum("BEETLE_LARVALSTAGESNUM", CFG_CUSTOM, 3);
/**  \brief THe probability that a beetle can hibernate in open fields */
static CfgFloat cfg_BeetleInFieldHibernateChance("BEETLE_INFIELDHIBERNATECHANCE", CFG_CUSTOM, 0.25, 0, 1);

// Movement parameters
/** \brief  Storage for the maximum daily movement parameter (m) */
static CfgInt cfg_BeetleMaxDailyMovement("BEETLE_MAXDAILYMOVEMENT", CFG_CUSTOM, 10);
/** \brief Movement probability type */
static CfgStr cfg_BeetleMoveProbType("BEETLE_MOVEPROBTYPE", CFG_CUSTOM, "BETABINOMIAL");
/**\brief  movement probability parameters to match with p_cfg_MoveProbType */
static CfgStr cfg_BeetleMoveProbArgs("BEETLE_MOVEPROBARGS", CFG_CUSTOM, "14 1 2 0");
/** \brief The temperature threshold for movement */
CfgFloat cfg_BeetleAdultMovementTempThreshold("BEETLE_ADULTMOVEMENTTEMPTHRESHOLD", CFG_CUSTOM, 1.0);
/** \brief The turning rate of adults */
static CfgFloat cfg_BeetleAdultTurnRate("BEETLE_ADULTTURNRATE", CFG_CUSTOM, 0.80, 0, 1.0);
/** \brief The start of aggregation behaviour */
static CfgInt cfg_BeetleStartAggregatingDay("BEETLE_STARTAGGREGATINGDAY", CFG_CUSTOM, 270);
/** \brief The variable that defines the chance of starting aggregating on StartAggregatingDay (note )*/
static CfgInt cfg_BeetleStartAggregatingDayProb("BEETLE_STARTAGGREGATINGDAYPROB", CFG_CUSTOM, 260);
/** \brief The day at which hibernation can start if in the correct habitat type */
static CfgInt cfg_BeetleStopAggregationDay("BEETLE_STOPAGGREGATINGDAY", CFG_CUSTOM, 280);
/** \brief  The adult dispersal temp threshold for DD calculation */
static CfgFloat cfg_BeetleAdultDispersalThreshold("BEETLEADULTDISPERSALTHRESHOLD", CFG_CUSTOM, 6.0);
/** \brief  The adult first possible day of reproductive activity */
static CfgInt cfg_BeetleStartReproductionDay("BEETLE_STARTREPRODUCTION_DAY", CFG_CUSTOM, 79);
/**
 * \brief The daily chance an overwintered adult starts reproductive activity.
 * \note The config key was corrected from the species-specific
 *       "POECILUS_DAILY_STARTREPRODUCTION_CHANCE" to the generic
 *       "BEETLE_DAILY_STARTREPRODUCTION_CHANCE". Any config file using the old key
 *       must be updated.
 */
static CfgFloat cfg_BeetleDailyStartReproductionChance("BEETLE_DAILY_STARTREPRODUCTION_CHANCE", CFG_CUSTOM, 0.033333);
/** \brief The number of tries allowed to find a short range legal move for short range moves */
CfgInt cfg_BeetleMaxShortRangeAttempts("BEETLE_MAX_SHORT_RANGE_ATTEMPTS", CFG_CUSTOM, 1);

// Development parameters
/**  \brief Day degree threshold constant for all stages (10 possible stages allowed for) */
// Sentinel default (-1): the base carries no species phenology; each species must set this
// in code and ValidateParameters() halts the run if the sentinel is still present.
static CfgArray_Double cfg_BeetleDevelopmentThresholds("BEETLE_DEVELOPMENTTHRESHOLDS", CFG_CUSTOM, 10, vector<double>{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1});
/**  \brief Day degree upper bound for all stages (10 possible stages allowed for) */
static CfgArray_Double cfg_BeetleDevelopmentMaximum("BEETLE_DEVELOPMENMAXIMUM", CFG_CUSTOM, 10, vector<double>{25.0, 25.0, 25.0, 25.0, 25.0, 99999,99999,99999,99999,99999});
/**
 * \brief Per-stage development target in accumulated day-degrees (10 stage slots).
 *
 * A stage completes when its heat sum above the per-stage lower threshold reaches
 * this target. Trailing zeros mark stages a species does not use.
 *
 * **Units:** degree-days (deg C * days). **Default:** {178.58, 101.4, 107.4,
 * 190.4, 147.7, 0...}, derived from Bembidion lampros (Boye Jensen 1990).
 * \warning Species-specific to B. lampros despite living in the base. Poecilus
 *          and Ladybird set their own values; Bembidion relies on this default.
 * \todo Replace with an invalid sentinel and require each species to set it, so
 *       an unset value fails loudly rather than inheriting Bembidion phenology.
 */
// Sentinel default (-1): see cfg_BeetleDevelopmentThresholds above.
static CfgArray_Double cfg_BeetleDevelopmentConstants("BEETLE_DEVELOPMENTCONSTANTS", CFG_CUSTOM, 10, vector<double>{-1,-1,-1,-1,-1,-1,-1,-1,-1,-1});
/**
 * \brief Per-stage temperature above which the elevated development rate applies.
 *
 * Below the inflection temperature a stage develops at the standard day-degree
 * rate; at or above it development uses cfg_BeetleDevelopmentAboveInflectionPoints.
 * The base default {9999...} is a neutral sentinel ("never reached"), so the
 * mechanism is inactive until a species enables it (e.g. Bembidion sets 12.0).
 *
 * \note This parameter already follows the intended pattern: a neutral base
 *       default plus an explicit per-species value. (9999, not a Bembidion value.)
 */
static CfgArray_Double cfg_BeetleDevelopmentInflectionPoints("BEETLE_DEVELOPMENTINFLECTIONPOINTS", CFG_CUSTOM, 10, vector<double>{9999, 9999, 9999, 9999, 9999, 9999, 9999, 9999, 9999 ,9999});
/**
 * \brief Multiplier applied to day-degree accrual once the inflection temperature
 *        is exceeded, per stage.
 *
 * **Default:** ratios derived from Bembidion lampros (Boye Jensen 1990).
 * \warning Bembidion-derived default in the base class; species should set their
 *          own. Flagged for the per-species refactor.
 */
static CfgArray_Double cfg_BeetleDevelopmentAboveInflectionPoints("BEETLE_DEVELOPMENTABOVEINFLECTIONPOINTS", CFG_CUSTOM, 5, vector<double>{(178.58 / 124.9), (101.4 / 87.5), (107.4 / 95.2), (190.4 / 189.3), (147.7 / 132.3)}); // 12 is the base for all Bembidion stages
/** \brief  The maximum number of eggs a beetle can produce */
CfgInt cfg_BeetleTotalNoEggs("BEETLE_TOTALEGGS", CFG_CUSTOM, 256);
/**
 * \brief Temperature (deg C) above which adults lay eggs.
 *
 * **Default:** 6, derived from Bembidion lampros.
 * \warning Set only in the base from this Bembidion-derived value and not re-set
 *          by every species (read into m_AdultEggLayingThreshold below). For any
 *          species whose reproduction path reads it this is a silent mismatch.
 * \todo Move to an explicit per-species default; treat unset as an error.
 */
// Sentinel default (-1): base linear egg-model parameter; the species that uses it must set it.
static CfgFloat cfg_BeetleAdultEggLayingThreshold("BEETLE_ADULT_EGG_LAYING_THRESHOLD", CFG_CUSTOM, -1);
/**
 * \brief Eggs per female per day per deg C above the egg-laying threshold.
 *
 * **Default:** 0.6, derived from Bembidion lampros.
 * \warning As with the egg-laying threshold, this is a Bembidion-derived base
 *          default not re-set by every species. Flagged for the refactor.
 */
// Sentinel default (-1): see cfg_BeetleAdultEggLayingThreshold above.
static CfgFloat cfg_BeetleEggProductionSlope("BEETLE_EGGPRODUCTIONSLOPE", CFG_CUSTOM, -1);

// Mortality parameters
/**  \brief The daily fixed mortality adult probability */
static CfgFloat cfg_BeetleDailyAdultMort("BEETLE_DAILYADULTMORT", CFG_CUSTOM, 0.001);
/**  \brief The daily fixed mortality pupal probability */
static CfgFloat cfg_BeetleDailyPupalMort("BEETLE_DAILYPUPALMORT", CFG_CUSTOM, 0.001);
/**  \brief The daily fixed mortality pupal probability */
static CfgInt cfg_BeetlePupaMaxAge("BEETLE_PUPAMAXAGE", CFG_CUSTOM, 60);
/**  \brief The daily fixed mortality larval probability */
static CfgFloat cfg_BeetleDailyLarvalMort("BEETLE_DAILYLARVALMORT", CFG_CUSTOM, 0.001);
/**  \brief The daily fixed mortality egg probability */
static CfgFloat cfg_BeetleDailyEggMort("BEETLE_DAILYEGGMORT", CFG_CUSTOM, 0.007);
/**   \brief  The egg soil cultivation mortality parameter */
static CfgFloat cfg_BeetleEgg_SoilCultivationMortality("BEETLE_EGGSOILMORT", CFG_CUSTOM, 0.500);
/**   \brief  The larval soil cultivation mortality parameter */
static CfgFloat cfg_BeetleLarva_SoilCultivationMortality("BEETLE_LARVAESOILMORT", CFG_CUSTOM, 0.500);
/**   \brief  The pupal soil cultivation mortality parameter */
static CfgFloat cfg_BeetlePupa_SoilCultivationMortality("BEETLE_PUPAESOILMORT", CFG_CUSTOM, 0.500);
/**   \brief  The adult soil cultivation mortality parameter */
static CfgFloat cfg_BeetleAdult_SoilCultivationMortality("BEETLE_ADULTSOILMORT", CFG_CUSTOM, 0.270);
/**   \brief  Mortality of each stage from non-inversion tillage (heavy stubble cultivator, heavy cultivator, shallow
 * harrow) in the species that use it (Bembidion). Negative (the default): the soil cultivation value of that stage, so
 * these operations kill as a plough does, as before. Thorbek & Bilde (2004) found non-inversion tillage not worse than
 * ploughing for carabids. */
static CfgFloat cfg_BeetleEgg_NonInvSoilMortality("BEETLE_EGGNONINVSOILMORT", CFG_CUSTOM, -1.0);
static CfgFloat cfg_BeetleLarva_NonInvSoilMortality("BEETLE_LARVAENONINVSOILMORT", CFG_CUSTOM, -1.0);
static CfgFloat cfg_BeetlePupa_NonInvSoilMortality("BEETLE_PUPAENONINVSOILMORT", CFG_CUSTOM, -1.0);
static CfgFloat cfg_BeetleAdult_NonInvSoilMortality("BEETLE_ADULTNONINVSOILMORT", CFG_CUSTOM, -1.0);
/**   \brief  The egg simple insecticide mortality parameter */
static CfgFloat cfg_BeetleEgg_InsecticideApplication("BEETLE_EGGINSECTICIDEMORT", CFG_CUSTOM, 0);
/**   \brief  The larval simple insecticide mortality parameter */
static CfgFloat cfg_BeetleLarva_InsecticideApplication("BEETLE_LARVAEINSECTICIDEMORT", CFG_CUSTOM, 0.800);
/**   \brief  The pupal simple insecticide mortality parameter */
static CfgFloat cfg_BeetlePupa_InsecticideApplication("BEETLE_PUPAEINSECTICIDEMORT", CFG_CUSTOM, 0.800);
/**   \brief  The adult simple insecticide mortality parameter */
static CfgFloat cfg_BeetleAdult_InsecticideApplication("BEETLE_ADULTINSECTICIDEMORT", CFG_CUSTOM, 0.800);
/**   \brief  The egg mechanical weeding mortality parameter */
static CfgFloat cfg_BeetleEggStriglingMort("BEETLE_EGGSTRIGLINGMORT", CFG_CUSTOM, 0.0);
/**   \brief  The larval mechanical weeding mortality parameter */
static CfgFloat cfg_BeetleLarvaStriglingMort("BEETLE_LARVASTRIGLINGMORT", CFG_CUSTOM, 0.0);
/**   \brief  The pupa mechanical weeding mortality parameter */
static CfgFloat cfg_BeetlePupaStriglingMort("BEETLE_PUPASTRIGLINGMORT", CFG_CUSTOM, 0.0);
/**   \brief  The adult mechanical weeding mortality parameter */
static CfgFloat cfg_BeetleAdultStriglingMort("BEETLE_ADULTSTRIGLINGMORT", CFG_CUSTOM, 0.250);
/**   \brief  The egg harvest mortality parameter */
static CfgFloat cfg_BeetleEggHarvestMort("BEETLE_EGGHARVESTMORT", CFG_CUSTOM, 0.0);
/**   \brief  The larval harvest mortality parameter */
static CfgFloat cfg_BeetleLarvaHarvestMort("BEETLE_LARVAHARVESTMORT", CFG_CUSTOM, 0.0);
/**   \brief  The pupal harvest mortality parameter */
static CfgFloat cfg_BeetlePupaHarvestMort("BEETLE_PUPAHARVESTMORT", CFG_CUSTOM, 0.0);
/**   \brief  The adult harvest mortality parameter */
static CfgFloat cfg_BeetleAdultHarvestMort("BEETLE_ADULTHARVESTMORT", CFG_CUSTOM, 0.290);
/** \brief  The density-dependent range parameter for Larva*/
static CfgInt cfg_BeetleDDepRange("BEETLE_DDEPRANGE", CFG_CUSTOM, 5);
/**
 * \brief The density-dependent range parameter for adults.
 * \note The config key was corrected to "BEETLE_ADULT_DDEPRANGE" so it no longer
 *       collides with the larval range cfg_BeetleDDepRange ("BEETLE_DDEPRANGE");
 *       the two can now be set independently. Any config file that used the shared
 *       key for the adult range must be updated.
 */
static CfgInt cfg_BeetleADDepRange("BEETLE_ADULT_DDEPRANGE", CFG_CUSTOM, 2);
/** \brief  Storage for density-dependent mortality parameter */
static CfgInt cfg_BeetleLDDepMort0("BEETLE_LDDEPMORTZERO", CFG_CUSTOM, 2);
/** \brief  Storage for density-dependent mortality parameter */
static CfgFloat cfg_BeetleLDDepMort1("BEETLE_LDDEPMORTONE", CFG_CUSTOM, 0.10);
/** \brief  Storage for density-dependent mortality parameter */
static CfgInt cfg_BeetleADDepMort0("BEETLE_ADDEPMORTZERO", CFG_CUSTOM, 2);
/** \brief  Storage for density-dependent mortality parameter */
static CfgFloat cfg_BeetleADDepMort1("BEETLE_ADDEPMORTONE", CFG_CUSTOM, 0.10);
/** \brief Allows the local adjustment of winter mortality temperatures to simulate locally adapted beetles */
static CfgFloat cfg_Beetle_NegativeScaler("BEETLE_NEGATIVESCALER", CFG_CUSTOM, 0.0);

// Pesticide engine on parameters
/** \brief the daily egg elimination rate for pesticides */
static CfgFloat cfg_BeetleEggPPPElimiationRate("BEETLE_EGGPPPELIMIATIONRATE", CFG_CUSTOM, 0.0, 0.0, 1.0);
/** \brief PPP effects threshold */
static CfgFloat cfg_BeetleEggPPPThreshold("BEETLE_EGGPPPTHRESHOLD", CFG_CUSTOM, 99999.9, 0.0, 100000);
/** \brief Effect probability on threshold exceedance */
static CfgFloat cfg_BeetleEggPPPEffectProb("BEETLE_EGGPPPEFFECTPROB", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief Effect probability for delayed effects on threshold exceedance */
static CfgFloat cfg_BeetleEggPPPEffectProbDecay("BEETLE_EGGLPPPEFFECTPROBDECAY", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief the daily larval elimination rate for pesticides */
static CfgFloat cfg_BeetleLarvalPPPElimiationRate("BEETLE_LARVALPPPELIMIATIONRATE", CFG_CUSTOM, 0.0, 0.0, 1.0);
/** \brief PPP effects threshold */
static CfgFloat cfg_BeetleLarvalPPPThreshold("BEETLE_LARVALPPPTHRESHOLD", CFG_CUSTOM, 99999.9, 0.0, 100000);
/** \brief Effect probability on threshold exceedance */
static CfgFloat cfg_BeetleLarvalPPPEffectProb("BEETLE_LARVALPPPEFFECTPROB", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief Effect probability for delayed effects on threshold exceedance */
static CfgFloat cfg_BeetleLarvalPPPEffectProbDecay("BEETLE_LARVALPPPEFFECTPROBDECAY", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief the daily pupal elimination rate for pesticides */
static CfgFloat cfg_BeetlePupalPPPElimiationRate("BEETLE_PUPALPPPELIMIATIONRATE", CFG_CUSTOM, 0.0, 0.0, 1.0);
/** \brief PPP effects threshold */
static CfgFloat cfg_BeetlePupalPPPThreshold("BEETLE_PUPALPPPTHRESHOLD", CFG_CUSTOM, 99999.9, 0.0, 100000);
/** \brief Effect probability on threshold exceedance */
static CfgFloat cfg_BeetlePupalPPPEffectProb("BEETLE_PUPALPPPEFFECTPROB", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief Effect probability for delayed effects on threshold exceedance */
static CfgFloat cfg_BeetlePupalPPPEffectProbDecay("BEETLE_PUPALPPPEFFECTPROBDECAY", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief the daily adult elimination rate for pesticides */
static CfgFloat cfg_BeetleAdultPPPElimiationRate("BEETLE_ADPPPELIMIATIONRATE", CFG_CUSTOM, 0.0, 0.0, 1.0);
/** \brief PPP effects threshold */
static CfgFloat cfg_BeetleAdultPPPThreshold("BEETLE_ADPPPTHRESHOLD", CFG_CUSTOM, 99999.9, 0.0, 100000);
/** \brief Effect probability on threshold exceedance */
static CfgFloat cfg_BeetleAdultPPPEffectProb("BEETLE_ADPPPEFFECTPROB", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief Effect probability for delayed effects on threshold exceedance */
static CfgFloat cfg_BeetleAdultPPPEffectProbDecay("BEETLE_ADPPPEFFECTPROBDECAY", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief Record the number of active adult beetles in the landscape */
static CfgStr cfg_BeetleActivityCountFile("BEETLE_ACTIVITYCOUNTFILE", CFG_CUSTOM, "BeetleActivesCount.txt");
/** \brief A reference to a crop type if we are looking for mortality locations within a special crop */
CfgInt cfg_BeetleInCropRef("BEETLE_INCROPREF", CFG_CUSTOM, 603); // 603 == tov_WWheatPTreatment
/** \brief The latest day in a year for beetle to wake up from hibernation.*/
CfgInt cfg_BeetleHibernationEndDay("BEETLE_HIBERNATIONENDDAY", CFG_CUSTOM, 120);
//----------
// Default assignment of static class members (add the others here)
//----------
int Beetle_Base::m_DDepRange = 3;
int Beetle_Base::m_DispersalDayDegrees = 8; // DK/PL = 8; NL = 48
int Beetle_Base::m_MaxShortRangeAttempts = 1;
int Beetle_Base::m_TodaysTempCategory = 0; // Not a parameter
std::vector<SimplePositionMapInt*> Beetle_Base::m_BeetleMaps = {};
//SimplePositionMapInt* Beetle_Base::m_BeetleEggMapsInt = nullptr;
std::unique_ptr<probability_distribution> Beetle_Base::m_Move_distribution = nullptr;
std::vector<double> Beetle_Base::m_DevelopmentConstants = {};
TToleList Beetle_Base::m_BeetleHalfReproductionLandscape = {tole_Foobar};
TToleList Beetle_Base::m_BeetleReproductionLandscape = {tole_Foobar};
TTovList Beetle_Base::m_BeetleSuitableForHibernation = {tov_Undefined};
double Beetle_Adult::m_AdultDenDepMort1 = 0.0;
double Beetle_Adult::m_AdultHarvestMort = 0.0;
double Beetle_Adult::m_AdultInsecticideApplication_ = 0.0;
double Beetle_Adult::m_AdultSoilCultivationMortality_ = 0.0;
double Beetle_Adult::m_AdultNonInvSoilMortality_ = -1.0;
double Beetle_Adult::m_AdultStriglingMort_ = 0.0;
double Beetle_Adult::m_BeetleAdultPppElimRate = 0.0;
double Beetle_Adult::m_BeetleAdultPppEffectProb = 0.0;
double Beetle_Adult::m_BeetleAdultPppEffectProbDecay = 0.0;
double Beetle_Adult::m_BeetleAdultPppThreshold = 0.0;
double Beetle_Adult::m_DailyAdultMort = 0.001;
double Beetle_Adult::m_InFieldHibernateChance = 0.25; //25
double Beetle_Adult::m_AdultDispersalThreshold = 6.0;
int Beetle_Adult::m_AdultDenDepMort0 = 0;
int Beetle_Adult::m_AdultMaxMoveDist = -1;
double Beetle_Adult::m_AdultMovementTempThreshold = 1;
double Beetle_Adult::m_AdultTurnRate = 0.80;
int Beetle_Adult::m_StartAggregatingDay = 270;
int Beetle_Adult::m_StartAggregatingDayProb = 260;
int Beetle_Adult::m_StopAggregationDay = 280;
int Beetle_Adult::m_TodaysEggProduction = 0;
int Beetle_Adult::m_StartReproductionDay = 0;
double Beetle_Adult::m_DailyStartReproductionChance = 0;
//vector<PointDirection> Beetle_Adult::m_plList = {};
//PointDirection Beetle_Adult::m_plPoint(0, 0, 0);
int Beetle_Pupae::m_Pupa_MaxAge = 365;
double Beetle_Pupae::m_BeetlePPPPEffectProb = 0;
double Beetle_Pupae::m_BeetlePPPPEffectProbDecay = 0;
double Beetle_Pupae::m_BeetlePPPPThreshold = 0;
double Beetle_Pupae::m_BeetlePupalPPPElimRate = 0;
double Beetle_Pupae::m_DailyPupaeMort = 0.001;
double Beetle_Pupae::m_Pupa_HarvestMort = 0;
double Beetle_Pupae::m_Pupa_InsecticideApplication = 0;
double Beetle_Pupae::m_Pupa_SoilCultivationMortality = 0;
double Beetle_Pupae::m_Pupa_NonInvSoilMortality = -1;
double Beetle_Pupae::m_Pupa_StriglingMort = 0;
std::vector<std::vector<double>> Beetle_Larvae::m_LarvalDailyTMort;
double Beetle_Larvae::m_BeetleLarvalPPPElimRate = 0;
double Beetle_Larvae::m_BeetleLPPPEffectProb = 0;
double Beetle_Larvae::m_BeetleLPPPEffectProbDecay = 0;
double Beetle_Larvae::m_BeetleLPPPThreshold = 0;
double Beetle_Larvae::m_DailyLarvaeMort = 0.001;
double Beetle_Larvae::m_Larva_HarvestMort = 0;
double Beetle_Larvae::m_Larva_InsecticideApplication = 0;
double Beetle_Larvae::m_Larva_SoilCultivationMortality = 0;
double Beetle_Larvae::m_Larva_NonInvSoilMortality = -1;
double Beetle_Larvae::m_Larva_StriglingMort = 0;
double Beetle_Larvae::m_LDDepMort1 = 0;
int Beetle_Larvae::m_LDDepMort0 = 0;
double Beetle_Egg_List::m_BeetleEggPPPElimRate = 0;
double Beetle_Egg_List::m_BeetleEPPPEffectProb = 0;
double Beetle_Egg_List::m_BeetleEPPPEffectProbDecay = 0;
double Beetle_Egg_List::m_BeetleEPPPThreshold = 0;
double Beetle_Egg_List::m_DailyEggMort = 0.007;
double Beetle_Egg_List::m_Egg_HarvestMort = 0;
double Beetle_Egg_List::m_Egg_InsecticideApplication = 0;
double Beetle_Egg_List::m_Egg_SoilCultivationMortality = 0;
double Beetle_Egg_List::m_Egg_NonInvSoilMortality = -1;
double Beetle_Egg_List::m_Egg_StriglingMort = 0;

// ------------------------------------------------------------------------------------------
//                          BEETLE_BASE
// ------------------------------------------------------------------------------------------

Beetle_Base::Beetle_Base(const int a_x, const int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr) : TAnimal(
	a_x, a_y) { Init(a_bpm_ptr); }
//----------
void Beetle_Base::ReInit(const int a_x, const int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr) {
	ReinitialiseObject(a_x, a_y);
	Init(a_bpm_ptr);
}
//----------
void Beetle_Base::Init(Beetle_Population_Manager* a_bpm_ptr) {
	m_OurPopulation = a_bpm_ptr;
	m_CurrentBState = tobs_Initiation;
	m_sludge_dose.Reset();
}
//----------
void Beetle_Base::PreyLinkEndStep(const int a_stage, const bool a_soil) {
	const int pred = PreyLinkPredator();
	if (pred == CollembolaPreyLink::pred_none || !CollembolaPreyLink::IsOn()) return;
#ifdef __SEWAGE_SLUDGE
	if (a_soil) CollembolaPreyLink::UpdateSoilDose(m_sludge_dose, m_OurLandscape, m_Location_x, m_Location_y);
	else CollembolaPreyLink::UpdateDietDose(pred, m_sludge_dose, m_Location_x, m_Location_y);
	if (CollembolaPreyLink::DoseKills(pred, a_soil ? stox_BembidionLarva : stox_BembidionAdult, m_sludge_dose)) {
		KillAndRemoveFromMap();
		return;
	}
#else
	(void)a_soil;
#endif
	CollembolaPreyLink::Record(pred, a_stage, m_OurLandscape, m_Location_x, m_Location_y,
		CollembolaPreyLink::FoodFactor(pred, m_Location_x, m_Location_y), m_sludge_dose);
}
//----------

/**
Do the housekeeping necessary to die as an object in the system.\n
*/
void Beetle_Base::StDie() {
	m_CurrentBState = tobs_Destroy;
	m_CurrentStateNo = -1;
	m_StepDone = true;
#ifdef __LAMBDA_RECORD
    m_OurPopulation->LamdaDeath(m_Location_x, m_Location_y);
#endif
}
//----------
bool Beetle_Base::OnFarmEvent(const FarmToDo a_event) { return m_OurPopulation->OnFarmEvent(a_event, this); }
//----------

void Beetle_Base::SetMoveDistribution(const string& a_type_str, const string& a_args_str) {
	// This uses the unique pointer to allow recreation of this distribution without changing any other code, just call this function with different values.
	m_Move_distribution = std::make_unique<probability_distribution>(a_type_str, a_args_str);
}
//----------

void Beetle_Base::Beetle_1M_Move(int a_dist) {
	bool is_allowed = false;
	int tries = 0;
	constexpr double same_probabilities[8]{ 0.125,0.250,0.375,0.5,0.625,0.75,0.875,1.0 };
	int new_x = m_Location_x;
	int new_y = m_Location_y;
	DecDensity(m_Location_x, m_Location_y);
	while (!is_allowed && (tries < m_MaxShortRangeAttempts)) {
		/**
		 * The movement distance is assumed to be 1m each time and the direction random 0-7
		 */
		 /** Use the array of equal probabilities. Choose the direction and return it  */
		const int hop_direction = ChooseDirection(same_probabilities);
		/** Check if the position is ok for moving in*/
		new_x = m_Location_x + (g_vector_x[hop_direction]* a_dist);
		new_y = m_Location_y + (g_vector_y[hop_direction]* a_dist);
		// Wrapping around:
		if (new_x > (m_OurLandscape->SupplySimAreaWidth() - 1)) {
			new_x -= (m_OurLandscape->SupplySimAreaWidth());
		}
		if (new_y > (m_OurLandscape->SupplySimAreaHeight() - 1)) {
			new_y -= (m_OurLandscape->SupplySimAreaHeight());
		}
		if (new_x < 0) {
			new_x += (m_OurLandscape->SupplySimAreaWidth());
		}
		if (new_y < 0) {
			new_y += (m_OurLandscape->SupplySimAreaHeight());
		}
		is_allowed = IsLocationAllowed(new_x, new_y);
		tries++;
	}
	// Move unless the new guard cell is busy and this species must not act outside its guard.
	if (m_OurPopulation->UpdateGuardMap(new_x, new_y, m_guard_cell_x, m_guard_cell_y) || !StayIfGuardBusy()) {
		m_Location_x = new_x;
		m_Location_y = new_y;
	}
	IncDensity(m_Location_x, m_Location_y);
}

void Beetle_Base::CopyMyself(const int a_beetle) {
	Struct_Beetle bs(m_Location_x, m_Location_y, m_OurLandscape, m_OurPopulation);
	m_OurPopulation->CreateObjects(a_beetle, this, nullptr, &bs, 1);
}
//----------

int Beetle_Base::GetDensity(const int a_x, const int a_y) const {
	/**
	* Each beetle knows its lifestage, so we use this to be sure that the correct position map is identified
	*/
	//if(m_Lifestage == 0) return m_BeetleEggMapsInt->GetMapValue(a_x, a_y);
	return m_BeetleMaps[static_cast<int>(m_Lifestage)]->GetMapValue(a_x, a_y);
}
//----------

int Beetle_Base::GetDensityStage(const int a_x, const int a_y, const unsigned a_stage) {
	//if(a_stage == 0) return m_BeetleEggMapsInt->GetMapValue(a_x, a_y);
	return m_BeetleMaps[a_stage]->GetMapValue(a_x, a_y);
}
//----------

int Beetle_Base::GetDensityRange(const int a_x, const int a_y, const int a_range) const {
	/**
	* Each beetle knows its lifestage, so we use this to be sure that the correct position map is identified
	* The base class has a static array of SimplePositionMapInts indexed by m_lifestage
	* NB there is no wrap testing with this function
	*/
	//if(static_cast<int>(m_Lifestage) == 0) return m_BeetleEggMapsInt->GetMapDensity(a_x, a_y, a_range);
	return m_BeetleMaps[static_cast<int>(m_Lifestage)]->GetMapDensity(a_x, a_y, a_range);
}
//----------

int Beetle_Base::GetDensityRangeEdge(int a_x, int a_y, const int a_range) const {
	/**
	* Each beetle knows its lifestage, so we use this to be sure that the correct position map is identified
	* The base class has a static array of SimplePositionMapInts indexed by m_lifestage
	* This version tests for landscape edge crossing and ignores values out of scope
	*/
	//if(static_cast<int>(m_Lifestage) == 0) return m_BeetleEggMapsInt->GetMapDensityEdge(a_x, a_y, a_range);
	return m_BeetleMaps[static_cast<int>(m_Lifestage)]->GetMapDensityEdge(a_x, a_y, a_range);
}
//----------

int Beetle_Base::GetDensityRangeStages(const int a_x, const int a_y, const int a_range, const int a_numberstageStart,
                                       const int a_numberstangeEnd) {
	/**
	* This sums the number of beetles in the range box for a consecutive number of life stage references from a_numberstageStart to but not including a_numberstangeEnd
	*/
	int sum = 0;
	for (int i = a_numberstageStart; i < a_numberstangeEnd; i++){
		//if(i == 0) sum += m_BeetleEggMapsInt->GetMapDensity(a_x, a_y, a_range);
		//else 
		sum += m_BeetleMaps[i]->GetMapDensity(a_x, a_y, a_range);
	}
	 
	return sum;
}
//----------

int Beetle_Base::GetDensityStages(const int a_x, const int a_y, const int a_numberstageStart, const int a_numberstangeEnd) {
	/**
	* This sums the number of beetles in the range box for a consecutive number of life stage references from a_numberstageStart to but not including a_numberstangeEnd
	*/
	int sum = 0;
	for (int i = a_numberstageStart; i < a_numberstangeEnd; i++){
		//if(i == 0) sum += m_BeetleEggMapsInt->GetMapDensity(a_x, a_y, a_range);
		//else 
		sum += m_BeetleMaps[i]->GetMapValue(a_x, a_y);
	}
	 
	return sum;
}
//----------

void Beetle_Base::KillAndRemoveFromMap() {
	m_StepDone = true;
	m_CurrentBState = tobs_BDying;
	m_CurrentStateNo = -1;
	DecDensity(m_Location_x, m_Location_y);
}

// ------------------------------------------------------------------------------------------
//                           BEETLE_EGG
// ------------------------------------------------------------------------------------------

/*! \brief Beetle egg list constructor */
Beetle_Egg_List::Beetle_Egg_List(const int today, Beetle_Population_Manager* a_bpm_ptr, Landscape* L): Beetle_Base(
	0, 0, L, a_bpm_ptr) {
	m_DayMade = today;
	m_Lifestage = bob_Egg;
	m_EggList.resize(g_thread_count);
	m_EggNumberArray = new int[g_thread_count];
	memset(m_EggNumberArray, 0, sizeof(int) * g_thread_count);
}
//----------

/**
 * \brief G_RNG_MODE 1: identity of a new egg.
 *
 * Eggs are laid during the female's own step, so the egg is her next child (hash of her identity and her birth
 * count), exactly as a newborn individual would be in Population_Manager::PushIndividual. If no individual is being
 * stepped (eggs created by manager code), the identity is keyed by species, day, location and a count of the eggs this
 * thread has made today without a parent: repeatable at a fixed thread count.
 */
uint64_t Beetle_Egg_List::NewEggRngId(const int a_x, const int a_y) const {
	RngAgentState* parent = g_rng_get_agent_fnc();
	if (parent != nullptr) return g_rng_child_id_fnc(parent);
	static thread_local uint32_t t_step = 0xFFFFFFFFu;
	static thread_local uint32_t t_count = 0;
	const uint32_t step = g_rng_step_fnc();
	if (t_step != step) { t_step = step; t_count = 0; }
	const uint64_t species = static_cast<uint64_t>(m_OurPopulation->GetPopulationType()) + 1u;
	uint64_t key = almass_rng::mix64((species << 48) ^ (0x4547474Eull << 16) ^ step); // "EGGN"
	key = almass_rng::mix64(key ^ ((static_cast<uint64_t>(static_cast<uint32_t>(a_x)) << 32) | static_cast<uint32_t>(a_y)));
	return almass_rng::mix64(key ^ ((static_cast<uint64_t>(omp_get_thread_num()) << 32) | t_count++));
}
//----------

/** G_RNG_MODE 1: identity of the stream for an egg's own daily draws. Derived from (not equal to) the egg's identity,
 * so the draws of the egg and of the larva that later carries the identity do not share numbers on the hatching day. */
static inline uint64_t egg_draw_id(const uint64_t a_egg_id) { return almass_rng::mix64(a_egg_id ^ 0x4547474400000000ull); } // "EGGD"
//----------

TTypesOfBeetleState Beetle_Egg_List::St_Develop() {
	if (m_OurPopulation->SupplyDayDegs(m_Lifestage, m_DayMade) > m_DevelopmentConstants[m_Lifestage]) // Hatch
	{
		return tobs_NextStage; // go to hatch
	}
	return tobs_Developing;
	// carry on developing
}
//----------

// All the beetle eggs have basically the same states
// so the Begin step and Step functions are essentially the same for all of them

void Beetle_Egg_List::BeginStep() {
	DailyMortality(); // should be dealt with for each species separately
	// based on the constants injected in the inherited class
	//distribute the eggs among the threads
	DistributeEggs();
}


/**
 * \brief Re-balance the day's eggs evenly across OpenMP threads.
 *
 * Eggs laid on a given day are held in per-thread lists; uneven laying leaves
 * some threads with far more eggs than others, hurting parallel scaling. This
 * moves eggs from over-full to under-full threads until each holds roughly the
 * mean. Returns early when there are too few eggs for balancing to be worthwhile.
 *
 * \note Pure bookkeeping: no eggs are created or destroyed, only reassigned.
 */
void Beetle_Egg_List::DistributeEggs(){


	int animal_num_per_g_thread_count = m_EggNumber / g_thread_count;

	if(animal_num_per_g_thread_count < 2) return; //not so many eggs, return

	//initialize the vectors for the threads that need more animals and the threads that need less animals
	std::vector<int> need_more_thread_vec;
	std::vector<int> num_needed_per_thread_vec;
	std::vector<int> need_less_thread_vec;
	std::vector<int> num_can_be_removed_per_thread_vec;
	for(int i=0; i<g_thread_count; i++){
		if(m_EggNumberArray[i] < animal_num_per_g_thread_count){
			need_more_thread_vec.push_back(i);
			num_needed_per_thread_vec.push_back(animal_num_per_g_thread_count - m_EggNumberArray[i]);
		}
		else if(m_EggNumberArray[i] > animal_num_per_g_thread_count){
			need_less_thread_vec.push_back(i);
			num_can_be_removed_per_thread_vec.push_back(m_EggNumberArray[i] - animal_num_per_g_thread_count);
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
					m_EggList[thread_id].push_front(m_EggList[thread_id2].front());
					m_EggList[thread_id2].pop_front();
					m_EggNumberArray[thread_id]++;
					m_EggNumberArray[thread_id2]--;
				}
				num_needed_per_thread_vec[index_needed_more] -= temp_moved_size;
				num_can_be_removed_per_thread_vec[index_needed_less] -= temp_moved_size;
			}
		}
	}
}

//----------

void Beetle_Egg_List::Step() {
	if (m_CurrentStateNo == -1 || m_StepDone) return;
	switch (m_CurrentBState)
	{
	case tobs_Initiation: // Initial
		m_CurrentBState = tobs_Developing;
		break;
	case tobs_Developing: // Developing
		m_CurrentBState = St_Develop(); //   st_Develop() can return: tobs_Hatching tobs_Developing
		if (m_CurrentBState == tobs_Developing) m_StepDone = true;
		break;
	case tobs_NextStage:
		m_CurrentBState = St_Hatch(); //   st_Hatch() can return: tobs_Initiation
		break;
	case tobs_Emerging:
	case tobs_Foraging:
	case tobs_Aggregating:
	case tobs_Hibernating:
	case tobs_Dispersing:
	case tobs_BDying:
	case tobs_Destroy:
		m_OurLandscape->Warn("Beetle_Egg_List::Step()", "Beetle Egg - Unknown State");
		g_msg->Warn(WARN_BUG, "State attempted was: ", static_cast<int>(m_CurrentBState));
		exit(1);
	}
}
//----------

// Hatching is the same for all the beetles
TTypesOfBeetleState Beetle_Egg_List::St_Hatch() {
	#pragma omp parallel
	{
	for(auto point: m_EggList[omp_get_thread_num()])
	{
		int temp_guard_x_index = point.m_x / cfg_MapGuardCellSize.value();
		int temp_guard_y_index = point.m_y / cfg_MapGuardCellSize.value();
		m_OurPopulation->SetGuardMapElement(temp_guard_x_index, temp_guard_y_index);
		DecDensity(point.m_x, point.m_y);
		Struct_Beetle BS(point.m_x, point.m_y, m_OurLandscape, m_OurPopulation);
		BS.m_rng_id = point.m_rng_id; // G_RNG_MODE 1: the larva is the same individual (0 in mode 0)
		m_OurPopulation->CreateObjects(bob_Larva1, this, nullptr, &BS, 1);
		m_OurPopulation->UnsetGuardMapElement(temp_guard_x_index, temp_guard_y_index);
	}

	m_EggList[omp_get_thread_num()].clear(); // empty the list
	m_EggNumberArray[omp_get_thread_num()] = 0;
	}
	m_EggNumber = 0;

	return tobs_Initiation;
#ifdef __LAMBDA_RECORD
    m_OurPopulation->LamdaBirth(m_Location_x,m_Location_y,size);
#endif
}
//----------

/**
 * \brief Remove eggs consumed by cannibalism, guided by a per-cell death map.
 *
 * For each egg whose location still has outstanding kills in a_death_map, the egg
 * is erased and the map and running totals decremented. Stops once a_kill_num is
 * exhausted. Runs per thread because each works on its own egg list.
 *
 * \param a_death_map Per-cell count of eggs still to be killed (decremented here).
 * \param a_kill_num  Remaining total kills required (decremented to zero).
 * \note Egg cannibalism is currently used by the ladybird model.
 */
void Beetle_Egg_List::CannibalismMortality(Eigen::MatrixXi& a_death_map, int& a_kill_num){

	//we can run in parallel because we don't track the pointer at each location
	int temp_thread_num = g_thread_count;

	bool is_enough_eggs = false;
	for (int thread_id=0; thread_id < temp_thread_num; thread_id++){
		auto prev_point = m_EggList[thread_id].before_begin();
		for (auto point = m_EggList[thread_id].begin(); point != m_EggList[thread_id].end();){
			bool not_deleted_flag = true;
			if(a_death_map((*point).m_y, (*point).m_x) > 0){
				a_death_map((*point).m_y, (*point).m_x) -= 1;
				point = m_EggList[thread_id].erase_after(prev_point); // Code for kill it
				not_deleted_flag = false;
				a_kill_num -= 1;
				m_EggNumberArray[thread_id]--;
				#pragma omp atomic
				m_EggNumber--;
				//DecDensity((*point).m_x, (*point).m_y, 0);
			}
			if(a_kill_num <= 0){
				is_enough_eggs = true;
				break;
			}
			if(not_deleted_flag){
				prev_point = point;
				++point;
			}
		}
		if(is_enough_eggs){
			break;
		}
	}
}

/**
 * \brief Apply daily background and management mortality to every egg in the list.
 *
 * Each egg is tested against the fixed daily egg mortality; survivors are then
 * tested against any farm-management events at their cell (which may also kill
 * them). Dead eggs are removed from the list and the density maps. Runs in
 * parallel over the per-thread egg lists.
 *
 * \return Always true (the egg list has acted for the day).
 * \note The behavioural state is saved and restored so the shared egg-list state
 *       is not disturbed by the per-egg event handling.
 */
bool Beetle_Egg_List::DailyMortality() {
	// Needs to go through all eggs in the list and test for background mortality
	// and while we are here for OnFarmEvent stuff

	const TTypesOfBeetleState behaviour = m_CurrentBState; // Use only to be sure we don't change it inadvertently
	const bool keyed = g_get_rng_mode_fnc() == 1;

	#pragma omp parallel
	{
	auto prev_point = m_EggList[omp_get_thread_num()].before_begin();
	for (auto point = m_EggList[omp_get_thread_num()].begin(); point != m_EggList[omp_get_thread_num()].end(); )
	{
		// G_RNG_MODE 1: this egg's draws today (background mortality here, management mortality in OnFarmEvent) come
		// from its own keyed stream, whichever thread holds it. Mode 0: the scope does nothing.
		RngAgentState egg_rng;
		if (keyed) egg_rng.id = egg_draw_id(point->m_rng_id);
		RngAgentScope egg_scope(&egg_rng);
		bool not_deleted_flag = true;
		if (g_rand_uni_fnc() < m_DailyEggMort)
		{
			// Remove the Egg it is dead
			int temp_guard_x_index = (*point).m_x / cfg_MapGuardCellSize.value();
			int temp_guard_y_index = (*point).m_y / cfg_MapGuardCellSize.value();
			m_OurPopulation->SetGuardMapElement(temp_guard_x_index, temp_guard_y_index);
			DecDensity((*point).m_x, (*point).m_y);
			point = m_EggList[omp_get_thread_num()].erase_after(prev_point); // Code for kill it
			m_OurPopulation->UnsetGuardMapElement(temp_guard_x_index, temp_guard_y_index);
			not_deleted_flag = false;
			m_EggNumberArray[omp_get_thread_num()]--;
			#pragma omp atomic
			m_EggNumber--;
		}
		else
		{
			FarmToDo event;
			int res = 0; // used to iterate through the event list
			while ((event = static_cast<FarmToDo>(m_OurLandscape->
				SupplyLastTreatment((*point).m_x, (*point).m_y, &res))) != sleep_all_day)
			{
				if (OnFarmEvent(event))
				{
					// Remove the Egg it is dead
					int temp_guard_x_index = (*point).m_x / cfg_MapGuardCellSize.value();
					int temp_guard_y_index = (*point).m_y / cfg_MapGuardCellSize.value();
					m_OurPopulation->SetGuardMapElement(temp_guard_x_index, temp_guard_y_index);
					DecDensity((*point).m_x, (*point).m_y);
					point = m_EggList[omp_get_thread_num()].erase_after(prev_point); // Code for kill it
					m_OurPopulation->UnsetGuardMapElement(temp_guard_x_index, temp_guard_y_index);
					not_deleted_flag = false;
					m_EggNumberArray[omp_get_thread_num()]--;
					#pragma omp atomic
					m_EggNumber--;
					break; //it is dead and removed, escape the loop
				}
			}
		}

		if(not_deleted_flag){
			prev_point = point;
			++point;
		}
	}
	}

	// We need to reset the m_CurrentBState in case its changed.
	// There is just one state for all the eggs for this day
	m_CurrentBState = behaviour;
	return true; // always returns true
}
//----------

/**
 * \brief Apply an extra per-egg mortality probability for extreme-temperature days.
 *
 * \param a_threshold Probability [0,1] that each egg dies today. Removed eggs are
 *        cleared from the list and the density map.
 * \note Currently used by the ladybird model via DoExtremeTempActions().
 */
void Beetle_Egg_List::ExtremeTempMortality(double a_threshold) {
	const bool keyed = g_get_rng_mode_fnc() == 1;
	#pragma omp parallel
	{
	int thread_num = omp_get_thread_num();
	auto prev_point = m_EggList[thread_num].before_begin();
	for (auto point = m_EggList[thread_num].begin(); point != m_EggList[thread_num].end(); )
	{
		// G_RNG_MODE 1: a draw keyed by the egg and the day (separate from its daily-mortality stream)
		const double u = keyed ? KeyedStream(RngDomain::AnimalDraw, point->m_rng_id, g_rng_step_fnc(), 0x45585452u).uni() // "EXTR"
			: g_rand_uni_fnc();
		if (u < a_threshold)
		{
			// Remove the Egg it is dead
			int temp_guard_x_index = (*point).m_x / cfg_MapGuardCellSize.value();
			int temp_guard_y_index = (*point).m_y / cfg_MapGuardCellSize.value();
			m_OurPopulation->SetGuardMapElement(temp_guard_x_index, temp_guard_y_index);
			DecDensity((*point).m_x, (*point).m_y);
			point = m_EggList[thread_num].erase_after(prev_point); // Code for kill it
			m_OurPopulation->UnsetGuardMapElement(temp_guard_x_index, temp_guard_y_index);
			m_EggNumberArray[thread_num]--;
			#pragma omp atomic
			m_EggNumber--;
		}
		else{
			prev_point = point;
			++point;
		}
	}
	}
}
//----------

// ------------------------------------------------------------------------------------------
//                           BEETLE_LARVAE
// ------------------------------------------------------------------------------------------
Beetle_Larvae::Beetle_Larvae(const int a_x, const int a_y, Landscape* a_l_ptr,
                             Beetle_Population_Manager* a_bpm_ptr): Beetle_Base(a_x, a_y, a_l_ptr, a_bpm_ptr) {
	m_DayMade = m_DayInYear;
}
//----------
void Beetle_Larvae::ReInit(const int a_x, const int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr) {
	Beetle_Base::ReInit(a_x, a_y, a_l_ptr, a_bpm_ptr);
	m_DayMade = m_DayInYear;
}
//----------

TTypesOfBeetleState Beetle_Larvae::St_Develop() {
	/**
		Determines temperature related mortality.
		If the larvae survives this then a density-dependent mortality is applied.
		If the the larvae survives the second mortality then development occurs based on the temperature experienced since the day before. Development rate depends on the larval stage. The code is speeded by these calculations being carried out by the Beetle_Population_Manager for all eggs, larvae and adults extant each day, hence only one calculation needs to be done for each life-stage instead of potentially millions.
	*/
	const double temp2 = floor(m_OurLandscape->SupplyTemp() + 0.5);
	if (TempRelatedMortality() > g_rand_uni_fnc()) return tobs_BDying; // die due to temperture effects
	// Find out if there is any danger of using wrap round
	//if (m_Location_x == 0 || m_Location_y == 0 || m_Location_x >= m_OurPopulation->SupplySimW() - 2 || m_Location_y >=
	//	m_OurPopulation->SupplySimH() - 2) { // No density dependent mortality at the edge (this is a fudge, but a small one with large landscapes)
	//}
	//selse {
		// Check for density dependent mortality 
		if (GetDensityDependentMortality()) return tobs_BDying; // die
	//}
	// Still alive so now do the development bit
	if (getDevelopment()) return tobs_NextStage;
	return tobs_Developing; // carry on developing
}
//----------

/**
 * \brief Test for density-dependent (cannibalism-type) larval mortality.
 *
 * If the local count of larvae+ (this stage up to, but not including, pupae)
 * within the density-dependence range reaches m_LDDepMort0, the larva dies with
 * probability m_LDDepMort1. Disabled when m_LDDepMort1 is zero.
 *
 * \return true if the larva dies this step, false otherwise.
 */
bool Beetle_Larvae::GetDensityDependentMortality() {
	if (m_LDDepMort1 > 0)
	{
		const int individuals = GetDensityRangeStages(m_Location_x, m_Location_y, GetDDepthRange(),
		                                              static_cast<int>(m_Lifestage), bob_Pupa);
		if (individuals >= m_LDDepMort0) if (g_rand_uni_fnc() < m_LDDepMort1) return true;
	}
	return false;
}
//----------

inline bool Beetle_Larvae::getDevelopment() const {
	/**
	 * This works for larvae that are born in a year and mature in the same year. It needs to be overridden for
	 * larvae with longer life-spans that might stretch over year boundaries.
	 **/
	if (m_OurPopulation->SupplyDayDegs(m_Lifestage, m_DayMade) > m_DevelopmentConstants[m_Lifestage]) return true;
	return false;
}
//----------

TTypesOfBeetleState Beetle_Larvae::St_NextStage() {
	DecDensity(m_Location_x, m_Location_y); // Must clear the map position
	Struct_Beetle BS(m_Location_x, m_Location_y, m_OurLandscape, m_OurPopulation);
	BS.m_sludge_dose = m_sludge_dose; // the burden stays with the animal into its next stage (2026-12)
	m_OurPopulation->CreateObjects(static_cast<int>(m_Lifestage) + 1, this, nullptr, &BS, 1);
	m_CurrentStateNo = -1;
	return tobs_Destroy;
}
//----------

void Beetle_Larvae::BeginStep() { 
	if (CheckManagementBeetle()) m_CurrentBState = tobs_BDying; 
	//to late to develop, die
	if(m_OurLandscape->SupplyDayInYear()>=364){
		m_CurrentBState = tobs_BDying;
	}
	}
//----------

void Beetle_Larvae::Step() {
	if (m_StepDone || m_CurrentStateNo == -1) return;
	switch (m_CurrentBState)
	{
	case tobs_Initiation: // Initial
		m_CurrentBState = tobs_Developing;
		IncDensity(m_Location_x, m_Location_y);
	//break;
	case tobs_Developing: // Developing  // NOLINT(clang-diagnostic-implicit-fallthrough)
		m_CurrentBState = St_Develop(); //   st_Develop() can return: tobs_Pupating tobs_LDying  tobs_Developing
		if (m_CurrentBState == tobs_Developing) m_StepDone = true;
		break;
	case tobs_NextStage:
		m_CurrentBState = St_NextStage(); // Can return: tobs_Destroy
		m_StepDone = true;
		break;
	case tobs_BDying:
		// Remove itself from the position map
		DecDensity(m_Location_x, m_Location_y);
		StDie();
		m_StepDone = true;
		break;
	case tobs_Emerging:
	case tobs_Foraging:
	case tobs_Aggregating:
	case tobs_Hibernating:
	case tobs_Dispersing:
	case tobs_Destroy:
		m_OurLandscape->Warn("Beetle_Larvae::Step()", "Beetle Larvae - Unknown State");
		g_msg->Warn(WARN_BUG, "State attempted was: ", static_cast<int>(m_CurrentBState));
		exit(1);
	}
}
//----------

void Beetle_Larvae::EndStep() {
#ifdef __BEETLEPESTICIDE1
	m_BodyBurden *= m_BeetleLarvalPPPElimRate;
	// Pick up the pesticide to add to the body burden
	m_BodyBurden += m_OurLandscape->SupplyPesticideTotal(m_Location_x, m_Location_y);
	InternalPesticideHandlingAndResponse();
	if (m_CurrentPppEffectProb > 0)
	{
		// Kill the beetle following a fixed probability of death. The test is taken each day until it dies.
		if (g_rand_uni_fnc() < m_CurrentPppEffectProb) { KillAndRemoveFromMap(); }
	}
#endif
	if (m_CurrentStateNo != -1) PreyLinkEndStep(1, true); // larvae live in the soil
}

// ------------------------------------------------------------------------------------------
//                           BEETLE_PUPAE
// ------------------------------------------------------------------------------------------
Beetle_Pupae::Beetle_Pupae(const int x, const int y, Landscape* L, Beetle_Population_Manager* a_bpm_ptr): Beetle_Base(
	x, y, L, a_bpm_ptr) {
	m_AgeDegrees = 0;
	m_DayMade = m_DayInYear;
	m_Lifestage = bob_Pupa;
}
//----------
void Beetle_Pupae::ReInit(const int a_x, const int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr) {
	Beetle_Base::ReInit(a_x, a_y, a_l_ptr, a_bpm_ptr);
	m_AgeDegrees = 0;
	m_DayMade = m_DayInYear;
	m_Lifestage = bob_Pupa;
}
//----------


int Beetle_Pupae::CalcLengthOfStageAtTemp(int a_temp2) const {
	if (a_temp2 < 1) a_temp2 = 1;
	// How long to develop at this temp
	return static_cast<int>(m_DevelopmentConstants[m_Lifestage] * g_speedy_Divides[a_temp2]);
};
//----------
TTypesOfBeetleState Beetle_Pupae::St_Develop() {
	/**
	 * /brief This is a general develop function that  makes use of functions that calculate daily mortality rates
	 * and length of the Pupa stage as a function of temperature.
	 **/
	const int temp2 = static_cast<int>(floor(m_OurLandscape->SupplyTemp() + 0.5));
	/*
	 * We call the function that calculates daily mortality chance, it takes into account background mortality
	 */
	const double DailyMortChance = calcDailyMortChance(temp2, CalcLengthOfStageAtTemp(temp2)) * 0.01;
	// take a mortality test (temperature related mortality + daily background mortality)
	if (g_rand_uni_fnc() < DailyMortChance + m_DailyPupaeMort) return tobs_BDying;
	// Still alive so now do the development bit
	if (temp2 > 0) m_AgeDegrees += temp2;
	if (m_OurPopulation->SupplyDayDegs(m_Lifestage, m_DayMade) > m_DevelopmentConstants[m_Lifestage]) return tobs_Emerging; // go to emerge
	return tobs_Developing; // carry on developing
}
//----------
TTypesOfBeetleState Beetle_Pupae::St_Emerge()
/** 
* Standard emergence of pupae - needs overriding in descendent classes only if adult enum number is not the same as bob_Adult
* Destroys the pupa object and creates an adult one.
*/
{
	DecDensity(m_Location_x, m_Location_y);
	Struct_Beetle bs(m_Location_x, m_Location_y, m_OurLandscape, m_OurPopulation);
	bs.m_sludge_dose = m_sludge_dose; // the burden stays with the animal into the adult stage (2026-12)
	m_OurPopulation->CreateObjects(bob_Adult, this, nullptr, &bs, 1);
	m_CurrentStateNo = -1; //Destroys object
	return tobs_Destroy;
}
//----------

void Beetle_Pupae::BeginStep() {
	/** The pupae needs only check the management at its location and respond accordingly. Uses the TAnimal CheckManagement but overrides OnFarmEvent (see Beetle_Base) */
	if (CheckManagementBeetle()) m_CurrentBState = tobs_BDying;
	if (m_AgeDays>m_Pupa_MaxAge) m_CurrentBState = tobs_BDying;

	//to late to develop, die
	if(m_OurLandscape->SupplyDayInYear()>=364){
		m_CurrentBState = tobs_BDying;
	}
}
//----------

void Beetle_Pupae::Step()
/** Standard step function for a beetle pupae base class */
{
	if (m_CurrentStateNo == -1 || m_StepDone) return;
	switch (m_CurrentBState)
	{
	case 0: // Initial
		m_CurrentBState = tobs_Developing;
		IncDensity(m_Location_x, m_Location_y);
		break;
	case tobs_Developing: // Developing
		m_CurrentBState = St_Develop(); //   st_Develop() can return: tobs_Emerging tobs_BDying  tobs_Developing
		m_StepDone = true;
		break;
	case tobs_Emerging:
		m_CurrentBState = St_Emerge(); //   st_Emerge() can return: tobs_Destroy
		m_StepDone = true;
		break;
	case tobs_BDying:
		DecDensity(m_Location_x, m_Location_y);
		StDie();
		m_StepDone = true;
		break;
	case tobs_NextStage:
	case tobs_Foraging:
	case tobs_Aggregating:
	case tobs_Hibernating:
	case tobs_Dispersing:
	case tobs_Destroy:
		m_OurLandscape->Warn("Beetle_Pupae::Step()", "Beetle Pupae - Unknown State");
		exit(1);
	}
}
//----------

void Beetle_Pupae::EndStep() {
#ifdef __BEETLEPESTICIDE1
	m_BodyBurden *= m_BeetlePupalPPPElimRate;
	// Pick up the pesticide to add to the body burden
	m_BodyBurden += m_OurLandscape->SupplyPesticideTotal(m_Location_x, m_Location_y);
	InternalPesticideHandlingAndResponse();
	if (m_CurrentPppEffectProb >= 0)
	{
		// Kill the beetle following a fixed probability of death. The test is taken each day until it dies.
		if (g_rand_uni_fnc() < m_CurrentPppEffectProb) { KillAndRemoveFromMap(); }
	}
#endif
	if (m_CurrentStateNo != -1) PreyLinkEndStep(2, true); // pupae lie in the soil
}

// ------------------------------------------------------------------------------------------
//                           BEETLE_ADULT
// ------------------------------------------------------------------------------------------

Beetle_Adult::Beetle_Adult(const int a_x, const int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr) : Beetle_Base(
	a_x, a_y, a_l_ptr, a_bpm_ptr) {
	Init();
}
//----------
void Beetle_Adult::ReInit(const int a_x, const int a_y, Landscape* a_l_ptr, Beetle_Population_Manager* a_bpm_ptr) {
	Beetle_Base::ReInit(a_x, a_y, a_l_ptr, a_bpm_ptr);
	Init();
}
//----------
int Beetle_Adult::GetStartAggregationDayProb() const {
	const int Day = m_DayInYear;
	const int startday = m_StartAggregatingDayProb;
	const int returnvalue = Day - startday;
	if (returnvalue > 0) { return returnvalue; }
	return 0;
}
//----------
void Beetle_Adult::Init() {
	m_Lifestage = bob_Adult;
	IncDensity(m_Location_x, m_Location_y);
	m_negDegrees = 0; //No negative degrees to sum
	// don't want to start accumulating Hibernate degrees until Jan 1st
	m_HibernateDegrees = -99999;
	m_OldDirection = g_random_fnc(8);
	m_EggCounter = 0;
	m_CanReproduce_bool = false;
	m_BodyBurden = 0;
	m_CurrentPppEffectProb = 0;
}
//----------
/**
If it is not yet time to start aggregating then the beetle does its daily movement and returns a zero value,
indicating it will stay in this state. If date has exceeded StartAggregatingDay, then the beetle has a increasing
probability with time of changing to aggregative behaviour.\n
If the beetle starts aggregating and it is from last season, then it is assumed that it will die.\n
*/
TTypesOfBeetleState Beetle_Adult::St_Forage() {
	// If its too cold then do not do any movement today
	if (m_OurLandscape->SupplyTemp() >= m_AdultMovementTempThreshold)
	{
		MoveToWithPlacesList(GetDistanceToMove());
		TryToReproduce();
		if (DDepMort()) return tobs_BDying; // die
	}
	return CheckDormancy();
}
//----------
inline int Beetle_Adult::GetDistanceToMove() {
	int dist = static_cast<int>(m_Move_distribution->Get());
	if (dist < 1) dist = 1;
	return dist;
}
//----------
TTypesOfBeetleState Beetle_Adult::CheckDormancy() {
	if (m_DayInYear < m_StartAggregatingDay) return m_CurrentBState;
	// We are post start aggregating date...
	if (g_random_fnc(100) < GetStartAggregationDayProb()) return tobs_Aggregating; // start aggregating
	return m_CurrentBState;
}
//----------
TTypesOfBeetleState Beetle_Adult::St_Aggregate() {
	const int p_distance = g_random_fnc(m_AdultMaxMoveDist) + 1;
	// If its too cold then do not do any movement today
	const int hab = m_OurPopulation->m_MoveMap->GetMapValue(m_Location_x, m_Location_y);
	if (m_DayInYear > 363)
	{
		// Has reached January so must decide if can hibernate here or die
		if (hab == 1 || g_rand_uni_fnc() < m_InFieldHibernateChance) return tobs_Hibernating; // die
		return tobs_BDying;
	}
	if (m_DayInYear > m_StopAggregationDay)
	{
		const TTypesOfVegetation tov = m_OurLandscape->SupplyVegType(m_Location_x, m_Location_y);
		if (IsSuitableForHibernation(tov)) { return tobs_Hibernating; }
	}
	if (m_OurLandscape->SupplyTemp() < m_AdultMovementTempThreshold) { return m_CurrentBState; }
	MoveToNoList(p_distance); // DailyMovement(p_distance, false);
	return m_CurrentBState; // Carry on aggregating
}
//----------
bool Beetle_Adult::CheckForDispersal() {
	if (m_DayInYear > cfg_BeetleHibernationEndDay.value()) return false;
	// don't disperse if after spring //Changed to 120 from 100 , to fit with Elzbieta's version TODO: put it to the variable
	if (m_DayInYear >= 60 && m_HibernateDegrees >= m_DispersalDayDegrees)
	{
		//If we don't start dispersing then ensure we enter code next time
		m_HibernateDegrees = m_DispersalDayDegrees;
		// test against the chance of dispersal
		// assume that it takes about one month to get 120 DDs
		// 30*(10-6)=120 - ALSO ASSUMES MEAN TEMP OF 10 DEGREES C
		// Therefore the probability of dispersing per day is that prob when
		// summed cumulatively gives 0.92 after 30 days (0.92 is the observed
		// dispersal % at 120DDs above 6 degrees C
		// this value is 0.081
		if (g_random_fnc(1000) < 81) return true; // dispersing
		if (m_DayInYear > 90) return true; // dispersing
	}
	return false; // don't disperse
}
//----------
/**
 Waits until the first chance of activity, then takes a test to determine if its time to disperse. 
 If so reproduction can start.
*/
TTypesOfBeetleState Beetle_Adult::St_Hibernate() {
	if (CheckDormancyExit()) return tobs_Dispersing;
	return m_CurrentBState; // still hibernating
}
//----------
bool Beetle_Adult::CheckDormancyExit() {
	if (m_DayInYear >= m_StartReproductionDay)
	{
		if (g_rand_uni_fnc() <= m_DailyStartReproductionChance) return true; // dispersing        return true;
	}
	return false;
}
//----------
TTypesOfBeetleState Beetle_Adult::St_Dispersal() {
	/**
	* Will now move in a direction away from high densities of beetles and towards good habitat.
	* If it is too cold to move the wait for the next day.
	*/
	// If its too cold then do not do any movement today
	if (m_TemperatureToday >= m_AdultMovementTempThreshold)
	{
		MoveToWithPlacesList(1 + static_cast<int>(m_Move_distribution->Get())); // Move minimum 1 m
		CheckReproduction();
		return tobs_Foraging;
	}
	return tobs_Dispersing;
}
//----------
void Beetle_Adult::CheckReproduction() {
	m_CanReproduce_bool = true; //Can only reproduce after hibernating else too young
	m_EggCounter = cfg_BeetleTotalNoEggs.value(); // start the egg production counter
}
//----------
void Beetle_Adult::IncNegDegrees() {
	const double temp = m_OurLandscape->SupplySoilTemp();
	if (m_OurLandscape->SupplySoilTemp() < cfg_Beetle_NegativeScaler.value()) m_negDegrees += (temp- cfg_Beetle_NegativeScaler.value());
}
//----------
// This version has no ageing/mortality whilst hibernating
TTypesOfBeetleState Beetle_Adult::Ageing() {
	// Check should the beetle die today if not hibernating
	if (m_CurrentBState != tobs_Hibernating)
	{
		if (g_rand_uni_fnc() < GetDailyMortalityRate())
		{
			return tobs_BDying;
		} // go to die
		if (m_CanReproduce_bool)
		{
			if (m_EggCounter < 0)
			{
				return tobs_BDying;
			} // All eggs laid so die
		}
	}
	return m_CurrentBState; // carry on
}
//----------
void Beetle_Adult::MoveToWithPlacesList(const int a_distance) {
	/**
	Move p_distance steps in a_direction with a_turning (0.0-1.0) chance of
	changing p_direction. This function will alter m_Location_x & m_Location_y.\n
	a_direction gives the preferred direction (0-7)\n
	a_distance is the number of steps\n
	The beetles will stop moving in suitable hibernation habitat late in the year.\n
	\n
	This method is very similar to Beetle_Adult::MoveToAggr but differs in the direction of movement
	relative to habitat types and the end of movement behaviour. In this case the beetle tries to lay eggs
	in MoveToAggre it test for hibernation conditions.\n
	*/
	PointDirection oldpt(m_Location_x, m_Location_y, m_OldDirection); // Save our current location
	Turning(); // Determine the direction
	m_plPoint.m_direction = m_OldDirection;
	m_plList.resize(0);
	// Get the direction to move
	/*
	  Improved speed here by checking if the max distance goes out of bounds
	  i.e. x+p_distance, y+p_distance & x-p_distance,y-p_distance
	  if not then there is no need to check for out of bounds later at all
	*/
	if (oldpt.m_x - a_distance < 0 || oldpt.m_y - a_distance < 0 || oldpt.m_x + a_distance >= m_OurPopulation->
		SupplySimW() || oldpt.m_y + a_distance >= m_OurPopulation->SupplySimH())
	{
		//---- There is a chance to run over the edge of the world, so we need the checks
		for (int i = 0; i < a_distance; i++)
		{
			// test the squares at Vector, Vector+1+2, Vector-1-2
			// if they are inaccessible (water,buildings,forest) try another square
			//
			int qual = 3;
			int tries = 0;
			while (qual == 3 && tries++ < 10)
			{
				// first watch out for out of bounds
				m_plPoint.m_x = oldpt.m_x + g_vector_x[m_plPoint.m_direction];
				m_plPoint.m_y = oldpt.m_y + g_vector_y[m_plPoint.m_direction];
				if (m_plPoint.m_x < 0) m_plPoint.m_x = (m_plPoint.m_x + m_OurPopulation->SupplySimW()) % m_OurPopulation
					->SupplySimW();
				else if (m_plPoint.m_x >= m_OurPopulation->SupplySimW()) m_plPoint.m_x = m_plPoint.m_x % m_OurPopulation
					->SupplySimW();
				if (m_plPoint.m_y < 0)
				{
					m_plPoint.m_y = (m_plPoint.m_y + m_OurPopulation->SupplySimH()) % m_OurPopulation->SupplySimH();
				}
				else if (m_plPoint.m_y >= m_OurPopulation->SupplySimH())
				{
					m_plPoint.m_y = m_plPoint.m_y % m_OurPopulation->SupplySimH();
				}
				qual = MoveTo_Quality_Assess();
			}
			if (qual != 3)
			{
				m_plList.push_back(m_plPoint);
				oldpt = m_plPoint;
			}
			else { m_plList.push_back(oldpt); }
		}
	}
	//---- Duplicated for speed
	else // No Out of bounds possible
	{
		for (int i = 0; i < a_distance; i++)
		{
			// test the squares at Vector, Vector+1+2, Vector-1-2
			// if they are inaccessible (water,buildings,forest) try another square
			//
			int qual = 3;
			int tries = 0;
			while (qual == 3 && tries++ < 10)
			{
				m_plPoint.m_x = oldpt.m_x + g_vector_x[m_plPoint.m_direction];
				m_plPoint.m_y = oldpt.m_y + g_vector_y[m_plPoint.m_direction];
				qual = MoveTo_Quality_Assess();
			}
			if (qual != 3)
			{
				m_plList.push_back(m_plPoint);
				oldpt = m_plPoint;
			}
			else { m_plList.push_back(oldpt); }
		}
	}
	// alter the location
	DecDensity(m_Location_x, m_Location_y);
	m_Location_x = oldpt.m_x;
	m_Location_y = oldpt.m_y;
	m_OurPopulation->UpdateGuardMap(m_Location_x, m_Location_y, m_guard_cell_x, m_guard_cell_y);
	m_OldDirection = m_plPoint.m_direction;
	IncDensity(m_Location_x, m_Location_y);
}
//----------

TTypesOfBeetleState Beetle_Adult::MoveToNoList(const int a_distance) {
	/**
	Move p_distance steps in p_direction with p_turning out of 100 chance of
	changing p_direction. This function will alter m_Location_x & m_Location_y.\n
	p_direction gives the preferred direction (0-7)\n
	p_distance is the number of steps\n
	This method does not alter m_CurrentBState
	*/
	PointDirection oldpt(m_Location_x, m_Location_y, m_OldDirection); // Save our current location
	m_plPoint.m_x = m_Location_x;
	m_plPoint.m_y = m_Location_y;
	/*
	  Improved speed here by checking if the max distance goes out of bounds
	  i.e. x+a_distance, y+a_distance & x-a_distance,y-a_distance
	  if not then there is no need to check for out of bounds later at all
	*/
	if (m_Location_x - a_distance < 0 || m_Location_y - a_distance < 0 || m_Location_x + a_distance >= m_OurPopulation->
		SupplySimW() || m_Location_y + a_distance >= m_OurPopulation->SupplySimH())
	{
		//---- Duplicated with out of bounds check for speed
		for (int i = 0; i < a_distance; i++)
		{
			// test the squares at Vector, Vector+1+2, Vector-1-2
			// if they are inaccessible (water,buildings,forest) try another square
			//
			int qual = 3;
			int tries = 0;
			while (qual == 3 && tries++ < 10)
			{
				// first watch out for out of bounds
				m_plPoint.m_x = oldpt.m_x + g_vector_x[m_OldDirection];
				m_plPoint.m_y = oldpt.m_y + g_vector_y[m_OldDirection];
				if (m_plPoint.m_x < 0) m_plPoint.m_x = (m_plPoint.m_x + m_OurPopulation->SupplySimW()) % m_OurPopulation
					->SupplySimW();
				else if (m_plPoint.m_x >= m_OurPopulation->SupplySimW()) m_plPoint.m_x = m_plPoint.m_x % m_OurPopulation
					->SupplySimW();
				if (m_plPoint.m_y < 0)
				{
					m_plPoint.m_y = (m_plPoint.m_y + m_OurPopulation->SupplySimH()) % m_OurPopulation->SupplySimH();
				}
				else if (m_plPoint.m_y >= m_OurPopulation->SupplySimH())
				{
					m_plPoint.m_y = m_plPoint.m_y % m_OurPopulation->SupplySimH();
				}
				qual = MoveTo_Quality_Assess();
				if (qual == 1) i = a_distance;
			}
			oldpt = m_plPoint;
		}
	}
	else // No Out of bounds possible /---- Duplicated for speed
	{
		for (int i = 0; i < a_distance; i++)
		{
			// if they are inaccessible (water,buildings,forest) try another square
			//
			int qual = 3;
			int tries = 0;
			while (qual == 3 && tries++ < 10)
			{
				m_plPoint.m_x = oldpt.m_x + g_vector_x[m_OldDirection];
				m_plPoint.m_y = oldpt.m_y + g_vector_y[m_OldDirection];
				qual = MoveTo_Quality_Assess();
				// Four possibilities, 3 - don't go, 2 chance to go, 1, stop moving, 0 = all good.
				if (qual == 1) i = a_distance;
			}
			oldpt = m_plPoint;
		}
	}
	// alter the location
	DecDensity(m_Location_x, m_Location_y);
	m_Location_x = m_plPoint.m_x;
	m_Location_y = m_plPoint.m_y;
	m_OurPopulation->UpdateGuardMap(m_Location_x, m_Location_y, m_guard_cell_x, m_guard_cell_y);
	IncDensity(m_Location_x, m_Location_y);
	return m_CurrentBState; // this method does not alter the m_CurrentBState
}
//----------
/**
Used by MoveTo where movement is determined by the suitability of the habitat moved to.
*/
int Beetle_Adult::MoveTo_Quality_Assess() {
	int qual;
	// Checks whether the location is occupied (only one adult per m2)
	// get the quality of the test area
	// if it is 3 then don't go here
	// 2 can walk there but it is non-habitat
	// 1 is special habitats, e.g. field edges, grassland for Bembidion
	// 0 & 1 habitat accessible, no turning
	if (GetDensity(m_plPoint.m_x, m_plPoint.m_y) == 0)
	{
		qual = m_OurPopulation->m_MoveMap->GetMapValue(m_plPoint.m_x, m_plPoint.m_y);
	}
	else qual = 3;
	// if it is 3 then don't go here
	if ((qual == 2 && g_rand_uni_fnc() >= 0.40) || qual == 3) TurningForced();
	// ***CJT*** Todo replace 0.4 with static & parameter
	return qual;
}
//----------
void Beetle_Adult::TryToReproduce() {
	//are we reproducing?
	if (m_CanReproduce_bool)
	{
		const TTypesOfLandscapeElement tole = m_OurLandscape->GetOwner_tole(m_Location_x, m_Location_y);
		// First find out how many eggs to produce depending on temperature
		int NoEggs = 0;
		// Calculated in the pop man so it only needs calculating once
		if (IsReproductionLandscape(tole)) { NoEggs = m_TodaysEggProduction; }
		else { if (IsHalfReproductionLandscape(tole)) { NoEggs = m_TodaysEggProduction >> 1; } }
		// Collembola prey link: food changes the eggs laid, but the lifetime egg counter is charged
		// the unscaled number, so food changes lifetime fecundity rather than only how soon the
		// counter runs out (Bilde et al. 2000). No random draw when the link is off.
		const int counted = NoEggs;
		const int pred = PreyLinkPredator();
		if (NoEggs > 0 && pred != CollembolaPreyLink::pred_none && CollembolaPreyLink::IsOn()) {
			double f = CollembolaPreyLink::FoodFactor(pred, m_Location_x, m_Location_y);
#ifdef __SEWAGE_SLUDGE
			f *= CollembolaPreyLink::ReproFactor(stox_BembidionAdult, m_sludge_dose); // sludge reproduction effect
#endif
			NoEggs = CollembolaPreyLink::StochasticRound(NoEggs * f);
		}
		if (counted > 0)
		{
			int my_current_x = m_Location_x;
			int my_current_y = m_Location_y;
			for (int i = 0; i < NoEggs; i++)
			{
				const int place = g_random_fnc(static_cast<int>(m_plList.size()));
				m_OurPopulation->UpdateGuardMap(m_plList[place].m_x, m_plList[place].m_y, m_guard_cell_x, m_guard_cell_y);
				Reproduce(m_plList[place].m_x, m_plList[place].m_y);
			}
			m_EggCounter -= counted;
			// _EggCounter will go negative when all eggs are used
			//- allows a small over-production
			m_OurPopulation->UpdateGuardMap(my_current_x, my_current_y, m_guard_cell_x, m_guard_cell_y);
		}
	}
	else CheckReproduction();
}
//----------

void Beetle_Adult::Reproduce(const int a_x, const int a_y) {
	Struct_Beetle BS(a_x, a_y, m_OurLandscape, m_OurPopulation);
	m_OurPopulation->CreateObjects(bob_Egg, this, nullptr, &BS, 1);
	m_OurPopulation->AddStageProductionRecord(1, 0);
	IncDensity(a_x, a_y, bob_Egg);
}
//----------

void Beetle_Adult::BeginStep() {
	if (CheckManagementBeetle()) m_CurrentBState = tobs_BDying;
	if (m_CurrentBState != tobs_BDying)
	{
		IncNegDegrees();
		m_CurrentBState = Ageing(); // Die if mortality occurs or is too old
	}
}
//----------

void Beetle_Adult::EndStep() {
#ifdef __BEETLEPESTICIDE1
	m_BodyBurden *= m_BeetleAdultPppElimRate;
	// Pick up the pesticide to add to the body burden
	m_BodyBurden += m_OurLandscape->SupplyPesticideTotal(m_Location_x, m_Location_y);
	InternalPesticideHandlingAndResponse();
	if (m_CurrentPppEffectProb >= 0)
	{
		// Kill the beetle following a fixed probability of death. The test is taken each day until it dies.
			if (g_rand_uni_fnc() < m_CurrentPppEffectProb) { KillAndRemoveFromMap(); }
	}
#endif
	if (m_CurrentStateNo != -1) PreyLinkEndStep(3, false); // adults eat Collembola
}
//----------

void Beetle_Adult::Step() {
	if (m_StepDone || m_CurrentStateNo == -1) return;
	switch (m_CurrentBState)
	{
	case tobs_Initiation: // nothing, same as 0
		m_CurrentBState = tobs_Foraging;
	// No need for break here
	case tobs_Foraging: // Forage  // NOLINT(clang-diagnostic-implicit-fallthrough)
		m_CurrentBState = St_Forage(); //   st_Forage() can return: tobs_Foraging tobs_BDying tobs_Aggregating
		if (m_CurrentBState != tobs_BDying) m_StepDone = true;
		break;
	case tobs_Aggregating: // Aggregate
		m_CurrentBState = St_Aggregate(); //   st_Aggregate() can return: tobs_Aggregating tobs_Hibernating tobs_BDying
		if (m_CurrentBState != tobs_BDying) m_StepDone = true;
		break;
	case tobs_Hibernating: // Hibernate
		m_CurrentBState = St_Hibernate(); //   st_Hibernate() can return: tobs_Dispersing tobs_BDying
		if (m_CurrentBState != tobs_BDying) m_StepDone = true;
		break;
	case tobs_Dispersing: // Disperse
		m_CurrentBState = St_Dispersal();
	//   st_Dispersal() can return: tobs_Dispersing (on very rare occasions: if the temp is low, it will try dispersing tomorrow) tobs_Foraging (basically the same type of movement as in Dispersal)
		if (m_CurrentBState != tobs_BDying) m_StepDone = true;
		break;
	case tobs_BDying: // Die
		DecDensity(m_Location_x, m_Location_y);
		StDie();
		break;
	case tobs_Developing:
	case tobs_NextStage:
	case tobs_Emerging:
	case tobs_Destroy:
	default:
		m_OurLandscape->Warn("Beetle_Adult::Step()", "Beetle Adult Unknown State");
		g_msg->Warn(WARN_BUG, "State attempted was: ", static_cast<int>(m_CurrentBState));
		exit(1);
	}
}
//----------

/**
Determines whether mortality has occured due to density-dependence. Uses ADDepMort1 as a probability of
dying if adult beetles are found by GetMapDensity.\n
*/
bool Beetle_Adult::DDepMort() const {
	int range = cfg_BeetleADDepRange.value(	);
	/*
	const int x = m_Location_x;
	const int y = m_Location_y;
	// Find out if there is any danger of using wrap round
	if (x < 0 || y < 0 || x >= m_OurPopulation->SupplySimW() - range || y >= m_OurPopulation->SupplySimW() - range)
	{
		int diff = 0;
		if (x < 0) { diff = abs(x); }
		else if (x >= m_OurPopulation->SupplySimW() - range) diff = x + range - m_OurPopulation->SupplySimW();
		if (y < 0) { if (diff < abs(y)) diff = abs(y); }
		else if (y >= m_OurPopulation->SupplySimH() - range)
		{
			if (const int diff2 = y + range - m_OurPopulation->SupplySimH(); diff2 > diff) diff = diff2;
		}
		range -= diff;
	}
	*/
	if (GetDensityRange(m_Location_x, m_Location_y, range) >= m_AdultDenDepMort0)
	{
		if (g_rand_uni_fnc() < m_AdultDenDepMort1) return true; // die
	}
	return false;
}
//----------
bool Beetle_Adult::IsSuitableForHibernation(const TTypesOfVegetation tov) {
	return m_OurLandscape->ClassificationVegGrass(tov);
}
//----------
bool Beetle_Adult::IsReproductionLandscape(const TTypesOfLandscapeElement tole) {
	if (m_BeetleReproductionLandscape.count(tole)) return true;
	return false;
}
bool Beetle_Adult::IsHalfReproductionLandscape(const TTypesOfLandscapeElement tole) {
	if (m_BeetleHalfReproductionLandscape.count(tole)) return true;
	return false;
}

// ------------------------------------------------------------------------------------------
//                      BEETLE_POPULATION_MANAGER
// ------------------------------------------------------------------------------------------

Beetle_Population_Manager::Beetle_Population_Manager(Landscape* a_l_ptr, const int a_n) : Population_Manager(a_l_ptr, a_n) {
	/**
	Initialises the population manager and creates the initial beetle population.\n
	Housekeeping actions such as setting up probe files and recording life-stage and state names are done here.\n
	An optimisation is to sort the larval list by x-coordinate to speed searching later. This removes the default
	randomising function for larvae.\n
	*/
	/** Must create position maps for egg,larva stages,pupae and adult. */
	m_is_paralleled = true; //all the beetles are parallel
	Beetle_Base::SizeBeetleMap(a_n);
	for (int ob = 0; ob < static_cast<int>(a_n); ob++)
	{
		//(*m_BeetlePositionMaps)[ob] = new SimplePositionMapInt(m_TheLandscape);
		(*m_BeetlePositionMaps).push_back( new SimplePositionMapInt(m_TheLandscape));
		Beetle_Base::SetBeetleMap(ob, (*m_BeetlePositionMaps)[ob]);
	}

	//m_EggPositionMap = new SimplePositionMapInt(m_TheLandscape);
	//Beetle_Base::m_BeetleEggMapsInt = m_EggPositionMap;
	m_MoveMap = new MovementMap(a_l_ptr, 0); // 0 for beetles
	m_EList = new std::vector<Beetle_Egg_List*>(365);
	// Create the egg lists
	for (int i = 0; i < 365; i++) { (*m_EList)[i] = new Beetle_Egg_List(i, this, m_TheLandscape); }
	// autom. called by constructor
	if (cfg_CfgRipleysOutputUsed.value()) { OpenTheRipleysOutputProbe(); }
	if (cfg_ReallyBigOutputUsed.value()) { OpenTheReallyBigProbe(); }
	else ReallyBigOutputPrb = nullptr;
	m_SimulationName = "Beetle";
	m_BeetleStartHabitats = m_BeetleToleTovs.BeetleStartHabitats.getList(); // Set up the start habitats list
	// Load List of Animal Classes
	m_ListNames[0] = "Egg";
	m_ListNames[1] = "Larva1";
	m_ListNames[2] = "Larva2";
	m_ListNames[3] = "Larva3";
	m_ListNames[4] = "Pupa";
	m_ListNames[5] = "Adult";
	m_ListNameLength = 6;
	m_StageProductionProduction.resize(m_ListNameLength);
	m_population_type = TOP_Beetle; // This will be replaced by descendent class
	// Load State Names
	StateNames[tobs_Initiation] = "Initiation";
	//Egg
	StateNames[tobs_Developing] = "Developing";
	//Larva
	StateNames[tobs_Developing] = "Developing";
	StateNames[tobs_NextStage] = "Next Life Stage";
	//Pupa
	StateNames[tobs_Developing] = "Developing";
	StateNames[tobs_Emerging] = "Emerging";
	//Adult
	StateNames[tobs_Foraging] = "Foraging";
	StateNames[tobs_Aggregating] = "Aggregating";
	StateNames[tobs_Hibernating] = "Hibernating";
	StateNames[tobs_Dispersing] = "Dispersing";
	StateNames[tobs_BDying] = "Beetle Dying";

	// Ensure that larvae are sorted w.r.t. x position not shuffled
	BeforeStepActions[1] = 1; // 1 = SortX

#ifdef __BEETLEPESTICIDE1
	//PestMortLocOutputOpen(); **CJT** Unused currently 25/11/2023
	m_InFieldNo = 0;
	m_OffFieldNo = 0;
	m_InCropNo = 0;
	m_InCropRef = m_TheLandscape->TranslateVegTypes(cfg_BeetleInCropRef.value());
#endif
	/*- - - - - - - - - -------- Start initialize static variable - - - - - - - - - -- - - - - - - - - --*/
	//Beetle_Base;
	tBeetleToleTovs BeetleToleTovs;
	Beetle_Base::SetBeetleSuitableForHibernation(BeetleToleTovs.BeetleSuitableForHibernation.getList());
	Beetle_Base::SetBeetleReproductionLandscape(BeetleToleTovs.BeetleReproductionLandscape.getList());
	Beetle_Base::SetBeetleHalfReproductionLandscape(BeetleToleTovs.BeetleHalfReproductionLandscape.getList());
	Beetle_Base::SetDDepRange(cfg_BeetleDDepRange.value());
	Beetle_Base::SetDevelopmentConstants(cfg_BeetleDevelopmentConstants.value());
	//Beetle_Egg_List 
	// Initialise any static variables
	Beetle_Egg_List::SetEgg_SoilCultivationMortality(cfg_BeetleEgg_SoilCultivationMortality.value());
	Beetle_Egg_List::SetEgg_NonInvSoilMortality(cfg_BeetleEgg_NonInvSoilMortality.value());
	Beetle_Egg_List::SetEgg_InsecticideApplication(cfg_BeetleEgg_InsecticideApplication.value());
	Beetle_Egg_List::SetEgg_StriglingMort(cfg_BeetleEggStriglingMort.value());
	Beetle_Egg_List::SetEgg_HarvestMort(cfg_BeetleEggHarvestMort.value());
	Beetle_Egg_List::SetEggPppElimRate(cfg_BeetleEggPPPElimiationRate.value()); // Initialize static variable
	Beetle_Egg_List::SetEggPppThreshold(cfg_BeetleEggPPPThreshold.value()); // Initialize static variable
	Beetle_Egg_List::SetEggPppEffectProb(cfg_BeetleEggPPPEffectProb.value()); // Initialize static variable
	Beetle_Egg_List::SetEggPppEffectProbDecay(cfg_BeetleEggPPPEffectProbDecay.value()); // Initialize static variable
	Beetle_Egg_List::SetDailyEggMort(cfg_BeetleDailyEggMort.value());
	//Beetle_Larvae 
	// Initialise any static variables
	Beetle_Larvae::SetLarvalPPPElimRate(cfg_BeetleLarvalPPPElimiationRate.value()); // Initialize static variable
	Beetle_Larvae::SetLPPPThreshold(cfg_BeetleLarvalPPPThreshold.value()); // Initialize static variable
	Beetle_Larvae::SetLPPPEffectProb(cfg_BeetleLarvalPPPEffectProb.value()); // Initialize static variable
	Beetle_Larvae::SetLPPPEffectProbDecay(cfg_BeetleLarvalPPPEffectProbDecay.value()); // Initialize static variable
	Beetle_Larvae::SetLarva_SoilCultivationMortality(cfg_BeetleLarva_SoilCultivationMortality.value());
	Beetle_Larvae::SetLarva_NonInvSoilMortality(cfg_BeetleLarva_NonInvSoilMortality.value());
	Beetle_Larvae::SetLarva_StriglingMort(cfg_BeetleLarvaStriglingMort.value());
	Beetle_Larvae::SetLarva_HarvestMort(cfg_BeetleLarvaHarvestMort.value());
	Beetle_Larvae::SetLarva_InsecticideApplication(cfg_BeetleLarva_InsecticideApplication.value());
	Beetle_Larvae::SetLDDepMort0(cfg_BeetleLDDepMort0.value());
	Beetle_Larvae::SetLDDepMort1(cfg_BeetleLDDepMort1.value());
	Beetle_Larvae::SetDailyLarvaMort(cfg_BeetleDailyLarvalMort.value());
	Beetle_Larvae::SetLarvalDailyMort(vector<double>{}, 0, 0); // If used this is set by the derived population managers in constructor

	//Beetle_Pupae 
	// Initialise any static variables
	Beetle_Pupae::SetPupalPPPElimRate(cfg_BeetlePupalPPPElimiationRate.value()); // Initialize static variable
	Beetle_Pupae::SetPPPPThreshold(cfg_BeetlePupalPPPThreshold.value()); // Initialize static variable
	Beetle_Pupae::SetPPPPEffectProb(cfg_BeetlePupalPPPEffectProb.value()); // Initialize static variable
	Beetle_Pupae::SetPPPPEffectProbDecay(cfg_BeetlePupalPPPEffectProbDecay.value()); // Initialize static variable
	Beetle_Pupae::SetPupa_SoilCultivationMortality(cfg_BeetlePupa_SoilCultivationMortality.value());
	Beetle_Pupae::SetPupa_NonInvSoilMortality(cfg_BeetlePupa_NonInvSoilMortality.value());
	Beetle_Pupae::SetPupa_InsecticideApplication(cfg_BeetlePupa_InsecticideApplication.value());
	Beetle_Pupae::SetPupa_HarvestMort(cfg_BeetlePupaHarvestMort.value());
	Beetle_Pupae::SetPupa_StriglingMort(cfg_BeetlePupaStriglingMort.value());
	Beetle_Pupae::SetDailyPupaeMort(cfg_BeetleDailyPupalMort.value());
	Beetle_Pupae::SetPupaMaxAge(cfg_BeetlePupaMaxAge.value());
	//Beetle_Adult 
	// Initialise any static variables
	Beetle_Adult::SetAdultPPPElimRate(cfg_BeetleAdultPPPElimiationRate.value()); // Initialize static variable
	Beetle_Adult::SetAdultPppThreshold(cfg_BeetleAdultPPPThreshold.value()); // Initialize static variable
	Beetle_Adult::SetAdultPppEffectProb(cfg_BeetleAdultPPPEffectProb.value()); // Initialize static variable
	Beetle_Adult::SetAdultPppEffectProbDecay(cfg_BeetleAdultPPPEffectProbDecay.value()); // Initialize static variable
	Beetle_Adult::SetAdult_SoilCultivationMortality(cfg_BeetleAdult_SoilCultivationMortality.value());
	Beetle_Adult::SetAdult_NonInvSoilMortality(cfg_BeetleAdult_NonInvSoilMortality.value());
	Beetle_Adult::SetAdult_InsecticideApplication(cfg_BeetleAdult_InsecticideApplication.value());
	Beetle_Adult::SetMoveDistribution(cfg_BeetleMoveProbType.value(), cfg_BeetleMoveProbArgs.value());
	Beetle_Adult::SetAdultDenDepMort0(cfg_BeetleADDepMort0.value());
	Beetle_Adult::SetAdultDenDepMort1(cfg_BeetleADDepMort1.value());
	Beetle_Adult::SetTodaysEggProduction(0); // This is reset every day by the population managers
	Beetle_Adult::SetAdultMaxMoveDist(cfg_BeetleMaxDailyMovement.value());
	Beetle_Adult::SetInFieldHibernateChance(cfg_BeetleInFieldHibernateChance.value());
	Beetle_Adult::SetAdult_HarvestMort(cfg_BeetleAdultHarvestMort.value());
	Beetle_Adult::SetAdult_StriglingMort(cfg_BeetleAdultStriglingMort.value());
	Beetle_Adult::SetDailyAdultMort(cfg_BeetleDailyAdultMort.value());
	Beetle_Adult::SetAdultMovementTempThreshold(cfg_BeetleAdultMovementTempThreshold.value());
	Beetle_Adult::SetAdultTurnRate(cfg_BeetleAdultTurnRate.value());
	Beetle_Adult::SetStartAggregatingDay(cfg_BeetleStartAggregatingDay.value());
	Beetle_Adult::SetStartAggregatingDayProb(cfg_BeetleStartAggregatingDayProb.value());
	Beetle_Adult::SetStopAggregationDay(cfg_BeetleStopAggregationDay.value());
	Beetle_Adult::SetDispersalThreshold(cfg_BeetleAdultDispersalThreshold.value());
	Beetle_Adult::SetStartReproductionDay(cfg_BeetleStartReproductionDay.value());
	Beetle_Adult::SetDailyStartReproductionChance(cfg_BeetleDailyStartReproductionChance.value());

	/*- - - - - - - - - -------- End initialize static variable - - - - - - - - - -- - - - - - - - - --*/

	// Set any parameter values for this object below here
	SetAdultEggLayingThreshold(cfg_BeetleAdultEggLayingThreshold.value());
	m_EggProductionSlope = cfg_BeetleEggProductionSlope.value();
	m_DevelConst1 = cfg_BeetleDevelopmentThresholds.value();
	m_DevelopmentInflectionPoints = cfg_BeetleDevelopmentInflectionPoints.value();
	m_AboveInflectionRates = cfg_BeetleDevelopmentAboveInflectionPoints.value();
}
//----------

void Beetle_Population_Manager::ValidateParameters() const {
	// Development parameters must be set by the derived species. The base cfg defaults are
	// deliberately invalid sentinels, so a negative first element means the species did not
	// set them in code. This is a fatal configuration error: Warn to the error file and stop.
	const vector<double>& devconst = Beetle_Base::GetDevelopmentConstantsVec();
	if (devconst.empty() || devconst[0] < 0.0) {
		g_msg->Warn(WARN_BUG, "Beetle_Population_Manager::ValidateParameters(): development constants were not set by the species (base sentinel present). Each species must set them in code.", "");
		exit(1);
	}
	if (m_DevelConst1.empty() || m_DevelConst1[0] < 0.0) {
		g_msg->Warn(WARN_BUG, "Beetle_Population_Manager::ValidateParameters(): development thresholds were not set by the species (base sentinel present). Each species must set them in code.", "");
		exit(1);
	}
}
//----------

Beetle_Population_Manager::~Beetle_Population_Manager() {
	// Ensure that any positions maps created are deleted
	int sz = int(m_BeetlePositionMaps->size());
	for (int ob = 0; ob < sz; ob++) { delete (*m_BeetlePositionMaps)[ob]; }
	delete m_MoveMap;
	// Create the egg lists
	for (int i = 0; i < 365; i++) { delete (*m_EList)[i]; }
	delete m_EList;
	//delete m_EggPositionMap;
}
//----------

bool Beetle_Population_Manager::IsStartHabitat(const int a_x, const int a_y) const {
	const TTypesOfLandscapeElement tole = m_TheLandscape->GetOwner_tole(a_x, a_y);
	return IsStartHabitatAux(tole);
}
//----------

void Beetle_Population_Manager::DoFirst() {
	/**
	This method removes any eggs that have survived until winter. In descendent classes other stages may need
	to be removed.\n
	It subsequently calculates day degree development for each day for each beetle stage. This is an optimising
	strategy to prevent each beetle individual calculating these.\n
	Finally it replaces the Egg_List BeginStep functionality. This is also an optimisation since it only requires
	365 Egg_lists, one for each day of the year instead of millions of individual eggs.\n
	NB this breaks the traditional ALMaSS protocol for handling animal individuals.\n
	*/
	int today = m_TheLandscape->SupplyDayInYear();
	if (today == 0)
	{
		for (int stg = 0; stg <= m_BeetleLarvalStagesNum + 1; ++stg) {
			m_DayDegs[stg] = {}; // Resets the values to zero
		}
		for (int i = 0; i < 365; i++) (*m_EList)[i]->Clear();
	}
	DayDegreeCalculations(today, false);
#ifdef __LAMBDA_RECORD
    if (today == March) {
        LamdaDumpOutput();
        LamdaClear();
    }
#endif
#ifdef __BEETLEPESTICIDE1
	//if (today == 0) PestMortLocOutput(); **CJT** Unused currently 25/11/2023
#endif
	// This replaces the BeginStep function for the eggs
	for (int i = 0; i < 365; i++) { (*m_EList)[i]->BeginStep(); }
	// Reset counters
	for (int s=0; s< int(m_StageProductionProduction.size()); s++) m_StageProductionProduction[s]=0;
}
//----------

/**
 * \brief Accumulate day-degree development and set today's temperature category.
 *
 * Computed once per day for the whole population (not per individual) as an
 * optimisation. For each stage, heat above the stage's lower threshold
 * (m_DevelConst1) is added to the running day-degree totals for every cohort day;
 * above the inflection temperature the accrual is scaled by m_AboveInflectionRates.
 * Also derives the temperature category used by stage mortality, triggers the
 * daily egg-production calculation, and calls the species extreme-temperature and
 * daily egg/larval mortality hooks.
 *
 * \param a_dayinyear Current day of year (cohorts created up to this day accrue).
 * \param a_usehourly If true, integrate over 24 hourly temperatures instead of the
 *        daily mean (capped per stage by cfg_BeetleDevelopmentMaximum).
 * \note Juvenile development uses soil temperature, except the ladybird model,
 *       which uses air temperature.
 */
void Beetle_Population_Manager::DayDegreeCalculations(const int a_dayinyear, bool a_usehourly) {
	const double soiltemptoday = m_TheLandscape->SupplySoilTemp();
	const double airtemp = m_TheLandscape->SupplyTemp();
	double atemptoday_e = 0, atemptoday_l = 0, atemptoday_p = 0;
	// Save some useful temperature related values used for mortality calculations for juvenile stages
	double atemptoday = soiltemptoday;
	if (m_population_type == TOP_Ladybird) atemptoday = airtemp;
	m_NoTemperatureCategories = static_cast<int>(floor((m_MortalityTempMax - m_MortalityTempMin) / m_MortalityTempStep + 0.5));
	if (atemptoday < m_MortalityTempMin) m_TemperatureCategory = 0;
	else if (atemptoday > m_MortalityTempMax) m_TemperatureCategory = m_NoTemperatureCategories - 1; // minus 1 because of zero based index
	else m_TemperatureCategory = static_cast<int>(floor((atemptoday - m_MortalityTempMin) / m_MortalityTempStep + 0.5));
	Beetle_Base::SetTodaysTempCategory(m_TemperatureCategory);
	// Calculate the number of eggs laid today
	CalculateDailyEggProduction(airtemp);
	// Calculated the DayDegrees for the different stages today
	for (int stg = 0; stg <= m_BeetleLarvalStagesNum + 1; ++stg) { // +1 for pupa
		double temp_added_today = 0.0;
		if (a_usehourly) {
			// Need to use hourly temperatures
			double atempsum = 0;
			for (int hour = 0; hour < 24; hour++)
			{
				double atemp = m_TheLandscape->SupplySoilTempHour(hour);
				atempsum += atemp;
				if (atemp > m_DevelConst1[stg]){
					if(atemp > cfg_BeetleDevelopmentMaximum.value()[stg]){
						atemp = cfg_BeetleDevelopmentMaximum.value()[stg];
					}
					temp_added_today += atemp - m_DevelConst1[stg];
				} 
			}
			temp_added_today /= 24.0;
			atemptoday = atempsum / 24.0;
		}
		else {
			if (atemptoday > m_DevelConst1[stg]) temp_added_today = atemptoday - m_DevelConst1[stg];
		}
		if (atemptoday > m_DevelopmentInflectionPoints[stg]) {
			for (int i = 0; i <= a_dayinyear; i++) {
				m_DayDegs[stg][i] += temp_added_today * m_AboveInflectionRates[stg];
			}
		}
		else {
			for (int i = 0; i <= a_dayinyear; i++) {
				m_DayDegs[stg][i] += temp_added_today;
			}
		}
	}
	// Do any extreme temperature mortality
	DoExtremeTempActions(atemptoday);
	// Set any egg mortalities needed today
	DoEggDailyMortalityActions(atemptoday);
	// Set any egg mortalities needed today
	DoLarvalDailyMortalityActions(atemptoday);
}
//----------

void Beetle_Population_Manager::DoBefore() {
	// This replaces the step function for the eggs
	for (int i = 0; i < 365; i++) (*m_EList)[i]->SetStepDone(false);
	for (int i = 0; i < 365; i++) (*m_EList)[i]->Step();
}
//----------

/**
The parent class Probe method needs to be overridden because of the use of
the Egg_List class. Otherwise functionality is the same as parent class.\n
*/
/** \todo \warning The probe function only works for eggs when the whole landscape is used. The rest needs rewriting.*/
unsigned Beetle_Population_Manager::Probe(int a_ListIndex, Probe_Data* a_TheProbe_ptr) {
	// Counts through the list and goes through each area to see if the animal
	// is standing there and if the farm, veg or element conditions are met
	AnimalPosition Sp{};
	unsigned NumberBeetles = 0;

	//lambda function to get the number of beetles using density map
	auto GetNumberBeetles = [&]() {
		int temp_max_x = m_TheLandscape->SupplySimAreaWidth();
		int temp_max_y = m_TheLandscape->SupplySimAreaHeight();

		if (a_TheProbe_ptr->m_NoFarms != 0)
		{
			#ifndef _MSC_VER
			#pragma omp parallel for collapse(2) reduction(+:NumberBeetles)
			#endif
			for(int x = 0; x < temp_max_x; x++){
				for(int y = 0; y < temp_max_y; y++){
					int temp_num = GetDensity(x, y, a_ListIndex);
					if(temp_num <= 0) continue;
					unsigned Farm = m_TheLandscape->SupplyFarmOwner(x, y);
					for (int i = 0; i < a_TheProbe_ptr->m_NoAreas; i++)
					{
						if ((a_TheProbe_ptr->m_FullLandscapeProbe) || (x >= a_TheProbe_ptr->m_Rect[i].m_x1 && y >= a_TheProbe_ptr->m_Rect[i].m_y1 && 
							x <= a_TheProbe_ptr->m_Rect[i].m_x2 && y <= a_TheProbe_ptr->m_Rect[i].m_y2))
							for (int k = 0; k < a_TheProbe_ptr->m_NoFarms; k++)
							{
								if (a_TheProbe_ptr->m_RefFarms[k] == Farm) NumberBeetles+=temp_num; // it is in the square so increment number
							}
					}
				}
			}
			return NumberBeetles;
		}
		else if (a_TheProbe_ptr->m_NoEleTypes != 0)
		{
			#ifndef _MSC_VER
			#pragma omp parallel for collapse(2) reduction(+:NumberBeetles)
			#endif
			for(int x = 0; x < temp_max_x; x++){
				for(int y = 0; y < temp_max_y; y++){
					int temp_num = GetDensity(x, y, a_ListIndex);
					if(temp_num <= 0) continue;
					int Ele_type = m_TheLandscape->SupplyElementType(x, y);
					for (unsigned i = 0; i < a_TheProbe_ptr->m_NoAreas; i++)
					{
						if ((a_TheProbe_ptr->m_FullLandscapeProbe) || (x >= a_TheProbe_ptr->m_Rect[i].m_x1 && y >= a_TheProbe_ptr->m_Rect[i].m_y1 && 
							x <= a_TheProbe_ptr->m_Rect[i].m_x2 && y <= a_TheProbe_ptr->m_Rect[i].m_y2))
							for (unsigned k = 0; k < a_TheProbe_ptr->m_NoEleTypes; k++)
							{
								if (a_TheProbe_ptr->m_RefEle[k] == Ele_type) NumberBeetles+=temp_num;
								// it is in the square so increment number
							}
					}
				}
			}
			return NumberBeetles;
		}
		else if (a_TheProbe_ptr->m_NoVegTypes != 0)
		{
			#ifndef _MSC_VER
			#pragma omp parallel for collapse(2) reduction(+:NumberBeetles)
			#endif
			for(int x = 0; x < temp_max_x; x++){
				for(int y = 0; y < temp_max_y; y++){
					int temp_num = GetDensity(x, y, a_ListIndex);
					if(temp_num <= 0) continue;
					int VegType = m_TheLandscape->SupplyVegType(x, y);
					for (unsigned i = 0; i < a_TheProbe_ptr->m_NoAreas; i++)
					{
						if ((a_TheProbe_ptr->m_FullLandscapeProbe) || (x >= a_TheProbe_ptr->m_Rect[i].m_x1 && y >= a_TheProbe_ptr->m_Rect[i].m_y1 && 
							x <= a_TheProbe_ptr->m_Rect[i].m_x2 && y <= a_TheProbe_ptr->m_Rect[i].m_y2))
						{
							for (unsigned k = 0; k < a_TheProbe_ptr->m_NoVegTypes; k++)
							{
								if (a_TheProbe_ptr->m_RefVeg[k] == VegType) NumberBeetles+=temp_num;
								// it is in the square so increment number
							}
						}
					}
				}
			}
			return NumberBeetles;
		}
		else // both must be zero
		{
			unsigned sz = static_cast<long>(GetPopulationSize(a_ListIndex));

			// It is worth checking whether we have a total dump of all individuals
			// if so don't bother with asking each where it is
			if (a_TheProbe_ptr->m_FullLandscapeProbe){
				NumberBeetles = sz;
			}
			else{// Asking for a subset - need to test them all
				#ifndef _MSC_VER
				#pragma omp parallel for collapse(2) reduction(+:NumberBeetles)
				#endif
				for(int x = 0; x < temp_max_x; x++){
					for(int y = 0; y < temp_max_y; y++){
						int temp_num = GetDensity(x, y, a_ListIndex);
						if(temp_num <= 0) continue;
						for (unsigned i = 0; i < a_TheProbe_ptr->m_NoAreas; i++)
						{
							if (x >= a_TheProbe_ptr->m_Rect[i].m_x1 && y >= a_TheProbe_ptr->m_Rect[i].m_y1 && x <=
								a_TheProbe_ptr->m_Rect[i].m_x2 && y <= a_TheProbe_ptr->m_Rect[i].m_y2)  NumberBeetles+=temp_num;
							// it is in the square so increment number
						}
					}
				}
			}
			return NumberBeetles;
		}
	};

	if (a_ListIndex == 0)
	{
		if(m_EPopSize <= m_TheLandscape->SupplySimArea()){ //loop all the egg listh
			int X;
			int Y;
			int today = m_TheLandscape->SupplyDayInYear();
			// Four possibilities
			// either NoVegTypes or NoElementTypes or NoFarmTypes is >0 or all==0
			if (a_TheProbe_ptr->m_NoFarms != 0)
			{
				#ifndef _MSC_VER
				#pragma omp parallel for reduction(+:NumberBeetles) private(X, Y)
				#endif
				for (int n = 0; n <= today; n++)
				{
					TListOfEggs* temp_egg_point_list = (*m_EList)[n]->GetEggPointList();
					for(int j = 0; j < g_thread_count; j++){
						for(auto it = (*temp_egg_point_list)[j].begin(); it != (*temp_egg_point_list)[j].end(); ++it){
							APoint pt = (*it);
							Y = pt.m_y;
							X = pt.m_x;
							unsigned Farm = m_TheLandscape->SupplyFarmOwner(X, Y);
							for (unsigned i = 0; i < a_TheProbe_ptr->m_NoAreas; i++)
							{
								if ((a_TheProbe_ptr->m_FullLandscapeProbe) || (X >= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_x1) && Y >= static_cast<int>(
										a_TheProbe_ptr->m_Rect[i].m_y1) && X <= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_x2)
									&&
									Y <= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_y2)))
									for (unsigned k = 0; k < a_TheProbe_ptr->m_NoFarms; k++)
									{
										if (a_TheProbe_ptr->m_RefFarms[k] == Farm) NumberBeetles++;
										// it is in the square so increment number
									}
							}
						}
					}
				}
			}
			else if (a_TheProbe_ptr->m_NoEleTypes != 0)
			{
				#ifndef _MSC_VER
				#pragma omp parallel for reduction(+:NumberBeetles) private(X, Y)
				#endif
				for (int n = 0; n <= today; n++)
				{
					TListOfEggs* temp_egg_point_list = (*m_EList)[n]->GetEggPointList();
					for(int j = 0; j < g_thread_count; j++){
						for(auto it = (*temp_egg_point_list)[j].begin(); it != (*temp_egg_point_list)[j].end(); ++it){
							APoint pt = (*it);
							Y = pt.m_y;
							X = pt.m_x;
							int EleType = m_TheLandscape->SupplyElementType(X, Y);
							for (unsigned i = 0; i < a_TheProbe_ptr->m_NoAreas; i++)
							{
								if ((a_TheProbe_ptr->m_FullLandscapeProbe) || (X >= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_x1) && Y >= static_cast<int>(
										a_TheProbe_ptr->m_Rect[i].m_y1) && X <= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_x2))
									&&
									Y <= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_y2))
									for (unsigned k = 0; k < a_TheProbe_ptr->m_NoEleTypes; k++)
									{
										if (a_TheProbe_ptr->m_RefEle[k] == EleType) NumberBeetles++;
										// it is in the square so increment number
									}
							}
						}
					}
				}
			}
			else if (a_TheProbe_ptr->m_NoVegTypes != 0)
			{
				#ifndef _MSC_VER
				#pragma omp parallel for reduction(+:NumberBeetles) private(X, Y)
				#endif
				for (int n = 0; n <= today; n++)
				{
					TListOfEggs* temp_egg_point_list = (*m_EList)[n]->GetEggPointList();
					for(int j = 0; j < g_thread_count; j++){
						for(auto it = (*temp_egg_point_list)[j].begin(); it != (*temp_egg_point_list)[j].end(); ++it){
							APoint pt = (*it);
							Y = pt.m_y;
							X = pt.m_x;
							int VegType = m_TheLandscape->SupplyVegType(X, Y);
							for (unsigned i = 0; i < a_TheProbe_ptr->m_NoAreas; i++)
							{
								if ((a_TheProbe_ptr->m_FullLandscapeProbe) || (X >= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_x1) && Y >= static_cast<int>(
										a_TheProbe_ptr->m_Rect[i].m_y1) && X <= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_x2))
									&&
									Y <= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_y2))
									for (unsigned k = 0; k < a_TheProbe_ptr->m_NoVegTypes; k++)
									{
										if (a_TheProbe_ptr->m_RefVeg[k] == VegType) NumberBeetles++;
										// it is in the square so increment number
									}
							}
						}
					}
				}
			}
			else // both must be zero
			{
				if (a_TheProbe_ptr->m_FullLandscapeProbe) { NumberBeetles = m_EPopSize; return NumberBeetles;}
				#ifndef _MSC_VER
				#pragma omp parallel for reduction(+:NumberBeetles) private(X, Y)
				#endif
				for (int n = 0; n <= today; n++)
				{
					TListOfEggs* temp_egg_point_list = (*m_EList)[n]->GetEggPointList();
					for(int j = 0; j < g_thread_count; j++){
						for(auto it = (*temp_egg_point_list)[j].begin(); it != (*temp_egg_point_list)[j].end(); ++it){
							APoint pt = (*it);
							Y = pt.m_y;
							X = pt.m_x;
							for (unsigned i = 0; i < a_TheProbe_ptr->m_NoAreas; i++)
							{
								if ((a_TheProbe_ptr->m_FullLandscapeProbe) || (X >= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_x1) && Y >= static_cast<int>(
										a_TheProbe_ptr->m_Rect[i].m_y1) && X <= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_x2))
									&&
									Y <= static_cast<int>(a_TheProbe_ptr->m_Rect[i].m_y2)) NumberBeetles++;
								// it is in the square so increment number
							}
						}
					}
				}
			}
		
		}
		else{//the population is too large, so use the density map
			GetNumberBeetles();
		}
	}
	else
	{
		int total_number = GetLiveArraySize(a_ListIndex);
		if(total_number <= m_TheLandscape->SupplySimArea()){
			NumberBeetles = Population_Manager::Probe(a_ListIndex, a_TheProbe_ptr);
		}
		else{//the population is too large, so use the density map
			GetNumberBeetles();
		}
	}
	return NumberBeetles;
}
//----------

/**
A spatial output. This dumps the x,y co-ordinates for all adults to a text file.\n
*/
void Beetle_Population_Manager::TheRipleysOutputProbe(ofstream* a_prb) {
	const auto totalF = GetLiveArraySize(bob_Adult);
	const int w = m_TheLandscape->SupplySimAreaWidth();
	const int h = m_TheLandscape->SupplySimAreaWidth();
	*a_prb << 0 << ' ' << w << ' ' << 0 << ' ' << h << ' ' << totalF << endl;
	for (unsigned j = 0; j < totalF; j++)
	{
		const TAnimal* a_an_ptr = SupplyAnimalPtr(bob_Adult, j);
		if (a_an_ptr->GetCurrentStateNo() != -1)
		{
			*a_prb << a_an_ptr->Supply_m_Location_x() << '\t' << a_an_ptr->Supply_m_Location_y() << endl;
		}
	}
	(*a_prb).flush();
}
//----------

/**
Another spatial output method. This time with extra information over and above the x,y, coord found in the Ripley Probe.\n
*/
void Beetle_Population_Manager::TheReallyBigOutputProbe() {
	const auto totalF = GetLiveArraySize(bob_Adult);
	int x, y;
	const int w = m_TheLandscape->SupplySimAreaWidth();
	const int h = m_TheLandscape->SupplySimAreaWidth();
	*ReallyBigOutputPrb << 0 << ' ' << w << ' ' << 0 << ' ' << h << ' ' << totalF << endl;
	for (unsigned j = 0; j < totalF; j++) //adult females
	{
		if (SupplyAnimalPtr(bob_Adult, j)->GetCurrentStateNo() != -1)
		{	
			TAnimal* a_an_ptr = SupplyAnimalPtr(bob_Adult, j);
			x=a_an_ptr->Supply_m_Location_x();
			y=a_an_ptr->Supply_m_Location_y();
			*ReallyBigOutputPrb << x << '\t' << y << '\t' << m_TheLandscape->SupplyPolyRef(x, y) << endl;
		}
	}
	ReallyBigOutputPrb->flush();
}
//----------

void Beetle_Population_Manager::TheAOROutputProbe() { m_AOR_Probe->DoBeetleProbe(bob_Adult, this); }
//----------

void Beetle_Population_Manager::OpenTheAOROutputProbe(const string& a_AORFilename) {
	m_AORProbeFileName = a_AORFilename;
	m_AOR_Probe = new AOR_Probe(this, m_TheLandscape, a_AORFilename);
}
//----------

void Beetle_Population_Manager::DoBeetleActiveProbe(const int a_lifestage) {
	ofstream outfile;
	const int year = m_TheLandscape->SupplyYearNumber();
	const int today = m_TheLandscape->SupplyDayInYear();
	int Actives = 0;
	int oldbeetlesA = 0;
	int oldbeetlesT = 0;
	if ((year == 1) && (today == 0))
	{
		outfile.open(cfg_BeetleActivityCountFile.value());
		outfile << "Year" << '\t' << "Day" << '\t' << "Total Beetles" << '\t' << "Total Old Adult Beetles" << '\t' << "Total No.YoungBeetles" << '\t' << "ActiveCount" << '\t' << "Active Old Adult Beetles" << '\t' << "Active No.YoungBeetles" << '\t' << "Eggs Today";
		for (int l=0; l<m_BeetleLarvalStagesNum; l++)
		{
			outfile << '\t' << "Larva"<<l;
		}
		outfile << '\t' << "Pupa Today" << '\t' << "Adults Today" << endl;
	}
	else 	outfile.open(cfg_BeetleActivityCountFile.value(), std::ios_base::app);
	int temp_num_thread = g_thread_count;
	int size2 = m_LiveArraySize[a_lifestage];
	for (int t=0; t<temp_num_thread; t++)
	{
		for(auto it = TheSubArrays[a_lifestage][t]->begin(); it != TheSubArrays[a_lifestage][t]->end(); ++it)
		{
			if((*it)->GetCurrentStateNo() >= 0)
			{
				bool old = ((*it)->SupplyAge() > 150);
				if ((*it)->WhatState() == int(tobs_Foraging)) {
					Actives++; // Count actives
					if (old) oldbeetlesA++;
				}
				if (old) oldbeetlesT++;
			}
		}
	}
	outfile << year << '\t' << today << '\t' << size2  << '\t' << oldbeetlesT << '\t' << size2- oldbeetlesT << '\t' << Actives << '\t' <<oldbeetlesA << '\t' << Actives - oldbeetlesA << '\t' << m_StageProductionProduction[0];
	for (int l = 0; l < m_BeetleLarvalStagesNum; l++)
	{
		outfile << '\t' << m_StageProductionProduction[l+1];
	}
	outfile << '\t' << m_StageProductionProduction[m_BeetleLarvalStagesNum + 1] << '\t' << m_StageProductionProduction[m_BeetleLarvalStagesNum + 2] << endl;
	outfile.close();
}

/**
	This method simply alters populations on 1st January - either by increasing or decreasing them. Increases are by
	'cloning', decrease by pro-rata mortality. The effect is under the control of configuration variables cfg_pm_eventfrequency
	and cfg_pm_eventsize.\n
*/
void Beetle_Population_Manager::Catastrophe() {
	int year = m_TheLandscape->SupplyYearNumber();
	if (year < cfg_CatastropheEventStartYear.value()) return;

	// First do we have the right day?
	const int today = m_TheLandscape->SupplyDayInYear();
	if (today != 1) return;
	// First do we have the right year?
	year = m_TheLandscape->SupplyYearNumber() - cfg_CatastropheEventStartYear.value();
	if (year % cfg_PmEventfrequency.value() != 0) return;

	Beetle_Adult* BA;
	// G_RNG_MODE 1: each adult's draw is keyed by the adult and the day, not by its place in the lists, and its copies are
	// its children (see CatastropheDraw). Mode 0: g_random_fnc(100) per list position, as before.
	const bool keyed = g_get_rng_mode_fnc() == 1;
	// Now if the % decrease is higher or lower than 100 we need to do different things
	int esize = cfg_PmEventsize.value();
	if (esize < 100)
	{
		const auto size2 = GetLiveArraySize(bob_Adult);
		for (unsigned j = 0; j < size2; j++)
		{
			if ((keyed ? CatastropheDraw(SupplyAnimalPtr(bob_Adult, j)) : g_random_fnc(100)) > esize)
			{
				// This is rightmost ugly! But I cannot find any nice way to cast an
				BA = dynamic_cast<Beetle_Adult*>(SupplyAnimalPtr(bob_Adult, j));
				BA->KillAndRemoveFromMap(); // Kill it
			}
		}
	}
	else if (esize > 100)
	{
		// This also requires a copy method in the target animals
		// esize also needs translating  120 = 20%, 200 = 100%
		if (esize < 200)
		{
			esize -= 100;
			const auto size2 = GetLiveArraySize(bob_Adult);
			for (unsigned j = 0; j < size2; j++)
			{
				if ((keyed ? CatastropheDraw(SupplyAnimalPtr(bob_Adult, j)) : g_random_fnc(100)) < esize)
				{
					BA = dynamic_cast<Beetle_Adult*>(SupplyAnimalPtr(bob_Adult, j));
					RngAgentScope copy_scope(BA->RngState()); // mode 1: the copy is BA's child (mode 0: no effect)
					BA->CopyMyself(bob_Adult); // Duplicate it
				}
			}
		}
		else
		{
			esize -= 100;
			esize /= 100; // this will throw away fractional parts so will get 1, 2, 3  from 200, 350 400
			const auto size2 = GetLiveArraySize(bob_Adult);
			for (unsigned j = 0; j < size2; j++)
			{
				for (int e = 0; e < esize; e++)
				{
					BA = dynamic_cast<Beetle_Adult*>(SupplyAnimalPtr(bob_Adult, j));
					RngAgentScope copy_scope(BA->RngState()); // mode 1: the copy is BA's child (mode 0: no effect)
					BA->CopyMyself(bob_Adult); // Duplicate it
				}
			}
		}
	}
	else return; // No change so do nothing
}
//----------

/**
 * \brief G_RNG_MODE 1: the catastrophe's number in [0, 100) for one adult, keyed by the adult's identity and the day.
 *
 * Catastrophe() and Catastrophe2() run in manager code outside any step and take the adults by their position in the
 * per-thread lists, so the global-stream draw an adult got depended on the list order and on the thread count. This
 * draw does not, and it leaves the adult's own stream alone. Used only in G_RNG_MODE 1.
 */
int Beetle_Population_Manager::CatastropheDraw(TAnimal* a_adult) {
	return KeyedStream(RngDomain::AnimalDraw, a_adult->GetRngId(), g_rng_step_fnc(), 0x43415441u).below(100); // "CATA"
}
//----------

void Beetle_Population_Manager::Catastrophe2() {
	// First do we have the right day?
	const int today = m_TheLandscape->SupplyDayInYear();
	if (today != cfg_PmEventday.value()) return;
	// First do we have the right year?
	const int year = m_TheLandscape->SupplyYearNumber();
	if (year < cfg_CatastropheEventStartYear.value()) return;
	if (year % cfg_PmEventfrequency.value() != 0) return;

	// Now if the % decrease is higher or lower than 100 we need to do different things
	const int esize = cfg_PmEventsize.value();
	const bool keyed = g_get_rng_mode_fnc() == 1; // G_RNG_MODE 1: keyed per adult and day, as in Catastrophe()
	if (esize < 100)
	{
		const auto size2 = GetLiveArraySize(bob_Adult);
		for (unsigned j = 0; j < size2; j++)
		{
			if ((keyed ? CatastropheDraw(SupplyAnimalPtr(bob_Adult, j)) : g_random_fnc(100)) >= esize)
			{
				// This is rightmost ugly! But I cannot find any nice way to cast an
				const auto BA = dynamic_cast<Beetle_Adult*>(SupplyAnimalPtr(bob_Adult, j));
				if (BA->SupplyPolygonType() != tole_Field) BA->KillAndRemoveFromMap(); // Kill it
			}
		}
	}
	else return; // No change so do nothing
}
//----------
void Beetle_Population_Manager::DoLast() {
#ifdef CATASTROPHE2
	Catastrophe2();
#else
        Catastrophe(); // This method must be overridden in descendent classes
#endif
	// Store the current population sizes
	int today = m_TheLandscape->SupplyDayInYear();
	m_EPopSize = 0;
	for (int i = 0; i <= today; i++) { m_EPopSize += SupplyDailyEggPopSize(i); }
}
//----------
void Beetle_Population_Manager::SupplyEggLocXY(const unsigned a_day, const int a_j, int& a_x, int& a_y) const {
	(*m_EList)[a_day]->Supply_m_Location(a_j, a_x, a_y);
}
//----------

inline bool Beetle_Population_Manager::IsStartHabitatAux(const TTypesOfLandscapeElement tole) const {
	if (m_BeetleStartHabitats.find(tole) != m_BeetleStartHabitats.end()) return true;
	return false;
}
//----------
unsigned Beetle_Population_Manager::GetPopulationSize(const int poptype) {
	if (poptype == 0) { return SupplyEggPopSize(); }
	return GetLiveArraySize(poptype);
}
//----------
#ifdef __BEETLEPESTICIDE1
void Beetle_Population_Manager::PestMortLocOutputError() {
	cout << "Cannot open output file for Beetle pesticide location output " << "Bem_PesticideLocationMort.txt" << endl;
	char ch;
	cin >> ch;
	exit(1);
}

//----------

void Beetle_Population_Manager::PestMortLocOutputOpen() {
	ofstream ofile("Bem_PesticideLocationMort.txt", ios::out);
	if (!ofile.is_open()) PestMortLocOutputError();
	ofile << "Year" << '\t' << "inCrop" << '\t' << "inField" << '\t' << "offField" << endl;
	ofile.close();
}
//----------

void Beetle_Population_Manager::PestMortLocOutput() {
	ofstream ofile("Bem_PesticideLocationMort.txt", ios::app);
	if (!ofile.is_open()) PestMortLocOutputError();
	ofile << m_TheLandscape->SupplyYearNumber() - 1 << '\t' << m_InCropNo << '\t' << m_InFieldNo << '\t' << m_OffFieldNo
		<< endl;
	ofile.close();
	m_InCropNo = 0;
	m_InFieldNo = 0;
	m_OffFieldNo = 0;
}
//----------
#endif

// ------------------------------------------------------------------------------------------
// PESTICIDE HANDLING CODE 
// ------------------------------------------------------------------------------------------
void Beetle_Adult::InternalPesticideHandlingAndResponse() {
	/**
	* If the body burden exceeds the trigger then an effect is tested for and implemented depending on the pesticide type.
	*/
	// Test against the threshold level for adult to determine if an effect needs to be tested for
	if (m_BodyBurden > m_BeetleAdultPppThreshold)
	{
		// We are above the PPP body burden threshold, so make a test for effect
		switch (m_OurLandscape->SupplyPesticideType())
		{
		case ttop_NoPesticide:
		case ttop_ReproductiveEffects: // Reproductive effects
			// TODO
			break;
		case ttop_AcuteEffects: // Acute mortality
		case ttop_AcuteEffectsDoseResponse: // Acute mortality
			if (g_rand_uni_fnc() < m_BeetleAdultPppEffectProb) { KillAndRemoveFromMap(); }
			break;
		case ttop_AcuteDelayedEffects:
			if (g_rand_uni_fnc() < m_BeetleAdultPppEffectProb * m_BodyBurden)
			{
				m_CurrentPppEffectProb = m_BeetleAdultPppEffectProbDecay;
			}
			break;
		case ttop_MultipleEffects:
			break;
		default:
			g_msg->Warn(
				"Unknown pesticide type used in Beetle_Adult::InternalPesticideHandlingAndResponse() pesticide code ",
				m_OurLandscape->SupplyPesticideType());
			exit(47);
		}
	}
}
//----------

void Beetle_Pupae::InternalPesticideHandlingAndResponse() {
	/**
	* If the body burden exceeds the trigger then an effect is tested for and implemented depending on the pesticide type.
	*/
	// Test against the threshold level for pupae to determine if an effect needs to be tested for
	if (m_BodyBurden > m_BeetlePPPPThreshold)
	{
		// We are above the PPP body burden threshold, so make a test for effect
		switch (m_OurLandscape->SupplyPesticideType())
		{
		case ttop_NoPesticide:
		case ttop_ReproductiveEffects: // Reproductive effects
			// TODO
			break;
		case ttop_AcuteEffects: // Acute mortality
		case ttop_AcuteEffectsDoseResponse: // Acute mortality
			if (g_rand_uni_fnc() < m_BeetlePPPPEffectProb) { KillAndRemoveFromMap(); }
			break;
		case ttop_AcuteDelayedEffects:
			if (g_rand_uni_fnc() < m_BeetlePPPPEffectProb * m_BodyBurden)
			{
				m_CurrentPppEffectProb = m_BeetlePPPPEffectProbDecay;
			}
			break;
		case ttop_MultipleEffects:
			break;
		default:
			g_msg->Warn(
				"Unknown pesticide type used in Beetle_Adult::InternalPesticideHandlingAndResponse() pesticide code ",
				m_OurLandscape->SupplyPesticideType());
			exit(47);
		}
	}
}
//----------

void Beetle_Larvae::InternalPesticideHandlingAndResponse() {
	/**
	* If the body burden exceeds the trigger then an effect is tested for and implemented depending on the pesticide type.
	*/
	// Test against the threshold level for larvae to determine if an effect needs to be tested for
	if (m_BodyBurden > m_BeetleLPPPThreshold)
	{
		// We are above the PPP body burden threshold, so make a test for effect
		switch (m_OurLandscape->SupplyPesticideType())
		{
		case ttop_NoPesticide:
		case ttop_ReproductiveEffects: // Reproductive effects
			// TODO
			break;
		case ttop_AcuteEffects: // Acute mortality
		case ttop_AcuteEffectsDoseResponse: // Acute mortality
			if (g_rand_uni_fnc() < m_BeetleLPPPEffectProb) { KillAndRemoveFromMap(); }
			break;
		case ttop_AcuteDelayedEffects:
			if (g_rand_uni_fnc() < m_BeetleLPPPEffectProb * m_BodyBurden)
			{
				m_CurrentPppEffectProb = m_BeetleLPPPEffectProbDecay;
			}
			break;
		case ttop_MultipleEffects:
			break;
		default:
			g_msg->Warn(
				"Unknown pesticide type used in Beetle_Adult::InternalPesticideHandlingAndResponse() pesticide code ",
				m_OurLandscape->SupplyPesticideType());
			exit(47);
		}
	}
}
//----------

void Beetle_Egg_List::InternalPesticideHandlingAndResponse() {
	/**
	* If the body burden exceeds the trigger then an effect is tested for and implemented depending on the pesticide type.
	*/
	// Test against the threshold level for larvae to determine if an effect needs to be tested for
	if (m_BodyBurden > m_BeetleEPPPThreshold)
	{
		// We are above the PPP body burden threshold, so make a test for effect
		switch (m_OurLandscape->SupplyPesticideType())
		{
		case ttop_NoPesticide:
		case ttop_ReproductiveEffects: // Reproductive effects
			// TODO
			break;
		case ttop_AcuteEffects: // Acute mortality
		case ttop_AcuteEffectsDoseResponse: // Acute mortality
			if (g_rand_uni_fnc() < m_BeetleEPPPEffectProb) { KillAndRemoveFromMap(); }
			break;
		case ttop_AcuteDelayedEffects:
			if (g_rand_uni_fnc() < m_BeetleEPPPEffectProb * m_BodyBurden)
			{
				m_CurrentPppEffectProb = m_BeetleEPPPEffectProbDecay;
			}
			break;
		case ttop_MultipleEffects:
			break;
		default:
			g_msg->Warn(
				"Unknown pesticide type used in Beetle_Adult::InternalPesticideHandlingAndResponse() pesticide code ",
				m_OurLandscape->SupplyPesticideType());
			exit(47);
		}
	}
}
//----------
