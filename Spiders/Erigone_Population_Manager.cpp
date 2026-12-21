/**
 * @file Erigone_Population_Manager.cpp
 * @brief Implementation of Erigone atra population management
 *
 * @details
 * Implements population-level processes for Erigone atra: parameter
 * loading, initial population seeding, once-per-day shared calculations
 * (development day-degrees, reproductive day-degrees, drought scores,
 * temperature-dependent juvenile mortality, hourly-resolved ballooning
 * conditions), object creation/removal, output probes, and the optional
 * stochastic catastrophe mechanism.
 *
 * @see Erigone_Population_Manager.h for class-level documentation
 * @see Erigone.h for the individual-level species classes
 *
 * @author Christopher John Topping, Aarhus University
 */

// Last modified by Chris Topping 8th July 2026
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
//---------------------------------------------------------------------------

#include <string.h>
#include <iostream>
#include <fstream>
#include <vector>
#include "../Landscape/ls.h"
#include "../BatchALMaSS/MovementMap.h"
#include "../BatchALMaSS/PopulationManager.h"
#include "../BatchALMaSS/AOR_Probe.h"
#include "../BatchALMaSS/PositionMap.h"
#include "../Spiders/Spider_BaseClasses.h"
#include "../Spiders/Erigone.h"
#include "../Spiders/Erigone_Population_Manager.h"
//---------------------------------------------------------------------------


/** @brief External configuration: interval (years) between catastrophe events, shared across species */
extern CfgInt cfg_PmEventfrequency;
/** @brief External configuration: percentage survival applied during a catastrophe event, shared across species */
extern CfgInt cfg_PmEventsize;
/** @brief External configuration: enables the monthly detailed output probe, shared across species */
extern CfgBool cfg_ReallyBigOutputMonthly_used;
/** @brief External configuration: enables the Ripley's K-function spatial output probe, shared across species */
extern CfgBool cfg_CfgRipleysOutputUsed;
/** @brief External configuration: enables the Area of Resistance output probe, shared across species */
extern CfgBool cfg_AorOutput_used;
/** @brief External configuration: enables the detailed per-individual output probe, shared across species */
extern CfgBool cfg_ReallyBigOutputUsed;
//extern CfgFloat cfg_Erig_SpiderMinWalkTemp;

//==================================================================================================
// DEVELOPMENT, REPRODUCTION, AND MORTALITY CONSTANTS
//==================================================================================================

/** @brief Daily background egg sac mortality probability, per 1000 */
static CfgInt cfg_Erig_DailyEggMort("ERIGONE_DAILYEGGMORT", CFG_CUSTOM, 40);
/** @brief Day-degree threshold for egg hatching */
static CfgFloat cfg_Erig_EggDevelConst2("ERIGONE_EGGDEVELCONSTTWO", CFG_CUSTOM, 1000);
/** @brief Day-degree threshold for juvenile maturation */
static CfgFloat cfg_Erig_JuvDevelConst2("ERIGONE_JUVDEVELCONSTTWO", CFG_CUSTOM, 1000.0);
/** @brief Density-dependent juvenile mortality constant (higher values increase crowding sensitivity) */
static CfgInt cfg_Erig_JuvDensityDepMortConst("ERIGONE_JUVDENSITYDEPMORTCONST", CFG_CUSTOM, 3); //  Was 4
/** @brief Density-dependent hatching mortality constant for egg sacs */
static CfgInt cfg_Erig_HatDensityDepMortConst("ERIGONE_HATDENSITYDEPMORTCONST", CFG_CUSTOM, 3); //  Was 3
/** @brief Day-degree threshold (good-food rate) for producing the next egg sac */
static CfgFloat cfg_Erig_EggProducConst("ERIGONE_EGGPRODUCCONST", CFG_CUSTOM, 1000);
/** @brief Maximum lifetime egg production per female */
static CfgInt cfg_Erig_Max_Egg_Production("ERIGONE_MAX_EGG_PRODUCTION", CFG_CUSTOM, 100);
/** @brief Daily background adult female mortality probability, per 1000 */
static CfgInt cfg_Erig_DailyFemaleMort("ERIGONE_DAILYFEMALEMORT", CFG_CUSTOM, 3);

/**
 * @brief Cumulative dispersal (ballooning) probability lookup by consecutive days in poor habitat
 * @details Indexed by m_BadHabitatDays (0-39). Probability rises over the
 * first ~11 days of poor habitat exposure before plateauing at 82/1000
 * (8.2% daily ballooning probability) from day 25 onwards.
 */
