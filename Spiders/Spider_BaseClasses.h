/**
 * @file Spider_BaseClasses.h
 * @brief Generic base classes shared by all ALMaSS spider species models
 *
 * @details
 * Declares the species-independent architecture of the ALMaSS spider
 * framework: the life-stage and behavioural-state enumerations, the
 * five-category habitat/food-quality classification (SpiderFoodQuality),
 * the struct used to pass creation parameters between population manager
 * and individuals (struct_Spider), the population-manager base class
 * (Spider_Population_Manager, providing daily shared calculations,
 * dispersal-distance and ballooning-time lookup tables, and position/
 * movement map ownership), and the three individual life-stage base
 * classes (Spider_Egg, Spider_Juvenile, Spider_Female), each implementing
 * the generic behavioural state machine that species-specific classes
 * (e.g. Erigone_*, Oedothorax_*) extend by overriding a small number of
 * virtual methods (OnFarmEvent, CheckToleTovIndex, CalcDrought,
 * CalculateEggsPerEggSac, and the constructors).
 *
 * @see Spider_BaseClasses.cpp for implementations
 * @see Spider_toletov.h for the landscape classification functions this
 * framework depends on
 * @see Erigone.h / Oedothorax.h for concrete species implementations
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
//---------------------------------------------------------------------------
#include <BatchALMaSS/MovementMap.h>
#include <BatchALMaSS/PositionMap.h>
#include "../Collembola/CollembolaPreyLink.h"
#ifndef Spider_BaseH
#define Spider_BaseH
//---------------------------------------------------------------------------

//#define __SpidDebug

// Forward Declarations

class Landscape;
class Spider_Population_Manager;

//------------------------------------------------------------------------------

/**
 * @brief The enumeration lists all spider life stages used by all spider species
 * @details Used as the ob_type/tspi_* argument to Spider_Population_Manager::CreateObjects()
 * and as the list index (0/1/2) for the three animal lists every spider
 * population manager owns (Egg, Juvenile, Adult/Female).
 */
enum TTypesOfSpiders : unsigned
{
    tspi_Egg = 0,        ///< Egg stage: sedentary development within an egg sac
    tspi_Spiderling,     ///< Juvenile stage: mobile, non-reproductive, capable of dispersal
    tspi_Female          ///< Adult female stage: mobile, reproductive, capable of dispersal
};

/**
 * @brief The enumeration lists five catagories of habitat for spiders. Chameleon is used when the vegetation type decides quality
 * @details Returned by the species-specific spider_tole_movemap_init_*()
 * functions (see Spider_toletov.h) and stored, as an unsigned value, in
 * each species' MovementMapUnsigned for fast per-cell lookup. sfq_Chameleon
 * is a placeholder meaning "look up the crop type" (via spider_toc_index())
 * rather than a fixed habitat rating in its own right, since arable field
 * quality depends on the crop grown rather than being fixed by the
 * landscape element type alone. The explicit numeric ordering below
 * (Chameleon=0 through Best=5) is significant: code that stores or compares
 * SpiderFoodQuality values as raw integers (e.g. movemap storage, or the
 * ordinal comparisons in Spider_Juvenile::AssessFood()) depends on Poor
 * ranking between None and Ok.
 */
enum SpiderFoodQuality : unsigned
{
    sfq_Chameleon = 0,   ///< Quality is not fixed; resolve via spider_toc_index() using the current crop type
    sfq_Lethal,          ///< Immediately fatal habitat (open water)
    sfq_None,            ///< No usable food/habitat value; triggers forced dispersal
    sfq_Poor,            ///< Marginal habitat; supports residency but at reduced development/reproduction rates
    sfq_Ok,              ///< Adequate habitat; intermediate development/reproduction rates
    sfq_Best,            ///< Optimal habitat; full development/reproduction rates
};

/**
 * @brief The enumeration lists all spider behavioural states used by all spider species
 * @details Drives the daily Step() state machine common to all three
 * life-stage classes. Egg uses Initiation/Develop/Hatch/Dying/Destroy;
 * Juvenile additionally uses AssessHabitat/Move/JBalloon/JWalk/Mature;
 * Female (which inherits from Juvenile) substitutes Reproduce/FBalloon/
 * FWalk for the juvenile-specific dispersal/maturation states. See the
 * Step() implementations in Spider_BaseClasses.cpp for the full per-stage
 * transition logic.
 */
