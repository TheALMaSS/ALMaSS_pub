/*
*******************************************************************************************************
Copyright (c) 2026, Xiaodong Duan, Aarhus University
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
/** \file SludgeChemTable.h
\brief <B>The chemical table for the sewage sludge exposure module.</B>

Loaded once at startup from the JSON file named by SLUDGE_CHEM_FILE. Holds, per chemical, the
concentration in sludge, the soil PNEC used by the effect model, and the precomputed daily decay
factor.
*/

#ifndef SLUDGECHEMTABLE_H
#define SLUDGECHEMTABLE_H

#include "../ALMaSSDefines.h"

#ifdef __SEWAGE_SLUDGE

#include <string>
#include <vector>

/** \brief One chemical tracked by the sludge module. */
struct SludgeChemical
{
	/** \brief Chemical name, for debug output only. */
	std::string m_name;
	/** \brief Concentration in sludge, mg chemical per kg sludge dry weight. */
	double m_conc_in_sludge_mgkg{ 0.0 };
	/** \brief Half life in soil, days. Zero means the chemical does not degrade (metals). */
	double m_dt50_days{ 0.0 };
	/** \brief Predicted no effect concentration, mg per kg dry soil. Negative means no PNEC is
		available for this chemical, in which case it is excluded from the toxic unit sum. */
	double m_pnec_mgkg{ -1.0 };
	/** \brief Multiplier applied to the element load once per day: exp(-ln2/DT50), or exactly 1.0
		for a non-degrading chemical. Resolved at load so the daily loop carries no branch. */
	double m_decay_factor{ 1.0 };
	/** \brief 1/(mixing depth * soil density * PNEC), precomputed so the toxic unit inner loop is a
		single multiply. Zero when no PNEC is available, which contributes nothing to the sum. */
	double m_tu_per_mg_m2{ 0.0 };
};

/**
\brief The chemical table, loaded once at startup and thereafter read only.

A static table rather than an instance member: the decay loop runs over every landscape element
every day and the effect model runs per Collembola cell per day, so both want the data without
chasing a pointer. Nothing mutates it after Load().
*/
class SludgeChemTable
{
public:
	/** \brief Read the chemical JSON. Returns false and leaves the table empty on any error, which
		disables the module rather than running it with a partial table. */
	static bool Load(const std::string& a_filename);
	/** \brief Recompute the cached toxic unit scalers. Called by Load, and again if the mixing depth
		or soil density configs are changed after load. */
	static void RecomputeToxicUnitScalers(void);

	/** \brief Number of chemicals tracked. Zero until Load succeeds. */
	static int Count(void) { return (int)m_chemicals.size(); }
	/** \brief True once a table has been loaded successfully. */
	static bool IsLoaded(void) { return m_loaded; }

	/** \brief Concentration in sludge of chemical a_index, mg/kg sludge dw. */
	static double ConcInSludge(int a_index) { return m_chemicals[a_index].m_conc_in_sludge_mgkg; }
	/** \brief Daily decay multiplier of chemical a_index. Exactly 1.0 for metals. */
	static double DecayFactor(int a_index) { return m_chemicals[a_index].m_decay_factor; }
	/** \brief Soil PNEC of chemical a_index, mg/kg dry soil; negative if unavailable. */
	static double Pnec(int a_index) { return m_chemicals[a_index].m_pnec_mgkg; }
	/** \brief Toxic units contributed per mg/m2 of chemical a_index. Zero if it has no PNEC. */
	static double ToxicUnitPerLoad(int a_index) { return m_chemicals[a_index].m_tu_per_mg_m2; }
	/** \brief Name of chemical a_index. */
	static const std::string& Name(int a_index) { return m_chemicals[a_index].m_name; }
	/** \brief The whole table, for debug reporting. */
	static const std::vector<SludgeChemical>& All(void) { return m_chemicals; }

	/** \brief Soil mass per m2 in the mixing layer (depth x density), kg/m2: turns an areal load
		(mg/m2) into a soil concentration (mg/kg). */
	static double SoilKgPerM2(void);
private:
	static std::vector<SludgeChemical> m_chemicals;
	static bool m_loaded;
};

/** \brief The species (or life stage) keys of the species-specific toxicity table. */
enum SludgeToxSpecies : int { stox_Collembola = 0, stox_BembidionLarva, stox_BembidionAdult, stox_Erigone, stox_count };

/**
\brief Species-specific toxicity: each species' own reproduction EC50 and survival LC50 per
chemical, replacing the one soil PNEC shared by all species.

Read from a JSON table (SLUDGE_SPECIES_TOX_FILE). For a species s and exposure concentrations C_c (mg/kg soil for
Collembola and Bembidion larvae, mg/kg food for predators), the toxic units are
TU_R = sum C_c / EC50_s,c and TU_S = sum C_c / LC50_s,c (concentration addition), and the effect is
log-logistic, E = 1 / (1 + TU^-beta). Survival effects become a daily hazard
h = -ln(1 - E) / T over the test duration T.
Active only with SLUDGE_TOX_MODE = "species"; the default "pnec" keeps the earlier model.
*/
class SludgeSpeciesTox
{
public:
	/** \brief Read the table; chemicals are matched to SludgeChemTable by name, so call after it. */
	static bool Load(const std::string& a_filename);
	/** \brief True when SLUDGE_TOX_MODE is "species" and the table is loaded. */
	static bool IsSpeciesMode(void) { return m_species_mode; }
	/** \brief 1/EC50 (reproduction) of chemical a_c for species a_sp; 0 = no effect or excluded. */
	static double InvR(int a_sp, int a_c) { return m_invR[a_sp][a_c]; }
	/** \brief 1/LC50 (survival) of chemical a_c for species a_sp; 0 = no effect or excluded. */
	static double InvS(int a_sp, int a_c) { return m_invS[a_sp][a_c]; }
	/** \brief Log-logistic effect fraction for toxic units a_tu and species a_sp. */
	static double Effect(int a_sp, double a_tu);
	/** \brief Remaining reproduction, 1 - E(TU_R). */
	static double ReproFactor(int a_sp, double a_tuR) { return 1.0 - Effect(a_sp, a_tuR); }
	/** \brief Daily survival hazard from TU_S: -ln(1 - E) / test days. */
	static double DailyHazard(int a_sp, double a_tuS);
	/** \brief True when the table gives per-chemical prey factors ("prey_baf" / "prey_cap_mgkg"). */
	static bool HasPreyFactors(void) { return m_has_prey; }
	/** \brief Soil-to-Collembola bioaccumulation factor of chemical a_c (default 1). */
	static double PreyBAF(int a_c) { return m_prey_baf[a_c]; }
	/** \brief Cap on the sludge-derived Collembola body concentration of chemical a_c, mg/kg (regulated metals;
	 *  default: no cap). */
	static double PreyCap(int a_c) { return m_prey_cap[a_c]; }
private:
	static bool m_species_mode;
	static std::vector<double> m_invR[stox_count];
	static std::vector<double> m_invS[stox_count];
	static bool m_has_prey;
	static std::vector<double> m_prey_baf;
	static std::vector<double> m_prey_cap;
};

#endif // __SEWAGE_SLUDGE
#endif // SLUDGECHEMTABLE_H
