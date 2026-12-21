/**
 * @file Erigone_Population_Manager.h
 * @brief Declares the population-level manager for the Erigone atra spider model
 *
 * @details
 * Erigone_Population_Manager coordinates all Erigone atra individuals
 * (eggs, juveniles, adult females), performing once-per-day population-level
 * calculations shared by all individuals and providing object creation,
 * output probes, and a stochastic catastrophe mechanism. Core mechanics are
 * inherited from Spider_Population_Manager; see Erigone_Population_Manager.cpp
 * for the Erigone-specific parameter values and daily calculations.
 *
 * @see Erigone.h for the individual-level species classes
 * @see Spider_Population_Manager for inherited generic mechanics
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
#ifndef ErigonePopulationManagerH
#define ErigonePopulationManagerH
//---------------------------------------------------------------------------

//------------------------------------------------------------------------------
// Forward Declarations

class struct_Spider;
class SimplePositionMap;
class MovementMap;

//---------------------------------------------------------------------------

/**
 * @class Erigone_Population_Manager
 * @brief Population manager for the Erigone atra spider model
 * @details See Erigone_Population_Manager.cpp for the full description of
 * daily processing (DoFirst) and parameter loading (Init).
 */
class Erigone_Population_Manager: public Spider_Population_Manager
{
 public:
    /** @brief Constructor; configures the three animal lists (Egg, Juvenile, Adult) and calls Init() */
    Erigone_Population_Manager(Landscape* p_L);
    /** @brief Loads Erigone-specific parameters and seeds the initial population; see Erigone_Population_Manager.cpp */
    virtual void Init (void);
    /** @brief Once-per-day population-level pre-step calculations; see Erigone_Population_Manager.cpp */
    virtual void DoFirst (void);
	/** @brief Destructor; releases the movement map */
	virtual ~Erigone_Population_Manager();
    /** @brief Creates new Erigone individuals and adds them to the appropriate list; see Erigone_Population_Manager.cpp */
    void CreateObjects(int ob_type, TAnimal *pvo, struct_Spider * data,int number);
  // Other interface functions
	/** @brief Triggers the Area of Resistance (AOR) output probe for adult females */
	virtual void TheAOROutputProbe();
    /** @brief Writes adult female locations to the Ripley's K-function output probe */
    virtual void TheRipleysOutputProbe(FILE* a_prb);
protected:
	// Methods
	/** @brief Applies a stochastic population-level catastrophe on 1st January; see Erigone_Population_Manager.cpp */
	void Catastrophe();
// Special functionality
#ifdef __RECORD_RECOVERY_POLYGONS
   /** \brief Special pesticide recovery code */
   void RecordRecoveryPolygons();
   int m_RecoveryPolygons[101];
   int m_RecoveryPolygonsC[101];
#endif
};
//---------------------------------------------------------------------------

#endif
