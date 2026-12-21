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
\brief
\file
Hare_all.h - contains the headers for all hare related classes\n
*/
/**
\file
\n
By C.J.Topping  May 2008\n
\n
*/

//---------------------------------------------------------------------------
#ifndef HaresH
#define HaresH


#include <mutex>
//---------------------------------------------------------------------------

class THare;
class THare_Population_Manager;
class Hare_Female;

//------------------------------------------------------------------------------
/**
Type definition for a list of hares
*/
typedef vector<THare*> TListOfHares;
//---------------------------------------------------------------------------

/**
Enumerator for hare object types
*/
typedef enum {
	hob_Infant,
	hob_Young,
	hob_Juvenile,
	hob_Male,
	hob_Female,
	hob_Foobar
}Hare_Object;

/**
	\brief
	Enumerator for hare behavioural states
*/
typedef enum {
	tohs_InitialState = 0,
	tohs_NextStage,
	tohs_Developing,
	tohs_Dispersal,
	tohs_Foraging,
	tohs_Resting,
	tohs_ReproBehaviour,
	tohs_Running,
	tohs_Dying,
	tohs_DestroyObject // Used to signal that all necessary behaviour is
	// done, safe to remove the object
}TTypeOfHareState;

/**
	\brief
	Enumerator for hare activities
*/
typedef enum {
	activity_Resting = 0,
	activity_Running,
	activity_Foraging,
	activity_Walking,
	activity_Dispersal,
	activity_Recovery,
	activity_oestrouscycle,
	activity_inoestrous,
	activity_gestation,
	activity_givebirth,
	activity_lactation,
	activity_nonAdult
}TTypeOfActivity;


/**
\brief
Data entry for mark release recapture data MRR_Data
*/
struct MRR_Entry {
	int m_HareRefNum;
	int m_trappings1;
	int m_trappings2;
};

/**
\brief
Class for running mark-release-recapture experiments
*/
class MRR_Data {
public:
	MRR_Data();
	void AddEntry(int a_RefNum);
	void OutputToFile();
	void IncTrapping() { m_currenttrapping++; }

protected:
	// Class for the MRR data before it is written to file-
	int m_currenttrapping;
	vector<MRR_Entry> m_Entries;
};

/**
\brief
Class used to pass hare information to CreateObjects
*/
class struct_Hare {
public:
	int x;
	int y;
	int age;
	Landscape* L;
	THare_Population_Manager* HM;
	Hare_Female* Mum;
	int RefNum;
	double weight;
};

