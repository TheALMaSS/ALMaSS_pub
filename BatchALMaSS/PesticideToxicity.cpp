#include <sstream>
//
// PesticideToxicity.cpp
//
/*
*******************************************************************************************************
Copyright (c) 2023, Xiaodong Duan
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


#include <iostream>
#include <fstream>
#include <vector>
#include "math.h"
#include "../ALMaSSDefines.h"
#include "../Landscape/ls.h"
#include "../BatchALMaSS/ALMaSS_Random.h"
#include "../BatchALMaSS/PopulationManager.h"
#include "PesticideToxicity.h"


/** \brief The minimum amount of pesticide in the animal's body. */
CfgFloat l_pest_zero_threshold_animal("PEST_ZERO_THRESHOLD_ANIMAL", CFG_CUSTOM, 1e-15);
extern CfgBool l_pest_enable_pesticide_engine;
extern int g_pest_NoPPPs;

extern Landscape* g_landscape_ptr;
#ifdef __POLLINERA_TKTD
extern TTypesOfPopulation g_Species;
#endif

/** \brief The decay rate of the pesticide body burden. The length of this vector maximum number of supported pesticide.*/
static CfgArray_Double pest_decay_rate_animal("PEST_DECAY_RATE_ANIMAL", CFG_CUSTOM, 10, vector<double>{3.68587817e-01, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9}); //d

/** \brief The vitality threshold array to eliminate pesticide body residue. */
static CfgArray_Double pest_vitality_threshold("PEST_VITALITY_THRESHOLD", CFG_CUSTOM, 10, vector<double>{7.17331738e-01, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9}); //v_th

/** \brief The constant array for vitality to eliminate pesticide body residue. */
static CfgArray_Double pest_vitality_constant("PEST_VITALITY_CONSTANT", CFG_CUSTOM, 10, vector<double>{8.88485357, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9}); //r_b

/** \brief The threshold array for pesticide to cause stress to the animal. */
static CfgArray_Double pest_threshold_stress("PEST_THRESHOLD_STRESS", CFG_CUSTOM, 10, vector<double>{2.63039070e-05, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9}); //z

/** \brief The killing rate array for pesticide. */
static CfgArray_Double pest_killing_rate("PEST_KILLING_RATE", CFG_CUSTOM, 10, vector<double>{4.88609678, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9}); //k

/** \brief The pesticide burdon (mg/mg) threshold value starts to have effect on the animal.*/
static CfgFloat pest_animal_effect_amount("PEST_ANIMAL_EFFECT_AMOUNT", CFG_CUSTOM, 0.1);

/** \brief The pesticide killing rate constant for GUTS-SD*/
static CfgFloat pest_animal_killing_rate("PEST_ANIMAL_KILLING_RATE", CFG_CUSTOM, 0.1);

/** \brief The parameter to calculate decay from the vitality.*/
static CfgFloat pest_decay_from_vitality("PEST_DECAY_FROM_VITALITY", CFG_CUSTOM, 0.1);

#ifdef __POLLINERA_TKTD
// REMOVED (now per-CAG from the CAG JSON via TAnimalToxicity::s_tktd, loaded once for Osmia):
//   cfg_pest_elimination_rate_vector -> s_tktd[p][TKTD_k_d]
//   cfg_pest_killing_rate_vector     -> s_tktd[p][TKTD_killing]   (JSON "b")
//   cfg_pest_damage_threshold_vector -> s_tktd[p][TKTD_threshold] (JSON "m")
//   cfg_pest_intake_buffer_weight    -> s_tktd[p][TKTD_w_o]  (oral/intake)
//   cfg_pest_contact_buffer_weight / cfg_pest_topical_buffer_weight -> s_tktd[p][TKTD_w_t]  (shared)
/** \brief The background hazard rate vector. */
CfgArray_Double cfg_pest_background_hazard_rate_vector("PEST_BACKGROUND_HAZARD_RATE_VECTOR", CFG_CUSTOM, 10, vector<double>{0.00005, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9, 0.9});
/** \brief The number of steps for a day to calculate the damage. */
CfgInt cfg_pest_damage_steps("PEST_DAMAGE_STEPS", CFG_CUSTOM, 20);
#endif


// Creates this animal's pesticide state: every vector sized to g_pest_NoPPPs and zero, the TKTD rows set
// to the shared table. Called only by PestState(), the first time the animal takes up pesticide or runs the TKTD
// model; until then the animal has no state and reads as an all-zero one. (Formerly this ran in both
// constructors, followed by reset(), whenever the engine was on, and every animal carried the empty vectors when
// it was off: the PesticideStore constructor body.)
void TAnimalToxicity::initPesticideStorage(){
	m_PestState.reset(new PesticideBodyState());
	PesticideBodyState& s = *m_PestState;
	s.m_pest_amount_vec.resize(g_pest_NoPPPs);
	#ifdef __POLLINERA_TKTD
	// s_tktd is filled ONCE at model setup (Landscape, right after the CAGs JSON loads) via InitTKTDParams(),
	// NOT here -- this runs inside the parallel animal steps and a lazy static fill would race.
	s.m_pest_intake_concentration_vec.resize(g_pest_NoPPPs);
	s.m_pest_intake_concentration_vec_previous.resize(g_pest_NoPPPs);
	s.m_pest_contact_concentration_vec.resize(g_pest_NoPPPs);
	s.m_pest_contact_concentration_vec_previous.resize(g_pest_NoPPPs);
	s.m_pest_topical_concentration_vec.resize(g_pest_NoPPPs);
	s.m_pest_topical_concentration_vec_previous.resize(g_pest_NoPPPs);
	s.m_pest_contact_vec_buffer.resize(g_pest_NoPPPs);
	s.m_pest_contact_vec_buffer_previous.resize(g_pest_NoPPPs);
	s.m_pest_intake_vec_buffer.resize(g_pest_NoPPPs);
	s.m_pest_intake_vec_buffer_previous.resize(g_pest_NoPPPs);
	s.m_pest_topical_vec_buffer.resize(g_pest_NoPPPs);
	s.m_pest_topical_vec_buffer_previous.resize(g_pest_NoPPPs);
	s.m_pest_elimination_rate_exp_vec.resize(g_pest_NoPPPs);
	s.m_pest_damage_vec.resize(g_pest_NoPPPs);
	s.m_pest_damage_vec_previous.resize(g_pest_NoPPPs);
	s.m_pest_hazard_vec.resize(g_pest_NoPPPs);
	s.m_pest_hazard_vec_previous.resize(g_pest_NoPPPs);
	s.m_oral_exposure_vec.assign(g_pest_NoPPPs, 0.0);
	s.m_topical_exposure_vec.assign(g_pest_NoPPPs, 0.0);
	s.m_contact_exposure_vec.assign(g_pest_NoPPPs, 0.0);
	s.m_tktd_row.assign(g_pest_NoPPPs, nullptr);
	#endif
	for (int i = 0; i<g_pest_NoPPPs; i++){
		s.m_pest_amount_vec[i] = 0.0;
		#ifdef __POLLINERA_TKTD
		s.m_pest_intake_concentration_vec[i] = 0.0;
		s.m_pest_intake_concentration_vec_previous[i] = 0.0;
		s.m_pest_contact_concentration_vec[i] = 0.0;
		s.m_pest_contact_concentration_vec_previous[i] = 0.0;
		s.m_pest_topical_concentration_vec[i] = 0.0;
		s.m_pest_topical_concentration_vec_previous[i] = 0.0;
		s.m_pest_contact_vec_buffer[i] = 0.0;
		s.m_pest_contact_vec_buffer_previous[i] = 0.0;
		s.m_pest_intake_vec_buffer[i] = 0.0;
		s.m_pest_intake_vec_buffer_previous[i] = 0.0;
		s.m_pest_topical_vec_buffer[i] = 0.0;
		s.m_pest_topical_vec_buffer_previous[i] = 0.0;
		s.m_pest_damage_vec[i] = 0.0;
		s.m_pest_damage_vec_previous[i] = 0.0;
		s.m_pest_hazard_vec[i] = 0.0;
		s.m_pest_hazard_vec_previous[i] = 0.0;
		// s_tktd is filled at setup only for TKTD species (InitTKTDParams). By the time this runs it is
		// either fully loaded (s_tktd_loaded true, filled single-threaded before any parallel work) or a
		// non-TKTD run (empty) -- so this guard is safe and race-free; it just avoids indexing an empty table.
		s.m_tktd_row[i] = s_tktd_loaded ? &s_tktd[i] : nullptr;
		s.m_pest_elimination_rate_exp_vec[i] = s_tktd_loaded ? std::exp(-s_tktd[i][TKTD_k_d]) : 1.0;
		#endif
	} 
}

