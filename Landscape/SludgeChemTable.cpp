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
/** \file SludgeChemTable.cpp
\brief <B>The chemical table for the sewage sludge exposure module.</B>
*/

#include "SludgeChemTable.h"

#ifdef __SEWAGE_SLUDGE

#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <nlohmann/json.hpp>

#include "Configurator.h"

using json = nlohmann::json;

extern CfgFloat cfg_SludgeMixDepth;
extern CfgFloat cfg_SludgeSoilDens;

std::vector<SludgeChemical> SludgeChemTable::m_chemicals;
bool SludgeChemTable::m_loaded = false;

/**
The toxic unit scaler folds three constants together so the effect model's inner loop is one
multiply-add per chemical. The mixing depth and soil density appear here and nowhere else in the
module: storage is an areal load in mg/m2, and the only place a soil concentration is needed is the
comparison against a PNEC in mg/kg, so the depth assumption is made once, visibly, at its point of
use.

A chemical with no PNEC gets a scaler of zero and so drops out of the sum rather than dividing by a
missing value. Perylene is the case that matters: the DTU report excludes it from the assessment
outright, and treating "NA" as a number would put a meaningless term into the mixture total.
*/
void SludgeChemTable::RecomputeToxicUnitScalers(void)
{
	const double soil_kg_m2 = cfg_SludgeMixDepth.value() * cfg_SludgeSoilDens.value();
	for (auto& c : m_chemicals) {
		if (c.m_pnec_mgkg > 0.0 && soil_kg_m2 > 0.0)
			c.m_tu_per_mg_m2 = 1.0 / (soil_kg_m2 * c.m_pnec_mgkg);
		else
			c.m_tu_per_mg_m2 = 0.0;
	}
}

/**
Reads the chemical JSON. On any failure the table is left empty and false is returned: a partially
loaded table would silently change the mixture total, so the module refuses to run rather than run
on half its chemicals.

The decay factor is resolved here rather than in the daily loop. Metals are the reason. Seven of the
v1 chemicals do not degrade at all, and k = ln2/DT50 divides by zero for them; encoding "does not
degrade" as DT50 = 0 and then taking the reciprocal would make exactly the chemicals that accumulate
indefinitely vanish on their first day instead. Resolving it once at load keeps the daily loop a
branch free multiply and makes the metal case explicit.
*/
bool SludgeChemTable::Load(const std::string& a_filename)
{
	m_chemicals.clear();
	m_loaded = false;

	std::ifstream file(a_filename);
	if (!file.is_open()) {
		std::cerr << "SludgeChemTable: failed to open chemical file: " << a_filename << std::endl;
		return false;
	}

	try {
		json config;
		file >> config;
		if (!config.contains("chemicals") || !config["chemicals"].is_array()) {
			std::cerr << "SludgeChemTable: no 'chemicals' array in " << a_filename << std::endl;
			return false;
		}
		for (const auto& entry : config["chemicals"]) {
			SludgeChemical c;
			c.m_name = entry.value("name", std::string("unnamed"));
			c.m_conc_in_sludge_mgkg = entry.value("conc_in_sludge_mgkg", 0.0);
			c.m_dt50_days = entry.value("dt50_days", 0.0);
			// A missing or explicitly null PNEC means the chemical is carried for its load but
			// excluded from the toxic unit sum.
			if (entry.contains("pnec_mgkg") && !entry["pnec_mgkg"].is_null())
				c.m_pnec_mgkg = entry["pnec_mgkg"].get<double>();
			else
				c.m_pnec_mgkg = -1.0;
			c.m_decay_factor = (c.m_dt50_days <= 0.0) ? 1.0 : std::exp(-M_LN2 / c.m_dt50_days);
			m_chemicals.push_back(c);
		}
	}
	catch (const std::exception& e) {
		std::cerr << "SludgeChemTable: error parsing " << a_filename << ": " << e.what() << std::endl;
		m_chemicals.clear();
		return false;
	}

	if (m_chemicals.empty()) {
		std::cerr << "SludgeChemTable: " << a_filename << " contained no chemicals" << std::endl;
		return false;
	}

	RecomputeToxicUnitScalers();
	m_loaded = true;
	std::cout << "SludgeChemTable: loaded " << m_chemicals.size() << " chemicals from "
	          << a_filename << std::endl;

#ifdef __SEWAGE_SLUDGE_DEBUG
	{
		// Report the mixture toxic units of a single application at the configured rate. This is the
		// number to sanity check against the Danish risk assessment before trusting any mortality.
		extern CfgFloat cfg_SludgeAppRate;
		double sum_tu = 0.0;
		for (const auto& c : m_chemicals)
			sum_tu += c.m_conc_in_sludge_mgkg * cfg_SludgeAppRate.value() * c.m_tu_per_mg_m2;
		std::cout << "SludgeChemTable: sum of toxic units for one application at "
		          << cfg_SludgeAppRate.value() << " kg/m2 = " << sum_tu << std::endl;
	}
#endif
	return true;
}