/*-------------------------------------------------------------------------------------------
--------------------------------------    THARE    ------------------------------------------
---------------------------------------------------------------------------------------------*/
/**
\brief Abstract base for all hare life-stage agents; holds shared state and the daily energy budget.

THare represents a single European brown hare (\em Lepus \em europaeus) as an
individual agent and is specialised by five life-stage subclasses
(Hare_Infant, Hare_Young, Hare_Juvenile, Hare_Male, Hare_Female). It carries the
state and behaviour common to all stages and runs each individual as a
behavioural state machine (foraging, resting, developing, dispersal, reproductive
behaviour, running/escape, dying) scheduled through BeginStep / Step / EndStep by
THare_Population_Manager.

\par Biological basis
The model is energetics-driven: a daily energy budget is the currency linking
foraging, growth, reproduction, movement and survival, in the physiology- and
behaviour-based individual-modelling tradition
(\ref HareRef_Stillman2001 "Stillman et al. 2001"; \ref HareRef_ToppingOdderskaer2004 "Topping & Odderskaer 2004";
\ref HareRef_Rizzotto1997 "Rizzotto & Focardi 1997"). Energetic relationships are
grounded in \ref HareRef_Hacklander2002a "Hacklander et al. (2002a)" for leverets,
\ref HareRef_McNab1988 "McNab (1988)" for adult allometry,
\ref HareRef_Taylor1982 "Taylor et al. (1982)" for the cost of transport, and
\ref HareRef_Robbins1993 "Robbins (1993)" / \ref HareRef_Belovsky1984 "Belovsky (1984)"
for body composition.

\par Implementation approach
Daily time step on a 1 m^2 raster landscape (~10 x 10 km, wrap-around). Each day
balances intake (Forage) against resting metabolism (GetRMR), activity, growth and
reproduction; a persistent deficit drives weight loss then starvation. Energetic
and growth quantities are precomputed once into lookup tables and indexed at run
time.

\par Key assumptions
- Energy balance, not explicit cognition, resolves individual decisions.
- All individuals in a cell experience the same vegetation and weather.
- Hares read the environment but do not modify it (one-way information flow).

\par Limitations
- Home-range fidelity and dispersal are deliberately simplified (a daily peg; a
  single obligate juvenile dispersal step).
- Several regulating relationships are calibrated rather than measured (members
  flagged [C]).

\see THare_Population_Manager, Hare_Female, \ref hare_references "References"
*/
class THare : public TAnimal {
	/**
	   Inherits m_Location_x, m_Location_y, m_OurLandscape and general step behaviour from TAnimal
	*/
protected:
	// Attributes
	/**
	\brief State variable - current behavioural state.
	\details One of: foraging, resting, developing, dispersal, reproductive
	behaviour, running (escape), dying. Transitions are driven mainly by internal
	condition (energy balance) and stimuli.
	*/
	TTypeOfHareState m_CurrentHState;
	/**
	\brief State variable - age of the individual (days).
	*/
	int m_Age = 0;
	/**
	\brief State variable - the life-stage type of the hare (infant/young/juvenile/male/female).
	*/
	Hare_Object m_Type;
	/**
	\brief State variable - body weight.
	\details Units: g DRY weight (not live weight). The dry-weight basis is
	load-bearing: all energetic and reproductive conversions assume it. Realised
	weight is energy-limited (growth curve fitted to
	\ref HareRef_Pielowski1971a "Pielowski 1971a" [G]; live max ~5.2 kg).
	*/
	double m_weight = 0.0;
	/**
	\brief State variable - body weight on the previous day (g dry weight).
	\details Used for growth-direction (weight-loss) tests in the starvation rule.
	*/
	double m_old_weight = 0.0;
	/**
	\brief
	Pointer to the hare's mum 
	*/
	Hare_Female* m_MyMum = nullptr;
	/**
	\brief
	Pointer to the hare population manager */
	THare_Population_Manager* m_OurPopulationManager;
	/**
	\brief State variable - physiological lifespan (days), age of natural death if nothing kills the hare first.
	\details Drawn around an upper bound of ~12.5 yr with a variation term
	(\ref HareRef_Pielowski1971b "Pielowski 1971b" [G]; range 8-12.5 yr).
	*/
	int m_Lifespan = 0;
	/**
	\brief State variable - potential activity time per day (minutes, of a 1440-minute budget).
	*/
	int m_ActivityTime = 0;
	/**
	\brief State variable - consecutive days in negative energy balance / weight loss (days).
	\details Drives the stage-specific starvation rule (Process 7). [C] thresholds.
	*/
	int m_StarvationDays = 0;
	/**
	\brief State variable - fat reserve / energy depot (g fat).
	\details Max ~4% of live weight (cfg_AdultMaxFat) [G]; fat = 7% live weight /
	21% dry matter (\ref HareRef_Robbins1993 "Robbins 1993").
	*/
	double m_fatReserve = 0.0;
	/**
	\brief State variable - energy available today (kJ); may be negative (deficit).
	*/
	double m_TodaysEnergy = 0.0;
	/**
	\brief State variable - cap on daily energy intake (kJ), expressed as a multiplier of RMR.
	*/
	double m_EnergyMax = 0.0;;
	/**
	\brief Energy cost of running (kJ m^-1), weight-indexed.
	\details Cost of transport COT = 10.7*w^(-0.316) kJ kg^-1 km^-1
	(\ref HareRef_Taylor1982 "Taylor et al. 1982"; Appendix II eqn 6) [G].
	*/
	double m_KJRunning = 0.0;; // KJ/metre
	/**
	\brief Energy cost of walking (kJ m^-1), weight-indexed.
	\details Same cost-of-transport relation as m_KJRunning
	(\ref HareRef_Taylor1982 "Taylor et al. 1982") [G].
	*/
	double m_KJWalking = 0.0; // KJ/metre
	/**
	\brief Energy cost of foraging activity (kJ min^-1), weight-indexed.
	*/
	double m_KJForaging = 0.0;; // KJ/minute
	/**
	\brief Running speed (m min^-1).
	*/
	double m_SpeedRunning = 0.0;; // metre/min
	/**
	\brief Walking speed (m min^-1).
	*/
	double m_SpeedWalking = 0.0;; // metre/min
	/**
	\brief State variable - energy obtained from foraging/feeding (kJ day^-1).
	*/
	double m_foragingenergy = 0.0;;
	/**
	\brief State variable - home-range attractor ("peg") x-coordinate (m).
	\details In the current calibrated baseline the peg is set to the previous
	day's END location (cfg_hare_peg_inertia = 1.00) [C]; within-day return
	probability ~ d^2 / 5000 using Manhattan distance d (cfg_hare_pegmoveto_chance) [C].
	Differs from the original 2010 description (C = 500000, drag 0.1, Euclidean).
	\see THare::MovePeg
	*/
	int m_peg_x = 0;
	/**
	\brief State variable - home-range attractor ("peg") y-coordinate (m). \see m_peg_x
	*/
	int m_peg_y = 0;
	/**
	\brief State variable - unique hare reference number; also encodes sex.
	*/
	int m_RefNum = 0;

	/**
	\brief State variable - experienced local density (alternative density-dependent configurations).
	*/
	int m_experiencedDensity = 0;
	/**
	\brief State variable - previous year's local density (alternative density-dependent configurations).
	*/
	int m_lastYearsDensity = 0;
	/**
	\brief State variable - density-dependence index (alternative density-dependent configurations).
	*/
	int m_ddindex = 0;
	/**
	\brief State variable - daily local density over the year (count per day, 365 entries).
	\details The active interference input: local density d feeds I = 1 - e^(d*s),
	s = cfg_HareInterferenceConstant = -0.03 [C]. Density is read from a coarse grid
	(256 m radius, realised as a 512 m grid cell; __DENSITYSHIFT 9). This is the
	model's primary density-dependent regulation route (Process 8).
	*/
	int m_expDensity[365] = {};
	/**
	\brief State variable - running sum of local density (alternative density-dependent configurations).
	*/
	int m_DensitySum = 0;
	/**
	\brief Flag for sickness - used in conjunction with disease configurations.
	*/
	bool m_IamSick = false;