void TAnimalToxicity:: addPesticide(double eating_amount, double amount_per_square,  double (Landscape::*a_supply_pest_func_pointer)(int, int, int), int loc_x, int loc_y) {
	for (int i = 0; i<g_pest_NoPPPs; i++){
		AddToBurden(i, (g_landscape_ptr->*a_supply_pest_func_pointer)(loc_x, loc_y, i));
	}
}

void TAnimalToxicity:: doDecay (void) {
	if (!m_PestState) return; // no state: the burden is 0 and stays 0
	PesticideBodyState& s = *m_PestState;

	for (int i = 0; i<g_pest_NoPPPs; i++){
		if(s.m_pest_amount_vec[i] > 0){
			s.m_pest_amount_vec[i] *= pest_decay_rate_animal.value(i);
		}
		
		if(s.m_pest_amount_vec[i] < l_pest_zero_threshold_animal.value()){
			s.m_pest_amount_vec[i] = 0.0;
		}
	} 

}


void TAnimalToxicity:: doDecay (double a_decay_rate) {
	if (!m_PestState) return; // no state: the burden is 0 and stays 0
	PesticideBodyState& s = *m_PestState;

	for (int i = 0; i<g_pest_NoPPPs; i++){
		if(s.m_pest_amount_vec[i] > 0){
			s.m_pest_amount_vec[i] *= a_decay_rate;
		}
		
		if(s.m_pest_amount_vec[i] < l_pest_zero_threshold_animal.value()){
			s.m_pest_amount_vec[i] = 0.0;
		}
	} 

}

#ifdef __POLLINERA_TKTD
// Shared, immutable per-CAG TKTD parameter table (see PesticideToxicity.h).
std::vector<std::array<double, TKTD_COUNT>> TAnimalToxicity::s_tktd;
bool TAnimalToxicity::s_tktd_loaded = false;
std::vector<std::vector<std::array<double, TKTD_COUNT>>> TAnimalToxicity::s_tktd_samples;
/** \brief If true, every adult female draws her TKTD parameters from the posterior samples file named in the CAG
 *  JSON ("tktd_samples_file", columns b, kd, m, w[topical], w[oral] in ALMaSS units, rates per day). */
static CfgBool cfg_tktd_parameter_samples_on("TKTD_PARAMETER_SAMPLES_ON", CFG_CUSTOM, false);

