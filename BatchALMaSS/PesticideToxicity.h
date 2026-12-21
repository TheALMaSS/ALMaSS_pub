//
// PesticideToxicity.h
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

#ifndef PesticideToxicityH
#define PesticideToxicityH
#include <numeric>
#include <array>
#include <vector>
#include <memory>
#include "PopulationManager.h" // for TAnimal (base class)

#ifdef __POLLINERA_TKTD
/** \brief Index of each per-CAG TKTD parameter within the shared s_tktd table. */
enum TktdParam { TKTD_k_d = 0, TKTD_killing, TKTD_threshold, TKTD_w_o, TKTD_w_t, TKTD_COUNT }; // JSON keys: k_d, b, m, w_o, w_t
#endif

/**
 * \brief The pesticide body state of one animal: its burden, and under TKTD its exposure, buffers, damage and hazard.
 *
 * These containers used to be members of every TAnimalToxicity,
 * so every egg, larva and pupa of every exposed species carried about 590 bytes of empty vectors even with the
 * pesticide engine off (PEST_ENABLE_PESTICIDE_ENGINE false, all ordinary scenarios). For species with many eggs
 * and larvae that was a large share of the peak memory. They now live in this struct, which an animal creates only when it
 * first needs it (TAnimalToxicity::PestState()): with the engine off no animal ever creates one, and with the
 * engine on an animal that never takes up any pesticide (for example an unexposed egg) has none. An animal without one
 * behaves exactly as one whose state is all zero, so outputs are unchanged with the engine off and on.
 *
 * Every vector has one entry per pesticide slot (g_pest_NoPPPs, the number of eCAGs in the landscape's CAGs
 * JSON). Units: burdens in the units the species adds them in (grams in the four-species pollinators and
 * Bombus); TKTD exposure as concentration in the food (mg/mg, oral) or dose (mg, contact and topical); damage
 * and hazard dimensionless (BufferGUTS). Created by TAnimalToxicity::initPesticideStorage(); read and written only by
 * TAnimalToxicity.
 */
struct PesticideBodyState
{
	/** \brief The body burden of each pesticide (the threshold model's dose; the GUTS-SD dose of doToxicity()). */
	std::vector<double> m_pest_amount_vec;
	/** \brief The accumulated GUTS-SD hazard of the pesticide burden (doToxicity()). */
	double m_pest_acc_hazard = 0.0;
	/** \brief The GUTS-SD hazard change of yesterday and of today (doToxicity(), doPestStressPara()). */
	double m_pest_hazard_change_yesterday = 0.0;
	double m_pest_hazard_change_today = 0.0;
	/** \brief The probability of dying today from the pesticide burden, last set by doToxicity() (0 to 1). */
	double m_my_animal_mortality = 0.0;
	#ifdef __POLLINERA_TKTD
	/** \brief This animal's TKTD parameters per pesticide slot: points to TAnimalToxicity::s_tktd[p] or to one row
	 *  of TAnimalToxicity::s_tktd_samples[p] (drawTKTDParameters()). */
	std::vector<const std::array<double, TKTD_COUNT>*> m_tktd_row;
	/** \brief Pesticide concentration for intake from the environment (reset each time step), and the previous step's. */
	std::vector<double> m_pest_intake_concentration_vec;
	std::vector<double> m_pest_intake_concentration_vec_previous;
	/** \brief Contact dose this step (stacked on the buffer), and the previous step's. */
	std::vector<double> m_pest_contact_concentration_vec;
	std::vector<double> m_pest_contact_concentration_vec_previous;
	/** \brief Topical (overspray) dose this step (stacked on the buffer), and the previous step's. */
	std::vector<double> m_pest_topical_concentration_vec;
	std::vector<double> m_pest_topical_concentration_vec_previous;
	/** \brief The BufferGUTS buffer of each route (oral, contact, topical), and the previous step's. */
	std::vector<double> m_pest_intake_vec_buffer;
	std::vector<double> m_pest_intake_vec_buffer_previous;
	std::vector<double> m_pest_contact_vec_buffer;
	std::vector<double> m_pest_contact_vec_buffer_previous;
	std::vector<double> m_pest_topical_vec_buffer;
	std::vector<double> m_pest_topical_vec_buffer_previous;
	/** \brief The exponential values for the elimination rates of the buffer, exp(-k_d) for a one-hour step. */
	std::vector<double> m_pest_elimination_rate_exp_vec;
	/** \brief The damage caused by each pesticide (and previous time step). */
	std::vector<double> m_pest_damage_vec;
	std::vector<double> m_pest_damage_vec_previous;
	/** \brief The hazard caused by each pesticide (and previous time step). */
	std::vector<double> m_pest_hazard_vec;
	std::vector<double> m_pest_hazard_vec_previous;
	/** \brief Today's exposure per pathway, used by calMortalityHourlyBufferBased() and cleared after it:
	 *  oral = concentration in the food (mg/mg), every active hour; contact = dose per active hour (mg), stacked on
	 *  the buffer every active hour; topical = whole overspray dose on the bee (mg), stacked once, as a one-hour
	 *  pulse in the first active hour. */
	std::vector<double> m_oral_exposure_vec;
	std::vector<double> m_topical_exposure_vec;
	std::vector<double> m_contact_exposure_vec;
	#endif
};