	/**
	\brief State variable - current body burden of pesticide (dose units).
	\details Present only when the runtime pesticide module is enabled
	(HARE_PESTICIDERESPONSE_ON, off by default); not part of the core demographic model.
	*/
	double m_pesticide_burden = 0.0;;
	/**
	\brief State variable - daily degradation rate of the pesticide in the body.
	*/
	double m_pesticidedegradationrate = 0.0;;
	/**
	\brief Flag to indicate pesticide effects (e.g. endocrine disruptors with delayed effects until birth).
	*/
	bool m_pesticideInfluenced1 = false;

public:
	/**
	\brief
	Will hold and array of palatability for hare for each tov type. Most are 1, but unpalatable vegetation can be specified here
	*/
	static double* m_vegPalatability;;
	// Methods
	/**
	\brief
	Constructor
	*/
	THare(int p_x, int p_y, Landscape* p_L, THare_Population_Manager* p_PPM);
	/**
	\brief
	Object Initiation
	*/
	void THareInit(int p_x, int p_y, THare_Population_Manager* p_PPM);
	/**
	\brief
	Destructor
	*/
	~THare() override;
	/**
	\brief
	Base implementation only - reimplemented
	*/
	virtual TTypeOfHareState st_Dispersal();
	/**
	\brief
	Base implementation only - reimplemented
	*/
	void BeginStep(void) override {
	}
	/**
	\brief
	Base implementation only - reimplemented
	*/
	void Step(void) override {
	}
	/**
	\brief
	Base implementation only - reimplemented
	*/
	void EndStep(void) override { MovePeg(); }

	// Interface Functions
	/**
	Provide the weight of the hare.
	*/
	double GetWeight() { return m_weight; }
	/**
	 \brief
	 Provide the wet weight of the hare.
	 */
	/**
	Uses a standard multiplier of 3.8 to convert dry to wet weight, then adds the fat (no water here).
	*/
	double GetTotalWeight() { return m_weight * 3.8 + m_fatReserve; }

	/** \brief
	 * Provide the age of the hare
	 */
	int GetAge() { return m_Age; }
	/**
	\brief
	Inform Mum that we are dead
	*/
	/**
	Really a Hare_Infant method. Implemented here because it is needed only for debug.
	*/
	void ON_MumDead(Hare_Female* a_Mum) {
		if (a_Mum != m_MyMum)
		{
			m_OurLandscape->Warn("Hare_Infant::On_MumDead  - not my mum!!", "");
			exit(1);
		}
		// I am now an orphan
		m_MyMum = nullptr;
	}
	/**
	\brief
	Set the mother pointer. Reimplemented in Hare_Infant
	*/
	static void SetMum(Hare_Female* /*a_af*/) {
	}
	/**
	\brief
	Get the mother pointer
	*/
	Hare_Female* GetMum() { return m_MyMum; }
	/**
	\brief
	Get todays RMR
	*/
	double GetRMR();
	/**
	\brief
	Test for predation
	*/
	virtual bool WasPredated();
	/**
	\brief
	Get the refnum for this hare
	*/
	int GetRefNum() { return m_RefNum; }
	/**
	\brief
	Mortality - overridden in descendent classes
	*/
	virtual void ON_Dead(void) {
	}
	/**
	\brief
	Loads static member m_vegPalatability with data
	*/
	void loadVegPalatability(void);

protected:
	/**
	\brief
	Run a distance in a direction
	*/
	bool Run(int a_dist, int a_direction);
	/**
	\brief
	Adjust energy balance for an activity
	*/
	void EnergyBalance(TTypeOfActivity a_activity, int dist);
	/**
	\brief
	Adjust time budger for an activity
	*/
	void TimeBudget(TTypeOfActivity a_activity, int dist);
	/**
	\brief
	Tidy up before removing the object on death
	*/
	void st_Dying();
	/**
	\brief
	Run
	*/
	virtual void Running(int a_max_dist);
	/**
	\brief
	Walking
	*/
	void Walking(int a_dist, int a_direction);
	/**
	\brief
	Foraging
	*/
	double Forage(int& time); // Returns energy obtained
	/**
	\brief
	Foraging but also incorporating pesticide exposure.
	*/
	double ForageP(int& time); // Returns energy obtained
	/**
	\brief
	Handles internal effects of pesticide exposure. If any effects are needed this method must be re-implemented by descendent classes.
	*/
	virtual void InternalPesticideHandlingAndResponse();
	/**
	\brief
	Handles internal effects of endocrine distrupter pesticide exposure. If any effects are needed this method must be re-implemented by descendent classes.
	*/
	virtual void GeneralEndocrineDisruptor(double /* a_pesticide_dose */) {
	}
	/**
	\brief
	Handles internal effects of organophosphate pesticide exposure. If any effects are needed this method must be re-implemented by descendent classes.
	*/
	virtual void GeneralOrganoPhosphate(double /* a_pesticide_dose */) {
	}
	/**
	\brief
	Forage from an area
	*/
	double ForageSquare(int a_x, int a_y);
	/**
	\brief
	Forage from an area and resturn pesticide exposure as well as food
	*/
	double ForageSquareP(int a_x, int a_y, double* a_pestexposure);
	/**
	\brief
	Get peg distance
	*/
	int GetPegDistance();
	/**
	\brief
	Get attractive force of peg
	*/
	int GetPegPull();
	/**
	\brief
	Get direction of peg
	*/
	int GetPegDirection();
	/**
	\brief
	Move the peg according to attraction forces
	*/
	void MovePeg();
	/**
	\brief
	Do we require a response to a farm event
	*/
	bool OnFarmEvent(FarmToDo event) override;
};

