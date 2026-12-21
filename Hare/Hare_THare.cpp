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

#include <cmath>
#include <iostream>
#include <fstream>
#ifdef __UNIX
#undef max
#endif
#include "../Landscape/ls.h"
#include "../BatchALMaSS/PopulationManager.h"
#include "../Hare/Hare_All.h"
#include "../Hare/Hare_toletov.h"



//---------------------------------------------------------------------------

extern CfgInt cfg_Hare_Recovery_Time;
// Physiological life-span
extern CfgInt cfg_hare_max_age;
extern CfgInt cfg_hare_max_age_var;
// extern CfgFloat cfg_Hare_StdKJWalking;
// extern CfgFloat cfg_Hare_StdKJForaging;
extern CfgInt cfg_hare_escape_dist;
extern CfgFloat cfg_Hare_StdSpeedWalking;
extern CfgFloat cfg_Hare_StdSpeedRunning;
extern CfgFloat cfg_ForageRestingRatio;
extern CfgFloat cfg_hare_ExtEff;
extern CfgInt cfg_hare_adult_predation;
extern CfgInt cfg_hare_minimum_breeding_weight;
static CfgFloat cfg_hare_lowfatextramort("HARE_LOWFATEXTRAMORT", CFG_CUSTOM, 10.0);
static CfgFloat cfg_hare_pesticidedegradationrate("HARE_PESTICIDEDEGRADATIONRATE", CFG_CUSTOM, 0.0);


//---------------------------------------------------------------------------
//       THARE CODE
//---------------------------------------------------------------------------
/**
THare constructor code
*/
THare::THare(int p_x, int p_y,
	Landscape* p_L, THare_Population_Manager* p_PPM) : TAnimal(p_x, p_y)
{
	THareInit(p_x, p_y, p_PPM);
}
//---------------------------------------------------------------------------
void THare::THareInit(int p_x, int p_y, THare_Population_Manager* p_PPM)
{
  // The THare constructor - only needs to know about the Hare Population
  // Manager
  m_OurPopulationManager=p_PPM;
  m_CurrentHState=tohs_InitialState;
  // Set the lifespan
  m_Lifespan=cfg_hare_max_age.value()+(g_random_fnc(cfg_hare_max_age_var.value()*2)-cfg_hare_max_age_var.value());
  // Energetic values - these can be overwritten by the constructor of
  // descendent classes
  m_KJRunning=0;
  m_KJWalking=0;
  m_KJForaging=0;
  m_SpeedRunning=cfg_Hare_StdSpeedRunning.value();
  m_SpeedWalking=cfg_Hare_StdSpeedWalking.value();
  m_fatReserve=0;
  m_StarvationDays=0;
  m_TodaysEnergy=0;
  //m_in_dispersal = false;
  //m_TimePerForageSquare= 13 * 13; // 24 squares
  m_ActivityTime=1440; // In the case of object creation, this cannot be set in the begin step
  m_foragingenergy=0.001; // a bit more than 0
  m_peg_x=p_x;
  m_peg_y=p_y;
  m_lastYearsDensity=0;
  m_experiencedDensity=0;
  for (int i=0; i<365; i++) m_expDensity[i]=0;
  m_DensitySum=0;
  m_ddindex=0;
  m_RefNum=p_PPM->GetHareRefNum();
  m_pesticideInfluenced1 = false;
  m_pesticide_burden = 0.0;
  m_pesticidedegradationrate = cfg_hare_pesticidedegradationrate.value(); // default of 0.0 will remove all body burden pesticide at the end of each day
}
//---------------------------------------------------------------------------

/**
THare destructor
*/
THare::~THare()
{
}
//---------------------------------------------------------------------------

void THare::loadVegPalatability()
{
	m_vegPalatability = new double[ toc_Foobar ];
	
    hare_tov_SetVegPalatability(m_vegPalatability);
}
//---------------------------------------------------------------------------

TTypeOfHareState THare::st_Dispersal()
{
  /**
  This function is really a dummy - but it needs to be here. \n
  The return values is meaningless, but stops the compiler complaining
  */
  return tohs_InitialState;
}
//---------------------------------------------------------------------------
/**
 * \brief Move the hare in a fleeing run and charge the energy and time budgets.
 *
 * Implements the escape/startle response (Process 5): the hare runs up to
 * a_max_dist in a random direction (retrying with an incremented distance until a
 * valid move is found), updating the density and guard maps, then debits the
 * running energy cost (from the fat reserve) and the running plus recovery time.
 * Dispatched here for all hare types; type-specific overrides are used where they
 * exist. Triggered with probability cfg_hare_proximity_alert; escape distance is
 * cfg_hare_escape_dist (100 m) [C].
 *
 * \param a_max_dist Maximum (and target) run distance in metres.
 * \see THare::OnFarmEvent, cfg_hare_escape_dist, \ref hare_references "References"
 */