/**
 * \brief A TAnimal that carries pesticide/toxicity state and behaviour.
 *
 * This class merges the former PesticideStore (pesticide storage + accumulation) and PesticideToxicity
 * (TKTD dynamics + host-animal mortality) directly into a TAnimal subclass. Only species that are exposed
 * to pesticide (Osmia, HoneyBee, Newt, Bombus and the four-species pollinators) derive from TAnimalToxicity;
 * every other species derives from TAnimal directly.
 *
 * Because the toxicity object IS the animal now, the former `m_my_animal_host` pointer is gone -- host
 * queries (location, vitality) are direct calls on `this`.
 *
 * Storage: the pesticide state is one pointer to a PesticideBodyState, created at the animal's first
 * pesticide uptake or TKTD call (PestState()), never with the engine off. Methods that only read the state
 * return what an all-zero state gives when the animal has none; methods that write create it. So the public
 * interface and every result are those of the former always-present vectors.
 */
class TAnimalToxicity : public TAnimal
{
protected:
	/** \brief This animal's pesticide body state; empty (nullptr) until the animal first takes up pesticide or
	 *  runs the TKTD model, and always empty with the pesticide engine off. */
	std::unique_ptr<PesticideBodyState> m_PestState;
	/** \brief This animal's pesticide state, created (all zero, TKTD rows from s_tktd) if it has none yet. */
	PesticideBodyState& PestState() { if (!m_PestState) initPesticideStorage(); return *m_PestState; }
	/** \brief Add an amount to the burden of one pesticide. Adding 0 to an animal without a state leaves it
	 *  without one: its burden is 0 either way, so no state is created for nothing. */
	void AddToBurden(int a_type, double a_amount) {
		if (!m_PestState && a_amount == 0.0) return;
		PestState().m_pest_amount_vec[a_type] += a_amount;
	}
	#ifdef __POLLINERA_TKTD
	/** \brief Shared, immutable per-CAG TKTD parameters: rows = pesticide slot / eCAG (g_pest_NoPPPs),
	 *  cols = {k_d, killing (JSON b), threshold (JSON m), w_o, w_t} (see TktdParam). Loaded ONCE at model setup via InitTKTDParams().
	 *  The JSON gives the rates k_d and b per day (BufferGUTS fits); they are stored per HOUR because the model
	 *  runs in hourly steps (calMortalityHourlyBufferBased). JSON b is the killing rate, m the damage threshold
	 *  (BufferGUTS / TK plate names), w_o / w_t the oral and topical+contact weights. */
	static std::vector<std::array<double, TKTD_COUNT>> s_tktd;
	static bool s_tktd_loaded;
	/** \brief Optional posterior parameter samples per pesticide slot (TKTD_PARAMETER_SAMPLES_ON). Each row has the
	 *  same layout and units as s_tktd. Empty for a slot without a samples file. */
	static std::vector<std::vector<std::array<double, TKTD_COUNT>>> s_tktd_samples;
	#endif
	/** \brief Create this animal's pesticide state: every vector sized to g_pest_NoPPPs and zero, TKTD rows set to
	 *  the shared table. Called by PestState() only, the first time the animal needs the state. */
	void initPesticideStorage();

public:
	/** \brief Constructors mirror TAnimal's. They allocate no pesticide state: it is created at first use. */
	TAnimalToxicity(int x, int y, Landscape* L);
	TAnimalToxicity(int x, int y);