const std::array <int,40> Erig_DispersalChance = // Depending on days starved
// uses a index up to 40 because m_BadHabiatDays is used as the index
// which can only vary 0->39
{
     8,   9, 10, 11, 12, 14, 15, 16, 18, 22,
    29,  49, 61, 65, 67, 69, 71, 72, 74, 75,
    77,  79, 80, 81, 82, 82, 82, 82, 82, 82,
    82,  82, 82, 82, 82, 82, 82, 82, 82, 82
};


/** @brief Minimum air temperature (degC) required for ballooning conditions to be considered viable this hour */
const double MinBallooningTemp = 5.0;

/**
 * @name Egg development thermal thresholds
 * @note cfg_Erig_EggDevelThreshold2 shares the configuration key
 * "ERIGONE_EGGDEVELTHRESHOLD" with cfg_Erig_EggDevelThreshold (line above)
 * in the author's source; this pre-existing duplicate key is preserved
 * here unchanged, but means the two CfgFloat objects may not behave as two
 * independently configurable parameters in practice - worth checking
 * against the config-loading system's handling of duplicate keys.
 * @{
 */
//thermal threshold for developmet of eggsacs
static CfgFloat cfg_Erig_EggDevelThreshold("ERIGONE_EGGDEVELTHRESHOLD", CFG_CUSTOM, 0.0);
static CfgFloat cfg_Erig_EggDevelThreshold2("ERIGONE_EGGDEVELTHRESHOLD", CFG_CUSTOM, 25.0);
/** @} */
static CfgFloat cfg_Erig_JuvDevelThreshold("ERIGONE_JUVDEVELTHRESHOLD",CFG_CUSTOM,0.0);
//factor to multiply Eggsac production rate by at intermediate food levels
static CfgFloat cfg_Erig_EggProducIntemediate("ERIGONE_EGGPRODUCINTERMEDIATE",CFG_CUSTOM, 0.66);
//factor to multiply Eggsac production rate by at poor food levels
static CfgFloat cfg_Erig_EggProducPoor("ERIGONE_EGGPRODUCPOOR",CFG_CUSTOM, 0.33);
/**
 * @name Sharpe-Schoolfield biophysical development rate parameters (egg development)
 * @{
 */
static CfgFloat cfg_Erig_EggDevelRHO25("ERIGONE_EGGVDEVELRH",CFG_CUSTOM,0.145043);
static CfgFloat cfg_Erig_EggDevelHA("ERIGONE_EGGVDEVELHA",CFG_CUSTOM,21132.95);
/** @} */
/**
 * @name Sharpe-Schoolfield biophysical development rate parameters (juvenile development)
 * @{
 */
static CfgFloat cfg_Erig_JuvDevelRHO25("ERIGONE_EGGVDEVELRH",CFG_CUSTOM,0.131541);
static CfgFloat cfg_Erig_JuvDevelHA("ERIGONE_JUVVDEVELHA",CFG_CUSTOM,31273.77);
/** @} */
//factor to multiply developmental rate by at intermediate food levels
static CfgFloat cfg_Erig_JuvDevelIntermediate("ERIGONE_JUVDEVELINTERMEDIATE",CFG_CUSTOM,0.66666666); 
// factor to multiply developmental rate by at poor food levels
static CfgFloat cfg_Erig_JuvDevelPoor("ERIGONE_JUVDEVELPOOR",CFG_CUSTOM,0.33333333); 
/** @brief Rolling 14-day mean temperature (degC) that must be exceeded before egg-sac production begins each season */
static CfgFloat cfg_Erig_EggProducThreshold("ERIGONE_EGGPRODUCTHRESHOLD",CFG_CUSTOM,6.0);
// good food levels
/**
 * @name Sharpe-Schoolfield biophysical rate parameters (egg-sac production)
 * @note Value adjusted from an earlier fit (1.069) to match Marcussen et al.
 * (1999), per the in-code comment; retained as the author's calibration note.
 * @{
 */
static CfgFloat cfg_Erig_EggProducRHO25("ERIGONE_EGGPRODUCRH",CFG_CUSTOM,0.6919); // was 1.069 adjusted to fit Marcussen et al 1999
static CfgFloat cfg_Erig_EggProducHA("ERIGONE_EGGPRODUCHA",CFG_CUSTOM,17500.0); 
/** @} */
//Dispersal
/**
 * @name Dispersal (ballooning) timing and distance parameters
 * @{
 */
