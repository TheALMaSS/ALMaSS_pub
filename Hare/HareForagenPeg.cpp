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


//---------------------------------------------------------------------------

extern CfgFloat cfg_hare_ExtEff;
extern double g_hare_peg_inertia;
extern double g_FarmIntensiveness;

/**
 * \brief Home-range "peg" return constant C (current calibrated value 5000). [C]
 *
 * Sets the strength of home-range fidelity. During the day, each foraging move
 * toward the best forage cell is, with a distance-dependent probability,
 * overridden by a move back toward the peg. The peg is chosen when
 * GetPegPull() (the squared Manhattan distance d^2) exceeds a uniform random
 * draw U(0, C), so the return probability rises as approximately d^2 / C.
 *
 * \par Provenance
 * CALIBRATED [C]. Differs from the original 2010 description: C was 500000 and
 * distance was Euclidean; the current baseline uses C = 5000 with Manhattan
 * (rectangular) distance (see GetPegDistance). Together with
 * cfg_hare_peg_inertia = 1.00 (peg reset to the day's end location) this makes
 * the peg track daily conditions rather than drift slowly.
 *
 * \see THare::GetPegPull, THare::MovePeg, \ref hare_references "References"
 */
CfgInt cfg_hare_pegmoveto_chance("HARE_PEGMOVETOCHANCE", CFG_CUSTOM, 5000);
CfgFloat cfg_hare_pesticide_contact_exposure_rate("HARE_PESTICIDE_CONTACT_RATE", CFG_CUSTOM, 0.0);
CfgFloat cfg_hare_pesticide_ingestion_exposure_rate("HARE_PESTICIDE_INGESTION_RATE", CFG_CUSTOM, 0.0);
#define __FSQRS 10

//---------------------------------------------------------------------------
//       THARE CODE
//---------------------------------------------------------------------------

/**
 * \brief Energy obtained by foraging from the current home range in the time available (Process 3).
 *
 * Shared by all life stages (implemented once here rather than per st_Foraging
 * because the mechanism is common). Within the time budget a_time the hare
 * samples nearby forage squares, moving toward the best while being pulled back
 * toward the home-range peg (GetPegPull / cfg_hare_pegmoveto_chance), and
 * accumulates the energy extracted (ForageSquare; Appendix II eqn 7,
 * \ref HareRef_Topping2010 "Topping et al. 2010"). Energetic and time costs of
 * foraging and associated movement are charged as the hare goes, so they are
 * already accounted for when growth is computed in st_Developing.
 *
 * \param a_time [in,out] Foraging time available (minutes); decremented as time is spent.
 * \return Energy obtained from foraging (kJ).
 * \see THare::ForageSquare, THare::GetPegPull, THare::ForageP, \ref hare_references "References"
 */