void THare::Running(int a_max_dist)
{
   int dist;
   bool b;
   //remove it from the density map at current location
   m_OurPopulationManager->SubtractHareDensity(m_Location_x, m_Location_y, m_Type);
   
   // The length of this loop can cause problems, hence in very small landscapes max_dist has to be small. A minimum distance was not used because this invites infinite looping.
   do {
    // Choose a distance......
	dist=a_max_dist;
	// and see if it is possible to go there in a random direction
	b=Run(a_max_dist++, g_random_fnc(8));
   } while (b==false);

  m_OurPopulationManager->UpdateGuardMap(m_Location_x, m_Location_y, m_guard_cell_x, m_guard_cell_y);
  //add it to the density map at new location
  m_OurPopulationManager->AddHareDensity(m_Location_x, m_Location_y, m_Type);
  

   // Now adjust our energy balance
   EnergyBalance(activity_Running, dist);
   TimeBudget(activity_Running, dist);
   TimeBudget(activity_Recovery, cfg_Hare_Recovery_Time.value());
}
//---------------------------------------------------------------------------
/**
Do the housekeeping necessary to die
*/
void THare::st_Dying() {
	if (m_MyMum) m_MyMum->ON_YoungKilled(this);
	m_CurrentHState=tohs_DestroyObject;
	m_CurrentStateNo=-1;
	m_MyMum=NULL;
	m_StepDone=true;
}
//---------------------------------------------------------------------------
/**
Moves the hare and alters the energy budget to simulate walking. \n
*/
void THare::Walking(int a_dist, int a_direction)
{
	while (!Run(a_dist, a_direction)) {
		a_direction=g_random_fnc(8);
		//a_dist=random(500); // This is just for cases like Illum� where it is possible to travel too far in all directions
		a_dist--; // This is because hares can get stuck otherwise.
	}
}
//---------------------------------------------------------------------------

bool THare::Run(int a_dist, int a_direction)
{
  // Need to move a_dist in direction a_direction
  int Width=m_OurPopulationManager->SupplySimW();
  int Height=m_OurPopulationManager->SupplySimH();
  int tx=m_Location_x;
  int ty=m_Location_y;
  switch(a_direction)
  {
    case 0: // North
      ty=m_Location_y-a_dist;
      if (ty<0) ty+=Height;
      break;
    case 1: // NorthWest
      // OK, OK I know, I should reduce the distance for the diagonal - but it
      // costs two multiplications if I do, and this is used a lot
      ty=m_Location_y-a_dist;
      tx=m_Location_x+a_dist;
      if (ty<0) ty+=Height;
      if (tx>=Width) tx-=Width;
      break;
    case 2: // West
      tx=m_Location_x+a_dist;
      if (tx>=Width) tx-=Width;
      break;
      case 3: // SouthWest
        ty=m_Location_y+a_dist;
        tx=m_Location_x+a_dist;
        if (tx>=Width) tx-=Width;
        if (ty>=Height) ty-=Height;
        break;
    case 4: // South
      ty=m_Location_y+a_dist;
      if (ty>=Height) ty-=Height;
      break;
    case 5: // SouthEast
      ty=m_Location_y+a_dist;
      tx=m_Location_x-a_dist;
      if (tx<0) tx+=Width;
      if (ty>=Height) ty-=Height;
      break;
    case 6: // East
      tx=m_Location_x-a_dist;
      if (tx<0) tx+=Width;
      break;
    case 7: // NorthEast
      ty=m_Location_y-a_dist;
      tx=m_Location_x-a_dist;
      if (tx<0) tx+=Width;
      if (ty<0) ty+=Height;
      break;
	default: // No direction
	  break;

  }
  // Now just before we do anything, check that we can go to tx,ty
  if ( hare_tole_can_walkacross(m_OurLandscape, tx, ty) )
  {
      m_Location_x = tx;
      m_Location_y = ty;
      //check the guard map for the new location
	    m_OurPopulationManager->UpdateGuardMap(m_Location_x, m_Location_y, m_guard_cell_x, m_guard_cell_y);
      return true;
  }
  else
  {
      return false;
  }

  // I know I can save code by only testing for boundary conditions
  // at the end, but 50% of the time this will involve an unnecessary test and
  // speed usually being the problem I think it is better this way
}
//---------------------------------------------------------------------------

/**
 * \brief Debit the daily energy budget for one activity.
 *
 * Subtracts the energetic cost of the given activity from the daily balance
 * (m_TodaysEnergy) or, for running, from the fat reserve. Costs use the
 * weight-indexed per-metre/per-minute rates (m_KJWalking, m_KJRunning,
 * m_KJForaging); resting cost is the RMR for the hare's age and weight
 * (THare_Population_Manager::GetRMR). Running debits m_fatReserve rather than
 * m_TodaysEnergy because it can be triggered at any time, when the daily balance
 * may not yet be meaningful, whereas the fat reserve is always defined.
 *
 * \param a_activity Activity type (resting, running, walking, dispersal, foraging).
 * \param dist Distance moved in metres (movement activities) or time in minutes
 *             (foraging). Interpretation depends on a_activity.
 * \see THare::TimeBudget, THare_Population_Manager::GetRMR, \ref hare_references "References"
 */