static CfgInt cfg_Erig_BallooningStart("ERIGONE_BALLOONINGSTART", CFG_CUSTOM, 0);
static CfgInt cfg_Erig_BallooningStop("ERIGONE_BALLOONINGSTOP", CFG_CUSTOM, 366);
static CfgFloat cfg_Erig_SpiderMinWalkTemp("ERIGONE_MIN_WALK_TEMP", CFG_CUSTOM, 3);
static CfgFloat  cfg_Erig_MaxBalloonPercent("ERIGONE_MAXBALLOONPERCENT", CFG_CUSTOM, 5);
static CfgFloat  cfg_Erig_MaxDistBalloonable("ERIGONE_MAXDISTBALLOONABLE", CFG_CUSTOM, 2200);
/** \brief The minimum ballooning distnace */
static CfgInt cfg_Erig_SmallestBallooningDistance("ERIGONE_SMALLESTBALLOONDIST", CFG_CUSTOM, 70);
/** \brief The size of the frequency category for ballooning distances */
static CfgInt cfg_Erig_BallooningDistanceInterval("ERIGONE_BALLOONINGSTEP", CFG_CUSTOM, 10);
/** @} */
//Reproduction
/** @brief Maximum spread distance (m) of hatchling spiderlings from the egg sac location */
static CfgInt cfg_Erig_EggSacSpread("ERIGONE_EGG_SAC_SPREAD", CFG_CUSTOM, 10);
// Mortality
/** @brief Constant baseline daily juvenile mortality probability (0-1); combined with the temperature-dependent term below */
static CfgFloat cfg_Erig_DailyJuvMort("ERIGONE_DAILYJUVMORT", CFG_CUSTOM, 0.003);
/**
 * @name Drought score parameters
 * @details Used in Erigone_Population_Manager::DoFirst() to compute
 * m_TodaysDroughtScore[0..2] = ((max(0,7dTemp-T_thresh))^2 + (max(0,RH_thresh-7dRH))^2) x scaler,
 * scaled by 1, 0.5, and 0.25 respectively for low/medium/high vegetation
 * biomass classes.
 * @{
 */
static CfgFloat cfg_Erig_DroughtTThreshold("ERIGONE_DROUGHTTTHRESHOLD", CFG_CUSTOM, 10.0);
static CfgFloat cfg_Erig_DroughtRHThreshold("ERIGONE_DROUGHTRHTHRESHOLD", CFG_CUSTOM, 90.0);
static CfgFloat cfg_Erig_DroughtScaler("ERIGONE_DROUGHTSCALER", CFG_CUSTOM, 0.0000125); 
/** @} */
/**
 * @brief Temperature-dependent daily juvenile mortality: slope and intercept parameters
 * @details Based on De Keer R & Maelfait J-P (1988a) Laboratory observations
 * on the development and reproduction of Erigone atra, Blackwall, 1833
 * (Aranea, Linyphiidae). Bulletin of the British Arachnological Society
 * 7:237-242. A temperature-related daily juvenile mortality term is used:
 * using the admittedly small numbers of spiders in the 10-20 degC range, a
 * linear relationship between temperature and survival was derived, such
 * that daily mortality = -0.0006 x temp + 0.011. If a higher baseline field
 * mortality is assumed, cfg_Erig_DailyJuvMort can still be used, with this
 * additional temperature-dependent term added on top, avoiding the need
 * for a separate, artificial overwintering mortality function.
 */
static CfgFloat cfg_Erig_TempDailyJuvMortParameterA("ERIGONE_DAILYTEMPJUVMORTPARAMA", CFG_CUSTOM, -0.0006);
static CfgFloat cfg_Erig_TempDailyJuvMortParameterB("ERIGONE_DAILYTEMPJUVMORTPARAMB", CFG_CUSTOM, 0.011);

/** @brief Density-dependence baseline constant (currently zero; retained for parity with the shared Spider_Egg density-dependence mechanism) */
static CfgInt cfg_ErigoneDensityDependentConstantZero("ERIGONE_DENDEPCONSTZERO", CFG_CUSTOM, 0);
/** @brief Initial adult population size at simulation start */
static CfgInt cfg_ErigoneStartNos("ERIGONE_STARTNO", CFG_CUSTOM, 50000);
//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
//---------------------------------------------------------------------------
//                      Erigone_Population_Manager
//---------------------------------------------------------------------------


/**
 * @brief Constructor
 * @param p_L Pointer to the Landscape object
 * @details Configures the base class with three animal lists (Egg,
 * Juvenile, Adult), names the lists for reporting/output purposes, and
 * calls Init() to complete parameter loading and initial population seeding.
 */
Erigone_Population_Manager::Erigone_Population_Manager(Landscape* p_L)
   : Spider_Population_Manager(p_L, 3)
{
  // Three lists are needed so need to remove 6 of the ten default arrays
    /** Loads the list of Animal Classes. */
    m_ListNames[0] = "Egg";		// from egg laying to the beginning of feeding
    m_ListNames[1] = "Juvenile";	// larval development + cocoon spinning
    m_ListNames[2] = "Adult";	// the summer diapause period
    m_ListNameLength = 3;
    Init();
}
//---------------------------------------------------------------------------