double THare::Forage(int &a_time)
{
	#define __SQRS 100 // __SQRS is the number of m2 foraged per forage square
	int y_add[8] = { -10, -10, 0, 10, 10, 10, 0, -10 }; // N,NE,E,SE,S,SW,W,NW
	int x_add[8] = {  0,  10, 10, 10, 0, -10, -10, -10 }; // N,NE,E,SE,S,SW,W,NW
	unsigned next=0;
	double food[8];
	int bestsquare = 0;
	/**
	* m_EnergyMax is the max amount of energy possible in one day (intake/cfg_hare_ExtEff to reduce calculations). This needs to be no more than they ever need,
	* the closer to this limit the faster the code will run due to avoiding unnecessary searching, but also will prevent 
	* high energy usage being offset by too high intake.
	* m_EnergyMax is set at the beginnng of each day in BeginStep.
	*/
	
	// Get the top corner of our square
	int x=m_Location_x;
	int y=m_Location_y;
	// Search central square
	double TotalFood = ForageSquare(x,y); // this calls walking automatically
	a_time -= __SQRS;
	EnergyBalance(activity_Foraging, __SQRS * 5); // Assume a 20cm swath, therefore distance = 5 * m2
	if ((a_time - __SQRS)<0)
	{
		return TotalFood;
	}
	// Set up searching for the next 8 squares around this one
	food[0]=0;
	int equal=0;
	double best=-1;
	for (int i=0; i<8; i++) 
	{
		x = m_Location_x+x_add[i];
		y = m_Location_y+y_add[i];
		food[i]=ForageSquare(x,y);
		if (food[i]>best) {
			best=food[i];
			equal=0;
			bestsquare=i;
		} else if (food[i]==best) 
		{
			equal++;
		}
	}
	if (equal>0) 
	{ 
		// No real direction to move in, so go towards our peg if this is OK
		unsigned pd=(GetPegDirection());
		// Our normal directions are 0-7 N,NE,E,SE,S,SW,W,NW		//
		if (food[pd] == best) bestsquare=pd;
		else {
			pd= (pd-1) & 0x07;
			if (food[pd] == best) bestsquare=pd;
			else {
				// First check the directions
				bestsquare=-1;
				while (bestsquare==-1) 
				{
					int t=g_random_fnc(8);
					if (food[t]==best) bestsquare=t;
				}
			}
		}
	}
	// Now move to the next square, also the best in food return
	a_time -= __SQRS;
	EnergyBalance(activity_Foraging, __SQRS * 5);
	Walking(10, bestsquare);
	TotalFood+=food[bestsquare];
	if (TotalFood>=m_EnergyMax)
	{
		return m_EnergyMax;
	}
	// OK now dependent upon the direction bestsquare, we need to check 3 or 5 new squares for food
	while (a_time>0) 
	{
		int nsqs;
		int subtract=1+(bestsquare & 1);
		if ( subtract == 1) nsqs = 3; else nsqs = 5;
		for (int j=0; j<nsqs; j++) {
			next=((bestsquare-subtract)+j) & 7;
			x = m_Location_x+x_add[next];
			y = m_Location_y+y_add[next];
			food[j]=ForageSquare(x,y);
			TotalFood+=food[j];
			a_time -= __SQRS;
			EnergyBalance(activity_Foraging, __SQRS*5);
		}
		// Choose the best
		int found=0;
		//bestsquare=0;
		for (int j=1; j<nsqs; j++) {
			if (food[j]>food[found]) found=j;
			else if (food[j]==food[found]) {
			  if (g_random_fnc(3)==0) {
				  found=j;
			  }
		  }
		}
		bestsquare=((bestsquare-subtract)+found) & 7;
		if (GetPegPull()> g_random_fnc(cfg_hare_pegmoveto_chance.value())) 
		{
			bestsquare=(GetPegDirection());
			// Our normal directions are 0-7 N,NE,E,SE,S,SW,W,NW
		}
		//
		Walking(10,bestsquare);
		if (TotalFood>m_EnergyMax) {
			return m_EnergyMax;
		}
	}
	if (TotalFood > m_EnergyMax)
	{
		TotalFood = m_EnergyMax;
	}
	return TotalFood;
}
//---------------------------------------------------------------------------

/**
 * \brief As THare::Forage, but also accumulating pesticide exposure during foraging.
 * \details Identical foraging mechanism to THare::Forage (Process 3); the only
 * difference is that it calls the ForageSquareP variant, which returns ingested
 * pesticide exposure alongside energy. Used when the runtime pesticide module is
 * enabled (HARE_PESTICIDERESPONSE_ON, off by default).
 * \param a_time [in,out] Foraging time available (minutes); decremented as spent.
 * \return Energy obtained from foraging (kJ).
 * \see THare::Forage, THare::ForageSquareP
 */