enum TTypesOfSpiderState : unsigned
{
    // General
    tosps_Initiation = 0,    ///< Initial state upon object creation or reinitialisation
    tosps_AssessHabitat,     ///< Evaluate current location quality to decide on residency vs dispersal
    tosps_Develop,           ///< Accumulate day-degrees for development or egg production
    tosps_Move,              ///< Decide whether to balloon or walk, based on today's weather (see GetWalking())
    tosps_Dying,             ///< Spider is dying and will be removed from the simulation
    // Egg
    tosps_Hatch,             ///< Egg sac hatches, creating juvenile objects in the neighbourhood
    // Juvenile
    tosps_JBalloon,          ///< Juvenile attempts ballooning dispersal
    tosps_Mature,            ///< Juvenile metamorphoses into an adult female
    tosps_JWalk,             ///< Juvenile executes local walking movement
    // Female
    tosps_Reproduce,         ///< Female accumulates reproductive day-degrees and may produce an egg sac
    tosps_FBalloon,          ///< Female attempts ballooning dispersal
    tosps_FWalk,             ///< Female executes local walking movement
    // Destroy
    tosps_Destroy            ///< Object scheduled for removal (e.g. an egg sac immediately after hatching)
};
//------------------------------------------------------------------------------

 /**
 \brief This is a data class that is used to create new instances of spider objects by CreateObjects in the relevant Spider_Population_Manager descendent class
 */
class struct_Spider
{
public:
    int x;
    int y;
    Landscape* L;
    Spider_Population_Manager* SpPM;
    int noEggs;
};
//------------------------------------------------------------------------------