/**
\brief Schedules the hare population each day and resolves cross-individual processes.

Coordinates all hares in the simulation: creates and destroys individuals,
advances the daily schedule (DoFirst / BeginStep / Step / EndStep / DoLast), and
resolves interactions that cannot be handled by a single agent in isolation -
most importantly the female-to-young energy (milk) transfer, which requires a
defined ordering. Holds the shared energetic/growth lookup tables and the
population-level output probes (POM, Ripley, AOR, MRR).

\par Biological basis
Population-level pattern emerges from individual energetics and behaviour
(\ref HareRef_DeAngelis2003 "DeAngelis & Mooij 2003"; \ref HareRef_Grimm2006 "Grimm et al. 2006").
On the predator-free, non-dispersing Illumø reference population, regulation was
hypothesised to act through condition-mediated, density-dependent processes
(\ref HareRef_Abildgaard1972 "Abildgård et al. 1972").

\par Implementation approach
Inherits the ALMaSS Population_Manager (\ref HareRef_ToppingDuan2024b "Topping & Duan 2024b").
Litter sizes are drawn from month-specific normal distributions
(CalcLitterSize / GetLitterSize) parameterised from
\ref HareRef_Hansen1992 "Hansen (1992)". RMR is served from precomputed age/weight
tables via GetRMR. The interference lookup is precomputed from
cfg_HareInterferenceConstant.

\see THare, Hare_Female, \ref hare_references "References"
*/
class THare_Population_Manager : public Population_Manager {
public:
	// Methods
	THare_Population_Manager(Landscape* L);
	~THare_Population_Manager(void) override;
	/** \brief Output method */
	void TheAOROutputProbe() override;
	void CreateObjects(int ob_type, TAnimal* pvo, void* null, struct_Hare* data, int number);
	/**
	\brief
	Returns the RMR given a specific age and mass
	*/
	double GetRMR(int a_age, double a_size);
	/**
	\brief
	Get the next ID number available
	*/
	int GetHareRefNum() { return ++m_RefNums; }
	/**
	Get the maximum daily energy needed for growth for this a_age
	*/
	double GetMaxDailyGrowthEnergy(int a_age) {
#ifdef __BOUNDSCHECK
	   if ((a_age<0) || (a_age>5000)) {
		     m_TheLandscape->Warn( "Hare GetMaxDailyGrowthEnergy a_age out of bounds", NULL );
			 exit( 1 );
	   }
#endif
		return m_MaxDailyGrowthEnergy[a_age];
	}
	/**
	\brief
	Get the maximum daily energy needed for growth for this a_age for use in protein construction
	*/
	double GetMaxDailyGrowthEnergyP(int a_age) {
#ifdef __BOUNDSCHECK
	   if ((a_age<0) || (a_age>5000)) {
		     m_TheLandscape->Warn( "Hare GetMaxDailyGrowthEnergyP a_age out of bounds", NULL );
			 exit( 1 );
	   }
#endif
		return m_MaxDailyGrowthEnergyP[a_age];
	}
	/**
	\brief
	Get the maximum daily energy needed for growth for this a_age for use in fat construction
	*/
	double GetMaxDailyGrowthEnergyF(int a_age) {
#ifdef __BOUNDSCHECK
	   if ((a_age<0) || (a_age>5000)) {
		     m_TheLandscape->Warn( "Hare GetMaxDailyGrowthEnergyF a_age out of bounds", NULL );
			 exit( 1 );
	   }
#endif
		return m_MaxDailyGrowthEnergyF[a_age];
	}
	/**
	\brief
	Get the growth efficiency for this a_age
	*/
	double GetGrowthEfficiency(int a_age) {
#ifdef __BOUNDSCHECK
	   if ((a_age<0) || (a_age>5000)) {
		     m_TheLandscape->Warn( "Hare GetGrowthEfficiency a_age out of bounds", NULL );
			 exit( 1 );
	   }
#endif
		return m_GrowthEfficiency[a_age];
	}
	/**
	\brief
	Get the growth efficiency for this a_age for creating protein
	*/
	double GetGrowthEfficiencyP(int a_age) {
#ifdef __BOUNDSCHECK
	   if ((a_age<0) || (a_age>5000)) {
		     m_TheLandscape->Warn( "Hare GetGrowthEfficiencyP a_age out of bounds", NULL );
			 exit( 1 );
	   }
#endif
		return m_GrowthEfficiencyP[a_age];
	}
	/**
	\brief
	Get the growth efficiency for this a_age for creating fat
	*/
	double GetGrowthEfficiencyF(int a_age) {
#ifdef __BOUNDSCHECK
	   if ((a_age<0) || (a_age>5000)) {
		     m_TheLandscape->Warn( "Hare m_GrowthEfficiencyF a_age out of bounds", NULL );
			 exit( 1 );
	   }
#endif
		return m_GrowthEfficiencyF[a_age];
	}
	/**
	\brief
	Get the cost of moving 1m in KJ dependent upon mass (
	*/
	double GetKJperM(int a_size) {
#ifdef __BOUNDSCHECK
	   if ((a_size<0) || (a_size>7000)) {
		   m_TheLandscape->Warn( "Hare GetKJperM a_size out of bounds", std::to_string(a_size) );
		   exit( 1 );
	   }
#endif
		return m_KJperM[a_size];
	}
	int GetLitterSize(int noLitters);
	/**
	\brief
	Density function - adds one to the density in the square containing by x,y. Each square is 256x256m in size
	*/
	void AddHareDensity(int x, int y, Hare_Object a_type) {
		m_DensityMap[a_type][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT]++;
	}
	/**
	\brief
	Density function - subtracts one from the density in the square containing by x,y. Each square is 256x256m in size
	*/
	void SubtractHareDensity(int x, int y, Hare_Object a_type) {
		m_DensityMap[a_type][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT]--;
	}
	/**
	\brief
	Density function - returns the density of infants in the square containing by x,y. Each square is 256x256m in size
	*/
	int GetInfantDensity(int x, int y) { return m_DensityMap[hob_Infant][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT]; }
	/**
	\brief
	Density function - returns the density of young in the square containing by x,y. Each square is 256x256m in size
	*/
	int GetYoungDensity(int x, int y) { return m_DensityMap[hob_Young][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT]; }
	/**
	\brief
	Density function - returns the density of juveniles in the square containing by x,y. Each square is 256x256m in size
	*/
	int GetJuvenileDensity(int x, int y) {
		return m_DensityMap[hob_Juvenile][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT];
	}
	/**
	\brief
	Density function - returns the density of males in the square containing by x,y. Each square is 256x256m in size
	*/
	int GetMaleDensity(int x, int y) { return m_DensityMap[hob_Male][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT]; }
	/**
	\brief
	Density function - returns the density of females in the square containing by x,y. Each square is 256x256m in size
	*/
	int GetFemaleDensity(int x, int y) { return m_DensityMap[hob_Female][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT]; }
	/**
	\brief
	Density function - returns the density of all hares in the square containing by x,y. Each square is 256x256m in size
	*/
	int GetTotalDensity(int x, int y) { return m_DensityMap[5][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT]; }
	/**
	\brief
	Density function - returns the density of adults in the square containing by x,y. Each square is 256x256m in size
	*/
	int GetAdultDensity(int x, int y) {
		return m_DensityMap[hob_Male][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT] + m_DensityMap[hob_Female][x >>
			__DENSITYSHIFT][y >> __DENSITYSHIFT];
	}
	/**
	\brief
	Density function - returns the density of adults in the square containing by x,y, but for last year at this time. Each square is 256x256m in size
	*/
	int GetDelayedAdultDensity(int x, int y) {
		return m_DensityMap[6][x >> __DENSITYSHIFT][y >> __DENSITYSHIFT];
	}
	/**
	\brief
	Return the proportion of time used in communicating with con-specifics.
	*/
	/**
	Based on:\n
	          m_Interference[i]=exp(i*cfg_HareInterferenceConstant)
	*/
	double GetInterference(int h) {
#ifdef __BOUNDSCHECK
	   if ((h<0) || (h>2499)) {
		     g_msg->Warn( "Hare Interference range out of bounds", std::to_string(h) );
			 exit( 1 );
	   }
#endif
		return m_Interference[h]; //[m_variableDD];
	}
	/**
	\brief
	Get stored polygon food quality
	*/
	double GetPolyFood(int a_poly) { return m_PolyFood[a_poly]; }
	/**
	\brief
	Set polygon food quality
	*/
	void SetPolyFood(int a_poly, double a_value) { m_PolyFood[a_poly] = a_value; }
	/** 	
	\brief
	BodyBurden output 
	*/
	void BodyBurdenOut(int a_year, int a_day, double a_bb, double a_mgkg) {
		fprintf(BodyBurdenPrb, "%d\t%d\t%g\t%g\n", a_year, a_day, a_bb, a_mgkg);
	}