double THare::ForageP(int &a_time)
{
	
	#define __SQRS 100 // __SQRS is the number of m2 foraged per forage square
	int y_add[8] = { -10, -10, 0, 10, 10, 10, 0, -10 }; // N,NE,E,SE,S,SW,W,NW
	int x_add[8] = { 0, 10, 10, 10, 0, -10, -10, -10 }; // N,NE,E,SE,S,SW,W,NW
	unsigned next = 0;
	double food[8];
	double pesticide[8];
	int bestsquare = 0;
	/**
	* m_EnergyMax is the max amount of energy possible in one day. This needs to be no more than they ever need,
	* the closer to this limit the faster the code will run due to avoiding unnecessary searching, but also will prevent
	* high energy usage being offset by too high intake.
	* m_EnergyMax is set at the beginnng of each day in BeginStep.
	*/

	// Get the top corner of our square
	int x = m_Location_x;
	int y = m_Location_y;
	// Search central square
	double PesticideExposure = 0.0;
	double TotalFood = ForageSquareP(x, y, &PesticideExposure); // this calls walking automatically
	a_time -= __SQRS;
	EnergyBalance(activity_Foraging, __SQRS * 5); // Assume a 20cm swath, therefore distance = 5 * m2
	if ((a_time - __SQRS)<0)
	{
		m_pesticide_burden += PesticideExposure;
		return TotalFood;
	}
	// Set up searching for the next 8 squares around this one
	food[0] = 0;
	int equal = 0;
	double best = -1;
	double tempP;
	for (int i = 0; i<8; i++)
	{
		x = m_Location_x + x_add[i];
		y = m_Location_y + y_add[i];
		tempP = 0.0;
		food[i] = ForageSquareP(x, y, &tempP);
		pesticide[i] = tempP;
		if (food[i]>best) {
			best = food[i];
			equal = 0;
			bestsquare = i;
		}
		else if (food[i] >= best)
		{
			equal++;
		}
	}
	if (equal>0)
	{
		// No real direction to move in, so go towards our peg if this is OK
		unsigned pd = (GetPegDirection());
		// Our normal directions are 0-7 N,NE,E,SE,S,SW,W,NW		//
		if (food[pd] >= best) bestsquare = pd;
		else {
			pd = (pd - 1) & 0x07;
			if (food[pd] >= best) bestsquare = pd;
			else {
				// First check the directions
				bestsquare = -1;
				while (bestsquare == -1)
				{
					int t = g_random_fnc(8);
					if (food[t] >= best) bestsquare = t;
				}
			}
		}
	}
	// Now move to the next square, also the best in food return
	Walking(10, bestsquare);
	a_time -= __SQRS;
	EnergyBalance(activity_Foraging, __SQRS * 5);
	TotalFood += food[bestsquare];
	PesticideExposure += pesticide[bestsquare];
	if (TotalFood >= m_EnergyMax)
	{
		m_pesticide_burden += PesticideExposure;
		return TotalFood;
	}
	// OK now dependent upon the direction bestsquare, we need to check 3 or 5 new squares for food
	while (a_time>0)
	{
		int nsqs;
		int subtract = 1 + (bestsquare & 1);
		if (subtract == 1) nsqs = 3; else nsqs = 5;
		for (int j = 0; j<nsqs; j++) {
			next = ((bestsquare - subtract) + j) & 7;
			x = m_Location_x + x_add[next];
			y = m_Location_y + y_add[next];
			food[j] = ForageSquareP(x, y, &PesticideExposure);
			TotalFood += food[j];
			a_time -= __SQRS;
			EnergyBalance(activity_Foraging, __SQRS * 5);
		}
		// Choose the best
		int found = 0;
		//bestsquare=0;
		for (int j = 1; j<nsqs; j++) {
			if (food[j]>food[found]) found = j;
			else if (food[j] == food[found]) {
				if (g_random_fnc(3) == 0) {
					found = j;
				}
			}
		}
		bestsquare = ((bestsquare - subtract) + found) & 7;
		if (GetPegPull()> g_random_fnc(cfg_hare_pegmoveto_chance.value()))
		{
			bestsquare = (GetPegDirection());
			// Our normal directions are 0-7 N,NE,E,SE,S,SW,W,NW
		}
		//
		Walking(10, bestsquare);
		if (TotalFood>m_EnergyMax) {
			m_pesticide_burden += PesticideExposure;
			return TotalFood;
		}
	}
	if (TotalFood > m_EnergyMax)
	{
		TotalFood = m_EnergyMax;
	}
	m_pesticide_burden += PesticideExposure;
	return TotalFood;
}
//---------------------------------------------------------------------------

/**
 * \brief Energy obtainable from a single 10x10 m forage cell (current calibrated form).
 *
 * Samples __FSQRS sub-points within the cell and returns the energy a hare could
 * extract, implementing Appendix II eqn 7 of \ref HareRef_Topping2010 "Topping et al. (2010)":
 * cell energy = extraction efficiency x food quality, where the landscape's
 * GetHareFoodQuality already combines accessibility (declining with sward height)
 * and digestibility (rising with the proportion of new growth). The change to a
 * best-sample-then-assume-whole-square scheme lets hares focus foraging.
 *
 * \par Provenance
 * Extraction efficiency cfg_hare_ExtEff = 5.8 is CALIBRATED [C] (unspecified in
 * the original description). The accessibility/digestibility coefficients are
 * also calibrated [C] (e.g. cfg_VegHeightForageReduction = 0.01275 cm^-1;
 * digestibility floor 0.5 old matter, \ref HareRef_Mowat1965 "Mowat et al. (1965)",
 * to ceiling 0.8 young growth, \ref HareRef_Robbins1993 "Robbins (1993)") and
 * differ from the Appendix II forms; the exact implemented digestibility form is
 * documented at this MIDox stage. Forage energetic content 3.5 kJ g^-1
 * (\ref HareRef_Robbins1993 "Robbins 1993") [G] and maximum ingestion 1.7 g min^-1
 * (\ref HareRef_Andersen1947 "Andersen 1947") [G] enter elsewhere in the budget.
 *
 * \param a_x,a_y Cell origin (m) on the 1 m^2 raster.
 * \return Energy obtainable from the cell, in kJ.
 * \see THare::Forage, cfg_hare_ExtEff, \ref hare_references "References"
 */
