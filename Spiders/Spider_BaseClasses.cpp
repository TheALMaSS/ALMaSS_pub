/**
 * @file Spider_BaseClasses.cpp
 * @brief Implementation of the generic spider base classes
 *
 * @details
 * Implements the species-independent mechanics declared in
 * Spider_BaseClasses.h: the daily behavioural state machines for
 * Spider_Egg, Spider_Juvenile, and Spider_Female; dispersal (ballooning
 * and walking) movement and mortality; density-dependent mortality checks;
 * food-quality assessment; egg-sac hatching and production; and the
 * Spider_Population_Manager constructor, which sets up the shared position
 * maps, state-name table, and ballooning-hours lookup used by every spider
 * species built on this framework.
 *
 * @see Spider_BaseClasses.h for class declarations and member documentation
 * @see Spider_toletov.h/.cpp for the landscape classification functions
 * called from AssessHabitat/CheckToleTovIndex/Balloon/Walk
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
// Version of 7th January 2020

#include <iostream>
#include <fstream>
#include "../Landscape/ls.h"
#include "../BatchALMaSS/MovementMap.h"
#include "../BatchALMaSS/PopulationManager.h"
#include "../BatchALMaSS/PositionMap.h"
#include "../Spiders/Spider_BaseClasses.h"
#include "../Spiders/Spider_toletov.h"


/** @brief Insect biomass threshold (g/m2 equivalent) below which food quality is sfq_None regardless of habitat rating */
static CfgFloat cfg_NoFoodLevel("SPID_NOFOODLEVEL", CFG_CUSTOM, 1.25); //1.25 because that will give low food after harvest, but no food after ploughing
/** @brief Insect biomass threshold below which food quality is sfq_Poor rather than sfq_Ok */
static CfgFloat cfg_LowFoodLevel("SPID_LOWFOODLEVEL", CFG_CUSTOM, 10.58);
/** @brief Insect biomass threshold above which food quality is upgraded to sfq_Best */
static CfgFloat cfg_HighFoodLevel("SPID_HIGHFOODLEVEL", CFG_CUSTOM, 18.515);

/** @brief Local-density radius (cells) used for density-dependent ballooning-arrival mortality */
static CfgInt cfg_BalDensityDepMortConst("SPID_BALDENSITYDEPMORTCONST", CFG_CUSTOM, 1); //  Was 5
/** @brief Local-density radius (cells) used for density-dependent walking-arrival mortality */
static CfgInt cfg_WalDensityDepMortConst("SPID_WALDENSITYDEPMORTCONST", CFG_CUSTOM, 1); //  Was 5
/** @brief Additional stochastic mortality probability (per 10000) applied to juveniles/females in sfq_Poor habitat, representing intraspecific competition */
static CfgInt cfg_ExtraCompetionMortality("SPID_EXTRACOMPETITIONMORTALITY", CFG_CUSTOM, 10); // was 10

/** \brief the daily egg elimination rate for pesticides */
static CfgFloat cfg_SpiderEggPPPElimiationRate("SPID_EGGPPPELIMIATIONRATE", CFG_CUSTOM, 0.0, 0.0, 1.0);
/** \brief PPP effects threshold */
static CfgFloat cfg_SpiderEggPPPThreshold("SPID_EGGPPPTHRESHOLD", CFG_CUSTOM, 99999.9, 0.0, 100000);
/** \brief Effect probability on threshold excedence */
static CfgFloat cfg_SpiderEggPPPEffectProb("SPID_EGGPPPEFFECTPROB", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief the daily juvenile elimination rate for pesticides */
static CfgFloat cfg_SpiderJuvPPPElimiationRate("SPID_JUVPPPELIMIATIONRATE", CFG_CUSTOM, 0.0, 0.0, 1.0);
/** \brief PPP effects threshold */
static CfgFloat cfg_SpiderJuvPPPThreshold("SPID_JUVPPPTHRESHOLD", CFG_CUSTOM, 99999.9, 0.0, 100000);
/** \brief Effect probability on threshold excedence */
static CfgFloat cfg_SpiderJuvPPPEffectProb("SPID_JUVPPPEFFECTPROB", CFG_CUSTOM, 0, 0.0, 1.0);
/** \brief the daily adult elimination rate for pesticides */
static CfgFloat cfg_SpiderAdultPPPElimiationRate("SPID_ADPPPELIMIATIONRATE", CFG_CUSTOM, 0.0, 0.0, 1.0);
/** \brief PPP effects threshold */
static CfgFloat cfg_SpiderAdultPPPThreshold("SPID_ADPPPTHRESHOLD", CFG_CUSTOM, 99999.9, 0.0, 100000);
/** \brief Effect probability on threshold excedence */
static CfgFloat cfg_SpiderAdultPPPEffectProb("SPID_ADPPPEFFECTPROB", CFG_CUSTOM, 0, 0.0, 1.0);

/**
 * @brief Cumulative ballooning-distance-frequency lookup (per 10000), indexed 0-30
 * @details Read by Spider_Population_Manager::Init() to build the 10000-entry
 * m_DispersalDistances table used by Spider_Juvenile::Balloon(): a uniform
 * random draw 0-99 is mapped through m_DispDistances[i]/10000ths of
 * individuals falling at or below distance-category i, giving a realistic
 * heavy-tailed ballooning distance distribution.
 */
std::array<int,31> Spider_Population_Manager::m_DispDistances =
{
    3,   11,   29,   71,  136,  235,  405,  673, 1054, 1567,
 2185, 2906, 3748, 4693, 5528, 6423, 7226, 7926, 8543, 8990,
 9360, 9614, 9782, 9882, 9950, 9979, 9991, 9997, 9999, 9999,
 10000
};

/** @brief Weekly-resolution mean daylight ballooning hours across the year (52 values), expanded to a daily 52*7 table in the Spider_Population_Manager constructor */
const double BallooningHours[52] = {
3.67,3.77,3.92,4.08,4.30,4.52,4.77,5.00,5.27,5.53,5.78,6.05,6.32,6.57,6.83,7.08,
7.33,7.58,7.80,8.03,8.22,8.40,8.53,8.62,8.67,8.67,8.60,8.52,8.37,8.20,8.02,7.78,
7.55,7.32,7.07,6.82,6.55,6.32,6.05,5.78,5.53,5.27,5.03,4.78,4.53,4.32,4.12,3.93,
3.77,3.67,3.62,3.60
};

//**per** changed to match fec. paper
int DroughtMort[8] = { 0,0,10,20,40,60,80,100 }; // **per** drought mortality lines

// Initialise any static member attributes (these will normally be parameters specific to species)
int Spider_Base::m_DenDependenceConst0 = 0;        // Initialize static variable
int Spider_Base::m_SimW = 0;                       // Initialize static variable
int Spider_Base::m_SimH = 0;                       // Initialize static variable
int Spider_Egg::m_DailyEggMortConst = 0;           // Initialize static variable
int Spider_Egg::m_HatDensityDepMortConst = 0;      // Initialize static variable
double Spider_Egg::m_EggDevelConst = 0;            // Initialize static variable
double Spider_Juvenile::m_JuvDevelConst = 0;       // Initialize static variable
int Spider_Juvenile::m_JuvDensityDepMortConst = 0; // Initialize static variable
std::array<int, 40> Spider_Juvenile::m_DispersalChance = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 }; // Initialize static array variable
double Spider_Female::m_EggProducConst = 0;        // Initialize static variable
int Spider_Female::m_Max_Egg_Production = 0;       // Initialize static variable
int Spider_Female::m_DailyFemaleMort = 0;          // Initialize static variable

