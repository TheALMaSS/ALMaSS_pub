/**
 * @file Erigone.h
 * @brief Species-specific implementation of Erigone atra (black money spider)
 *
 * @details
 * Declares the Erigone atra species classes (egg sac, juvenile, adult
 * female), each extending the corresponding Spider_Base descendant
 * (Spider_Egg, Spider_Juvenile, Spider_Female) with Erigone-specific farm
 * event responses, drought handling, and reproductive clutch-size timing.
 * Erigone atra is a small linyphiid ("money") spider common in European
 * arable and field-margin habitats. Generic development, dispersal, and
 * density-dependence mechanics are inherited unchanged from
 * Spider_BaseClasses.h.
 *
 * @see Erigone.cpp for implementations, parameter values, and biological rationale
 * @see Spider_BaseClasses.h for the base class architecture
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
#ifndef Spider_allH
#define Spider_allH
//---------------------------------------------------------------------------
// Forward Declarations

class Erigone_Population_Manager;
class Landscape;
class m_JuvPosMap;
class m_AdultPosMap;
class Spider_Base;
class struct_Spider;

//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @class Erigone_Egg
 * @brief Represents an Erigone atra egg sac
 * @details Development, density-dependent hatching mortality, and daily
 * background mortality are all inherited unchanged from Spider_Egg; this
 * class only supplies the farm-event response.
 * @see Spider_Egg
 */
class Erigone_Egg : public Spider_Egg
{
public:
    /** @brief Constructor; delegates to Spider_Egg */
    Erigone_Egg(int x, int y,Landscape* L, Erigone_Population_Manager* EPM, int Eggs);
protected:
public:
    /** @brief Applies Erigone-specific stochastic mortality in response to a farm management event; see Erigone.cpp for the full event-category breakdown */
    virtual bool OnFarmEvent(FarmToDo event);
};
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @class Erigone_Juvenile
 * @brief Represents an Erigone atra juvenile (spiderling to immature)
 * @details Overrides the base food-quality lookup implicitly via the
 * inherited Spider_Juvenile::CheckToleTovIndex() (Erigone uses the base
 * class movemap-driven behaviour unmodified, unlike Oedothorax which
 * overrides it for its grass-associated preference), and adds
 * Erigone-specific farm-event responses and drought mortality.
 * @see Spider_Juvenile
 */
class Erigone_Juvenile : public Spider_Juvenile
{
public:
    /** @brief Constructor; delegates to Spider_Juvenile */
    Erigone_Juvenile(int x, int y,Landscape* L, Erigone_Population_Manager* EPM);
    /** @brief Applies Erigone-specific stochastic mortality and forced-dispersal responses to a farm management event; see Erigone.cpp */
    virtual bool OnFarmEvent(FarmToDo event);
    /** @brief Applies drought-related mortality based on vegetation-biomass class; see Erigone.cpp */
    void CalcDrought() override;
    /** @brief Erigone reads the Collembola prey link */
    int PreyLinkPredator() const override { return CollembolaPreyLink::pred_Erigone; }
};
//---------------------------------------------------------------------------------------------------------------------------------------

/**
 * @class Erigone_Female
 * @brief Represents an adult female Erigone atra spider
 * @details Adds reproductive behaviour (clutch-size timing, see
 * CalculateEggsPerEggSac()) to the juvenile dispersal/habitat-assessment
 * behaviour inherited via Spider_Female (itself derived from
 * Spider_Juvenile).
 * @see Spider_Female
 * @see Erigone_Egg
 */
class Erigone_Female : public Spider_Female
{
public:
    /** @brief Constructor; delegates to Spider_Female */
    Erigone_Female(int x, int y, Landscape* L, Erigone_Population_Manager* EPM);
protected:
    /** @brief Applies Erigone-specific stochastic mortality and forced-dispersal responses to a farm management event; see Erigone.cpp */
    virtual bool OnFarmEvent(FarmToDo event);
    /** \brief Determines the number of eggs per egg sac */
    virtual int CalculateEggsPerEggSac();
    /** @brief Applies drought-related mortality; explicitly redeclared here (rather than relying on Spider_Juvenile's) because spiders do not use double inheritance to reach the juvenile implementation through Spider_Female */
    void CalcDrought() override;  // This is needed because spiders don't use double inheritance
public:
    /** @brief Erigone reads the Collembola prey link */
    int PreyLinkPredator() const override { return CollembolaPreyLink::pred_Erigone; }
};
//---------------------------------------------------------------------------------------------------------------------------------------

#endif