double THare::ForageSquare(int a_x, int a_y)
{
	int polyref;
	double food=0.0;
	int sw=m_OurLandscape->SupplySimAreaWidth();
	int sh=m_OurLandscape->SupplySimAreaHeight();
	// Do the search and return the value
	// Now we need the irritating boundary check
	if ((a_x >= sw-10) || (a_y > sh-10) || (a_x < 0 ) || (a_y < 0)) 
	{
		// We check __FSQRS% of the cell and assume that the hare can find forage matching the best square
		for (int i=0; i<__FSQRS; i++) 
		{
			// Here is the boundary check
			int x = (sw+a_x+g_random_fnc(10)) % sw;
			int y = (sh+a_y+g_random_fnc(10)) % sh;
			// All OK now, so get the polygon information and food
			polyref=m_OurLandscape->SupplyPolyRef(x,y);
			double f=m_OurPopulationManager->GetPolyFood(polyref);
			if (f < 0.0)
			{
				TTypesOfCrops toc = m_OurLandscape->SupplyCropType(polyref);
				// if we are a field do this
				if (toc != toc_None) f = m_OurLandscape->GetHareFoodQuality(polyref) * m_vegPalatability[toc];
				else f = m_OurLandscape->GetHareFoodQuality(polyref); // not a field
				m_OurPopulationManager->SetPolyFood(polyref,f);
			}
			 food+=f; //Changed foraging methods - now find the best sample cell and assume the whole square is this good - allows focus in foraging
			//if (f > food) food = f;

		}
	} else 
	{
		for (int i=0; i<__FSQRS; i++) 
		{
			int x = a_x+g_random_fnc(10);
			int y = a_y+g_random_fnc(10);
			polyref=m_OurLandscape->SupplyPolyRef(x,y);
			double f=m_OurPopulationManager->GetPolyFood(polyref);
			if (f <  0.0)
			{
				TTypesOfCrops toc = m_OurLandscape->SupplyCropType(polyref);
				// if we are a field do this
				if (toc != toc_None) f = m_OurLandscape->GetHareFoodQuality(polyref) * m_vegPalatability[toc];
				else f = m_OurLandscape->GetHareFoodQuality(polyref); // not a field
			}
			food+=f; //Changed foraging methods - now find the best sample cell and assume the whole square is this good - allows focus in foraging
			//if (f > food) food = f;
		}
	}
	return food * 10 * cfg_hare_ExtEff.value(); // Assume they eat from all 100 m2 at this rate
}
//---------------------------------------------------------------------------


/**
 * \brief As THare::ForageSquare, but also returning pesticide exposure from the cell.
 * \details Computes the energy obtainable from a 10x10 m cell (Appendix II eqn 7,
 * extraction efficiency x food quality; see ForageSquare) and additionally sums
 * the ingested pesticide exposure for the sampled sub-points, returned via
 * a_pesticideexposure. Used only with the runtime pesticide module.
 * \param a_x,a_y Cell origin (m).
 * \param[out] a_pesticideexposure Accumulated ingested pesticide exposure for the cell.
 * \return Energy obtainable from the cell (kJ).
 * \see THare::ForageSquare, THare::ForageP
 */