//---------------------------------------------------------------------------------------------------------------------------------------
//-----------------------------------------START class Spider_Base-----------------------------------------------------------------------
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Delegates to the species-specific spider_tole_egss_position_valid() (see Spider_toletov.h) */
bool Spider_Base::EggPosValid(unsigned a_x, unsigned a_y)
{
    return spider_tole_egss_position_valid(m_OurLandscape, a_x, a_y);
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Density-dependent hatching mortality test for a candidate spiderling location
 * @param a_x, a_y Candidate location (clamped to landscape bounds internally)
 * @param a_range Half-width (cells) of the square neighbourhood to sum position-map occupancy over
 * @return true if the summed occupancy in the (2*a_range)-wide square around
 * (a_x,a_y) exceeds m_DenDependenceConst0 (density-dependent death); false otherwise
 * @details Called from Spider_Egg::Hatch() for each candidate hatchling
 * location before it is accepted, preventing hatchling clustering beyond
 * the species' density-dependence threshold.
 */
bool Spider_Base::HatchDensityMort(int a_x, int a_y, int a_range) {
    int x1, y1, x2, y2;
    // Define extent
    x1 = a_x - a_range;
    y1 = a_y - a_range;
    //range=range<<1;
    x2 = a_x + a_range;
    y2 = a_y + a_range;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > m_SimW) x2 = m_SimW;
    if (y2 > m_SimH) y2 = m_SimH;
    int sum = 0;
    for (int i = x1; i < x2; i++) {
        for (int j = y1; j < y2; j++) {
            sum += CheckPosMap(i, j);
        }
    }
    if (sum > m_DenDependenceConst0) {
        return true; // Den Dep Killed it
    }
    return false; // all OK
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Constructor; delegates all state initialisation to Init() */
Spider_Base::Spider_Base(int x, int y, Landscape* L, Spider_Population_Manager* p_spMan) : TAnimal(x, y) {
    Init(p_spMan);
}

/** @brief Reinitialises a reused (object-pooled) instance at a new location */
void Spider_Base::ReInit(int x, int y, Landscape* L, Spider_Population_Manager* p_spMan) {
    ReinitialiseObject(x, y);
    Init(p_spMan);
}

/** @brief Shared initialisation: resets age/state/pesticide accumulator and records the owning population manager */
void Spider_Base::Init(Spider_Population_Manager* p_spMan) {
    m_CurrentSpState = TTypesOfSpiderState::tosps_Initiation;
    m_AgeDegrees = 0;
    m_Age = 0;
    m_OurPopulationManager = p_spMan;
    m_pesticide_accum = 0.0;
    m_sludge_dose.Reset();
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Reads the position-map value at (x,y) via the life-stage-specific m_OurPosMap */
inline int Spider_Base::CheckPosMap(unsigned x, unsigned y) {
    return m_OurPosMap->GetMapValue(x, y);
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Returns whether any occupied cell exists within range of (x,y) on this life stage's position map */
inline bool Spider_Base::GetPosMapPositive(unsigned x, unsigned y, unsigned range) {
    return m_OurPosMap->GetMapPositive(x, y, range);
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Returns the count of occupied cells within range of (x,y) on this life stage's position map */
inline int Spider_Base::GetPosMapDensity(unsigned x, unsigned y, unsigned range) {
    return m_OurPosMap->GetMapDensity(x, y, range);
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Clears the position-map entry at (x,y) for this life stage (called on death, dispersal, or maturation) */
inline void Spider_Base::ClearPosMap(unsigned x, unsigned y) {
    return m_OurPosMap->ClearMapValue(x, y);
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Marks (x,y) as occupied on this life stage's position map */
inline void Spider_Base::SetPosMap(unsigned x, unsigned y) {
    m_OurPosMap->SetMapValue(x, y);
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief End-of-step pesticide body-burden update for adult females
 * @details Compiled only when __SPIDER_PESTICIDE is defined. Applies daily
 * elimination (cfg_SpiderAdultPPPElimiationRate), adds today's pesticide
 * exposure at the current location, and, once the accumulated burden
 * exceeds cfg_SpiderAdultPPPThreshold, tests a fixed daily kill probability
 * (cfg_SpiderAdultPPPEffectProb) each day until death occurs. This is
 * explicitly noted as arbitrary/simplified pesticide-effect code, not a
 * validated toxicokinetic model.
 */
void Spider_Female::EndStep() {
        // Arbitrary pesticide influence code.
#ifdef __SPIDER_PESTICIDE
    m_pesticide_accum *= cfg_SpiderAdultPPPElimiationRate.value();
    // Pick up the pesticide to add to the body burden
    m_pesticide_accum += m_OurLandscape->SupplyPesticideTotal(m_Location_x, m_Location_y);
    if (m_pesticide_accum > cfg_SpiderAdultPPPThreshold.value())
    {
        // Kill the spider following a fixed probability of death. The test is taken each day until it dies.
        if (g_rand_uni_fnc() < cfg_SpiderAdultPPPEffectProb.value()) { m_CurrentSpState = tosps_Dying; }
    }
#endif
    PreyLinkEndStep(2); // 2 = female
}

/** @brief End-of-step pesticide body-burden update for juveniles; see Spider_Female::EndStep for the mechanism (juvenile-specific parameters) */
void Spider_Juvenile::EndStep() {
    // Arbitrary pesticide influence code.
#ifdef __SPIDER_PESTICIDE
    m_pesticide_accum *= cfg_SpiderJuvPPPElimiationRate.value();
    // Pick up the pesticide to add to the body burden
    m_pesticide_accum += m_OurLandscape->SupplyPesticideTotal(m_Location_x, m_Location_y);
    if (m_pesticide_accum > cfg_SpiderJuvPPPThreshold.value())
    {
        // Kill the spider following a fixed probability of death. The test is taken each day until it dies.
        if (g_rand_uni_fnc() < cfg_SpiderJuvPPPEffectProb.value()) { m_CurrentSpState = tosps_Dying; }
    }
#endif
    PreyLinkEndStep(1); // 1 = juvenile
}

/**
 * @brief Collembola prey link, end of day: dietary sludge dose (sludge build) and the daily
 * prey-link output (a_stage: 1 juvenile, 2 female). Does nothing unless this spider is a link predator (Erigone) and the link is on.
 */
void Spider_Juvenile::PreyLinkEndStep(int a_stage) {
    const int pred = PreyLinkPredator();
    if (pred == CollembolaPreyLink::pred_none || !CollembolaPreyLink::IsOn()) return;
#ifdef __SEWAGE_SLUDGE
    CollembolaPreyLink::UpdateDietDose(pred, m_sludge_dose, m_Location_x, m_Location_y);
    if (CollembolaPreyLink::DoseKills(pred, stox_Erigone, m_sludge_dose)) {
        m_CurrentSpState = tosps_Dying;
        return;
    }
#endif
    CollembolaPreyLink::Record(pred, a_stage, m_OurLandscape, m_Location_x, m_Location_y,
        CollembolaPreyLink::FoodFactor(pred, m_Location_x, m_Location_y), m_sludge_dose);
}

/** @brief End-of-step pesticide body-burden update for egg sacs; see Spider_Female::EndStep for the mechanism (egg-specific parameters) */
void Spider_Egg::EndStep() {
    // Arbitrary pesticide influence code.
#ifdef __SPIDER_PESTICIDE
    m_pesticide_accum *= cfg_SpiderEggPPPElimiationRate.value();
    // Pick up the pesticide to add to the body burden
    m_pesticide_accum += m_OurLandscape->SupplyPesticideTotal(m_Location_x, m_Location_y);
    if (m_pesticide_accum > cfg_SpiderEggPPPThreshold.value())
    {
        // Kill the spider following a fixed probability of death. The test is taken each day until it dies.
        if (g_rand_uni_fnc() < cfg_SpiderEggPPPEffectProb.value()) { m_CurrentSpState = tosps_Dying; }
    }
#endif
}



//---------------------------------------------------------------------------------------------------------------------------------------
//----------------------------------------- START class Spider_Egg-----------------------------------------------------------------------
//---------------------------------------------------------------------------------------------------------------------------------------
/** @brief Constructor; records lay date, clutch size, and attaches the egg position map */
Spider_Egg::Spider_Egg(int x, int y, Landscape* L, Spider_Population_Manager* SpPM, int Eggs) :  Spider_Base(x, y, L, SpPM) {
    m_DateLaid = L->SupplyDayInYear();
    m_NoEggs = Eggs;
    m_OurPosMap = SpPM->m_EggPosMap;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Reinitialises a reused egg-sac object at a new location with a new clutch */
void Spider_Egg::ReInit(int x, int y, Landscape* L, Spider_Population_Manager* SpPM, int Eggs) {
    Spider_Base::ReInit(x, y, L, SpPM);
    m_DateLaid = L->SupplyDayInYear();
    m_NoEggs = Eggs;
    m_OurPopulationManager = SpPM;
    m_OurPosMap = SpPM->m_EggPosMap;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief BeginStep: checks for farm management events affecting this egg sac */
void Spider_Egg::BeginStep() {
    CheckManagement();
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Egg-sac daily behavioural state machine
 * @details Initiation -> Develop (accumulate day-degrees, possibly die or
 * hatch, see st_Develop) -> Hatch (create juveniles, see st_Hatch) or
 * Dying (remove from position map, see st_Die) -> Destroy (object removed).
 * Exits the program via Warn()/exit(1) on an unrecognised state, since a
 * missing case would otherwise leave the egg sac silently stuck.
 */
void Spider_Egg::Step() {
    if (m_StepDone || m_CurrentStateNo == -1) return;
#ifdef __CJTDebug_5
    if (IsAlive() != 0x0DEADC0DE) DEADCODEError();
#endif
    switch (m_CurrentSpState) {
    case tosps_Initiation: // Initial
        m_CurrentSpState = tosps_Develop;
        break;
    case tosps_Develop:
        m_CurrentSpState = st_Develop();
        break;
    case tosps_Hatch:
        st_Hatch();
        m_StepDone = true;
        break;

    case tosps_Dying:
        st_Die();
        m_StepDone = true;
        break;
    case tosps_Destroy:
        // Only used when an object is deleted effectively without passing through dying, e.g. egg object on hatch
        m_StepDone = true;
        break;
    default:
        m_OurLandscape->Warn("Spider Egg - unknown state", NULL);
        exit(1);
    }
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Removes the egg sac's entry from the egg position map on death */
void Spider_Egg::st_Die() {
    m_OurPopulationManager->m_EggPosMap->ClearMapValue(m_Location_x, m_Location_y);
    m_CurrentStateNo = -1;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Triggers spiderling creation (Hatch()) and marks the egg-sac object for destruction */
void Spider_Egg::st_Hatch() {
    Hatch(m_OurPopulationManager->GetEggSacSpread(), m_OurPopulationManager->GetDoubleEggSacSpread(), m_NoEggs, m_HatDensityDepMortConst);
    m_OurPopulationManager->m_EggPosMap->ClearMapValue(m_Location_x, m_Location_y);
    m_CurrentSpState = tosps_Destroy; //Destroys object
    m_CurrentStateNo = -1;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Daily egg-sac development: background mortality then day-degree threshold check
 * @return tosps_Dying on stochastic mortality; tosps_Hatch once accumulated
 * day-degrees (looked up for this egg sac's lay-date) exceed
 * m_EggDevelConst; tosps_Develop otherwise (continue accumulating)
 */
TTypesOfSpiderState Spider_Egg::st_Develop() {
    //if (random(10000) < cfg_Erig_DailyEggMort.value()) return tosps_Dying; // stochastic mortality go to die
    if (g_random_fnc(10000) < m_DailyEggMortConst) return tosps_Dying; // stochastic mortality go to die
    if (m_OurPopulationManager->GetEggDevelDegrees(m_DateLaid) > m_EggDevelConst) {
        //m_OurPopulation->WriteToTestFile(2, m_OurLandscape->SupplyDayInYear());
        return tosps_Hatch; // go to hatch
    }
    else
    {
        m_StepDone = true;
        return tosps_Develop; // carry on developing
    }
}
//---------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Creates up to a_noeggs juvenile spiderlings around the egg sac's location
 * @param a_eggsackspread Maximum spread distance (m) from the egg sac (species OEgg/EGG_SAC_SPREAD parameter)
 * @param a_doubleeggsacspread 2 x a_eggsackspread, used to size the random offset range
 * @param a_noeggs Number of eggs to attempt to hatch
 * @param a_range Density-dependence test radius (species HatDensityDepMortConst parameter)
 * @details Clamps the egg sac's own location away from the landscape edge
 * (mx/my) so that random offsets never need to wrap around, then makes up
 * to 500 attempts to place each spiderling at a random offset within the
 * spread radius, subject to: the candidate location being a legal egg
 * position (EggPosValid), not already occupied on the juvenile position
 * map, and passing the density-dependent hatching mortality test
 * (HatchDensityMort). Successfully placed spiderlings are created via
 * Spider_Population_Manager::CreateObjects(tspi_Spiderling, ...); those
 * that fail the density test still count toward a_noeggs (i.e. are
 * "used up" as density-dependent mortality) but are not created.
 */
void Spider_Egg::Hatch(int a_eggsackspread, unsigned a_doubleeggsacspread, unsigned a_noeggs, unsigned a_range)
{
    // Intially spreads the spiders over a EggSacSpread x EggSacSpread area
    // so as to minimise local density dependence

    unsigned Eggs = 0;
    struct_Spider* SS;
    SS = new struct_Spider;
    SS->L = m_OurLandscape;
    SS->SpPM = m_OurPopulationManager;
    // do this to avoid testing from wrap around
    // - always moves co-ords away from edge
    int mx = m_Location_x;
    int my = m_Location_y;
    if (mx < a_eggsackspread) mx = a_eggsackspread;
    if (my < a_eggsackspread) my = a_eggsackspread;
    if (mx + a_eggsackspread >= m_SimW)  mx = m_SimW - (a_eggsackspread + 1);
    if (my + a_eggsackspread >= m_SimH)  my = m_SimH - (a_eggsackspread + 1);
    int tx, ty;
    int tries = 0;
    while ((Eggs < a_noeggs) & (tries < 500)) {
        tries++;
        tx = mx + g_random_fnc(a_doubleeggsacspread) - a_eggsackspread;
        ty = my + g_random_fnc(a_doubleeggsacspread) - a_eggsackspread;
        if (EggPosValid(tx, ty))
        {
            // Must write to the position map
            if (m_OurPopulationManager->m_JuvPosMap->GetMapValue(tx, ty) == 0) {
                if (!HatchDensityMort(tx, ty, a_range)) {
                    m_OurPopulationManager->m_JuvPosMap->SetMapValue(tx, ty); // This one needs specifically to access a position map that is not m_OurPosMap
                    SS->x = tx;
                    SS->y = ty;
                    m_OurPopulationManager->CreateObjects(tspi_Spiderling, this, SS, 1);
                }
                Eggs++;
            }
        }

    }
    delete SS;
}
//---------------------------------------------------------------------------------------------------------------------------------------


//---------------------------------------------------------------------------------------------------------------------------------------
//---------------------------------------START class Spider_Juvenile --------------------------------------------------------------------
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Constructor; attaches the juvenile position map and randomises initial movement direction */
Spider_Juvenile::Spider_Juvenile(int x, int y, Landscape* L, Spider_Population_Manager* SpPM) : Spider_Base(x, y, L, SpPM)
{
    m_AgeDegrees = 0;
    m_Age = 0;
    m_OurPopulationManager = SpPM;
    m_OurPosMap = SpPM->m_JuvPosMap;
    m_BadHabitatDays = 0;
    m_MyDirection = (char)g_random_fnc(8);
    m_MustBalloon = false;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Reinitialises a reused juvenile object at a new location */
void Spider_Juvenile::ReInit(int x, int y, Landscape* L, Spider_Population_Manager* p_SpPM)
{
    Spider_Base::ReInit(x, y, L, p_SpPM);
    m_AgeDegrees = 0;
    m_Age = 0;
    m_OurPopulationManager = p_SpPM;
    m_OurPosMap = p_SpPM->m_JuvPosMap;
}
//---------------------------------------------------------------------------------------------------------------------------------------


/**
 * @brief BeginStep: applies drought and management checks, then a one-off day-7 settling mortality test
 * @details On exactly the 7th day of life, tests whether the local
 * juvenile-position-map neighbourhood (radius m_JuvDensityDepMortConst,
 * clamped to landscape bounds) has any occupied cell; if so, the juvenile
 * dies immediately (density-dependent settling mortality, representing
 * competition/cannibalism risk among newly dispersed spiderlings sharing a
 * patch). Otherwise clears then resets its own position-map entry as
 * normal.
 */
void Spider_Juvenile::BeginStep() {
#ifdef __CJTDebug_5
    if (IsAlive() != 0x0DEADC0DE) DEADCODEError();
#endif
    CalcDrought();
    CheckManagement(); // This can lead to death, or movement or no change
    // CJT 31-01-2007 if ( ( m_Age++ > 6 ) && ( m_Age < 10 ) ) {
    if (m_Age++ == 7) {
        ClearPosMap(m_Location_x, m_Location_y);
        // Seventh day of life so check for density dependent dispersal mortaltity
        unsigned int range = m_JuvDensityDepMortConst;
        // NB these two must be signed!
        int x1 = m_Location_x - range;
        int y1 = m_Location_y - range;
        int y2 = m_Location_y + range;
        if (y2 > m_SimH) range -= (++y2 - m_SimH);
        if (x1 < 0) x1 = 0;
        if (y1 < 0) y1 = 0;
        range = (range << 1); // *2
        if (GetPosMapPositive(x1, y1, range)) {
            m_CurrentStateNo = -1; // Die
            m_StepDone = true;
#ifdef __SpidDebug
            m_OurPopulationManager->RecordJDeath();
#endif
            return;
        }
    }
    SetPosMap(m_Location_x, m_Location_y);
}
//---------------------------------------------------------------------------------------------------------------------------------------


/**
 * @brief Juvenile daily behavioural state machine
 * @details Initiation -> Develop (day-degree accumulation and food-quality
 * lookup, see st_Develop) -> AssessHabitat (habitat suitability check, see
 * st_AssessHabitat/AssessHabitat) -> Move (dispatches to JBalloon or JWalk
 * depending on today's weather, see GetWalking()) -> JBalloon/JWalk
 * (dispersal attempt, see st_Balloon/st_Walk) -> Mature (metamorphosis to
 * adult female, see Maturation) or Dying (removal). Exits via Warn()/exit(1)
 * on an unrecognised state.
 */
void Spider_Juvenile::Step() {
    if (m_StepDone || m_CurrentStateNo == -1) return;
#ifdef __CJTDebug_5
    if (IsAlive() != 0x0DEADC0DE) DEADCODEError();
#endif
    switch (m_CurrentSpState) {
    case tosps_Initiation: // Initial
        m_CurrentSpState = tosps_Develop;
        break;

    case tosps_Develop:
        // The last thing done each time step
        // next behaviour is either death, maturation, assess habitat or move
        m_CurrentSpState = st_Develop();
        m_StepDone = true;
        break;

    case tosps_AssessHabitat:
        // Is the first thing a spider does if not moving or dying or maturing
        // Results in either death or development or movment
        m_CurrentSpState = st_AssessHabitat();
        break;

    case tosps_Move:
        // Just a switch which determines whether to balloon or walk
        if (!m_OurPopulationManager->GetWalking()) m_CurrentSpState = tosps_JBalloon; else
            m_CurrentSpState = tosps_JWalk;
        break;

    case tosps_JBalloon:
        m_CurrentSpState = st_Balloon();
        break;

    case tosps_JWalk:
        // Results in either death or to Develop
        m_CurrentSpState = st_Walk();
        break;

    case tosps_Mature:
        Maturation();
        m_OurPosMap->ClearMapValue(m_Location_x, m_Location_y);
        m_CurrentStateNo = -1;
        m_StepDone = true;
        break;

    case tosps_Dying:
        m_OurPosMap->ClearMapValue(m_Location_x, m_Location_y);
        m_CurrentStateNo = -1;
        m_StepDone = true;
#ifdef __SpidDebug
        m_OurPopulationManager->RecordJDeath();
#endif
        break;

    default:
        m_OurLandscape->Warn("Spider Juvenile - unknown state", "");
        exit(1);
    }
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Daily juvenile development: baseline mortality, food-scaled day-degree accumulation, maturation/dispersal decision
 * @return tosps_Dying on stochastic mortality; tosps_Mature once
 * accumulated day-degrees exceed m_JuvDevelConst; otherwise tosps_Develop
 * (m_CurrentSpState may additionally be set to tosps_Move as a side effect
 * if a stochastic dispersal draw succeeds)
 * @details Food quality (AssessFood()) gates development: sfq_None adds a
 * bad-habitat day with no development; sfq_Poor/Ok/Best each add the
 * correspondingly-scaled day-degree contribution from the population
 * manager and reset the bad-habitat-day counter. If development has not
 * reached the maturation threshold, a dispersal draw is made using
 * m_DispersalChance[m_BadHabitatDays] (rising with consecutive bad-habitat
 * days, see Spider_Juvenile::m_DispersalChance).
 */
TTypesOfSpiderState  Spider_Juvenile::st_Develop() {
    if (g_rand_uni_fnc() < m_OurPopulationManager->GetJuvMort()) {
#ifdef __SpidDebug
        m_OurPopulationManager->RecordDeath(6);
#endif
    return TTypesOfSpiderState::tosps_Dying;
}
    // Collembola prey link: scales the day-degree step continuously (exactly 1 when off)
    const double ff = CollembolaPreyLink::FoodFactor(PreyLinkPredator(), m_Location_x, m_Location_y);
    switch (AssessFood()) {
    case sfq_None: // No Food
      // No development
        AddToBadHabitatDays();
        break;
        // Not much food
    case sfq_Poor:
        m_AgeDegrees += m_OurPopulationManager->GetJuvDegrees_poor() * ff;
        m_BadHabitatDays = 0;
        break;
    case sfq_Ok:
        m_AgeDegrees += m_OurPopulationManager->GetJuvDegrees_intermediate() * ff;
        m_BadHabitatDays = 0;
        break;
    case sfq_Best: // Lots of food
        m_AgeDegrees += m_OurPopulationManager->GetJuvDegrees_good() * ff;
        m_BadHabitatDays = 0;
        break;
    }
    if (m_AgeDegrees > m_JuvDevelConst) {
        return TTypesOfSpiderState::tosps_Mature; // go to mature
    }
    else
    {
        if (g_random_fnc(100) < (m_DispersalChance[m_BadHabitatDays])) {
            m_CurrentSpState = tosps_Move;
        }
    }
    return TTypesOfSpiderState::tosps_Develop; // carry on developing
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Metamorphoses a juvenile into an adult female at a nearby unoccupied, maturation-valid location
 * @details Searches outward within a 5x5-cell window to the north-west of
 * the juvenile's current location (see the b/a offset loop) for the first
 * cell that is both maturation-valid (spider_tole_juvenile_maturation_valid)
 * and unoccupied on the adult position map, then creates the new adult
 * female there via CreateObjects(tspi_Female, ...). If no such cell is
 * found within the search window, no adult is created (the juvenile is
 * still removed from the simulation by the caller in Step()).
 */
void Spider_Juvenile::Maturation() {
    bool done = false;
    struct_Spider* aps;
    aps = new struct_Spider;
    aps->SpPM = m_OurPopulationManager;
    aps->L = m_OurLandscape;
    int x_ex, y_ex, tx, ty;
    if (m_Location_x < 5) x_ex = m_Location_x; else x_ex = 5;
    if (m_Location_y < 5) y_ex = m_Location_y; else y_ex = 5;
    for (int a = 0; a < y_ex; a++) {
        for (int b = 0; b < x_ex; b++) {
            tx = m_Location_x - b;
            ty = m_Location_y - a;

            if (spider_tole_juvenile_maturation_valid(m_OurLandscape, tx, ty))
            {
                // Must write to the position map
                if (m_OurPopulationManager->m_AdultPosMap->GetMapValue(tx, ty) == 0) 
                {
                    m_OurPopulationManager->m_AdultPosMap->SetMapValue(tx, ty);
                    aps->x = tx;
                    aps->y = ty;
                    m_OurPopulationManager->CreateObjects(tspi_Female, this, aps, 1);
                    done = true;
#ifdef __SpidDebug
                    m_OurPopulationManager->RecordMature();
#endif
                }
            }
            
            if (done == true) break;
        }
        if (done == true) break;
    }
    delete aps;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Ballooning-dispersal behavioural state
 * @return Always tosps_Develop (the outcome of the attempt is recorded via
 * m_CurrentSpState/m_MustBalloon side effects rather than the return value)
 * @details Clears the juvenile's old position-map entry, then dispatches
 * to Balloon(): result 0 (died in flight or on arrival) sets
 * tosps_Dying; result 1 (weather unsuitable, stayed put) sets
 * tosps_Develop; result 2 (successfully moved) clears m_MustBalloon. The
 * position map is re-set at the (possibly new) location in all cases.
 */
TTypesOfSpiderState Spider_Juvenile::st_Balloon()
{
    // Results in either death or to Develop
    // First clear the old position
    ClearPosMap(m_Location_x, m_Location_y);
    switch (Balloon()) {
    case 0:
#ifdef __SpidDebug
        m_OurPopulationManager->RecordDeath(7);
#endif
        m_CurrentSpState = tosps_Dying;
        break;
    case 1: // Could not move to a new place
        m_CurrentSpState = tosps_Develop;
        break;
    case 2: // Moved to a new place
        m_MustBalloon = false;
        break;
    }
    m_OurPosMap->SetMapValue(m_Location_x, m_Location_y);
    return tosps_Develop;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Walking-dispersal behavioural state
 * @return tosps_Dying if Walk() returns 0 (died on arrival); tosps_Develop otherwise
 * @details Clears the old position-map entry before attempting the walk
 * and re-sets it at the resulting location if the juvenile survived
 * (whether or not it actually moved).
 */
TTypesOfSpiderState Spider_Juvenile::st_Walk()
{
    m_OurPosMap->ClearMapValue(m_Location_x, m_Location_y);
    switch (Walk()) {
    case 0:
        m_StepDone = true;
#ifdef __SpidDebug
        m_OurPopulationManager->RecordDeath(8);
#endif
        return tosps_Dying;
        break;
    case 1: //Could not move
    case 2: // Moved to a new place
        m_OurPosMap->SetMapValue(m_Location_x, m_Location_y);
        break;
    }
    return tosps_Develop;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Optional end-of-season cull for under-developed juveniles
 * @details If a juvenile's accumulated day-degrees are below 75% of the
 * maturation threshold (m_JuvDevelConst) when this is called (typically
 * near year-end by the population manager), the juvenile is killed. This
 * represents the reduced overwinter survival prospects of individuals that
 * are developmentally far from maturity as winter approaches; whether/when
 * to call this method is a population-manager (species-level) decision.
 */
void Spider_Juvenile::SpecialWinterMort() {
    if ((m_AgeDegrees) < (m_JuvDevelConst * 0.75)) {
#ifdef __SpidDebug
        m_OurPopulationManager->RecordDeath(9);
#endif
        m_CurrentSpState = tosps_Dying;
    }
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Combines habitat-based food quality with local insect biomass into a final SpiderFoodQuality
 * @return sfq_None if the habitat quality is below sfq_Poor, or if the
 * (habitat-scaled) insect biomass is below cfg_NoFoodLevel; sfq_Poor if
 * below cfg_LowFoodLevel; sfq_Best if above cfg_HighFoodLevel; sfq_Ok
 * otherwise
 * @details Insect biomass at the current location is scaled down for
 * habitats rated below sfq_Best by CheckToleTovIndex() (25% of raw biomass
 * if habitat is below sfq_Ok, 50% if below sfq_Best), reflecting that
 * habitat structure affects realised prey availability/accessibility, not
 * just raw insect abundance.
 */
SpiderFoodQuality Spider_Juvenile::AssessFood() {
	const SpiderFoodQuality sfq = CheckToleTovIndex();
    double insects = m_OurLandscape->SupplyInsects(m_Location_x, m_Location_y);
    if (sfq < sfq_Poor) return sfq_None;
    if (sfq < sfq_Ok) insects *= 0.25;
    if (sfq < sfq_Best) insects *= 0.50;
    if (insects < cfg_NoFoodLevel.value()) return sfq_None;
    if (insects < cfg_LowFoodLevel.value()) return sfq_Poor;
    if (insects > cfg_HighFoodLevel.value()) return sfq_Best;
    return sfq_Ok;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Stochastic ballooning-arrival mortality, scaled linearly with distance travelled (m_BallooningMortalityPerMeter) */
bool Spider_Juvenile::BallooningMortality(int dist) {
    //Mortality related directly to distance travelled
    if (g_random_fnc(100) < dist * m_OurPopulationManager->GetBallooningMortalityPerMeter()) {

       return true;
    }
    return false;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Attempts a ballooning dispersal event for today
 * @return 1 if today's ballooning time is zero (no attempt made, "carry on");
 * otherwise the result of BalloonTo() (0 = died, 1 = could not move, 2 = moved)
 * @details If ballooning is possible today (GetBTimeToday() > 0), draws a
 * dispersal distance from the population manager's cumulative distance
 * table scaled by today's ballooning duration, tests distance-dependent
 * mortality (BallooningMortality), and if the individual survives, moves it
 * in today's wind direction (BalloonTo).
 */
int Spider_Juvenile::Balloon() {
    if (m_OurPopulationManager->GetBTimeToday() > 0) {
        // can disperse
        // Step 3 Mortality
        int Distance = (int)(m_OurPopulationManager->GetDispDist(g_random_fnc(100)) * m_OurPopulationManager->GetBTimeToday());
        if (BallooningMortality(Distance)) {
            return 0; // Signal to die
        }
        // Step 4 where to go to
        int Direction = m_OurPopulationManager->GetWindDirection();
        return BalloonTo(Direction, Distance); // 0-2 Die, Balloon, Stay
    }
    /* } */
    return 1; // carry on
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Attempts a one-metre walking dispersal step for today
 * @return 1 if walking is not currently viable (below minimum walking
 * temperature) or no dispersal draw succeeds ("carry on"); otherwise the
 * result of WalkTo() (0 = died, 1 = could not move, 2 = moved)
 * @details Gated on GetMinWalkTemp(); if walking conditions are met, draws
 * a dispersal decision using m_DispersalChance[m_BadHabitatDays] and, if
 * successful, moves one metre in the juvenile's fixed personal direction
 * (m_MyDirection).
 */
int Spider_Juvenile::Walk() {
    if (m_OurPopulationManager->GetMinWalkTemp()) {
        // Step 1 should I disperse?
        if (g_random_fnc(100) < (m_DispersalChance[m_BadHabitatDays])) {
            // Want to disperse
            // Step 2 where to go to
            int Direction = m_MyDirection & -1;
            return WalkTo(Direction);
        }
    }
    return 1; // carry on
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Base-class habitat/food-quality lookup via the species movemap, with chameleon resolution
 * @return The SpiderFoodQuality at the current location
 * @details Reads the pre-calculated species MovementMapUnsigned value for
 * speed; if that value is sfq_Chameleon (crop-dependent arable land), falls
 * through to the live crop-type lookup spider_toc_index(). Species classes
 * (e.g. Oedothorax_Juvenile) override this method entirely with their own
 * habitat classification rather than calling this base implementation,
 * since each species has its own MovementMapUnsigned built from its own
 * spider_tole_movemap_init_*() function.
 */
SpiderFoodQuality Spider_Juvenile::CheckToleTovIndex() {

    // Alternative version to see if we can increase speed using a movementmap
    const auto mmapval = (SpiderFoodQuality)m_OurPopulationManager->m_MoveMap->GetMapValue(m_Location_x, m_Location_y);
    if (mmapval == sfq_Chameleon) {

        return (spider_toc_index(m_OurLandscape, m_Location_x, m_Location_y));
        
    }
    return mmapval;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Evaluates current-location habitat suitability and decides residency, development, dispersal, or death
 * @return tosps_Dying (sfq_Lethal location), tosps_Move (sfq_None location,
 * or forced by m_MustBalloon, or humidity failure with ballooning weather
 * available), or tosps_Develop (habitat adequate, or poor habitat but
 * ballooning weather unavailable so the individual stays and accrues a bad
 * habitat day)
 * @details If m_MustBalloon was already set (e.g. by a farm-management
 * event), forces an immediate move regardless of habitat quality.
 * Otherwise queries CheckToleTovIndex() and branches: sfq_Poor applies an
 * extra stochastic competition-mortality test (cfg_ExtraCompetionMortality)
 * before deciding whether to stay or attempt dispersal; sfq_Ok/sfq_Best
 * additionally check humidity (CheckHumidity(), currently a stub always
 * returning true - see the @todo in Spider_BaseClasses.h) and treat
 * insufficient humidity similarly to poor habitat. Exits via Warn()/exit(1)
 * on an unrecognised SpiderFoodQuality value.
 */
TTypesOfSpiderState Spider_Juvenile::AssessHabitat() {
    if (m_MustBalloon) {
        m_MustBalloon = true;
        return m_CurrentSpState = tosps_Move;
    }
    SpiderFoodQuality result = CheckToleTovIndex();
    switch (result) {
    case sfq_Lethal:
#ifdef __SpidDebug
        m_OurPopulationManager->RecordDeath(5);
#endif
        return tosps_Dying; // Code for dying
    case sfq_None:
        m_MustBalloon = true;
        return tosps_Move;
    case sfq_Poor:
        // Extra Mortality for competition sake
        if (g_random_fnc(10000) < cfg_ExtraCompetionMortality.value())
        {
#ifdef __SpidDebug
            m_OurPopulationManager->RecordDeath(4);
#endif
            return tosps_Dying;
        }
        if (m_OurPopulationManager->IsBallooningWeather()) return tosps_Move; // try to balloon 
        else
        {
            AddToBadHabitatDays();
            return tosps_Develop;
        }
    case sfq_Ok:
    case sfq_Best:
        if (!m_OurPopulationManager->CheckHumidity(m_Location_x, m_Location_y)) {
            // Is too dry
            if (m_OurPopulationManager->IsBallooningWeather()) return tosps_Move; // try to balloon
            AddToBadHabitatDays();
            return tosps_Develop;
        }
        return tosps_Develop;

    default:
        m_OurLandscape->Warn("AssessHabitat - Bad return code", NULL);
        exit(1);
    }
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Moves the individual 'distance' metres in one of 8 compass 'direction's, with landscape wraparound
 * @param direction 0=N, 1=NE, 2=E, 3=SE, 4=S, 5=SW, 6=W, 7=NW
 * @param distance Distance to move (metres); clamped to less than the
 * landscape width to avoid wrapping around more than once
 * @return 0 if the destination is lethal (e.g. open water) or fails
 * density-dependent arrival mortality; 2 otherwise (successful move)
 * @details Updates the guard-map bookkeeping used for thread-safe parallel
 * execution (UpdateGuardMap) after moving, then tests destination
 * lethality (spider_tole_lethal) and local density-dependent arrival
 * mortality (using cfg_BalDensityDepMortConst as the neighbourhood radius)
 * before confirming the move.
 * @note This method's return contract (0/2, never 1) differs from
 * WalkTo()'s (0/1/2); Balloon() only ever forwards this 0/2 result.
 */
int Spider_Juvenile::BalloonTo(int direction, int distance) {
    // moves the spider 'distance' metres in 'direction' direction
    // returns 2 if the new location is not lethal otherwise returns 0
      // For small landscapes ballooning round the world and back can be a problem
      // First clears its positions since it might try to count itself
    if (distance >= m_SimW) distance -= m_SimW;
    //
    switch (direction) {
    case 0: // North
        m_Location_y -= distance;
        if (m_Location_y < 0) m_Location_y += m_SimH;
        break;
    case 1: // NE
        m_Location_x += distance;
        m_Location_y -= distance;
        if (m_Location_y < 0) m_Location_y += m_SimH;
        if (m_Location_x >= m_SimW)  m_Location_x -= m_SimW;
        break;
    case 2: // E
        m_Location_x += distance;
        if (m_Location_x >= m_SimW) m_Location_x -= m_SimW;
        break;
    case 3: // SE
        m_Location_x += distance;
        m_Location_y += distance;
        if (m_Location_x >= m_SimW) m_Location_x -= m_SimW;
        if (m_Location_y >= m_SimH) m_Location_y -= m_SimH;
        break;
    case 4: // S
        m_Location_y += distance;
        if (m_Location_y >= m_SimH) m_Location_y -= m_SimH;
        break;
    case 5: // SW
        m_Location_x -= distance;
        m_Location_y += distance;
        if (m_Location_x < 0) m_Location_x += m_SimW;
        if (m_Location_y >= m_SimH) m_Location_y -= m_SimH;
        break;
    case 6: // W
        m_Location_x -= distance;
        if (m_Location_x < 0) m_Location_x += m_SimW;
        break;
    case 7: // NW
        m_Location_x -= distance;
        m_Location_y -= distance;
        if (m_Location_x < 0) m_Location_x += m_SimW;
        if (m_Location_y < 0) m_Location_y += m_SimH;
        break;
    }

    m_OurPopulationManager->UpdateGuardMap(m_Location_x, m_Location_y, m_guard_cell_x, m_guard_cell_y);
    
    // Now find out if the habitat is lethal
    if (spider_tole_lethal( m_OurLandscape, m_Location_x, m_Location_y))
    {
        return 0; //Die
    }

    unsigned int range = cfg_BalDensityDepMortConst.value();
    // NB these two must be signed!
    int x1 = m_Location_x - range;
    int y1 = m_Location_y - range;
    int y2 = m_Location_y + range;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (y2 >= m_SimH) range -= (++y2 - m_SimH);
    range = (range << 1); // *2
    if (GetPosMapPositive(x1, y1, range)) return 0;
    return 2;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Moves the individual one metre in one of 8 compass 'direction's, with landscape wraparound
 * @param direction 0=N, 1=NE, 2=E, 3=SE, 4=S, 5=SW, 6=W, 7=NW
 * @return 0 if the move succeeds but local density-dependence kills the
 * individual on arrival; 1 if the destination is lethal (no move made);
 * 2 if the move succeeds and the individual survives
 * @details Computes the candidate destination without committing to it,
 * tests destination lethality (spider_tole_lethal) first (returning 1,
 * "could not move", without applying the density test if lethal), then
 * applies local density-dependent mortality (cfg_WalDensityDepMortConst
 * radius) before committing the new location and guard-map update.
 * @note Unlike BalloonTo(), a lethal destination here returns 1 ("stayed
 * put") rather than 0 ("died") - walking individuals simply decline to
 * step into lethal cells rather than being harmed by attempting to.
 */
int Spider_Juvenile::WalkTo(int direction) {
    // moves the spider 1 metre in 'direction' direction
    // returns 2 if the new location is OK otherwise returns 0 for death or 1 for no move
    int tx = m_Location_x;
    int ty = m_Location_y;
    switch (direction) {
    case 0: // North
        ty -= 1;
        if (ty < 0) ty += m_SimH;
        break;
    case 1: // NE
        tx += 1;
        ty -= 1;
        if (ty < 0) ty += m_SimH;
        if (tx >= m_SimW) tx -= m_SimW;
        break;
    case 2: // E
        tx += 1;
        if (tx >= m_SimW) tx -= m_SimW;
        break;
    case 3: // SE
        tx += 1;
        ty += 1;
        if (tx >= m_SimW) tx -= m_SimW;
        if (ty >= m_SimH) ty -= m_SimH;
        break;
    case 4: // S
        ty += 1;
        if (ty >= m_SimH) ty -= m_SimH;
        break;
    case 5: // SW
        tx -= 1;
        ty += 1;
        if (tx < 0) tx += m_SimW;
        if (ty >= m_SimH) ty -= m_SimH;
        break;
    case 6: // W
        tx -= 1;
        if (tx < 0) tx += m_SimW;
        break;
    case 7: // NW
        tx -= 1;
        ty -= 1;
        if (tx < 0) tx += m_SimW;
        if (ty < 0) ty += m_SimH;
        break;
    }
    // Now find out if the habitat is lethal
    TTypesOfLandscapeElement ele = m_OurLandscape->SupplyElementType(tx, ty);
    int sum = 0;
    
    if (spider_tole_lethal(m_OurLandscape, tx, ty))
    {
        return 1;
    }
    else
    {
        int x1, y1, x2, y2;
        // Define extent
        x1 = m_Location_x - cfg_WalDensityDepMortConst.value();
        x2 = m_Location_x + cfg_WalDensityDepMortConst.value();
        y1 = m_Location_y - cfg_WalDensityDepMortConst.value();
        y2 = m_Location_y + cfg_WalDensityDepMortConst.value();
        if (x1 < 0) x1 = 0;
        if (y1 < 0) y1 = 0;
        if (x2 > m_SimW) x2 = m_SimW;
        if (y2 > m_SimH) y2 = m_SimH;
        for (int i = x1; i < x2; i++) {
            for (int j = y1; j < y2; j++) {
                //if position not empty die (density dependence)
                sum += CheckPosMap(i, j);
            }
        }
        if (sum > m_DenDependenceConst0) return 0; //die
    }

    m_Location_x = tx;
    m_Location_y = ty;
    m_OurPopulationManager->UpdateGuardMap(m_Location_x, m_Location_y, m_guard_cell_x, m_guard_cell_y);
    return 2; // Moved OK
}
//---------------------------------------------------------------------------------------------------------------------------------------


//---------------------------------------------------------------------------------------------------------------------------------------
//---------------------------------------START class Spider_Female ----------------------------------------------------------------------
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Constructor; initialises reproductive state to zero and attaches the adult position map */
Spider_Female::Spider_Female(int x, int y, Landscape* L, Spider_Population_Manager* SpPM) : Spider_Juvenile(x, y, L, SpPM) {
    m_EggSacDegrees = 0;
    m_lifespan = 0;
    m_EggsProduced = 0;
    m_OurPosMap = SpPM->m_AdultPosMap;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Reinitialises a reused adult female object at a new location, resetting reproductive state */
void Spider_Female::ReInit(int x, int y, Landscape* L, Spider_Population_Manager* EPM) {
    Spider_Juvenile::ReInit(x, y, L, EPM);
    m_EggSacDegrees = 0;
    m_lifespan = 0;
    m_EggsProduced = 0;
    m_OurPosMap = EPM->m_AdultPosMap;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Walking-dispersal state for adult females; identical mechanism to Spider_Juvenile::st_Walk but returns to tosps_Reproduce rather than tosps_Develop on survival */
TTypesOfSpiderState Spider_Female::st_Walk()
{
    m_OurPosMap->ClearMapValue(m_Location_x, m_Location_y);
    switch (Walk()) {
    case 0:
        m_StepDone = true;
        return tosps_Dying;
        break;
    case 1: //Could not move
    case 2: // Moved to a new place
        m_OurPosMap->SetMapValue(m_Location_x, m_Location_y);
        break;
    }
    return  tosps_Reproduce;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/** @brief Ballooning-dispersal state for adult females; identical mechanism to Spider_Juvenile::st_Balloon but returns to tosps_Reproduce rather than tosps_Develop */
TTypesOfSpiderState Spider_Female::st_Balloon()
{
    // First clear the old position
    m_OurPosMap->ClearMapValue(m_Location_x, m_Location_y);
    switch (Balloon()) {
    case 0: // killed
        m_StepDone = true;
        return tosps_Dying;
        break;
    case 1: //Could not move
        break;
    case 2: // Moved to a new place
        m_MustBalloon = false;
        break;
    }
    m_OurPosMap->SetMapValue(m_Location_x, m_Location_y);
    return tosps_Reproduce;
}
//---------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief BeginStep: enforces the fixed maximum lifespan and daily background mortality, otherwise applies drought/management checks
 * @details Females are removed unconditionally at 365 days of adult life
 * (m_lifespan), independent of any species-specific mortality; below that
 * age a stochastic daily mortality test (m_DailyFemaleMort) is applied
 * first, and only if the female survives both checks are CalcDrought() and
 * CheckManagement() invoked for the day.
 */
void Spider_Female::BeginStep() {
    // Can result in death or movement or no change
    // if we run out of life we die
    m_lifespan++;
    if (m_lifespan == 365) {
        m_OurPosMap->ClearMapValue(m_Location_x, m_Location_y);
        m_CurrentStateNo = -1;
        m_StepDone = true;
    }
    else {
        if (g_random_fnc(10000) < m_DailyFemaleMort) {
            m_OurPosMap->ClearMapValue(m_Location_x, m_Location_y);
            m_CurrentStateNo = -1;
            m_StepDone = true;
        }
        else {
            CalcDrought();
            CheckManagement();
        }
    }
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Adult female daily behavioural state machine
 * @details Initiation -> AssessHabitat (first action each day unless
 * CheckManagement already forced Move) -> Reproduce/Develop (day-degree
 * accumulation toward the next egg sac, see st_Reproduce) -> Move
 * (dispatches to FBalloon or FWalk depending on today's weather) ->
 * FBalloon/FWalk (dispersal attempt) -> Dying (removal). This state
 * machine is noted in the original source as based on the Erigone
 * implementation and may need overriding in descendent classes of other
 * species if their reproductive cycle differs structurally. Exits via
 * Warn()/exit(1) on an unrecognised state.
 */
void Spider_Female::Step() {
    /**
    * This state is based on the Erigone code and may need to be overridden in descendent classes of other species.
    */
    if (m_StepDone || m_CurrentStateNo == -1) return;
    switch (m_CurrentSpState) {
    case tosps_Initiation: // Initial
        m_CurrentSpState = tosps_AssessHabitat;
        m_StepDone = true;
        break;
    case tosps_Develop:
    case tosps_Reproduce:
        // The last thing done each time step
        // results in either death or AssessHabitat
        switch (st_Reproduce()) {
        case 0:
            m_CurrentSpState = tosps_Dying;
            break;
        case 1:
            m_CurrentSpState = tosps_AssessHabitat;
            break;
        }
        m_StepDone = true;
        break;
    case tosps_AssessHabitat:
        // The first thing done each day unless the CheckManagement says Move
        m_CurrentSpState = st_AssessHabitat();
        if (g_random_fnc(100) < (m_DispersalChance[m_BadHabitatDays])) {
            m_CurrentSpState = tosps_Move;
        }
        break;
    case tosps_Move:
        // Just a switch to decide whether to balloon or walk
        // Can arrive here from CheckManagement or AssessHabitat
        if (!m_OurPopulationManager->GetWalking()) m_CurrentSpState = tosps_FBalloon; else
            m_CurrentSpState = tosps_FWalk;
        break;
    case tosps_FBalloon:
        m_CurrentSpState = st_Balloon();
        break;
    case tosps_FWalk:
        m_CurrentSpState = st_Walk();
        break;
    case tosps_Dying:
        m_OurPosMap->ClearMapValue(m_Location_x, m_Location_y);
        m_CurrentStateNo = -1;
        m_StepDone = true;
        break;
    default:
        m_OurLandscape->Warn("Spider_Female - unknown state", "");
        exit(1);
    }
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Daily reproductive development: food-scaled egg-sac day-degree accumulation and production trigger
 * @return 0 if the female should die this step (lifetime egg production
 * cap exceeded after a successful egg-sac production); 1 otherwise
 * @details Mirrors Spider_Juvenile::st_Develop's food-quality gating but
 * accumulates toward m_EggProducConst rather than m_JuvDevelConst. Once
 * the threshold is passed, attempts ProduceEggSac(); on success, resets
 * the day-degree counter and checks the lifetime egg-production cap
 * (m_Max_Egg_Production) - if exceeded, signals death (representing
 * reproductive senescence/exhaustion after the species' maximum lifetime
 * fecundity has been reached).
 */
int Spider_Female::st_Reproduce() {
    //Get EggSac Degrees
    // Collembola prey link: scales the day-degree step continuously (exactly 1 when off)
    const double ff = CollembolaPreyLink::FoodFactor(PreyLinkPredator(), m_Location_x, m_Location_y);
    switch (AssessFood()) {
    case sfq_None:
        AddToBadHabitatDays();
        return 1;
        break;
    case sfq_Poor:
        m_EggSacDegrees += m_OurPopulationManager->GetEggDegreesPoor() * ff;
        m_BadHabitatDays = 0;
        break;
    case sfq_Ok:
        m_EggSacDegrees += m_OurPopulationManager->GetEggDegreesInt() * ff;
        m_BadHabitatDays = 0;
        break;
    case sfq_Best:
        m_EggSacDegrees += m_OurPopulationManager->GetEggDegreesGood() * ff;
        m_BadHabitatDays = 0;
        break;
    }
    if (m_EggSacDegrees > m_EggProducConst) {
        if (ProduceEggSac()) {
            ZeroEggSacDegrees();
            if (m_EggsProduced > m_Max_Egg_Production) {
                return 0; // Die
            }
        }
    }
    return 1;
}
//---------------------------------------------------------------------------------------------------------------------------------------
/**
 * @brief Attempts to lay an egg sac at the female's current location
 * @return true if a new egg-sac object was created; false if clutch size
 * is zero, or if the location is already occupied on the egg position map
 * (maximum local egg density already reached)
 * @details When blocked by existing egg-sac occupancy, the eggs are still
 * counted toward m_EggsProduced ("they are dead but she produced them") -
 * this is noted in-code as a maximum-density-dependence simplification
 * that descendent classes may need to override (e.g. to allow searching
 * for a nearby free cell instead of failing outright).
 */
bool Spider_Female::ProduceEggSac() {
    int NoEggs = CalculateEggsPerEggSac();
    if (NoEggs > 0) {
        if (m_OurPopulationManager->m_EggPosMap->GetMapValue(m_Location_x, m_Location_y)) {
            /**
            *     This version has maximum density dependence and may need to be overridden in descendent classes
            */
            m_EggsProduced += NoEggs; // They are dead but she produced them
            return false;
        }
        else {
            // Collembola prey link: food changes the eggs laid, but the lifetime cap
            // (m_Max_Egg_Production) is counted with the unscaled number, so food changes lifetime
            // fecundity rather than only how soon the cap is reached (diet changed E. atra lifetime
            // egg output ~5-fold, Marcussen et al. 1999). No random draw when the link is off.
            const int pred = PreyLinkPredator();
            int laid = NoEggs;
            if (pred != CollembolaPreyLink::pred_none && CollembolaPreyLink::IsOn()) {
                double f = CollembolaPreyLink::FoodFactor(pred, m_Location_x, m_Location_y);
#ifdef __SEWAGE_SLUDGE
                f *= CollembolaPreyLink::ReproFactor(stox_Erigone, m_sludge_dose); // sludge reproduction effect
#endif
                laid = CollembolaPreyLink::StochasticRound(NoEggs * f);
            }
            if (laid > 0) CreateEggSac(laid); // adds laid to m_EggsProduced
            m_EggsProduced += NoEggs - laid;
            return true;
        }
    }
    return false;
}
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Creates the new egg-sac object and updates population bookkeeping
 * @param a_NoEggs Number of eggs to place in the new sac
 * @details Constructs a struct_Spider describing the sac's location and
 * clutch size, calls CreateObjects(tspi_Egg, ...) to instantiate it, marks
 * the female as needing to disperse (m_MustBalloon = true - "prevents
 * females from producing more than one egg sac in one spot"), updates the
 * lifetime eggs-produced counter, and marks the location on the egg
 * position map.
 */
void Spider_Female::CreateEggSac(int a_NoEggs)
{
    struct_Spider* SS;
    SS = new struct_Spider;
    SS->x = m_Location_x;
    SS->y = m_Location_y;
    SS->L = m_OurLandscape;
    SS->SpPM = m_OurPopulationManager;
    SS->noEggs = a_NoEggs;
    m_OurPopulationManager->CreateObjects(tspi_Egg, this, SS, 1);
    m_MustBalloon = true; //**per** line to prevent females to produce more than one eggsac in one spot
    m_EggsProduced += a_NoEggs;
    m_OurPopulationManager->m_EggPosMap->SetMapValue(m_Location_x, m_Location_y);
    delete SS;
}
//---------------------------------------------------------------------------------------------------------------------------------------

//---------------------------------------------------------------------------------------------------------------------------------------
//---------------------------------------START class Spider_Population_Manager-----------------------------------------------------------
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @brief Constructor
 * @param p_L Pointer to the Landscape object
 * @param N Number of animal lists (typically 3: Egg, Juvenile, Female)
 * @details Enables parallel execution for all spiders (m_is_paralleled),
 * allocates the three shared position maps, sets default list/state names
 * for reporting, configures per-time-step execution order (shuffle for all
 * three lists), zeroes the annual egg day-degree accumulator and expands
 * the 52-week BallooningHours table into a full 52*7-day lookup, defaults
 * dispersal to walking-only, and zeroes reproduction accumulators. Debug
 * builds (__RECORD_RECOVERY_POLYGONS, __SpidDebug) additionally initialise
 * their respective counters/files. Species-specific parameter values
 * (mortality rates, development constants, etc.) are NOT set here - that
 * is the responsibility of the descendent class's own Init() override.
 */
Spider_Population_Manager::Spider_Population_Manager(Landscape* p_L, int N) : Population_Manager(p_L, N)
{

    m_is_paralleled = true; //all spiders are parallelized
    m_AdultPosMap = new SimplePositionMap(m_TheLandscape);
    m_JuvPosMap = new SimplePositionMap(m_TheLandscape);
    m_EggPosMap = new SimplePositionMap(m_TheLandscape);
    // Other variables
    m_MinWalkTemp = false;
    // Load List of Animal Classes
    m_ListNames[0] = "Egg";
    m_ListNames[1] = "Juvenile";
    m_ListNames[2] = "Female";
    m_ListNameLength = 3;

    // Load State Names
    StateNames[tosps_Initiation] = "Initiation";
    // Egg
    StateNames[tosps_Develop] = "Developing";
    StateNames[tosps_Hatch] = "Hatching";
    StateNames[tosps_Dying] = "Dying";
    // Juvenile
    StateNames[tosps_Develop] = "Developing";
    StateNames[tosps_JBalloon] = "Ballooning";
    StateNames[tosps_AssessHabitat] = "AssessHabitat";
    StateNames[tosps_Mature] = "Maturation";
    StateNames[tosps_Dying] = "Dying";
    // Female
    StateNames[tosps_Reproduce] = "Reproduce";
    StateNames[tosps_FBalloon] = "Ballooning";
    StateNames[tosps_Dying] = "Dying";
    // Destroy
    StateNames[tosps_Destroy] = "Destroy";
    // Ensure that spider's execution order is shuffled after each time step
    // or do nothing if that is prefered
    BeforeStepActions[0] = 0; // 0 = Shuffle, 1 = SortX, 2 = SortY, 3 = do nothing
    BeforeStepActions[1] = 0; // 0 = Shuffle, 1 = SortX, 2 = SortY, 3 = do nothing
    BeforeStepActions[2] = 0; // 0 = Shuffle, 1 = SortX, 2 = SortY, 3 = do nothing

    m_BallooningWeather = false;

    // Zero the egg degrees
    for (int i = 0; i < 365; i++) m_EggDegrees[i] = 0;
    // 3. Dispersal Time
    int count = 0;
    for (int i = 0; i < 52; i++)
        for (int j = 0; j < 7; j++)
        {
            BallooningHrs[count++] = BallooningHours[i];
        }
    // Zero the rain counter
    //m_DaysSinceRain = 0;

    // Default set spiders to walking
    m_WalkingOnly = true;
    // Set out value for juv mort
    m_EggProdThresholdPassed = false;
    m_EggProdDDegsPoor = 0;
    m_EggProdDDegsInt = 0;
    m_EggProdDDegsGood = 0;
#ifdef __RECORD_RECOVERY_POLYGONS
    /* Open the output file and append */
    ofstream ofile("RecoveryPolygonsCounter.txt", ios::out);
    ofile << "This file records the number of females in each polygon each day" << endl;
    ofile.close();
    /* Open the polygon recovery file and read in polygons to m_RecoveryPolygons */
    ifstream ifile("RecoveryPolygonsList.txt", ios::in);
    int n;
    ifile >> n;
    m_RecoveryPolygons[0] = n;
    for (int i = 0; i < n; i++) ifile >> m_RecoveryPolygons[1 + i];
    for (int i = 0; i < n; i++) m_RecoveryPolygonsC[1 + i] = 0;
    ifile.close();
#endif
#ifdef __SpidDebug
    for (int i=0; i<10; i++) m_Deaths[i] = 0;
    m_JDeaths = 0;
    m_Mature = 0;
#endif
}

/** @brief Destructor; releases the three shared position maps (the species MovementMapUnsigned is owned/released by the descendent class) */
Spider_Population_Manager::~Spider_Population_Manager()
{
    delete m_AdultPosMap;
    delete m_JuvPosMap;
    delete m_EggPosMap;
}

/** @brief Base-class Init(); intentionally a no-op - all real initialisation happens in the descendent species class's Init() override */
void Spider_Population_Manager::Init()
{
    ;
}

/**
 * @brief Tests whether point (p_x,p_y) lies within a p_range-sided square anchored at (p_sqx,p_sqy), with landscape wraparound
 * @param p_x, p_y Point to test
 * @param p_sqx, p_sqy Top-left corner of the square
 * @param p_range Side length of the square
 * @return true if the point falls within the square, accounting for the
 * square wrapping around the landscape's toroidal edges; false otherwise
 * @details Handles the general case plus the edge cases where the square
 * overlaps the landscape's east/south boundary (wrapping to the opposite
 * edge) and the corner case where it overlaps both simultaneously.
 */
bool Spider_Population_Manager::InSquare(int p_x, int p_y, int p_sqx, int p_sqy, int p_range)
{
    // Simply checks if co-ordinates p_x,p_y are in the square formed by
    // p_sqx,p_sqy,p_sqx+p_range,p_sqy+p_range
    // The function is long but reasonably efficient - I think

    int x_extent = p_sqx + p_range;
    int y_extent = p_sqy + p_range;
    if (x_extent >= SimW)
    {
        if (y_extent >= SimH)  // overlaps TR corner of sim area
        {
            // Top right square (limited by SimAreaHeight & SimAreaWidth
            if ((p_x >= p_sqx) && (p_y >= p_sqy)) return true;
            // Top Left Square (limited by 0,SimAreaHeight)
            if ((p_y >= p_sqy) && (p_y < y_extent - SimH)) return true;
            // Bottom Left square (limited by 0,0)
            if ((p_x >= x_extent - SimW) &&
                (p_y < y_extent - SimH)) return true;
            // Bottom Right square (limited by SimAreaWidth,0)
            if ((p_x >= p_sqx) && (p_y < y_extent - SimH)) return true;

        }
        else // Overlaps the west edge of the sim area
        {
            if ((p_x >= p_sqx) && (p_y >= p_sqy) && (p_y < y_extent)) return true;
            if ((p_x < x_extent - SimW) && (p_y >= p_sqy) && (p_y < y_extent)) return true;
        }
    }
    else
    {
        if (y_extent >= SimH) // overlaps top of simulation area
        {
            if ((p_x >= p_sqx) && (p_x < x_extent) &&
                (p_y >= p_sqy)) return true;
            if ((p_x >= p_sqx) && (p_x < x_extent) &&
                (p_y < y_extent - SimH)) return true;
        }
        else // territory does not overlap end of simulation area
        {
            if ((p_x >= p_sqx) && (p_x < x_extent) &&
                (p_y >= p_sqy) && (p_y < y_extent)) return true;
        }
    }
    return false; // not in territory
}
//---------------------------------------------------------------------------------------------------------------------------------------
//---------------------------------------END class Spider_Population_Manager-------------------------------------------------------------
//---------------------------------------------------------------------------------------------------------------------------------------