/** @brief Destructor; releases the movement map allocated in Init() */
Erigone_Population_Manager::~Erigone_Population_Manager()
{
    delete m_MoveMap;
}
//---------------------------------------------------------------------------

/**
 * @brief Loads Erigone-specific parameters and seeds the initial population
 * @details Loads all ERIGONE_* configuration values, constructs the
 * movement map (spref=1, dispatching to spider_tole_movemap_init_Erigone()
 * via MovementMapUnsigned::Init()) and dispersal-distance lookup table,
 * opens configured output probes, sets one-off species-specific parameters
 * on template Spider_Egg/Spider_Juvenile/Spider_Female objects, and creates
 * the initial adult population in parallel across available OpenMP threads
 * (ERIGONE_STARTNO, default 50000 individuals), placing each new adult on
 * a currently unoccupied landscape cell.
 */
void Erigone_Population_Manager::Init()
{
    m_EggSacSpread = cfg_Erig_EggSacSpread.value();
    m_DoubleEggSacSpread = 2 * m_EggSacSpread;
    m_BallooningMortalityPerMeter = cfg_Erig_MaxBalloonPercent.value() / cfg_Erig_MaxDistBalloonable.value();
    // Juvenile mortality is base mortality, but to this is added a temperature related daily mortality.
    m_DailyJuvMort = cfg_Erig_DailyJuvMort.value();
    m_EggSacSpread = cfg_Erig_EggSacSpread.value();
    m_BallooningStart = cfg_Erig_BallooningStart.value();
    m_BallooningStop = cfg_Erig_BallooningStop.value();

    m_EggDevelopmentThreshold = cfg_Erig_EggDevelThreshold.value();
    m_EggDevelopmentThreshold2 = cfg_Erig_EggDevelThreshold2.value();
    m_MinWalkTempThreshold = cfg_Erig_SpiderMinWalkTemp.value();

  m_MoveMap = new MovementMapUnsigned(m_TheLandscape, 1); // 1 for Erigone
  // Ballooning distances
  int count = 0;
  // ***Lumi*** can we replace this with a new distribution function?
  int distance = cfg_Erig_SmallestBallooningDistance.value();
  for (int i = 0; i < 31; i++)
  {
      while (count < m_DispDistances[i])
      {
          m_DispersalDistances[count++] = distance;
      }
      distance += cfg_Erig_BallooningDistanceInterval.value();
  }
  
  if ( cfg_CfgRipleysOutputUsed.value() ) {
    OpenTheRipleysOutputProbe();
  }
  if ( cfg_ReallyBigOutputUsed.value() ) {
    OpenTheReallyBigProbe();
  } else ReallyBigOutputPrb=0;
 // Set the simulation name
  m_SimulationName =  "Erigone";
 /**
 * A few objects are created here just to set the species specific parameter values.
 * It is preferred that this is done here rather than the constructure for parameters that are const since this only needs doing once.
 */
 Spider_Egg* spegg = new Spider_Egg(0, 0, m_TheLandscape, this,0);
 spegg->m_SimW = m_TheLandscape->SupplySimAreaWidth();
 spegg->m_SimH = m_TheLandscape->SupplySimAreaHeight();
 spegg->m_DenDependenceConst0 = cfg_ErigoneDensityDependentConstantZero.value();
 spegg->m_DailyEggMortConst = cfg_Erig_DailyEggMort.value();
 spegg->m_EggDevelConst = cfg_Erig_EggDevelConst2.value();
 spegg->m_HatDensityDepMortConst = cfg_Erig_HatDensityDepMortConst.value();
 delete spegg;
 Spider_Juvenile* spjuv = new Spider_Juvenile(0, 0, m_TheLandscape, this);
 spjuv->m_JuvDensityDepMortConst = cfg_Erig_JuvDensityDepMortConst.value();
 spjuv->m_JuvDevelConst = cfg_Erig_JuvDevelConst2.value();
 delete spjuv;
 Spider_Female* spad = new Spider_Female(0, 0, m_TheLandscape, this);
 spad->m_EggProducConst = cfg_Erig_EggProducConst.value();
 spad->m_Max_Egg_Production = cfg_Erig_Max_Egg_Production.value();
 spad->m_DailyFemaleMort = cfg_Erig_DailyFemaleMort.value();
 spad->m_DispersalChance = Erig_DispersalChance; 

 delete spad;
 if (g_get_rng_mode_fnc() == 1) {
    // G_RNG_MODE 1: ERIGONE_STARTNOS placement attempts, one after another with positions keyed by founder index, so
    // the founders' number, positions and identities (numbered in this order by PushIndividual) do not depend on the
    // thread count. A position that is already taken is skipped, so the count can be slightly below N. (The parallel
    // version below places N/threads + 1 per thread from each thread's own stream.)
    struct_Spider aps;
    aps.SpPM = this;
    aps.L = m_TheLandscape;
    const uint64_t species = static_cast<uint64_t>(TOP_Erigone) << 32;
    for (int i = 0; i < cfg_ErigoneStartNos.value(); i++)
    {
        aps.x = g_random_keyed_fnc(m_TheLandscape->SupplySimAreaWidth(), RngDomain::Founder, species | static_cast<uint32_t>(i), 0);
        aps.y = g_random_keyed_fnc(m_TheLandscape->SupplySimAreaHeight(), RngDomain::Founder, species | static_cast<uint32_t>(i), 1);
        if (m_AdultPosMap->GetMapValue(aps.x, aps.y) == 0)
        {
            m_AdultPosMap->SetMapValue(aps.x, aps.y);
            CreateObjects(tspi_Female, NULL, &aps, 1);
        }
    }
 }
 else {
 int temp_thread_num = omp_get_max_threads();
 int start_num_in_thread = (cfg_ErigoneStartNos.value() / temp_thread_num +1);
 #pragma omp parallel
 {
    // Create adults
    struct_Spider* aps;
    aps = new struct_Spider;
    aps->SpPM = this;
    aps->L = m_TheLandscape;
    aps->x = g_random_fnc(m_TheLandscape->SupplySimAreaWidth());
    aps->y = g_random_fnc(m_TheLandscape->SupplySimAreaHeight());

    for (int i=0; i<start_num_in_thread; i++) // Start number of spiders
    {
        aps->x = g_random_fnc(m_TheLandscape->SupplySimAreaWidth());
        aps->y = g_random_fnc(m_TheLandscape->SupplySimAreaHeight());
        int temp_index_x = aps->x / m_guard_cell_size;
        int temp_index_y = aps->y / m_guard_cell_size;
        omp_set_nest_lock(guardAt(temp_index_x, temp_index_y));
        if (m_AdultPosMap->GetMapValue(aps->x,aps->y)==0)
        {
            m_AdultPosMap->SetMapValue(aps->x,aps->y);
            CreateObjects(tspi_Female,NULL,aps,1);
        }
        omp_unset_nest_lock(guardAt(temp_index_x, temp_index_y));
    }
    delete aps;
 }
 }
  m_population_type = TOP_Erigone;

  // Ensure that spider's execution order is shuffled after each time step
 // or do nothing if that is prefered
  BeforeStepActions[0]=0; // 0 = Shuffle, 1 = SortX, 2 = SortY, 3 = do nothing
  BeforeStepActions[1]=0; // 0 = Shuffle, 1 = SortX, 2 = SortY, 3 = do nothing
  BeforeStepActions[2]=0; // 0 = Shuffle, 1 = SortX, 2 = SortY, 3 = do nothing

#ifdef __RECORD_RECOVERY_POLYGONS
	/* Open the output file and append */
	ofstream ofile("RecoveryPolygonsCounter.txt",ios::out);
	ofile << "This file records the number of females in each polygon each day" << endl;
	ofile.close();
	/* Open the polygon recovery file and read in polygons to m_RecoveryPolygons */
	ifstream ifile("RecoveryPolygonsList.txt",ios::in);
	int n;
	ifile >> n;
	m_RecoveryPolygons[0] = n;
	for (int i=0; i<n; i++) ifile >> m_RecoveryPolygons[1+i];
	for (int i=0; i<n; i++) m_RecoveryPolygonsC[1+i]=0;
	ifile.close();
#endif
}
//---------------------------------------------------------------------------
#ifdef __RECORD_RECOVERY_POLYGONS
/**
 * @brief Special pesticide-recovery-experiment bookkeeping (debug builds only)
 * @details Only compiled when __RECORD_RECOVERY_POLYGONS is defined. Loops
 * through all live juveniles and adults across every OpenMP sub-array,
 * and increments a per-polygon counter for each individual found within
 * one of the polygons listed in m_RecoveryPolygons (loaded from
 * RecoveryPolygonsList.txt in Init()), appending the day's totals to
 * RecoveryPolygonsCounter.txt.
 */