double THare::ForageSquareP(int a_x, int a_y, double * a_pesticideexposure)
{
	int polyref;
	double somepesticide = 0.0;
	double food = 0.0;
	int sw = m_OurLandscape->SupplySimAreaWidth();
	int sh = m_OurLandscape->SupplySimAreaHeight();
	// Do the search and return the value
	// Now we need the irritating boundary check
	if ((a_x >= sw - 10) || (a_y > sh - 10) || (a_x < 0) || (a_y < 0))
	{
		// We check __FSQRS% of the cell and assume that the hare can find forage matching the best square
		for (int i = 0; i<__FSQRS; i++) 
		{
			// Here is the boundary check
			int x = (sw + a_x + g_random_fnc(10)) % sw;
			int y = (sh + a_y + g_random_fnc(10)) % sh;
			// All OK now, so get the polygon information and food
			polyref = m_OurLandscape->SupplyPolyRef(x, y);
			somepesticide += m_OurLandscape->SupplyPesticidePTotal(x, y);
			double f = m_OurPopulationManager->GetPolyFood(polyref);
			if (f < 0.0)
			{
				TTypesOfCrops toc = m_OurLandscape->SupplyCropType(polyref);
				// if we are a field do this
				if (toc != toc_None) f = m_OurLandscape->GetHareFoodQuality(polyref) * m_vegPalatability[toc];
				else f = m_OurLandscape->GetHareFoodQuality(polyref); // not a field
			}
			food += f; //Changed foraging methods - now find the best sample cell and assume the whole square is this good - allows focus in foraging
		}
	}
	else
	{
		for (int i = 0; i<__FSQRS; i++)
		{
			int x = a_x + g_random_fnc(10);
			int y = a_y + g_random_fnc(10);
			polyref = m_OurLandscape->SupplyPolyRef(x, y);
			somepesticide += m_OurLandscape->SupplyPesticidePTotal(x, y);
			double f = m_OurPopulationManager->GetPolyFood(polyref); // returns -1 if not already set
			if (f < 0.0)
			{
				TTypesOfCrops toc = m_OurLandscape->SupplyCropType(polyref);
				// if we are a field do this
				if (toc != toc_None) f = m_OurLandscape->GetHareFoodQuality(polyref) * m_vegPalatability[toc];
				else f = m_OurLandscape->GetHareFoodQuality(polyref); // not a field
			}
			food += f;
		}
	}
	// somepesticide now has the pesticide exposure in units per 10m2, but we need 100m and there are two routes with different rates of intake, so first X10
	somepesticide *= 10;
	// contact exposure
	(*a_pesticideexposure) += somepesticide * cfg_hare_pesticide_contact_exposure_rate.value();
	// ingestion exposure
	(*a_pesticideexposure) += somepesticide * cfg_hare_pesticide_ingestion_exposure_rate.value();
	return food * 10 * cfg_hare_ExtEff.value(); // Assume they eat from all 100 m2 at this rate
}
//---------------------------------------------------------------------------


//---------------------------------------------------------------------------
//---------------------------------------------------------------------------
//                          Peg Related Code
//---------------------------------------------------------------------------
//---------------------------------------------------------------------------

inline int THare::GetPegDistance() 
{
/**
* \brief Manhattan (rectangular) distance from the hare to its home-range peg, with wrap-around.
*
* Home-range fidelity is represented by an attractive "peg." In the current
* calibrated baseline the peg is reset each day to the hare's END location
* (cfg_hare_peg_inertia = 1.00, applied in MovePeg), so it is effectively
* "yesterday's endpoint": it anchors within-day movement while letting the range
* track changing conditions. (This replaces the original description of a peg
* that "drags slowly"; original inertia/drag was 0.1.)
*
* This and the related peg functions are deliberately kept branch-light because
* they are called very frequently. Distance avoids sqrt and is returned in
* rectangular (Manhattan) coordinates; it is complicated only by the fact that
* peg and hare may lie on opposite sides of the wrap-around world.
* NB: dispersal ignores the peg.
*
* \return Rectangular distance to the peg, in metres.
* \see THare::GetPegPull, THare::MovePeg, \ref hare_references "References"
*/
	  int d1=abs(m_Location_x-m_peg_x);
	  if (d1 > (int) m_OurPopulationManager->SupplySimWH()) d1 = abs(d1-m_OurPopulationManager->SupplySimW());
	  int d2=abs(m_Location_y-m_peg_y);
	  if (d2 > (int) m_OurPopulationManager->SupplySimWH()) d2 = abs(d2-m_OurPopulationManager->SupplySimH());
	  return d1+d2;
}

inline int THare::GetPegPull() 
{
	/**
	* \brief Squared rectangular (Manhattan) distance from the peg, d^2.
	*
	* Used directly as the home-range return test: the hare moves toward the peg
	* when GetPegPull() > U(0, cfg_hare_pegmoveto_chance), i.e. the return
	* probability is approximately d^2 / 5000 [C]. \see cfg_hare_pegmoveto_chance
	*/
	int d = GetPegDistance();
		return d*d;
}