double SludgeChemTable::SoilKgPerM2(void)
{
	return cfg_SludgeMixDepth.value() * cfg_SludgeSoilDens.value();
}

// ---------------------------------------------------------------------------------------------
// Species-specific toxicity
// ---------------------------------------------------------------------------------------------
/** \brief "pnec": one soil PNEC per chemical for every species (earlier model, kept for
	comparison); "species": each species' own EC50/LC50 from SLUDGE_SPECIES_TOX_FILE. */
CfgStr cfg_SludgeToxMode("SLUDGE_TOX_MODE", CFG_CUSTOM, "pnec");
/** \brief Species toxicity table (JSON): each species' EC50 and LC50 per chemical. */
CfgStr cfg_SludgeSpeciesToxFile("SLUDGE_SPECIES_TOX_FILE", CFG_CUSTOM, "sludge_species_toxicity.json");
/** \brief Log-logistic slope for Collembola; recalibrated against Petersen et al. 2003. */
CfgFloat cfg_SludgeToxBetaCollembola("SLUDGE_TOX_BETA_COLLEMBOLA", CFG_CUSTOM, 2.0, 0.05, 20.0);
/** \brief Log-logistic slope for the predators; 2 within the 1-4 fitted for Hg in Folsomia. */
static CfgFloat cfg_SludgeToxBetaPredator("SLUDGE_TOX_BETA_PREDATOR", CFG_CUSTOM, 2.0, 0.05, 20.0);
/** \brief Duration of the survival tests behind the LC50s, days. */
static CfgFloat cfg_SludgeToxTestDays("SLUDGE_TOX_TEST_DAYS", CFG_CUSTOM, 28.0, 1.0, 1000.0);
/** \brief Include organic chemicals in predator toxicity (for sensitivity runs). */
static CfgBool cfg_SludgeToxPredatorOrganics("SLUDGE_TOX_PREDATOR_ORGANICS", CFG_CUSTOM, false);
/** \brief Predator toxicity effects on (metals; organics per the key above). */
static CfgBool cfg_SludgeToxPredatorOn("SLUDGE_TOX_PREDATOR_ON", CFG_CUSTOM, true);

bool SludgeSpeciesTox::m_species_mode = false;
std::vector<double> SludgeSpeciesTox::m_invR[stox_count];
std::vector<double> SludgeSpeciesTox::m_invS[stox_count];
bool SludgeSpeciesTox::m_has_prey = false;
std::vector<double> SludgeSpeciesTox::m_prey_baf;
std::vector<double> SludgeSpeciesTox::m_prey_cap;