/**
 * @class Spider_Population_Manager
 * @brief Generic base class for all spider species population managers
 * @details
 * Owns the three shared position maps (egg/juvenile/adult) and the
 * species-specific habitat MovementMapUnsigned, and performs the daily,
 * population-level calculations that individual spiders query via the
 * Get*()/Is*() accessor methods below: development day-degrees (good/
 * intermediate/poor food), egg-sac production day-degrees, drought scores,
 * dispersal-distance and ballooning-time lookups, and today's wind
 * direction/ballooning-weather flag. Concrete species classes (e.g.
 * Erigone_Population_Manager, Oedothorax_Population_Manager) override
 * Init() and DoFirst() to load species-specific CfgFloat/CfgInt parameter
 * values into the protected members here and to perform these daily
 * calculations with the correct species-specific constants.
 */
 class Spider_Population_Manager : public Population_Manager
 {
     // Attributes
 public:
     /** \brief A representation of the landscape in terms of quality - NB MUST be assigned by the descendent population manager class Init() method  */
     MovementMapUnsigned* m_MoveMap;
     /** \brief Pointer to the egg position map  */
     SimplePositionMap* m_EggPosMap;
     /** \brief Pointer to the egg position map  */
     SimplePositionMap* m_JuvPosMap;
     /** \brief Pointer to the egg position map  */
     SimplePositionMap* m_AdultPosMap;
     /** \brief An array to hold the dispersal distances possible as a probability 0-30 (x out of 10000) */
     static std::array<int, 31> m_DispDistances;
 protected:
     /** \brief The daily probability of a juvenile dying - to be assigned in a descendent classes population manager  */
     double m_DailyJuvMort;
     /** \brief The distribution of dispersal distances - to be assigned in a descendent classes population manager  */
     int m_DispersalDistances[10000];
     /** \brief The daily number of ballooning hours - to be assigned in a descendent classes population manager  */
     double BallooningHrs[52 * 7];
     /** \brief The number of days since last rain  */
     int m_DaysSinceRain;
     /** \brief Holds the current month  */
     int m_TodaysMonth;
     /** \brief Holds the current drought score for three vegetation classes  */
     double m_TodaysDroughtScore[3];
     /** \brief The current day's ballooning time  */
     double m_TodaysBallooningTime;
     /** \brief Used to spread spiderlings on day 1 of hatch - to be assigned in a descendent classes population manager  */
     int m_EggSacSpread;
     /** \brief Twice the m_EggSacSpread, used to save multiplications  */
     int m_DoubleEggSacSpread;
     /** \brief The mortality of ballooned distance - to be assigned in a descendent classes population manager  */
     double m_BallooningMortalityPerMeter;
     /** \brief  A flag for passing minimum temperature for producing eggs */
     bool m_EggProdThresholdPassed;
     /** \brief Todays wind direction  */
     int m_WindDirection;
     /** \brief A flag for whether the weather is correct for ballooning  */
     bool m_BallooningWeather;
     /** \brief A limiter for the day in year to start ballooning - to be assigned in a descendent classes population manager  */
     int m_BallooningStart;
     /** \brief A limiter for the day in year to stop ballooning - to be assigned in a descendent classes population manager  */
     int m_BallooningStop;
     /** \brief The lower threshold for egg development - to be assigned in a descendent classes population manager  */
     double m_EggDevelopmentThreshold;
     /** \brief The upper threshold for egg development - to be assigned in a descendent classes population manager  */
     double m_EggDevelopmentThreshold2;
     /** \brief Cumulative day degrees from 1st Jan  */
     double m_EggDegrees[365];
     /** \brief  Contribution to day degrees under good food */
     double m_JuvDegreesGood;
     /** \brief Contribution to day degrees under intermediate food  */
     double m_JuvDegreesIntermediate;
     /** \brief Contribution to day degrees under poor food  */
     double m_JuvDegreesPoor;
     /** \brief Links reproduction to food levels and day degrees - good food */
     double m_EggProdDDegsGood;
     /** \brief  Links reproduction to food levels and day degrees - intermediate food   */
     double m_EggProdDDegsInt;
     /** \brief  Links reproduction to food levels and day degrees - poor food   */
     double m_EggProdDDegsPoor;
     /** \brief A flag to denote the spider does not balloon  */
     bool m_WalkingOnly;
     /** \brief A flag to show whether minimum walking temperature is reached  */
     bool m_MinWalkTemp;
     /** \brief A minimum dispersal by walking temperature  */
     double m_MinWalkTempThreshold;
#ifdef __SpidDebug
     /** \brief For debug to record adult death types */
     int m_Deaths[10];
     /** \brief For debug to record juv death */
     int m_JDeaths;
     /** \brief For debug to record maturation */
     int m_Mature;
#endif
     // Methods
 public:
     /** \brief Return the EggSacSpread value  */
     inline int GetEggSacSpread() {
         return m_EggSacSpread;
     }
     /** \brief Return 2 x EggSacSpread value   */
     inline int GetDoubleEggSacSpread() {
         return m_DoubleEggSacSpread;
     }
     /** \brief Return ballooning mortality per meter  */
     double GetBallooningMortalityPerMeter() {
         return m_BallooningMortalityPerMeter;
     }
     /** \brief Return the number of days since rain  */
     int GetDaysSinceRain() {
         return m_DaysSinceRain;
     }
     /** \brief Return current month  */
     int GetTodaysMonth() { 
         return m_TodaysMonth; }
     /** \brief Returns the drought score for high, medium or low plant biomass  */
     double GetTodaysDroughtSc(int index) { 
         return m_TodaysDroughtScore[index]; }
     /** \brief Return current juvenile mortality rate  */
     double GetJuvMort() { 
         return m_DailyJuvMort; }
     /** \brief Returns the dispsersal distance associated with a particular frequency value  */
     int GetDispDist(int chance) {
         return m_DispersalDistances[chance];
     }
     /** \brief Returns ballooning hours for a given day  */
     double GetBTime(int day) {
         return BallooningHrs[day];
     }
     /** \brief Returns todays ballooning time  */
     double GetBTimeToday() { 
         return m_TodaysBallooningTime; }
     /** \brief Returns the wind direction  */
     int GetWindDirection() { 
         return m_WindDirection; }
     /** \brief Returns the flag for ballooning weather  */
     bool IsBallooningWeather() { 
         return m_BallooningWeather; };
     /** \brief Returns todays egg sac production day degrees for poor food  */
     double GetEggDegreesPoor() { 
         return m_EggProdDDegsPoor; }
     /** \brief Returns todays egg sac production day degrees for intermediate food  */
     double GetEggDegreesInt() {
         return m_EggProdDDegsInt; }
     /** \brief Returns todays egg sac production day degrees for good food  */
     double GetEggDegreesGood() {
         return m_EggProdDDegsGood; }
     /** \brief Returns todays juvenile development  day degrees for good food  */
     double GetJuvDegrees_good() { 
         return m_JuvDegreesGood; }
     /** \brief Returns todays juvenile development  day degrees for intermediate food  */
     double GetJuvDegrees_intermediate() { 
         return m_JuvDegreesIntermediate; }
     /** \brief Returns todays juvenile development  day degrees for poor food  */
     double GetJuvDegrees_poor() { 
         return m_JuvDegreesPoor; }
     /** \brief Returns todays egg development  day degrees  */
     double GetEggDevelDegrees(int day) { 
         return m_EggDegrees[day]; }
     /** \brief Returns humid or not  */
     bool CheckHumidity(int /* x */, int /* y */) { 
         return true; } // TODO
     /** \brief Returns walking only flag  */
     bool GetWalking() { 
         return m_WalkingOnly; }
     /** \brief Returns the minimum walking temperature  */
     bool GetMinWalkTemp() {
         return m_MinWalkTemp; }
     /** \brief The constructor  */
     Spider_Population_Manager(Landscape* p_L, int N);
     /** \brief An initiation method to initialise all the necessary values - must be overridden for species specific functionality  */
     virtual void Init(void);
     /** \brief DoFirst method, to be overridden in descendent classes  */
     virtual void DoFirst(void) { ; }
     /** \brief Destructor  */
     virtual ~Spider_Population_Manager();
     /** \brief A method to generate the AOR probe output  */
     virtual void TheAOROutputProbe() { ; }
     /** \brief A method to generate the Ripley probe output  */
     virtual void TheRipleysOutputProbe(FILE* a_prb) { ; }
     /** \brief Returns true if p_x,p_y is inside the square defined by p_sqz,p_sqy as TL corner and p_range size length  */
     bool InSquare(int p_x, int p_y, int p_sqx, int p_sqy, int p_range);
     /** \brief Allows for the possibility to create population level mortality  */
     void virtual Catastrophe() { ; }
     /** \brief Creates new spider objects - this must be overridden in descendent classes  */
     virtual void CreateObjects(int ob_type, TAnimal* pvo, struct_Spider* data, int number) { ; }
#ifdef __SpidDebug
     /** \brief For debug to record death types */
     void RecordDeath(int a_type) { m_Deaths[a_type]++; }
     /** \brief For debug to record death types */
     void RecordJDeath() { m_JDeaths++; }
     /** \brief For debug to record death types */
     void RecordMature() { m_Mature++; }
#endif
};
//---------------------------------------------------------------------------