	/**
	\brief	Input variable - Juvenile mortality rate
	*/
	double m_JuvMortRate;
	/**
	\brief	Input variable - Adult mortality rate
	*/
	double m_AdultMortRate;
	/**
	\brief	Input variable - Young mortality rate
	*/
	double m_YoungMortRate;
	/**
	\brief	Variable for adding stochasticity
	*/
	float m_GoodYearBadYear;
	/**
	\brief	Array for storing minimum acceptable size with age
	*/
	double m_DMWeight[5001];
	/**
	\brief	Input variable - Threshold density dependence level
	*/
	int m_HareThresholdDD;

protected:
	// Attributes
	/**	\brief	The last hare ID used	*/
	int m_RefNums;
	/** \brief Hunting Bag */
	int m_shot;
	/**	\brief	Stochasticity around mortality parameters	*/
	double m_MortStochast;
	/**	\brief	Array storing density-dependence effect with density	*/
	double m_Interference[2500];
	//[21]; // this limit should never be reached, but it may be under debugging tests so watch out.
	/**	\brief	Array storing densities measured in different ways	*/
	int m_DensityMap[8][200][200]; //NB maps larger than 50km in any one dimension -> memory overun
	/**	\brief	Used to vary the density dependence each year	*/
	int m_variableDD;
	/**	\brief	Storage for litter size distributions (not used in default config)	*/
	int m_LitterSize[12][7];
	/**	\brief	Temporary storage	*/
	double* m_PolyFood;
	// Energetic constants will go into these arrays
	// They are filled by the Init method
	/**	\brief	Precalculated RMR with age	*/
	double m_RMR[2][366]; // Will also needs bounds checking
	/**	\brief	Precalculated max growth energy requirement with size	*/
	double m_MaxDailyGrowthEnergy[5001]; // Will also needs bounds checking
	/**	\brief	Precalculated growth efficiency with size	*/
	double m_GrowthEfficiency[5001]; // Will also needs bounds checking
	/**	\brief	Precalculated max growth energy requirement with size for protein	*/
	double m_MaxDailyGrowthEnergyP[5001]; // Will also needs bounds checking
	/**	\brief	Precalculated max growth energy requirement with size for fat	*/
	double m_MaxDailyGrowthEnergyF[5001]; // Will also needs bounds checking
	/**	\brief	Precalculated growth efficiency for protein with size	*/
	double m_GrowthEfficiencyP[5001]; // Will also needs bounds checking
	/**	\brief	Precalculated growth efficiency for fat with size	*/
	double m_GrowthEfficiencyF[5001]; // Will also needs bounds checking
	/**	\brief	Precalculated cost of locomotion - KJ per m per kg	*/
	double m_KJperM[7001];
	/**	\brief	Data structure for MarkReleaseRecapture expts	*/
	MRR_Data* m_OurMRRData;
	/** Probe for pestidcide output/testing */
	FILE* BodyBurdenPrb;
	// Methods
	void Init();
	void CalcLitterSize(double mean, double SD, int litter);
	//   virtual bool StepFinished();
	void DoFirst() override;
	//   virtual void DoBefore(){}
	//   virtual void DoAfter(){}
	void DoLast() override;
	void POMOutputs();
	void MRROutputs();
	/**	\brief	Standard spatial output	*/
	virtual void TheRipleysOutputProbe(FILE* a_prb);
	/**	\brief	An extra global mortality	*/
	void ExtraPopMort(void);
	void Hunting(void);
	void HuntingGrid(void);
	void HuntingDifferentiatedBeetleBankArea(void);
	void Catastrophe() override;
};