void Erigone_Population_Manager::RecordRecoveryPolygons()
{
	/**
	Only used for recovery pesticide experiment. 
	Loops through all beetle and records the numbers in any polygon identified as needing to be recorded in m_RecoveryPolygons[]
	*/

	int temp_thread_num = omp_get_max_thread();
    for(int life_stage=1; life_stage<3; life_stage++){
        for(int t=0; t<temp_thread_num; t++){
            for(auto it = TheSubArrays[life_stage][t]->begin(); it != TheSubArrays[life_stage][t]->end(); ++it){
                //check if the spider is alive
                if((*it)->GetCurrentStateNo()>=0){
                    int p = (*it)->SupplyPolygonRef();
                    for (int i=1; i<=m_RecoveryPolygons[0]; i++)
                    {
                        if (p == m_RecoveryPolygons[i]) 
                        {
                            m_RecoveryPolygonsC[i]++;
                            break;
                        }
                    }
                }
            }
        }
    }

	/* Open the output file and append */
	ofstream ofile("RecoveryPolygonsCounter.txt",ios::app);
	for (int i=1; i<=m_RecoveryPolygons[0]; i++)
	{
		ofile << m_RecoveryPolygonsC[i] << '\t';
		m_RecoveryPolygonsC[i] = 0;
	}
	ofile << endl;
	ofile.close();
}
//---------------------------------------------------------------------------
#endif