/**
 * @class Spider_Base
 * @brief Generic base class for all spider individuals (eggs, juveniles, adult females)
 * @details
 * Holds the state common to every spider life stage: age (in both days and
 * accumulated day-degrees), current behavioural state
 * (TTypesOfSpiderState), pesticide body-burden accumulator, and the pointer
 * back to the owning Spider_Population_Manager. Provides the shared
 * position-map helpers (CheckPosMap/SetPosMap/ClearPosMap/
 * GetPosMapPositive/GetPosMapDensity) used by descendent classes for
 * density-dependent mortality checks, and the density-dependent hatching
 * mortality test (HatchDensityMort) used when new spiderlings emerge from
 * an egg sac.
 */
class Spider_Base : public TAnimal
{
    // Attributes
public:
    /** \brief This is the number of local spiders needed before density dependent mortality will kill   */
    static int m_DenDependenceConst0;
    /** \brief The width of the landscape  */
    static int m_SimW;
    /** \brief The height of the landscape  */
    static int m_SimH;
    /** \brief Body-burden of pesticde  */
    double m_pesticide_accum;
    /** \brief Sludge burden taken in with Collembola prey (CollembolaPreyLink; sludge build only) */
    CollembolaPreyLink::Dose m_sludge_dose;
public:
    /** \brief The sewage-sludge dose, read when a juvenile matures */
    const CollembolaPreyLink::Dose& SupplySludgeDose() const { return m_sludge_dose; }
    /** \brief Sets the dose carried over from the juvenile (after Init(), which resets it) */
    void SetSludgeDose(const CollembolaPreyLink::Dose& a_dose) { m_sludge_dose = a_dose; }
public:
    /** \brief Which predator of the Collembola prey link this is; pred_none unless overridden (Erigone) */
    virtual int PreyLinkPredator() const { return CollembolaPreyLink::pred_none; }
    /** \brief A local pointer the population manager  */
protected:
    /** \brief Stores the spiders age in day degrees  */
    double m_AgeDegrees;
    /** \brief Stores the spiders age in days  */
    int m_Age;
    /** \brief Stores the current behavioural state  */
    TTypesOfSpiderState m_CurrentSpState;
    /** \brief This is a useful parameter holding the spider type */
	unsigned m_Lifestage{ 0 };
    // Methods
public:
    Spider_Population_Manager* m_OurPopulationManager;
    /** \brief Constructor  */
    Spider_Base(int x, int y, Landscape* L, Spider_Population_Manager* SpMan);
    /** \brief Reinitialise object code  */
    void ReInit(int x, int y, Landscape* L, Spider_Population_Manager* SpMan);
    /** \brief Used it initialise objects (also used by ReInit)  */
    void Init(Spider_Population_Manager* p_spMan);
    /** \brief Returns the current spider behavioural state  */
    virtual int WhatState() { return int(m_CurrentSpState); }
    /** \brief Determines the impact of any farm management events at the spiders location - must be overridden */
    virtual bool OnFarmEvent(FarmToDo /* event */) { return true; }
    /** \brief Destroys the spider  */
    virtual void KillThis() { 
        m_CurrentSpState = TTypesOfSpiderState::tosps_Dying; 
    }
protected:
    /** \brief Checks if its possible to create an eggsac here  */
    virtual bool EggPosValid(unsigned a_x, unsigned a_y);
    /** \brief Contains a pointer to the relevant position map - allocation of this must be controlled by the descendent class init */
    SimplePositionMap* m_OurPosMap;
    /** \brief Checks for density-dependent mortality at this location  */
    bool HatchDensityMort(int a_x, int a_y, int a_range);
    /** \brief Returns the value in m_OurPosMap for this location  */
    virtual int CheckPosMap(unsigned x, unsigned y);
    /** \brief Returns whether there are any non-zero values within range of this coordinate (TL corner)  */
    virtual bool GetPosMapPositive(unsigned x, unsigned y, unsigned range);
    /** \brief Returns total number of non-zero locations within range of this coordinate (TL corner)  */
    virtual int GetPosMapDensity(unsigned x, unsigned y, unsigned range);
    /** \brief Clears a PosMap location  */
    virtual void ClearPosMap(unsigned x, unsigned y);
    /** \brief Sets a PosMap location to non-zero  */
    virtual void SetPosMap(unsigned x, unsigned y);
};