/**
\brief Leveret 0-10 days: immobile, milk-dependent.

\par Biological basis
Precocial but nest-bound in the first days; resting metabolism is strongly age-
and temperature-dependent and needs are met by milk
(\ref HareRef_Hacklander2002a "Hacklander et al. 2002a").
\par Implementation
No foraging movement; energy arrives via ON_BeingFed from the dam; constant
target gain of 26 g day^-1 [G] where energy allows; deterministic death after 4
consecutive weight-loss days [C] (cfg_infant_starvation_threshold). Transitions to
Hare_Young at >10 days.
\see Hare_Female, \ref hare_references "References"
*/
class Hare_Infant : public THare {
public:
	void BeginStep(void) override;
	void Step(void) override;
	void EndStep(void) override;
	/**
	\brief
	Hare infant constructor
	*/
	Hare_Infant(int p_x, int p_y, Landscape* p_L, THare_Population_Manager* p_PPM);
	/** \brief Infant object reinitiation*/
	void ReInit(struct_Hare a_data);
	/** \brief Object initiation */
	void Init();
	/**
	\brief
	Hare infant destructor
	*/
	~Hare_Infant() override;
	// Interface Functions
	/**
	\brief
	This hare has been killed
	*/
	void ON_Dead() override;
	void ON_BeingFed(double a_someMilk);
	/**
	\brief
	Set the weight.
	*/
	/**
	This is only used when a hare is born, so no need to have it in the base class
	*/
	void SetWeight(double w) { m_weight = w; }
	/**
	\brief
	Set the mother pointer.
	*/
	void SetMum(Hare_Female* a_af) { m_MyMum = a_af; }

protected:
	TTypeOfHareState st_Developing();
	void st_NextStage();
	/**
	\brief
	Do we require a response to a farm event
	*/
	bool OnFarmEvent(FarmToDo event) override;
	// Attributes
};