bool SludgeSpeciesTox::Load(const std::string& a_filename)
{
	m_species_mode = false;
	const int n = SludgeChemTable::Count();
	for (int s = 0; s < stox_count; ++s) { m_invR[s].assign(n, 0.0); m_invS[s].assign(n, 0.0); }
	m_has_prey = false;
	m_prey_baf.assign(n, 1.0);
	m_prey_cap.assign(n, std::numeric_limits<double>::infinity());
	std::ifstream file(a_filename);
	if (!file.is_open()) {
		std::cerr << "SludgeSpeciesTox: failed to open " << a_filename << std::endl;
		return false;
	}
	const char* keys[stox_count] = { "Collembola", "Bembidion_larva", "Bembidion_adult", "Erigone" };
	try {
		json config;
		file >> config;
		for (int s = 0; s < stox_count; ++s) {
			const auto& chems = config.at("species").at(keys[s]).at("chemicals");
			const bool predator = (s != stox_Collembola);
			for (int c = 0; c < n; ++c) {
				const auto& v = chems.at(SludgeChemTable::Name(c));
				if (predator && !cfg_SludgeToxPredatorOn.value()) continue;
				if (predator && !v.value("metal", false) && !cfg_SludgeToxPredatorOrganics.value()) continue;
				if (!v["R"].is_null()) m_invR[s][c] = 1.0 / v["R"].get<double>();
				if (!v["S"].is_null()) m_invS[s][c] = 1.0 / v["S"].get<double>();
			}
		}
		// Optional per-chemical prey factors for the predators' dietary dose: Collembola body
		// concentration = min(BAF x soil-equivalent concentration, cap). Chemicals not listed keep BAF 1, no cap.
		if (config.contains("prey_baf") || config.contains("prey_cap_mgkg")) {
			m_has_prey = true;
			for (int c = 0; c < n; ++c) {
				const std::string& name = SludgeChemTable::Name(c);
				if (config.contains("prey_baf") && config["prey_baf"].contains(name))
					m_prey_baf[c] = config["prey_baf"][name].get<double>();
				if (config.contains("prey_cap_mgkg") && config["prey_cap_mgkg"].contains(name))
					m_prey_cap[c] = config["prey_cap_mgkg"][name].get<double>();
			}
		}
	}
	catch (const std::exception& e) {
		std::cerr << "SludgeSpeciesTox: error reading " << a_filename << ": " << e.what() << std::endl;
		return false;
	}
	m_species_mode = true;
	{
		// Plumbing check, printed at every start: toxic units of ONE application at the configured
		// rate, mixed into the soil layer, for each species key (soil route; for the predators this is
		// the dietary TU if their food had the soil concentration, i.e. w = BAF = 1).
		extern CfgFloat cfg_SludgeAppRate;
		for (int sp = 0; sp < stox_count; ++sp) {
			double tuR = 0.0, tuS = 0.0, top = 0.0; int itop = -1;
			for (int c = 0; c < n; ++c) {
				const double conc = SludgeChemTable::ConcInSludge(c) * cfg_SludgeAppRate.value() / SludgeChemTable::SoilKgPerM2();
				tuR += conc * m_invR[sp][c];
				tuS += conc * m_invS[sp][c];
				if (conc * m_invR[sp][c] > top) { top = conc * m_invR[sp][c]; itop = c; }
			}
			std::cout << "SludgeSpeciesTox: one application, " << keys[sp] << ": TU_R " << tuR << ", TU_S " << tuS;
			if (itop >= 0) std::cout << " (largest TU_R share " << SludgeChemTable::Name(itop) << " " << (tuR > 0 ? 100.0 * top / tuR : 0.0) << " %)";
			std::cout << std::endl;
		}
	}
	std::cout << "SludgeSpeciesTox: species-specific toxicity from " << a_filename
	          << " (predators " << (cfg_SludgeToxPredatorOn.value() ? "on" : "off")
	          << ", predator organics " << (cfg_SludgeToxPredatorOrganics.value() ? "on" : "off") << ")" << std::endl;
	if (m_has_prey) {
		std::cout << "SludgeSpeciesTox: per-chemical prey factors (BAF / cap mg/kg):";
		for (int c = 0; c < n; ++c)
			if (m_prey_baf[c] != 1.0 || std::isfinite(m_prey_cap[c]))
				std::cout << " " << SludgeChemTable::Name(c) << " " << m_prey_baf[c] << "/" << m_prey_cap[c];
		std::cout << std::endl;
	}
	return true;
}

double SludgeSpeciesTox::Effect(int a_sp, double a_tu)
{
	if (a_tu <= 0.0) return 0.0;
	const double beta = (a_sp == stox_Collembola) ? cfg_SludgeToxBetaCollembola.value() : cfg_SludgeToxBetaPredator.value();
	return 1.0 / (1.0 + std::pow(a_tu, -beta));
}

double SludgeSpeciesTox::DailyHazard(int a_sp, double a_tuS)
{
	const double e = Effect(a_sp, a_tuS);
	if (e <= 0.0) return 0.0;
	if (e >= 1.0) return 1.0e3;
	return -std::log(1.0 - e) / cfg_SludgeToxTestDays.value();
}

#endif // __SEWAGE_SLUDGE