/** \brief The generic base class for spider eggsacs  */
/**
 * @class Spider_Egg
 * @brief Generic base class for spider egg sacs
 * @details
 * Implements the shared egg-sac life cycle: daily stochastic background
 * mortality and day-degree-threshold hatching (st_Develop), density- and
 * spread-controlled placement of new juveniles within the egg-sac's
 * hatching radius (Hatch), and removal of the egg-sac's position-map entry
 * on death or hatching (st_Die/st_Hatch). Species classes typically only
 * need to override OnFarmEvent() and provide a constructor; all
 * development and hatching mechanics are inherited unchanged.
 */
class Spider_Egg : public Spider_Base
{
// Attributes
public:
    /** \brief This is a space for holding cfg species specific parameters - this is the mortality constant associated with Spider_Egg::Hatch */
    static int m_HatDensityDepMortConst;
    /** \brief This is a space for holding cfg species specific parameters - this is the daily egg mortality probability Spider_Egg::st_Develop */
    static int m_DailyEggMortConst;
    /** \brief This is a space for holding cfg species specific parameters - this is a developmental threshold for hatch in Spider_Egg::st_Develop */
    static double m_EggDevelConst;
protected:
    /** \brief The day in year the eggsac was produced  */
    int m_DateLaid;
    /** \brief The number of eggs contained in the eggsac  */
    int m_NoEggs;
// Methods
public:
void EndStep();
    /** \brief The Spider_Egg constructor  */
    Spider_Egg(int x, int y, Landscape* L, Spider_Population_Manager* EPM, int Eggs);
    /** \brief Used to reinitialise and object  */
    virtual void ReInit(int x, int y, Landscape* L, Spider_Population_Manager* EPM, int Eggs);
    /** \brief The begin step code  */
    virtual void BeginStep();
    /** \brief The Step code  */
    virtual void Step();
    /** \brief Sets the number of eggs attribute  */
    void SetNoEggs(int Eggs) { m_NoEggs = Eggs; }
    /** \brief Returns the number of eggs in the eggsac  */
    int GetNoEggs() { return m_NoEggs; }
    /** \brief Determines the impact of any farm management events at the eggsac's location  */
    virtual bool OnFarmEvent(FarmToDo event) { return true; }
protected:
    /** \brief The behavioural state develop  */
    TTypesOfSpiderState st_Develop();
    /** \brief The behavioural state hatch  */
    virtual void st_Hatch() ;
    /** \brief The behavioural state die  */
    virtual void st_Die();
    /** \brief Determines the number and location of spiderlings to survive hatching and triggers creation of juvenile objects  */
    virtual void Hatch(int a_eggsackspread, unsigned a_doubleeggsacspread, unsigned a_noeggs, unsigned a_range);
};
//------------------------------------------------------------------------------