	#ifdef __POLLINERA_TKTD
	/** \brief Fill the shared per-CAG TKTD table (s_tktd) once from the CAG JSON. Call this ONCE at model
	 * setup (single-threaded, right after the CAGs JSON is loaded and g_pest_NoPPPs is known), NOT lazily
	 * from a ctor -- ctors run inside the parallel animal/nest-creation region, where a lazy static fill
	 * races and segfaults. No-op if already loaded or the running species has no TKTD. */
	static void InitTKTDParams();
	#endif

	/** \brief Add pesticide based on the eating amount and the amount of food per square meter. */
	void addPesticide(double eating_amount, double amount_per_square, double (Landscape::*a_supply_pest_func_pointer)(int, int, int), int loc_x, int loc_y);
	/** \brief Add pesticide based on the given amount and the given type. */
	void addPesticide(double a_mount, int a_type) {AddToBurden(a_type, a_mount);}
	/** \brief Set the pesticide vector based on the given vector. */
	void SetPesticideVector(std::vector<double>& a_pest_amount_vec) { PestState().m_pest_amount_vec = a_pest_amount_vec;}
	/** \brief Return the pesticide amount array (creates the pesticide state: the caller may write to it). */
	std::vector<double>* supplyPesticide(void) {return &PestState().m_pest_amount_vec;}
	/** \brief Return the pesticide amount (0 for an animal without pesticide state). */
	double supplyPesticide(int a_type = 0) {return m_PestState ? m_PestState->m_pest_amount_vec[a_type] : 0.0;}
	/** \brief Return the total pesticide amount (0 for an animal without pesticide state). */
	double supplyTotalPesticide(void) {
		if (!m_PestState) return 0.0;
		return std::accumulate(m_PestState->m_pest_amount_vec.begin(), m_PestState->m_pest_amount_vec.end(), 0.0);
	}
	/** \brief Default: decay the pesticide body burden. */
	void doDecay(void);
	/** \brief Decay the pesticide body burden using the given decay rate. */
	void doDecay(double a_decay_rate);