void THare::EnergyBalance(TTypeOfActivity a_activity, int dist)
{
  /** The fat store is in kJ so no conversion is required here. The fat store can
      only reach a maximum fraction of body weight (cfg_AdultMaxFat). */
  switch (a_activity)
  {
    case activity_Resting:
      m_TodaysEnergy-=m_OurPopulationManager->GetRMR(m_Age,GetTotalWeight());
      break;
    case activity_Running:
      // Note here it is the fatReserve that is altered
      // This is because this activity could be called at anytime, and we
      // do not know if m_TodaysEnergy is set to anything sensible. fatReserve is
      // always sensible though. Note this will potentially influence behaviour
      // if running causes a low fatReserve.
      m_fatReserve-=dist*m_KJRunning;    // dist in metres
      break;
    case activity_Dispersal:
      m_TodaysEnergy-=dist*m_KJWalking;  // dist in metres
      break;
    case activity_Walking:
      m_TodaysEnergy-=dist*m_KJWalking;  // dist in metres
      break;
    case activity_Foraging:
      m_TodaysEnergy-=dist*m_KJForaging; // dist in minutes
	  // Checking code
	  m_foragingenergy+=dist*m_KJForaging;
      break;
    default:
      m_OurLandscape->Warn("THare::EnergyBalance - unknown activity",NULL);
      exit(1);
  }
}
//---------------------------------------------------------------------------

/**
 * \brief Debit the daily time budget for one activity.
 *
 * Subtracts time spent from the remaining activity time (m_ActivityTime, of a
 * 1440-minute day). Movement activities convert distance (m) to time using the
 * relevant speed (m_SpeedWalking, m_SpeedRunning); resting, foraging and recovery
 * are debited directly in minutes.
 *
 * \param a_activity Activity type.
 * \param dist Distance in metres (movement) or time in minutes (resting/foraging/recovery).
 * \see THare::EnergyBalance
 */
void THare::TimeBudget(TTypeOfActivity a_activity, int dist)
{
  switch (a_activity)
  {
    case activity_Resting:
      m_ActivityTime-=dist; // dist is in time here (minutes)
      break;
    case activity_Running:
      m_ActivityTime-=(int)(dist/m_SpeedRunning);  // dist in metres
      break;
    case activity_Walking:
      m_ActivityTime-=(int)(dist/m_SpeedWalking); // dist in metres
      break;
    case activity_Foraging:
      m_ActivityTime-=dist; // dist in minutes
      break;
    case activity_Dispersal:
		m_ActivityTime -= (int)(dist / m_SpeedWalking); // dist in metres 
      break;
    case activity_Recovery:
      m_ActivityTime-=dist; // dist in minutes
      break;
    default:
      m_OurLandscape->Warn("THare::TimeBudget - unknown activity",NULL);
      exit(1);
  }
}
//---------------------------------------------------------------------------

/**
Gets the hare RMR based on age and mass
*/
double THare::GetRMR() {
	   return m_OurPopulationManager->GetRMR(m_Age,GetTotalWeight());
}
//---------------------------------------------------------------------------

/**
 * \brief Predation / background mortality test for adults (Process 7).
 *
 * Returns true if the hare dies this day from the stage-specific daily
 * background/predation probability (m_AdultMortRate, derived from the calibrated
 * cfg_hare_*_predation values [C]). Optional compile-time switches add
 * size-related (__SIZERELATEDDEATH2) and low-fat-related (__LOWFATRELATEDDEATH)
 * extra mortality; these were explored under pattern-oriented testing.
 * Called only from adult states.
 *
 * \return true if the individual dies this day, false otherwise.
 * \see cfg_hare_adult_predation, \ref hare_references "References"
 */
bool THare::WasPredated() {
	// This is only called by adult states, so don't call it from any other hare class
#ifdef __SIZERELATEDDEATH2
	if (m_weight<cfg_hare_minimum_breeding_weight.value()) test*=2;
#endif
#ifdef __LOWFATRELATEDDEATH
	if (m_Age>365) if (m_fatReserve<1.0) {
		test= (int)(cfg_hare_lowfatextramort.value() * test); // Increase the chance of dying if fat reserves drop to low levels
	}
#endif
	if (g_rand_uni_fnc()<m_OurPopulationManager->m_AdultMortRate) return true;
	return false;
}
//---------------------------------------------------------------------------

/**
 * \brief Default response to a farm-management event: flee if disturbed.
 *
 * Base behaviour for mobile hares: any event other than sleep_all_day triggers an
 * escape run of cfg_hare_escape_dist (Process 5). Most management effects act
 * indirectly (through changes in vegetation/forage or via stage-specific direct
 * mortality, overridden in Hare_Infant/Hare_Young); only direct behavioural
 * responses are handled here.
 *
 * \param event The farm management operation occurring on the hare's cell.
 * \return true so that the next event checked is sensible; false for sleep_all_day (no event).
 * \see THare::Running, cfg_hare_escape_dist
 */
bool THare::OnFarmEvent( FarmToDo event )
{
    if (event != sleep_all_day)
    {
        Running(cfg_hare_escape_dist.value());
        return true; // This will ensure that the next event checked is sensible.
    }
    return false; // sleep_all_day: no event, nothing to react to (CheckManagement never passes it)
}
//---------------------------------------------------------------------------