/**
 * @brief Once-per-day population-level pre-step calculations
 * @details Performs, in order: end-of-season egg/female reset (day 364),
 * start-of-season day-degree reset (day 0), today's wind direction, and -
 * within the (year-round, by default) ballooning window - an hourly
 * sunrise-to-sunset scan of temperature and wind speed to determine how
 * many hours today are suitable for ballooning (m_TodaysBallooningTime);
 * egg and juvenile development day-degree calculation (good/intermediate/
 * poor food rates via the Sharpe-Schoolfield biophysical model); egg-sac
 * production day-degree calculation once the seasonal 14-day mean
 * temperature threshold is passed; three-class drought score calculation;
 * and temperature-dependent juvenile mortality calculation.
 */
void Erigone_Population_Manager::DoFirst()
{
#ifdef __RECORD_RECOVERY_POLYGONS
    /**
    There is also a special bit of code that is used for pesticide tests
    */
    RecordRecoveryPolygons();
#endif
    int today = m_TheLandscape->SupplyDayInYear();
    if (today == 364)
    {
        // Kill all eggs
        unsigned s = (unsigned)GetLiveArraySize(0);
        for (unsigned j = 0; j < s; j++)
        {
            int x{ 0 }, y{ 0 };
            TAnimal* a_ani_ptr = SupplyAnimalPtr(0, j);
            x = a_ani_ptr->Supply_m_Location_x();
            y = a_ani_ptr->Supply_m_Location_y();
            m_EggPosMap->ClearMapValue(x, y);
            a_ani_ptr->KillThis();
        }
        // Ensure all females have zero egg sac devel. degrees
        s = (unsigned)GetLiveArraySize(2);
        Erigone_Female* SFem;
        for (unsigned j = 0; j < s; j++)
        {
            SFem = (Erigone_Female*)SupplyAnimalPtr(2, j);
            SFem->ZeroEggSacDegrees();
        }
    }
    // Zero the daydegrees for the beginning of the year
    if (today == 0)
    {
        for (int i = 0; i < 365; i++) m_EggDegrees[i] = 0;
        m_EggProdThresholdPassed = false;
    }
    // Set the wind direction for today
    m_WindDirection = m_TheLandscape->SupplyWindDirection8();
    const double temp = m_TheLandscape->SupplyTemp();
    // Is it ballooning time of year?
    if (!((today >= m_BallooningStart) && (today < m_BallooningStop)))
    {
        m_WalkingOnly = true;
    }
    else
    {
        m_WalkingOnly = false;
        // Calculates the ballooning time today based on hourly temperatures and hourly wind speed, and daylight. Assumes ballooning from 1 hour from sun up to sundown
        const int sunup = g_date->SunRiseTime(today) / 60;
        const int sundown = g_date->SunSetTime(today) / 60;
        m_TodaysBallooningTime = 0;
        for (int h = sunup; h <= sundown; h++)
        {
            const double T = g_weather->GetTempHour(h);
            const double W = g_weather->GetWindHour(h);
            if ((T >= MinBallooningTemp) && (W < 3.0)) m_TodaysBallooningTime += 1.0;
        }
        if (temp >= m_MinWalkTempThreshold) m_MinWalkTemp = true;
        else m_MinWalkTemp = false;
    }

    //Create proportion (per mille, i.e. 1000 to hatch) of development finished for eggs and juveniles
 //eggs

    double t = temp;
    double Added = 0;
    if (temp > m_EggDevelopmentThreshold) 
    {
        if (temp > m_EggDevelopmentThreshold2) t = temp - (temp - m_EggDevelopmentThreshold); else t = temp;
        Added = 1000 * ((cfg_Erig_EggDevelRHO25.value() * ((273.15 + t) / 298.15)) * //1.987=Gas constant
            exp((cfg_Erig_EggDevelHA.value() / 1.987) * ((1 / 298.15) - (1 / (273.15 + t)))));
    }
    // Add today's day degrees to the day degrees experienced each day to date
    for (int d = 0; d <= today; d++)
    {
        m_EggDegrees[d] += Added;
    }


    // Juveniles
    // these differ from the eggs because we have three rates of growth dependent
    // upon the food supply at the spiders location
    if (temp > cfg_Erig_JuvDevelThreshold.value())
    {
        if (temp > m_EggDevelopmentThreshold2) t = temp - (temp - m_EggDevelopmentThreshold); else t = temp;
        m_JuvDegreesGood = 1000 * ((cfg_Erig_JuvDevelRHO25.value() * ((273.15 + t) / 298.15)) *
            exp((cfg_Erig_JuvDevelHA.value() / 1.987) * ((1 / 298.15) - (1 / (273.15 + t)))));
        m_JuvDegreesPoor = cfg_Erig_JuvDevelPoor.value() * m_JuvDegreesGood;
        m_JuvDegreesIntermediate = cfg_Erig_JuvDevelIntermediate.value() * m_JuvDegreesGood;
    }
    else {
        m_JuvDegreesGood = 0;
        m_JuvDegreesPoor = 0;
        m_JuvDegreesIntermediate = 0;
    }
    //
    // Eggsac production
    if (m_EggProdThresholdPassed) {
        if (temp > 0) {
            if (temp > m_EggDevelopmentThreshold2) t = temp - (temp - m_EggDevelopmentThreshold); else t = temp;
            /*New version   using biophysical model
             */
            m_EggProdDDegsGood = 1000 * ((cfg_Erig_EggProducRHO25.value() * ((273.15 + t) / 298.15)) * exp((cfg_Erig_EggProducHA.value() / 1.987) * ((1 / 298.15) - (1 / (273.15 + t))))) - 89.9;
            if (m_EggProdDDegsGood < 0) m_EggProdDDegsGood = 0.0;
            m_EggProdDDegsPoor = cfg_Erig_EggProducPoor.value() * m_EggProdDDegsGood;
            m_EggProdDDegsInt = cfg_Erig_EggProducIntemediate.value() * m_EggProdDDegsGood;
        }
        else {
            m_EggProdDDegsPoor = 0;
            m_EggProdDDegsInt = 0;
            m_EggProdDDegsGood = 0;
        }
    }
    else
    {
        long date = m_TheLandscape->SupplyGlobalDate();
        double SevenDayTemp = 0;
        for (long d = date; d > date - 14; d--)
        {
            SevenDayTemp += (double)m_TheLandscape->SupplyTemp(d);
        }
        SevenDayTemp /= 14.0;
        if (SevenDayTemp > cfg_Erig_EggProducThreshold.value()) {
            m_EggProdThresholdPassed = true;
        }
    }
    // Work out drought for each of three veg classes
    // Temperature score is square value above a threshold
    // Humitidy score is squared value below a RH threshold
    // the values are summed and then scaled by a scaling factor which is different for three classes of vegeation cover
    double dtemp = (g_weather->GetTempPeriod(g_date->Date(), 7) / 7.0) - cfg_Erig_DroughtTThreshold.value(); if (dtemp < 0) dtemp = 0.0;
    double RH = (g_weather->GetRHPeriod(g_date->Date(), 7) / 7.0);
	RH = cfg_Erig_DroughtRHThreshold.value()-RH;
    if (RH < 0.0) RH = 0.0;
    const double score = (dtemp * dtemp + RH * RH) * cfg_Erig_DroughtScaler.value();
    m_TodaysDroughtScore[0] = score;
    m_TodaysDroughtScore[1] = score * 0.5;
    m_TodaysDroughtScore[2] = score * 0.25;
    // Juvenile temperature related mortality
    double jtemp = temp;
    if (jtemp < 0) jtemp = 0; else if (jtemp > 20.0) jtemp = 20.0; // This limits the effect of temperature decreasing mortality below 1.2% per day.
    m_DailyJuvMort = cfg_Erig_DailyJuvMort.value() + cfg_Erig_TempDailyJuvMortParameterA.value() * jtemp + cfg_Erig_TempDailyJuvMortParameterB.value();
    m_TodaysMonth = m_TheLandscape->SupplyMonth();
}