/** \brief The generic base class for juvenile spiders  */
/**
 * @class Spider_Juvenile
 * @brief Generic base class for juvenile (post-hatch, pre-reproductive) spiders
 * @details
 * Implements the shared juvenile behavioural state machine: development
 * (st_Develop, scaling day-degree accumulation by AssessFood()'s returned
 * quality), habitat assessment and forced/voluntary dispersal decisions
 * (AssessHabitat, st_Balloon/st_Walk, Balloon/Walk, BalloonTo/WalkTo),
 * maturation into an adult female at a nearby unoccupied location
 * (Maturation), day-7 density-dependent settling mortality (BeginStep),
 * and an optional end-of-year "special winter mortality" cull for
 * under-developed individuals (SpecialWinterMort). Species classes
 * typically only override CheckToleTovIndex() (habitat/food preference),
 * CalcDrought() (if drought mortality applies), and OnFarmEvent().
 */
class Spider_Juvenile : public Spider_Base
{
public:
    // Static parameter passing attributes
    /** \brief Juvenile density dependent mortality threshold  */
    static int m_JuvDensityDepMortConst;
    /** \brief Disperals probability as a function of bad habitat days  */
    static std::array<int, 40> m_DispersalChance;
    /** \brief Day degrees maturation threshold  */
    static double m_JuvDevelConst;
protected:
    /** \brief The currrent movement direction  */
    char m_MyDirection;
    /** \brief Flag to force ballooning if possible  */
    bool m_MustBalloon;
    /** \brief The number of days in bad conditions  */
    int m_BadHabitatDays;
    /** \brief The running score of drought conditions  */
    double m_droughtFactor;
public:
    void EndStep();
    /** \brief the constructor  */
    Spider_Juvenile(int x, int y, Landscape* L, Spider_Population_Manager* SpPM);
    /** \brief Used to reinitialise reused objects  */
    virtual void ReInit(int x, int y, Landscape* L, Spider_Population_Manager* SpPM);
    /** \brief The BeginStep code  */
    virtual void BeginStep();
    /** \brief The Step code  */
    virtual void Step();
    /** \brief Determines the impact of any farm management events at the juvenile's location  */
    virtual bool OnFarmEvent(FarmToDo event) { return true; }
    /** \brief Used to impose extra mortaltiy to those spiderlings that don't reach a minimum developmental stage by the end of the year  */
    virtual void SpecialWinterMort();
protected:
    /** \brief The behavioural state development  */
    virtual TTypesOfSpiderState st_Develop();
    /** \brief The behavioural state assess habitat  */
    virtual TTypesOfSpiderState st_AssessHabitat() {
        return AssessHabitat();
    };
    /** \brief The behavioural state balloon  */
    virtual TTypesOfSpiderState st_Balloon();
    /** \brief The bheavioural state walk  */
    virtual TTypesOfSpiderState st_Walk();
    /** \brief The behavioural state maturation  */
    virtual void Maturation();
    /** \brief Determines the ballooning mortality associated with distance dist  */
    virtual bool BallooningMortality(int dist);
    /** \brief Carry out ballooning in a given direction and distance  */
    virtual int BalloonTo(int direction, int distance);
    /** \brief Walk in a given direction  */
    virtual int WalkTo(int direction);
    /** \brief Evaluates the habitat at current location  */
    virtual TTypesOfSpiderState AssessHabitat();
    /** \brief Carries out ballooning  */
    virtual int Balloon();
    /** \brief Carries out walking  */
    virtual int Walk();
    /** \brief Evaluates food status at current location  */
    virtual SpiderFoodQuality AssessFood();
    /** \brief Returns the movement map value at current location  */
    virtual SpiderFoodQuality CheckToleTovIndex();
    /** \brief Increments bad habitat days up to max of 39  */
    virtual void AddToBadHabitatDays() { if (m_BadHabitatDays < 39) m_BadHabitatDays++; }
    /** \brief Collembola prey link at the end of the day: sludge dose and output (no-op if off) */
    void PreyLinkEndStep(int a_stage);
    /** \brief For extension in descendent classes to calculate drought days for mortality  */
    virtual void CalcDrought() {}
};
//------------------------------------------------------------------------------