// Read a posterior samples CSV (header with b, kd, m, w[topical], w[oral]; other columns ignored) into rows laid out
// like s_tktd, with the rates converted from per day to per hour.
static std::vector<std::array<double, TKTD_COUNT>> LoadTKTDSamples(const std::string& a_path){
	std::vector<std::array<double, TKTD_COUNT>> rows;
	std::ifstream f(a_path);
	if (!f.is_open()) { g_msg->Warn(WARN_FILE, "TKTD samples file cannot be opened: ", a_path); exit(1); }
	std::string line;
	std::getline(f, line);
	if (!line.empty() && line.back() == '\r') line.pop_back();
	std::vector<std::string> head; { std::stringstream ss(line); std::string tok; while (std::getline(ss, tok, ',')) head.push_back(tok); }
	auto col = [&](const std::string& a_name){
		for (int i = 0; i < (int)head.size(); i++) if (head[i] == a_name) return i;
		g_msg->Warn(WARN_FILE, "TKTD samples file has no column " + a_name + ": ", a_path); exit(1); return -1;
	};
	const int ib = col("b"), ikd = col("kd"), im = col("m"), iwt = col("w[topical]"), iwo = col("w[oral]");
	while (std::getline(f, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (line.empty()) continue;
		std::vector<double> v; { std::stringstream ss(line); std::string tok; while (std::getline(ss, tok, ',')) v.push_back(tok.empty() ? 0.0 : std::stod(tok)); }
		std::array<double, TKTD_COUNT> r{};
		r[TKTD_k_d]       = v[ikd] / 24.0;
		r[TKTD_killing]   = v[ib] / 24.0;
		r[TKTD_threshold] = v[im];
		r[TKTD_w_o]       = v[iwo];
		r[TKTD_w_t]       = v[iwt];
		rows.push_back(r);
	}
	if (rows.empty()) { g_msg->Warn(WARN_FILE, "TKTD samples file has no rows: ", a_path); exit(1); }
	return rows;
}

void TAnimalToxicity::InitTKTDParams() {
	if (s_tktd_loaded) return;
	if (g_Species != TOP_Osmia) return;                 // Osmia only for now
	const int n = g_pest_NoPPPs;
	s_tktd.assign(n, std::array<double, TKTD_COUNT>{});
	for (int p = 0; p < n; ++p) {                        // engine slot p == cag_id p
		// JSON names follow BufferGUTS / TK plate: k_d = elimination rate, b = killing rate, m = damage threshold,
		// w_o / w_t = oral and topical weights. Rates are per day; the model runs in hourly steps, so store them
		// per hour.
		s_tktd[p][TKTD_k_d]       = g_landscape_ptr->getCagParams(p, "k_d") / 24.0;
		s_tktd[p][TKTD_killing]   = g_landscape_ptr->getCagParams(p, "b") / 24.0;
		s_tktd[p][TKTD_threshold] = g_landscape_ptr->getCagParams(p, "m");
		s_tktd[p][TKTD_w_o] = g_landscape_ptr->getCagParams(p, "w_o");
		s_tktd[p][TKTD_w_t] = g_landscape_ptr->getCagParams(p, "w_t");
	}
	s_tktd_loaded = true;
	s_tktd_samples.assign(n, {});
	if (cfg_tktd_parameter_samples_on.value()) {
		for (int p = 0; p < n; ++p) {
			const auto& cag = g_landscape_ptr->CAGs["ecags"][p];
			if (!cag.contains("tktd_samples_file")) continue;
			const std::string path = cag["tktd_samples_file"].get<std::string>();
			s_tktd_samples[p] = LoadTKTDSamples(path);
			// std::cout << "PesticideToxicity: eCAG " << p << " draws TKTD parameters per female from " << s_tktd_samples[p].size()
			//           << " samples in " << path << "\n";
		}
	}
	// std::cout << "PesticideToxicity: loaded per-CAG TKTD params for " << n << " eCAGs (Osmia), k_d and b (killing rate) converted to per hour.\n";
}
#endif

// No pesticide state is created here. It is created at the animal's first pesticide uptake or TKTD call
// (PestState()), all zero, which is the state these constructors used to build when the engine was on.
TAnimalToxicity::TAnimalToxicity(int x, int y, Landscape* L) : TAnimal(x, y, L) {}

TAnimalToxicity::TAnimalToxicity(int x, int y) : TAnimal(x, y) {}

void TAnimalToxicity:: copyPesticide(TAnimalToxicity* a_pest_store){
	// An animal without pesticide state has a zero burden and zero hazards, so copying from it gives zeros.
	const PesticideBodyState* from = a_pest_store->m_PestState.get();
	if (!from && !m_PestState) return; // both zero: nothing to copy, and no state needed
	PesticideBodyState& s = PestState();
	for (int i = 0; i < g_pest_NoPPPs; i++){
		s.m_pest_amount_vec[i] = from ? from->m_pest_amount_vec[i] : 0.0;
	}
	s.m_pest_acc_hazard = from ? from->m_pest_acc_hazard : 0.0;
	s.m_pest_hazard_change_yesterday = from ? from->m_pest_hazard_change_yesterday : 0.0;
	s.m_pest_hazard_change_today = from ? from->m_pest_hazard_change_today : 0.0;
	s.m_my_animal_mortality = from ? from->m_my_animal_mortality : 0.0;
}

double TAnimalToxicity:: doToxicity (double a_decay_rate, double a_mass) {
	PesticideBodyState& s = PestState();
	//do the decay first
	doDecay(a_decay_rate);

	//sum all the pesticide
	double temp_total_pest_sum = supplyTotalPesticide();

	if(a_mass > 0){ //concentration is used
		temp_total_pest_sum /= a_mass;
	}

	//GUTS-SD model (Death Dilemma and Organism Recovery in Ecotoxicology, Roman Ashauer, 2015)
	//calculation of the hazard rate, the background hazard rate is excluded since this will be included in the animal mortality calculation
	double pest_diff = temp_total_pest_sum - pest_animal_effect_amount.value();
	s.m_pest_hazard_change_yesterday = s.m_pest_hazard_change_today;
	s.m_pest_hazard_change_today = 0;
	if (pest_diff > 0){
		s.m_pest_hazard_change_today = pest_animal_killing_rate.value()*pest_diff;
		s.m_pest_acc_hazard += s.m_pest_hazard_change_today;
	}
	s.m_my_animal_mortality = 1 - exp(-(s.m_pest_hazard_change_yesterday+s.m_pest_hazard_change_today)/2);

	return s.m_my_animal_mortality;
}

void TAnimalToxicity:: doContact(double a_surface_area, double a_absorption_rate, int a_x, int a_y){
	//get the host animal's current location, if the position is not provided
	if(a_x == -1 || a_y == -1){
		a_x = this->Supply_m_Location_x();
		a_y = this->Supply_m_Location_y();
	}

	double current_pest = 0;

	for (int i=0; i<g_pest_NoPPPs; i++){
		//use the plant surface for contact
		current_pest = g_landscape_ptr->SupplyPesticidePlantSurface(a_x, a_y, i);
		//Please note that the unit of current_pest is mg/m2
		AddToBurden(i, a_absorption_rate*current_pest*a_surface_area);
	} 
}


void TAnimalToxicity:: doOverspray(double a_surface_area, double a_over_spray_chance, double a_absorption_rate, int a_x, int a_y) {
	//test against the chance
	if(g_rand_uni_fnc()>= a_over_spray_chance) {return;} //no overspray happens
	//get the host animal's current location, if the position is not provided
	if(a_x == -1 || a_y == -1){
		a_x = this->Supply_m_Location_x();
		a_y = this->Supply_m_Location_y();
	}
	
	// The overspray body-burden uses the pesticide actually applied to the element the animal is on
	// today (recorded per eCAG by ApplyPesticide). If nothing was applied there, the vector is empty
	// and we do nothing -- no more fixed per-pesticide placeholder amount.
	const std::vector<double>& applied = g_landscape_ptr->SupplyDailyPesticide(a_x, a_y);
	for(int i = 0; i < (int)applied.size(); i++){
		//add the overspray pesticide (toxicity*dosage actually applied to this element today)
		AddToBurden(i, a_surface_area*a_absorption_rate*applied[i]);
	}
}

void TAnimalToxicity:: reset(void) {
	if (!m_PestState) return; // no state: already reset
	PesticideBodyState& s = *m_PestState;
	s.m_pest_acc_hazard = 0;
	s.m_pest_hazard_change_yesterday = 0;
	s.m_pest_hazard_change_today = 0;
	s.m_my_animal_mortality = 0;
	s.m_pest_amount_vec.resize(g_pest_NoPPPs);
	for (int i = 0; i<g_pest_NoPPPs; i++){
		s.m_pest_amount_vec[i] = 0.0;
	} 
}

void TAnimalToxicity:: doDecayFromVitality (void) {
	if (!m_PestState) return; // no state: the burden is 0 and stays 0
	PesticideBodyState& s = *m_PestState;
	double temp_decay = exp(-pest_decay_from_vitality.value()*this->SupplyVitality());

	for (int i = 0; i<g_pest_NoPPPs; i++){
		if(s.m_pest_amount_vec[i] > 0){
			s.m_pest_amount_vec[i] *= temp_decay;
		}
		
		if(s.m_pest_amount_vec[i] < l_pest_zero_threshold_animal.value()){
			s.m_pest_amount_vec[i] = 0.0;
		}
	} 

}

void TAnimalToxicity:: doDecayFromVitalityAndAge(double a_vitality, double a_age) {
	doDecayParaFromVitalityAndAge(a_vitality, a_age, pest_decay_rate_animal.value(), pest_vitality_threshold.value(), pest_vitality_constant.value());
}

void TAnimalToxicity:: doDecayParaFromVitalityAndAge(double a_vitality, double a_age, std::vector<double> a_pest_decay_rate, std::vector<double> a_pest_vitality_threshold, std::vector<double> a_pest_vitality_constant) {
	if (!m_PestState) return; // no state: the burden is 0 and stays 0
	PesticideBodyState& s = *m_PestState;
	for (int i = 0; i<g_pest_NoPPPs; i++){
		if(s.m_pest_amount_vec[i] > 0){
			double temp_decay = a_pest_decay_rate[i];
			if(a_vitality >= a_pest_vitality_threshold[i]){
				temp_decay *= (exp(-a_pest_vitality_constant[i]*a_vitality)/(a_age+0.5));
			}
			s.m_pest_amount_vec[i] *= temp_decay;
			if(s.m_pest_amount_vec[i] < l_pest_zero_threshold_animal.value()){
				s.m_pest_amount_vec[i] = 0.0;
			}
		}
	}
}

double TAnimalToxicity:: doPestStress(void){

	return doPestStressPara(pest_threshold_stress.value(), pest_killing_rate.value());
}

double TAnimalToxicity:: doPestStressPara(std::vector<double> a_pest_threshold_stress, std::vector<double> a_pest_killing_rate){
	PesticideBodyState& s = PestState();
	double temp_stress = 0;
	s.m_pest_hazard_change_yesterday = s.m_pest_hazard_change_today;
	s.m_pest_hazard_change_today = 0;

	for (int i = 0; i<g_pest_NoPPPs; i++){
		if(s.m_pest_amount_vec[i] > a_pest_threshold_stress[i]){
			s.m_pest_hazard_change_today += a_pest_killing_rate[i]*(s.m_pest_amount_vec[i] - a_pest_threshold_stress[i]);
		}
	}

	//temp_stress = exp(-(s.m_pest_hazard_change_yesterday+s.m_pest_hazard_change_today)/2);
	temp_stress = (s.m_pest_hazard_change_yesterday+s.m_pest_hazard_change_today)/2;
	
	return temp_stress;
}

#ifdef __POLLINERA_TKTD


void TAnimalToxicity:: updateBuffer(void){
	PesticideBodyState& s = PestState();
	// The buffer takes the new exposure if it is higher. The decay towards a lower exposure is applied at the
	// end of the step (updateHazard), after the damage and hazard of the step have used the old buffer.
	for(int pest_type = 0; pest_type < g_pest_NoPPPs; pest_type++){
		if(s.m_pest_intake_concentration_vec[pest_type] >= s.m_pest_intake_vec_buffer[pest_type]){
			s.m_pest_intake_vec_buffer[pest_type] = s.m_pest_intake_concentration_vec[pest_type];
		}
		if(s.m_pest_contact_concentration_vec[pest_type] >= s.m_pest_contact_vec_buffer[pest_type]){
			s.m_pest_contact_vec_buffer[pest_type] = s.m_pest_contact_concentration_vec[pest_type];
		}
		if(s.m_pest_topical_concentration_vec[pest_type] >= s.m_pest_topical_vec_buffer[pest_type]){
			s.m_pest_topical_vec_buffer[pest_type] = s.m_pest_topical_concentration_vec[pest_type];
		}
	}
	
	#ifdef __POLLINERA_TKTD_DEBUG
	//below is for debugging purpose, need to be commented out
	std::fstream buffer_file;
    buffer_file.open("buffer.csv", ios::out | ios::app);
	buffer_file << s.m_pest_intake_vec_buffer[0] << "," << s.m_pest_topical_vec_buffer[0] << "," << s.m_pest_contact_vec_buffer[0] << std::endl;
	buffer_file.close();
	#endif
}

void TAnimalToxicity:: calculateBuffer(double a_time, int pest_type, double &a_oral, double &a_topical, double &a_contact){
	PesticideBodyState& s = PestState();
	double temp_elimination_rate_exp = std::exp(-(*s.m_tktd_row[pest_type])[TKTD_k_d]*a_time);
	if(s.m_pest_intake_concentration_vec[pest_type] >= s.m_pest_intake_vec_buffer[pest_type]){
		a_oral = s.m_pest_intake_concentration_vec[pest_type];
	}
	else{
		a_oral = s.m_pest_intake_concentration_vec[pest_type] + (s.m_pest_intake_vec_buffer[pest_type] - s.m_pest_intake_concentration_vec[pest_type])*temp_elimination_rate_exp;
	}

	//check the contact concentration is higher than the current concentration
	if(s.m_pest_contact_concentration_vec[pest_type] >= s.m_pest_contact_vec_buffer[pest_type]){
		a_contact = s.m_pest_contact_concentration_vec[pest_type];
	}
	else{
		a_contact = s.m_pest_contact_concentration_vec[pest_type] + (s.m_pest_contact_vec_buffer[pest_type] - s.m_pest_contact_concentration_vec[pest_type])*temp_elimination_rate_exp;
	}

	//check the topical concentration is higher than the current concentration
	if(s.m_pest_topical_concentration_vec[pest_type] >= s.m_pest_topical_vec_buffer[pest_type]){
		a_topical = s.m_pest_topical_concentration_vec[pest_type];
	}
	else{
		a_topical = s.m_pest_topical_concentration_vec[pest_type] + (s.m_pest_topical_vec_buffer[pest_type] - s.m_pest_topical_concentration_vec[pest_type])*temp_elimination_rate_exp;
	}
}

void TAnimalToxicity:: updateDamage(void){
	PesticideBodyState& s = PestState();
	for (int pest_type = 0; pest_type<g_pest_NoPPPs; pest_type++){
		s.m_pest_damage_vec_previous[pest_type] = s.m_pest_damage_vec[pest_type]; //store the previous value
		//update the damage
		s.m_pest_damage_vec[pest_type] = (*s.m_tktd_row[pest_type])[TKTD_w_o]*s.m_pest_intake_concentration_vec_previous[pest_type] + (*s.m_tktd_row[pest_type])[TKTD_w_t] * s.m_pest_contact_concentration_vec_previous[pest_type] + (*s.m_tktd_row[pest_type])[TKTD_w_t]*s.m_pest_topical_concentration_vec_previous[pest_type]; //from the previous environmental concentration
		s.m_pest_damage_vec[pest_type] += (s.m_pest_damage_vec_previous[pest_type] - (*s.m_tktd_row[pest_type])[TKTD_w_o]*s.m_pest_intake_concentration_vec_previous[pest_type] - (*s.m_tktd_row[pest_type])[TKTD_w_t]*s.m_pest_contact_concentration_vec_previous[pest_type] - (*s.m_tktd_row[pest_type])[TKTD_w_t]*s.m_pest_topical_concentration_vec_previous[pest_type])*s.m_pest_elimination_rate_exp_vec[pest_type]; //from the previous buffer
		//okay, let's check if the new exposure is lower than that in the buffer
		//first, check the intake
		if(s.m_pest_intake_vec_buffer_previous[pest_type] > s.m_pest_intake_concentration_vec_previous[pest_type]){
			s.m_pest_damage_vec[pest_type] += (*s.m_tktd_row[pest_type])[TKTD_k_d]*(*s.m_tktd_row[pest_type])[TKTD_w_o]*(s.m_pest_intake_vec_buffer_previous[pest_type] - s.m_pest_intake_concentration_vec_previous[pest_type]) * s.m_pest_elimination_rate_exp_vec[pest_type];
		}
		//second, check the contact
		if(s.m_pest_contact_vec_buffer_previous[pest_type] > s.m_pest_contact_concentration_vec_previous[pest_type]){
			s.m_pest_damage_vec[pest_type] += (*s.m_tktd_row[pest_type])[TKTD_k_d]*(*s.m_tktd_row[pest_type])[TKTD_w_t]*(s.m_pest_contact_vec_buffer_previous[pest_type] - s.m_pest_contact_concentration_vec_previous[pest_type]) * s.m_pest_elimination_rate_exp_vec[pest_type];
		}
		//third, check the topical
		if(s.m_pest_topical_vec_buffer_previous[pest_type] > s.m_pest_topical_concentration_vec_previous[pest_type]){
			s.m_pest_damage_vec[pest_type] += (*s.m_tktd_row[pest_type])[TKTD_k_d]*(*s.m_tktd_row[pest_type])[TKTD_w_t]*(s.m_pest_topical_vec_buffer_previous[pest_type] - s.m_pest_topical_concentration_vec_previous[pest_type]) * s.m_pest_elimination_rate_exp_vec[pest_type];
		}
	}

	#ifdef __POLLINERA_TKTD_DEBUG
	//below is for debugging purpose, need to be commented out
	std::fstream damage_file;
    damage_file.open("damage.csv", ios::out | ios::app);
	damage_file << s.m_pest_damage_vec[0] << std::endl;
	damage_file.close();
	#endif
}

double TAnimalToxicity:: calculateDamage(double a_time, int pest_type){
	PesticideBodyState& s = PestState();
	double a_return_damage = 0;
	double temp_elimination_rate_exp = std::exp(-(*s.m_tktd_row[pest_type])[TKTD_k_d]*a_time);
	double temp_elimination_t = (*s.m_tktd_row[pest_type])[TKTD_k_d]*a_time;
	//update the damage
	a_return_damage = (*s.m_tktd_row[pest_type])[TKTD_w_o]*s.m_pest_intake_concentration_vec_previous[pest_type] + (*s.m_tktd_row[pest_type])[TKTD_w_t] * s.m_pest_contact_concentration_vec_previous[pest_type] + (*s.m_tktd_row[pest_type])[TKTD_w_t]*s.m_pest_topical_concentration_vec_previous[pest_type]; //from the previous environmental concentration

	a_return_damage += (s.m_pest_damage_vec_previous[pest_type] - (*s.m_tktd_row[pest_type])[TKTD_w_o]*s.m_pest_intake_concentration_vec_previous[pest_type] - (*s.m_tktd_row[pest_type])[TKTD_w_t]*s.m_pest_contact_concentration_vec_previous[pest_type] - (*s.m_tktd_row[pest_type])[TKTD_w_t]*s.m_pest_topical_concentration_vec_previous[pest_type])*temp_elimination_rate_exp; //from the previous buffer
	//okay, let's check if the new exposure is lower than that in the buffer
	//first, check the intake
	if(s.m_pest_intake_vec_buffer_previous[pest_type] > s.m_pest_intake_concentration_vec_previous[pest_type]){
		a_return_damage += temp_elimination_t*(*s.m_tktd_row[pest_type])[TKTD_w_o]*(s.m_pest_intake_vec_buffer_previous[pest_type] - s.m_pest_intake_concentration_vec_previous[pest_type]) * temp_elimination_rate_exp;
	}
	//second, check the contact
	if(s.m_pest_contact_vec_buffer_previous[pest_type] > s.m_pest_contact_concentration_vec_previous[pest_type]){
		a_return_damage += temp_elimination_t*(*s.m_tktd_row[pest_type])[TKTD_w_t]*(s.m_pest_contact_vec_buffer_previous[pest_type] - s.m_pest_contact_concentration_vec_previous[pest_type]) * temp_elimination_rate_exp;
	}
	//third, check the topical
	if(s.m_pest_topical_vec_buffer_previous[pest_type] > s.m_pest_topical_concentration_vec_previous[pest_type]){
		a_return_damage += temp_elimination_t*(*s.m_tktd_row[pest_type])[TKTD_w_t]*(s.m_pest_topical_vec_buffer_previous[pest_type] - s.m_pest_topical_concentration_vec_previous[pest_type]) * temp_elimination_rate_exp;
	}
	return a_return_damage;
}

/*
void TAnimalToxicity:: updateHazard(void){
	for(int pest_type = 0; pest_type<g_pest_NoPPPs; pest_type++){
		m_pest_hazard_vec_previous[pest_type] = m_pest_hazard_vec[pest_type]; //store the previous value
		double step_size = 1.0/cfg_pest_damage_steps.value();
		double temp_previous_hazard =  m_pest_hazard_vec[pest_type];
		double temp_previous_damage = m_pest_damage_vec_previous[pest_type];
		for (int j=0; j<cfg_pest_damage_steps.value(); j++){
			double accumulated_step_size = (j+1)*step_size;
			//okay, let's calculate the damage
			double current_damage = calculateDamage(accumulated_step_size, pest_type);
			//check the damage with the threshold
			if(current_damage > (*m_tktd_row[pest_type])[TKTD_threshold] && temp_previous_damage > (*m_tktd_row[pest_type])[TKTD_threshold]){
				m_pest_hazard_vec[pest_type] += (*m_tktd_row[pest_type])[TKTD_killing]*(current_damage - (*m_tktd_row[pest_type])[TKTD_threshold] + temp_previous_damage - (*m_tktd_row[pest_type])[TKTD_threshold])*step_size/2;
			}

			//only one side is larger than the threshold
			else if(current_damage > (*m_tktd_row[pest_type])[TKTD_threshold] || temp_previous_damage > (*m_tktd_row[pest_type])[TKTD_threshold]){
				double temp_t = 0;
				double larger_damage = 0;
				if(current_damage > (*m_tktd_row[pest_type])[TKTD_threshold]){
					temp_t = step_size*(current_damage - (*m_tktd_row[pest_type])[TKTD_threshold])/(current_damage - temp_previous_damage);
					larger_damage = current_damage;
				}
				else{
					temp_t = step_size*(temp_previous_damage - (*m_tktd_row[pest_type])[TKTD_threshold])/(current_damage - temp_previous_damage);
					larger_damage = temp_previous_damage;
				}
				m_pest_hazard_vec[pest_type] += (*m_tktd_row[pest_type])[TKTD_killing]*temp_t*(larger_damage-(*m_tktd_row[pest_type])[TKTD_threshold])/2;
			}
			temp_previous_damage = current_damage;
		}
		m_pest_hazard_vec[pest_type] += cfg_pest_background_hazard_rate_vector.value()[pest_type]; //add the background hazard
	}

	//below is for debugging purpose, need to be commented out
	std::fstream hazard_file;
    hazard_file.open("hazard.csv", ios::out | ios::app);
	hazard_file << m_pest_hazard_vec[0] << std::endl;
	hazard_file.close();
}
*/

double TAnimalToxicity:: calculateHazard(double a_time, int pest_type, double a_oral_buffer, double a_topical_buffer, double a_contact_buffer, double a_damage){
	PesticideBodyState& s = PestState();
	double temp_new_hazard = 0;
	double temp_elimination_rate_exp = std::exp(-(*s.m_tktd_row[pest_type])[TKTD_k_d]*a_time);
	double temp_elimination_rate = (*s.m_tktd_row[pest_type])[TKTD_k_d];
	temp_new_hazard = ((*s.m_tktd_row[pest_type])[TKTD_w_o]*s.m_pest_intake_concentration_vec_previous[pest_type] + (*s.m_tktd_row[pest_type])[TKTD_w_t] * s.m_pest_contact_concentration_vec_previous[pest_type] + (*s.m_tktd_row[pest_type])[TKTD_w_t]*s.m_pest_topical_concentration_vec_previous[pest_type])*a_time;;
	temp_new_hazard += (a_damage - (*s.m_tktd_row[pest_type])[TKTD_w_o]*s.m_pest_intake_concentration_vec_previous[pest_type] - (*s.m_tktd_row[pest_type])[TKTD_w_t]*s.m_pest_contact_concentration_vec_previous[pest_type] - (*s.m_tktd_row[pest_type])[TKTD_w_t]*s.m_pest_topical_concentration_vec_previous[pest_type])*(1-temp_elimination_rate_exp)/temp_elimination_rate;

	if(s.m_pest_intake_vec_buffer_previous[pest_type] > s.m_pest_intake_concentration_vec_previous[pest_type]){
		temp_new_hazard += ((1-(temp_elimination_rate*a_time+1)*temp_elimination_rate_exp)/temp_elimination_rate)*(*s.m_tktd_row[pest_type])[TKTD_w_o]*(a_oral_buffer - s.m_pest_intake_concentration_vec_previous[pest_type]);
	}
	//second, check the contact
	if(s.m_pest_contact_vec_buffer_previous[pest_type] > s.m_pest_contact_concentration_vec_previous[pest_type]){
		temp_new_hazard += ((1-(temp_elimination_rate*a_time+1)*temp_elimination_rate_exp)/temp_elimination_rate)*(*s.m_tktd_row[pest_type])[TKTD_w_t]*(a_contact_buffer - s.m_pest_contact_concentration_vec_previous[pest_type]);
	}
	//third, check the topical
	if(s.m_pest_topical_vec_buffer_previous[pest_type] > s.m_pest_topical_concentration_vec_previous[pest_type]){
		temp_new_hazard += ((1-(temp_elimination_rate*a_time+1)*temp_elimination_rate_exp)/temp_elimination_rate)*(*s.m_tktd_row[pest_type])[TKTD_w_t]*(a_topical_buffer - s.m_pest_topical_concentration_vec_previous[pest_type]);
	}
	return temp_new_hazard;
}

void TAnimalToxicity:: updateHazard(void){
	PesticideBodyState& s = PestState();
	for(int pest_type = 0; pest_type<g_pest_NoPPPs; pest_type++){
		s.m_pest_hazard_vec_previous[pest_type] = s.m_pest_hazard_vec[pest_type]; //store the previous value
		//s.m_pest_hazard_vec[pest_type] += cfg_pest_background_hazard_rate_vector.value()[pest_type]; //add the background hazard

		if(s.m_pest_damage_vec[pest_type] > (*s.m_tktd_row[pest_type])[TKTD_threshold] && s.m_pest_damage_vec_previous[pest_type] > (*s.m_tktd_row[pest_type])[TKTD_threshold]){
			double temp_new_hazard = calculateHazard(1, pest_type, s.m_pest_intake_vec_buffer_previous[pest_type], s.m_pest_topical_vec_buffer_previous[pest_type], s.m_pest_contact_vec_buffer_previous[pest_type], s.m_pest_damage_vec_previous[pest_type]);
			//if(temp_new_hazard > (*s.m_tktd_row[pest_type])[TKTD_threshold]){
			s.m_pest_hazard_vec[pest_type] += (*s.m_tktd_row[pest_type])[TKTD_killing]*(temp_new_hazard - (*s.m_tktd_row[pest_type])[TKTD_threshold]);
			//}
			if(temp_new_hazard <= (*s.m_tktd_row[pest_type])[TKTD_threshold])
			{
				// std::cout << "Error: the new hazard is lower than the threshold" << std::endl;
			}
		}

		else if(s.m_pest_damage_vec[pest_type] >= (*s.m_tktd_row[pest_type])[TKTD_threshold] || s.m_pest_damage_vec_previous[pest_type] >= (*s.m_tktd_row[pest_type])[TKTD_threshold]){
			//let's find the point where the damage is higher than the threshold
			double temp_time_point = 0.5;
			double temp_shift_point = 0.5;
			double temp_positive_point = -1;
			bool temp_left_flag = true; //true means the left starting point is positive
			if(s.m_pest_damage_vec[pest_type] > (*s.m_tktd_row[pest_type])[TKTD_threshold]){ //go to the right, the right end is positive
				temp_left_flag = false;
			}
			for(int i=0; i<cfg_pest_damage_steps.value(); i++){
				temp_time_point /= 2;
				double temp_new_damage = calculateDamage(temp_shift_point, pest_type);
				if(temp_new_damage > (*s.m_tktd_row[pest_type])[TKTD_threshold]){
					temp_positive_point = temp_shift_point;
					if(temp_left_flag){
						temp_shift_point += temp_time_point;
					}
					else{
						temp_shift_point -= temp_time_point;
					}
				}
				else{
					if(temp_left_flag){
						temp_shift_point -= temp_time_point;
					}
					else{
						temp_shift_point += temp_time_point;
					}
				}
			}

			if(temp_positive_point > 0){
				double temp_new_hazard = 0;
				if(temp_left_flag){
					temp_positive_point += temp_time_point;
					temp_new_hazard = calculateHazard(temp_positive_point, pest_type, s.m_pest_intake_vec_buffer_previous[pest_type], s.m_pest_topical_vec_buffer_previous[pest_type], s.m_pest_contact_vec_buffer_previous[pest_type], s.m_pest_damage_vec_previous[pest_type]);
					s.m_pest_hazard_vec[pest_type] += (*s.m_tktd_row[pest_type])[TKTD_killing]*(temp_new_hazard - (*s.m_tktd_row[pest_type])[TKTD_threshold]*temp_positive_point);
				}
				else{
					temp_positive_point -= temp_time_point;
					double temp_oral_buffer = 0;
					double temp_topical_buffer = 0;
					double temp_contact_buffer = 0;
					calculateBuffer(temp_positive_point, pest_type, temp_oral_buffer, temp_topical_buffer, temp_contact_buffer);
					double temp_damage = calculateDamage(temp_positive_point, pest_type);
					//temp_new_hazard = calculateHazard(1, pest_type, s.m_pest_intake_vec_buffer_previous[pest_type], s.m_pest_topical_vec_buffer_previous[pest_type], s.m_pest_contact_vec_buffer_previous[pest_type]) - calculateHazard(temp_positive_point, pest_type, s.m_pest_intake_vec_buffer_previous[pest_type], s.m_pest_topical_vec_buffer_previous[pest_type], s.m_pest_contact_vec_buffer_previous[pest_type]);
					temp_new_hazard = calculateHazard(1-temp_positive_point, pest_type, s.m_pest_intake_vec_buffer_previous[pest_type], s.m_pest_topical_vec_buffer_previous[pest_type], s.m_pest_contact_vec_buffer_previous[pest_type], temp_damage);
					s.m_pest_hazard_vec[pest_type] += (*s.m_tktd_row[pest_type])[TKTD_killing]*(temp_new_hazard - (*s.m_tktd_row[pest_type])[TKTD_threshold]*(1-temp_positive_point));
				}

			}
		}

		// End of the step: the buffer decays towards a lower exposure, this step's exposure becomes the
		// "previous" exposure used by the next step's damage, and the current exposure is cleared.
		s.m_pest_intake_vec_buffer_previous[pest_type] = s.m_pest_intake_vec_buffer[pest_type];
		if(s.m_pest_intake_concentration_vec[pest_type] < s.m_pest_intake_vec_buffer[pest_type]){
			s.m_pest_intake_vec_buffer[pest_type] = s.m_pest_intake_concentration_vec[pest_type] + (s.m_pest_intake_vec_buffer[pest_type] - s.m_pest_intake_concentration_vec[pest_type])*s.m_pest_elimination_rate_exp_vec[pest_type];
		}
		s.m_pest_contact_vec_buffer_previous[pest_type] = s.m_pest_contact_vec_buffer[pest_type];
		if(s.m_pest_contact_concentration_vec[pest_type] < s.m_pest_contact_vec_buffer[pest_type]){
			s.m_pest_contact_vec_buffer[pest_type] = s.m_pest_contact_concentration_vec[pest_type] + (s.m_pest_contact_vec_buffer[pest_type] - s.m_pest_contact_concentration_vec[pest_type])*s.m_pest_elimination_rate_exp_vec[pest_type];
		}
		s.m_pest_topical_vec_buffer_previous[pest_type] = s.m_pest_topical_vec_buffer[pest_type];
		if(s.m_pest_topical_concentration_vec[pest_type] < s.m_pest_topical_vec_buffer[pest_type]){
			s.m_pest_topical_vec_buffer[pest_type] = s.m_pest_topical_concentration_vec[pest_type] + (s.m_pest_topical_vec_buffer[pest_type] - s.m_pest_topical_concentration_vec[pest_type])*s.m_pest_elimination_rate_exp_vec[pest_type];
		}
		s.m_pest_intake_concentration_vec_previous[pest_type] = s.m_pest_intake_concentration_vec[pest_type];
		s.m_pest_contact_concentration_vec_previous[pest_type] = s.m_pest_contact_concentration_vec[pest_type];
		s.m_pest_topical_concentration_vec_previous[pest_type] = s.m_pest_topical_concentration_vec[pest_type];
		s.m_pest_intake_concentration_vec[pest_type] = 0;
		s.m_pest_contact_concentration_vec[pest_type] = 0;
		s.m_pest_topical_concentration_vec[pest_type] = 0;
	}

	#ifdef __POLLINERA_TKTD_DEBUG
	//below is for debugging purpose, need to be commented out
	std::fstream hazard_file;
    hazard_file.open("hazard.csv", ios::out | ios::app);
	hazard_file << s.m_pest_hazard_vec[0] << std::endl;
	hazard_file.close();
	#endif
}

double TAnimalToxicity:: calMortalityBufferBased(){
	PesticideBodyState& s = PestState();
	double temp_mortality = 0;
	double temp_hazard = 0;
	for(int pest_type = 0; pest_type<g_pest_NoPPPs; pest_type++){
		temp_hazard += (s.m_pest_hazard_vec[pest_type] - s.m_pest_hazard_vec_previous[pest_type]);
	}
	temp_mortality = 1 - exp(-temp_hazard);
	return temp_mortality;
}

void TAnimalToxicity:: drawTKTDParameters(void){
	if (!s_tktd_loaded) return;
	PesticideBodyState& s = PestState();
	for (int p = 0; p < g_pest_NoPPPs; p++) {
		const auto& samples = s_tktd_samples[p];
		if (samples.empty()) s.m_tktd_row[p] = &s_tktd[p];
		else if (samples.size() == 1) s.m_tktd_row[p] = &samples[0];   // nothing to draw (keeps the random sequence unchanged)
		else s.m_tktd_row[p] = &samples[g_random_fnc((int)samples.size())];
		s.m_pest_elimination_rate_exp_vec[p] = std::exp(-(*s.m_tktd_row[p])[TKTD_k_d]);
	}
}

void TAnimalToxicity:: resetTKTDState(void){
	if (!m_PestState) return; // no state: already clear
	PesticideBodyState& s = *m_PestState;
	std::fill(s.m_pest_intake_concentration_vec.begin(), s.m_pest_intake_concentration_vec.end(), 0.0);
	std::fill(s.m_pest_intake_concentration_vec_previous.begin(), s.m_pest_intake_concentration_vec_previous.end(), 0.0);
	std::fill(s.m_pest_contact_concentration_vec.begin(), s.m_pest_contact_concentration_vec.end(), 0.0);
	std::fill(s.m_pest_contact_concentration_vec_previous.begin(), s.m_pest_contact_concentration_vec_previous.end(), 0.0);
	std::fill(s.m_pest_topical_concentration_vec.begin(), s.m_pest_topical_concentration_vec.end(), 0.0);
	std::fill(s.m_pest_topical_concentration_vec_previous.begin(), s.m_pest_topical_concentration_vec_previous.end(), 0.0);
	std::fill(s.m_pest_intake_vec_buffer.begin(), s.m_pest_intake_vec_buffer.end(), 0.0);
	std::fill(s.m_pest_intake_vec_buffer_previous.begin(), s.m_pest_intake_vec_buffer_previous.end(), 0.0);
	std::fill(s.m_pest_contact_vec_buffer.begin(), s.m_pest_contact_vec_buffer.end(), 0.0);
	std::fill(s.m_pest_contact_vec_buffer_previous.begin(), s.m_pest_contact_vec_buffer_previous.end(), 0.0);
	std::fill(s.m_pest_topical_vec_buffer.begin(), s.m_pest_topical_vec_buffer.end(), 0.0);
	std::fill(s.m_pest_topical_vec_buffer_previous.begin(), s.m_pest_topical_vec_buffer_previous.end(), 0.0);
	std::fill(s.m_pest_damage_vec.begin(), s.m_pest_damage_vec.end(), 0.0);
	std::fill(s.m_pest_damage_vec_previous.begin(), s.m_pest_damage_vec_previous.end(), 0.0);
	std::fill(s.m_pest_hazard_vec.begin(), s.m_pest_hazard_vec.end(), 0.0);
	std::fill(s.m_pest_hazard_vec_previous.begin(), s.m_pest_hazard_vec_previous.end(), 0.0);
	std::fill(s.m_oral_exposure_vec.begin(), s.m_oral_exposure_vec.end(), 0.0);
	std::fill(s.m_topical_exposure_vec.begin(), s.m_topical_exposure_vec.end(), 0.0);
	std::fill(s.m_contact_exposure_vec.begin(), s.m_contact_exposure_vec.end(), 0.0);
}

double TAnimalToxicity:: calMortalityHourlyBufferBased(const bool* a_hourly_activity){
	PesticideBodyState& s = PestState();
	/**
	* One day in 24 hourly steps. In an hour with activity the animal gets today's exposure (set earlier with
	* setOralExposure / setContactExposure; setTopicalExposure only in the first active hour), otherwise none.
	* Each step updates buffer,
	* damage and hazard. The return value is the probability of dying today, from the hazard gained over the
	* day. Today's exposure is cleared at the end.
	*/
	double hazard_start = 0.0;
	for(int pest_type = 0; pest_type<g_pest_NoPPPs; pest_type++) hazard_start += s.m_pest_hazard_vec[pest_type];

	// Topical (overspray) is a single dose: a one-hour pulse in the first active hour, as in the lab topical
	// tests the parameters were fitted to. Oral and contact last for every active hour.
	int first_active_hour = -1;
	for (int hour = 0; hour < 24; hour++) if (a_hourly_activity[hour]) { first_active_hour = hour; break; }

	for (int hour = 0; hour < 24; hour++) {
		for(int pest_type = 0; pest_type<g_pest_NoPPPs; pest_type++){
			if(a_hourly_activity[hour]){
				updateTopicalExposure(hour == first_active_hour ? s.m_topical_exposure_vec[pest_type] : 0.0, pest_type);
				updateContactExposure(s.m_contact_exposure_vec[pest_type], pest_type);
				updateIntakeExposure(s.m_oral_exposure_vec[pest_type], pest_type);
			}
			else{
				updateTopicalExposure(0, pest_type);
				updateContactExposure(0, pest_type);
				updateIntakeExposure(0, pest_type);
			}
		}
		updateBuffer();
		updateDamage();
		updateHazard();
	}

	double hazard_end = 0.0;
	for(int pest_type = 0; pest_type<g_pest_NoPPPs; pest_type++) hazard_end += s.m_pest_hazard_vec[pest_type];

	std::fill(s.m_topical_exposure_vec.begin(), s.m_topical_exposure_vec.end(), 0.0);
	std::fill(s.m_contact_exposure_vec.begin(), s.m_contact_exposure_vec.end(), 0.0);
	std::fill(s.m_oral_exposure_vec.begin(), s.m_oral_exposure_vec.end(), 0.0);

	return 1 - std::exp(-(hazard_end - hazard_start));
}

#endif