/**
\brief Leveret 11-35 days: low mobility, milk plus solid food.

\par Biological basis
Mixed milk/solid intake, the solid share rising with age and temperature
(\ref HareRef_Hacklander2002a "Hacklander et al. 2002a"; see g_PropSolidFood).
\par Implementation
Limited foraging; weaned at 35 days -> Hare_Juvenile. Deterministic death after 4
consecutive weight-loss days [C] (cfg_young_starvation_threshold).
\see \ref hare_references "References"
*/
class Hare_Young : public Hare_Infant {
public:
	void BeginStep(void) override;
	void Step(void) override;
	void EndStep(void) override;
	Hare_Young(int p_x, int p_y, Landscape* p_L, THare_Population_Manager* p_PPM, double p_weight);
	/** \brief Young object reinitiation*/
	void ReInit(struct_Hare a_data);
	/** \brief Object initiation */
	void Init(double p_weight);
	~Hare_Young() override;
	// Interface
	/**
	\brief
	This hare has been killed
	*/
	void ON_Dead() override;

protected:
	TTypeOfHareState st_Developing();
	/**
	\brief
	Not used
	*/
	TTypeOfHareState st_Dispersal() override;
	/**
	\brief
	Young foraging
	*/
	TTypeOfHareState st_Foraging();
	/**
	\brief
	Maturation to Hare_Juvenile
	*/
	void st_NextStage();
	/**
	\brief
	Resting
	*/
	TTypeOfHareState st_Resting();
	/**
	\brief
	Response to farm actions
	*/
	bool OnFarmEvent(FarmToDo event) override;
};

/**
\brief Juvenile 36-365 days: fully mobile, non-reproductive.

\par Biological basis
Energy-limited growth toward the first-year asymptote, maximum first-year weight
at ~240 days (\ref HareRef_Pielowski1971a "Pielowski 1971a").
\par Implementation
Full foraging and peg-based home-range movement; one obligate natal dispersal
step on entry (100-1100 m) [C]; threshold-then-probabilistic starvation (8 deficit
days, then ~0.75 day^-1) [C]. Matures to adult (Hare_Male/Hare_Female) at >=180
days within the breeding season, else at one year.
\see Hare_Male, Hare_Female, \ref hare_references "References"
*/
class Hare_Juvenile : public THare {
public:
	void BeginStep(void) override;
	void Step(void) override;
	void EndStep(void) override;
	Hare_Juvenile(int p_x, int p_y, Landscape* p_L, THare_Population_Manager* p_PPM, double p_weight);
	/** \brief Juvenile object reinitiation*/
	void ReInit(struct_Hare a_data);
	/** \brief Object initiation */
	void Init(double p_weight);
	~Hare_Juvenile() override;
	// Interface
	void ON_Dead() override;

protected:
	// States
	virtual TTypeOfHareState st_Developing();
	/**
	\brief
	Juvenile Dispersal
	*/
	TTypeOfHareState st_Dispersal() override;
	/**
	\brief
	Juvenile foraging
	*/
	TTypeOfHareState st_Foraging();
	/**
	\brief
	Maturation to Hare_Male or Hare_Female
	*/
	void st_NextStage();
	/**
	\brief
	Juvenile Resting
	*/
	TTypeOfHareState st_Resting();
	// Methods
	/**
	\brief
	Test for maturation
	*/
	bool ShouldMature();
	/** \brief Test for mortality */
	bool WasPredated() override;
};

/**
\brief Adult male: as juvenile foraging/movement; provides mating presence within 1000 m.

\par Implementation
Adult allometric RMR (\ref HareRef_McNab1988 "McNab 1988"); adult starvation rule
(16 deficit days, then ~0.50 day^-1, age-interpolated below 370 days) [C]. A male
within 1000 m allows a receptive female to mate.
\see Hare_Juvenile, Hare_Female, \ref hare_references "References"
*/
class Hare_Male : public Hare_Juvenile {
public:
	void BeginStep(void) override;
	void Step(void) override;
	void EndStep(void) override;
	/**
	\brief
	Constructor
	*/
	Hare_Male(int p_x, int p_y, Landscape* p_L, THare_Population_Manager* p_PPM, double p_weight, int a_age, int a_Ref);
	/** \brief Male object reinitiation*/
	void ReInit(struct_Hare a_data);
	/** \brief Object initiation */
	void Init(double p_weight, int a_age, int a_Ref);
	/**
	\brief
	Destructor
	*/
	~Hare_Male() override;
	// Interface
	void ON_Dead() override;

protected:
	// States
	/**
	\brief
	Male Development
	*/
	TTypeOfHareState st_Developing() override;
	/**
	\brief
	Male Foraging
	*/
	TTypeOfHareState st_Foraging();
	/**
	\brief
	Male Resting
	*/
	static TTypeOfHareState st_Resting();
	/**
	\brief
	Currently Unused
	*/
	static TTypeOfHareState st_ReproBehaviour();
	// Methods
	/**	\brief	Handles internal effects of pesticide exposure. If any effects are needed this method must be re-implemented by descendent classes.	*/
	void InternalPesticideHandlingAndResponse() override;
	/**
	\brief
	Handles internal effects of endocrine distrupter pesticide exposure. If any effects are needed this method must be re-implemented by descendent classes.
	*/
	void GeneralEndocrineDisruptor(double /* a_pesticide_dose */) override;
	/**
	\brief
	Handles internal effects of organophosphate pesticide exposure. If any effects are needed this method must be re-implemented by descendent classes.
	*/
	void GeneralOrganoPhosphate(double /* a_pesticide_dose */) override;
};