/** \brief The generic base class for female spiders  */
/**
 * @class Spider_Female
 * @brief Generic base class for adult (reproductively mature) female spiders
 * @details
 * Inherits the juvenile dispersal and habitat-assessment machinery from
 * Spider_Juvenile and adds reproduction: day-degree accumulation toward
 * the next egg sac scaled by food quality (st_Reproduce), egg-sac creation
 * subject to local egg-density dependence (ProduceEggSac/CreateEggSac),
 * a fixed maximum lifespan cull (BeginStep, 365 days), and daily background
 * mortality. Species classes typically only override
 * CalculateEggsPerEggSac() (clutch size), CalcDrought(), and OnFarmEvent().
 */
class Spider_Female : public Spider_Juvenile
{
// Attributes
public:
    /** \brief Daydegrees threshold needed to produce an eggsac  */
    static double m_EggProducConst;
    /** \brief The maximum number of eggs possible  */
    static int m_Max_Egg_Production;
    /** \brief Daily mortality probability  */
    static int m_DailyFemaleMort;
protected:
    /** \brief Day degrees sum for eggsac production  */
    double m_EggSacDegrees;
    /** \brief Record of the number of eggs produced  */
    int m_EggsProduced;
    /** \brief Limits the age to which the female spider can reach  */
    int m_lifespan;
// Methods
public:
void EndStep();
    /** \brief The construtor  */
    Spider_Female(int x, int y, Landscape* L, Spider_Population_Manager* EPM);
    /** \brief Reinitialise reused objects  */
    void ReInit(int x, int y, Landscape* L, Spider_Population_Manager* EPM);
    /** \brief The BeingStep code  */
    virtual void BeginStep();
    /** \brief The Step code  */
    virtual void Step();
    /** \brief Determines the impact of any farm management events at the female's location  */
    virtual bool OnFarmEvent(FarmToDo event) { return true; }
    /** \brief Reset eggsac day degrees counter to zero  */
    void ZeroEggSacDegrees() { m_EggSacDegrees = 0; }
protected:
    /** \brief The behavioural state reproduce  */
    int st_Reproduce();
    /** \brief Produce an eggsac at current location  */
    bool ProduceEggSac();
    /** \brief Determines the number of eggs per egg sac - This must be overidden in descendent classes */
    virtual int CalculateEggsPerEggSac() { return 0; }
    /** \brief Creates the egg sac in the system */
    void CreateEggSac(int a_NoEggs);
    /** \brief The behavioural state balloon  */
    virtual TTypesOfSpiderState st_Balloon();
    /** \brief the behavioural state walk  */
    virtual TTypesOfSpiderState st_Walk();
};
//------------------------------------------------------------------------------

#endif