inline int THare::GetPegDirection() 
{
	/**
	\brief Closest of four diagonal directions toward the peg (NE/SE/SW/NW), wrap-around aware.

	One of the branch-light peg helpers (called very frequently; see
	GetPegDistance for the current daily-reset peg behaviour). Returns the nearest
	direction to the peg: 1 NE, 3 SE, 5 SW, 7 NW. Only four returns are used
	because this is fast and simple; full 8-direction resolution would be harder
	to keep fast. Complicated only by the peg possibly lying across the wrap-around
	world boundary. NB: dispersal ignores the peg.
	*/
	int d1 = m_Location_x - m_peg_x;
	  int d2 = m_Location_y - m_peg_y;
	  if ((d1 == 0) && (d2 == 0)) return g_random_fnc(8);
	  if (abs(d1) > (int)m_OurPopulationManager->SupplySimWH())
	  {
		  if (d1<0) 
		  {
			  if ( abs(d2) > (int) m_OurPopulationManager->SupplySimHH())
			  {
				  if (d2<0) return 7; //NW;
				  else return 5; //SW;
			  }
			  else 
			  {
				  if (d2<0) return 5; //SW;
				  else return 7; //NW;
			  }
		  }
		  else 
		  {
			  if ( abs(d2) > (int) m_OurPopulationManager->SupplySimHH()) 
			  {
				  if (d2<0) return 1; //NE;
				  else return 3; //SE;
			  }
			  else {
				  if (d2<0) return 3; //SE;
				  else return 1; //NE;
			  }
		  }
	  }
	  else 
	  {
		  if (d1<0) 
		  {
			  if ( abs(d2) > (int) m_OurPopulationManager->SupplySimHH())
			  {
				  if (d2<0) return 1; //NE;
				  else return 3; //SE;
			  }
			  else {
				  if (d2<0) return 3; //SE;
				  else return 1; //NE;
			  }
		  }
		  else {
			  if ( abs(d2) > (int) m_OurPopulationManager->SupplySimHH()) {
				  if (d2<0) return 7; //NW;
				  else return 5; //SW;
			  }
			  else {
				  if (d2<0) return 5; //SW;
				  else return 7; //NW;
			  }
		  }
	  }
}


  void THare::MovePeg() 
{
	  /**
	  \brief Move the home-range peg toward the hare's current location by the inertia proportion.

	  Called at end of day (EndStep). The peg is advanced toward the hare's
	  position by a fixed proportion g_hare_peg_inertia (= cfg_hare_peg_inertia).
	  In the current calibrated baseline this proportion is 1.00 [C], so the peg
	  is set to the hare's day-end location ("yesterday's endpoint"); it does NOT
	  drag slowly as in the original description (original inertia/drag 0.1).
	  Wrap-around is handled per axis. NB: dispersal ignores the peg.
	  \see cfg_hare_pegmoveto_chance, THare::GetPegDistance, \ref hare_references "References"
	  */
	  //
	  // Find the distance between the peg & x,y and add a fixed proportion to move peg
	  int d1=(m_Location_x-m_peg_x);
	  if (abs(d1)< (int) m_OurPopulationManager->SupplySimWH()) m_peg_x += int(d1*g_hare_peg_inertia); // Global used for speed
	  else {
		  if (d1<0) d1+=m_OurPopulationManager->SupplySimWH(); else d1-=m_OurPopulationManager->SupplySimWH();
		  m_peg_x += int(d1*g_hare_peg_inertia);
	  }
	  d1=(m_Location_y-m_peg_y);
	  if (abs(d1)< (int) m_OurPopulationManager->SupplySimHH()) m_peg_y += int(d1*g_hare_peg_inertia);
	  else {
		  if (d1<0) d1+=m_OurPopulationManager->SupplySimHH(); else d1-=m_OurPopulationManager->SupplySimHH();
		  m_peg_y += int(d1*g_hare_peg_inertia);
	  }
  }
  //-------------------------------------------------------------------------------------------------------------------------

  void THare::InternalPesticideHandlingAndResponse()
  {
	  /**
	  * This method needs to be re-implemented for any class which has pesticide response behaviour. e.g. see Hare_Female::InternalPesticideHandlingAndResponse
	  */
	  m_pesticide_burden *= m_pesticidedegradationrate; // Does nothing by default except internal degredation of the pesticide
  }
  //-------------------------------------------------------------------------------------------------------------------------