//---------------------------------------------------------------------------



/**
 * @brief Creates new Erigone individuals and adds them to the appropriate list
 * @param ob_type Life stage to create: 0 = Egg, 1 = Juvenile, 2 = Adult female
 * @param data Struct providing location, landscape pointer, and (for eggs) clutch size
 * @param number Number of individuals to create
 * @details Called during initial seeding and whenever new individuals are
 * produced during the simulation (hatching, egg-sac laying).
 */
void Erigone_Population_Manager::CreateObjects(int ob_type,
    TAnimal* pvo, struct_Spider* data, int number)
{
    Erigone_Female* new_Female;
    Erigone_Juvenile* new_Juvenile;
    Erigone_Egg* new_Egg;

    for (int i = 0; i < number; i++)
    {
        if (ob_type == 0)
        {
            new_Egg = new Erigone_Egg(data->x, data->y, data->L, this, data->noEggs);
            PushIndividual(ob_type, new_Egg);
            IncLiveArraySize(ob_type);
        }
        if (ob_type == 1)
        {
            new_Juvenile = new Erigone_Juvenile(data->x, data->y, data->L, this);
            PushIndividual(ob_type, new_Juvenile);
            IncLiveArraySize(ob_type);
        }
        if (ob_type == 2)
        {
            new_Female = new Erigone_Female(data->x, data->y, data->L, this);
            // A maturing juvenile hands its sewage-sludge dose to the female it becomes (2026-12); pvo is null for the
            // initial population.
            if (pvo != nullptr) new_Female->SetSludgeDose(static_cast<Spider_Base*>(pvo)->SupplySludgeDose());
            PushIndividual(ob_type, new_Female);
            IncLiveArraySize(ob_type);
        }
    }
}
//---------------------------------------------------------------------------