	/** \brief Copy pesticide from another toxicity object. */
	void copyPesticide(TAnimalToxicity* a_pest_store);
	/** \brief Overspray this animal when a pesticide application happens where it is. */
	void doOverspray(double a_surface_area, double a_over_spray_chance, double a_absorption_rate, int a_x = -1, int a_y = -1);
	/** \brief Contact for the animal foraging in a contaminated area. */
	void doContact(double a_surface_area, double a_absorption_rate, int a_x = -1, int a_y = -1);
	/** \brief Supply this animal's mortality rate caused by pesticide. */
	double supplyPestMortality(void) {return m_PestState ? m_PestState->m_my_animal_mortality : 0.0;}
	/** \brief Reset the toxicity state; call when the host animal dies. */
	void reset(void);
	/** \brief Default calculation of the toxicity effect. */
	double doToxicity(double a_decay_rate, double a_mass=-1);
	/** \brief Decay the pesticide body burden based on the animal's vitality. */
	void doDecayFromVitality(void);
	/** \brief Decay based on the given vitality value and the animal's age. */
	void doDecayFromVitalityAndAge(double a_vitality, double a_age);
	/** \brief Decay based on the given vitality value, age and parameters. */
	void doDecayParaFromVitalityAndAge(double a_vitality, double a_age, std::vector<double> a_pest_decay_rate, std::vector<double> a_pest_vitality_threshold, std::vector<double> a_pest_vitality_constant);
	/** \brief Calculate the pesticide stress using the default parameters. */
	double doPestStress(void);
	/** \brief Calculate the pesticide stress using the passed parameters. */
	double doPestStressPara(std::vector<double> a_pest_threshold_stress, std::vector<double> a_pest_killing_rate);
	#ifdef __POLLINERA_TKTD
	/** \brief Reset the exposure from the environment. */
	void resetExposure(void){
		if (!m_PestState) return; // no state: every exposure is already 0
		PesticideBodyState& s = *m_PestState;
		s.m_pest_intake_concentration_vec_previous.assign(s.m_pest_intake_concentration_vec.begin(), s.m_pest_intake_concentration_vec.end());
		std::fill(s.m_pest_intake_concentration_vec.begin(), s.m_pest_intake_concentration_vec.end(), 0.0);
		s.m_pest_contact_concentration_vec_previous.assign(s.m_pest_contact_concentration_vec.begin(), s.m_pest_contact_concentration_vec.end());
		std::fill(s.m_pest_contact_concentration_vec.begin(), s.m_pest_contact_concentration_vec.end(), 0.0);
		s.m_pest_topical_concentration_vec_previous.assign(s.m_pest_topical_concentration_vec.begin(), s.m_pest_topical_concentration_vec.end());
		std::fill(s.m_pest_topical_concentration_vec.begin(), s.m_pest_topical_concentration_vec.end(), 0.0);
	}
	/** \brief Clear the whole TKTD state (exposure, buffers, damage, hazard). Needed when a pooled object is
	 *  re-used for a new animal, otherwise the new animal inherits the previous one's damage and buffers. */
	void resetTKTDState(void);
	/** \brief Give this animal its TKTD parameters: one random posterior sample per pesticide when samples are
	 *  loaded, otherwise the fixed values. Also sets the matching buffer elimination factor. Call when a new
	 *  animal starts (including a re-used pooled object). */
	void drawTKTDParameters(void);
	/** \brief Update the exposure from intake for the current time step. */
	void updateIntakeExposure(double a_intake_concentration, int a_intake_type){
		PestState().m_pest_intake_concentration_vec[a_intake_type] = a_intake_concentration;
	}
	/** \brief Update the exposure from topical for the current time step. A positive dose is stacked on the buffer. */
	void updateTopicalExposure(double a_topical_concentration, int a_topical_type){
		PesticideBodyState& s = PestState();
		if(a_topical_concentration > 0){
			s.m_pest_topical_concentration_vec[a_topical_type] = s.m_pest_topical_vec_buffer[a_topical_type] + a_topical_concentration;
		}
		else{
			s.m_pest_topical_concentration_vec[a_topical_type] = a_topical_concentration;
		}
	}
	/** \brief Update the exposure from contact for the current time step. A positive dose is stacked on the buffer. */
	void updateContactExposure(double a_contact_concentration, int a_contact_type){
		PesticideBodyState& s = PestState();
		if(a_contact_concentration > 0){
			s.m_pest_contact_concentration_vec[a_contact_type] = s.m_pest_contact_vec_buffer[a_contact_type] + a_contact_concentration;
		}
		else{
			s.m_pest_contact_concentration_vec[a_contact_type] = a_contact_concentration;
		}
	}
	/** \brief Set today's oral exposure (concentration in the food) for one pesticide. */
	void setOralExposure(int a_pest_type, double a_amount) {PestState().m_oral_exposure_vec[a_pest_type] = a_amount;}
	/** \brief Set today's topical exposure (dose per active hour) for one pesticide. */
	void setTopicalExposure(int a_pest_type, double a_amount) {PestState().m_topical_exposure_vec[a_pest_type] = a_amount;}
	/** \brief Set today's contact exposure (dose per active hour) for one pesticide. */
	void setContactExposure(int a_pest_type, double a_amount) {PestState().m_contact_exposure_vec[a_pest_type] = a_amount;}
	/** \brief Run the TKTD model hour by hour for one day and return the probability of dying today. Today's
	 *  exposure is applied in the hours flagged in a_hourly_activity (24 values) and cleared afterwards. */
	double calMortalityHourlyBufferBased(const bool* a_hourly_activity);
	/** \brief Update the buffer. */
	void updateBuffer(void);
	/** \brief Calculate the buffer in the given time. */
	void calculateBuffer(double a_time, int pest_type, double &a_oral, double &a_topical, double &a_contact);
	/** \brief Update the damage. */
	void updateDamage(void);
	/** \brief Calculate the damage in the given time. */
	double calculateDamage(double a_time, int pest_type);
	/** \brief Update the hazard. */
	void updateHazard(void);
	/** \brief Calculate the hazard in the given time. */
	double calculateHazard(double a_time, int pest_type, double a_oral_buffer, double a_topical_buffer, double a_contact_buffer, double a_damage);
	/** \brief Update the mortality rate for the buffer-guts based method. */
	double calMortalityBufferBased(void);
	#endif
};

#endif //end PesticideToxicityH