/**
\brief Adult female: reproduction, gestation and lactation in addition to adult behaviour.

\par Biological basis
Lactation is the most energetically demanding phase
(\ref HareRef_Hacklander2002a "Hacklander et al. 2002a"; \ref HareRef_Hacklander2002b "2002b");
the seasonal litter pattern follows Danish farmland data
(\ref HareRef_Hansen1992 "Hansen 1992").
\par Implementation
Breeding is gated by season (day-of-year 18-240) [C] and condition (weight >= 780 g
[C]; fat > ~3% body weight [C]). A 21-day oestrous cycle and 41-day gestation;
foetal mass is drawn daily from fat reserves above a small floor. Litter size is
drawn from month-specific normal distributions [G]. During lactation the female
meets each leveret's requirement where she can, otherwise shares available energy
equally; if she must draw on body protein she ceases lactation and abandons the
litter.
\see Hare_Infant, THare_Population_Manager, \ref hare_references "References"
*/
class Hare_Female : public Hare_Juvenile {
protected:
	// Attributes
	/** \brief State variable - number of current dependent young (count). */
	int m_NoYoung;
	/** \brief State variable - litters produced this season (count; output). */
	int m_litter_no;
	/** \brief State variable - female is sterile this season (true/false). */
	bool m_sterile;
	//double m_SurplusEnergy;
	/** \brief State variable - days into the oestrous cycle (days; cycle length 21, counter to 20). */
	int m_OestrousCounter;
	/** \brief State variable - days into gestation (days; gestation 41). */
	int m_GestationCounter;
	/** \brief State variable - accumulated foetal/leveret material (g). */
	double m_LeveretMaterial;
	/** \brief State variable - current reproductive state (anoestrous / oestrous / pregnant / lactating). */
	TTypeOfActivity m_reproActivity;
	/** \brief State variable - pointers to current dependent young. */
	TListOfHares m_MyYoung;
	/** \brief Mutex guarding the young list (concurrent access). */
	std::mutex m_MyYoungMutex;

	/** \brief Update oestrous counter */
	void UpdateOestrous();
	/** \brief Update gestation counter */
	void UpdateGestation();
	/** \brief Produce a litter */
	void GiveBirth();
	/** \brief Find somewhere nice for the babies to hide */
	APoint PlaceYoung();
	/** \brief Lactation */
	void DoLactation();
	/** \brief Mate */
	void Mating();

public:
	/** \brief Female BeginStep */
	void BeginStep(void) override;
	/** \brief Female Step */
	void Step(void) override;
	/** \brief Female EndStep */
	void EndStep(void) override;
	/** \brief Female Constructor */
	Hare_Female(int p_x, int p_y, Landscape* p_L, THare_Population_Manager* p_PPM, double p_weight, int a_age,
	            int a_Ref);
	/** \brief Female object reinitiation*/
	void ReInit(struct_Hare a_data);
	/** \brief Object initiation */
	void Init(double p_weight, int a_age, int a_Ref);
	/** \brief Female Destructor */
	~Hare_Female() override;
	// Interface functions
	/** \brief Used to record energetic status */
	void dumpEnergy();
	/** \brief Female is sterile */
	void SetSterile() { m_sterile = true; }
	/** \brief The female is dead */
	void ON_Dead() override;
	/** \brief  Swap a young list pointer*/
	bool UpdateYoung(THare* a_old, THare* a_new);
	/** \brief Add a leveret to the list of kids */
	void AddYoung(THare* a_new);
	/** \brief A leveret has been killed */
	void ON_YoungKilled(THare* a_young);
	/** \brief A leveret has matured */
	void ON_RemoveYoung(THare* a_young);
	/** \brief Last leveret predated */
	void AllYoungKilled();
	/** \brief No more young to look after */
	void AllYoungMatured();
	// *** DeBugging Methods ***
	/** \brief Debug function */
	bool ON_AreYouMyMum(THare* a_young);
	/** \brief Debug function */
	bool SanityCheckYoungList();
	// *** End Debug ***

protected:
	// States
	/**
	\brief
	Female Dispersal
	*/
	TTypeOfHareState st_Dispersal() override;
	/**
	\brief
	Female Developing
	*/
	TTypeOfHareState st_Developing() override;
	/**
	\brief
	Female Foraging
	*/
	TTypeOfHareState st_Foraging();
	/**
	\brief
	Resting
	*/
	static TTypeOfHareState st_Resting();
	/**
	\brief
	Reproductive behaviour control
	*/
	TTypeOfHareState st_ReproBehaviour();
	//Methods
	/**	\brief	Handles internal effects of pesticide exposure. If any effects are needed this method must be re-implemented by descendent classes.	*/
	void InternalPesticideHandlingAndResponse() override;
	/**
	\brief
	Handles internal effects of endocrine distrupter pesticide exposure for female.
	*/
	void GeneralEndocrineDisruptor(double a_pesticide_dose) override;
	/**
	\brief
	Handles internal effects of organophosphate pesticide exposure for female.
	*/
	void GeneralOrganoPhosphate(double a_pesticide_dose) override;
};

//---------------------------------------------------------------------------
#endif