//-----------------------------------------------------------------------------
/**
 * @brief Applies a stochastic population-level catastrophe on 1st January
 * @details Only triggers on day 1 of years that are exact multiples of
 * cfg_PmEventfrequency, and only removes individuals (esize < 100); no
 * effect otherwise. Intended for exploring population resilience to
 * discrete large-scale mortality events rather than for routine use.
 * @warning Adding individuals via this mechanism is explicitly avoided in
 * the current implementation, as it is unsafe in the current
 * multi-threaded context.
 */
void Erigone_Population_Manager::Catastrophe( void ) {
	// This version simply alters populations on 1st January - it is very dangerous to
	// add individuals in many of the models so beware!!!!

	// First do we have the right day?
	int today = m_TheLandscape->SupplyDayInYear();
	if (today!=1) return;
	// First do we have the right year?
	int year = m_TheLandscape->SupplyYearNumber();
	if (year%cfg_PmEventfrequency.value()!=0) return;
    Erigone_Egg* SpE = NULL;
	Erigone_Juvenile* SpJ = NULL;
    Erigone_Female*  SpF = NULL;
	// Now if the % decrease is higher or lower than 100 we need to do different things
	int esize=cfg_PmEventsize.value();
	if (esize<100) {
		unsigned size2;
			size2 = (unsigned)GetLiveArraySize(0);
			for ( unsigned j = 0; j < size2; j++ ) {
				if (g_random_fnc(100) >= esize)  {
                        SpE = dynamic_cast < Erigone_Egg * > ( SupplyAnimalPtr(0, j) );
                        SpE->KillThis(); // Kill it
				}
				}
			size2 = (unsigned) GetLiveArraySize(1);
			for ( unsigned j = 0; j < size2; j++ ) {
				if (g_random_fnc(100) >= esize) {
                        SpJ = dynamic_cast < Erigone_Juvenile * > ( SupplyAnimalPtr(1, j) );
                        SpE->KillThis(); // Kill it
                }
				}
			size2 = (unsigned) GetLiveArraySize(2);
			for ( unsigned j = 0; j < size2; j++ ) {
				if (g_random_fnc(100) >= esize) {
                        SpF = dynamic_cast <Erigone_Female * > ( SupplyAnimalPtr(2, j) );
                        SpE->KillThis(); // Kill it
                }
				}
		}
	else return; // No change so do nothing
}
//-----------------------------------------------------------------------------

/** @brief Triggers the Area of Resistance (AOR) output probe for the adult female list (index 2) */
void Erigone_Population_Manager::TheAOROutputProbe()
{
	m_AOR_Probe->DoProbe(2);
}
//-----------------------------------------------------------------------------

/**
 * @brief Writes adult female locations to the Ripley's K-function output probe
 * @param a_prb Open file pointer to which coordinates are written
 */
void Erigone_Population_Manager::TheRipleysOutputProbe( FILE* a_prb  ) {
  Erigone_Female* FS;
  unsigned totalF=(unsigned)GetLiveArraySize(2);
  int x,y;
  int w = m_TheLandscape->SupplySimAreaWidth();
  int h = m_TheLandscape->SupplySimAreaWidth();
  fprintf(a_prb,"%d %d %d %d %d\n", 0,w ,0, h, totalF);
  for (unsigned j=0; j<totalF; j++)      //adult females
  {
	  FS=dynamic_cast<Erigone_Female*>(SupplyAnimalPtr(2, j));
	  x=FS->Supply_m_Location_x();
	  y=FS->Supply_m_Location_y();
	  fprintf(a_prb,"%d\t%d\n", x,y);
  }
  fflush(a_prb);
}

//-----------------------------------------------------------------------------


