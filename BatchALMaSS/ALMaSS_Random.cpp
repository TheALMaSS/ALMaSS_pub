// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
/**
 * \file almass_random.cpp
 * \author Luminita C. Totu
 * \version August 2023
 *
 * \brief Implementing almass specific random number generation and probability distribution classes, based on/wrapping std functionality 
 *
 * \section LICENSE
 *
 * \section DESCRIPTION
 * This file contains the definition of the rng global object, which holds the basic randomess source (the seeded pseudo random generator). 
 * The file also contains the definition of functions declared in almass_random-h header file
 */

#include <iostream>
#include <fstream>
#include <chrono>
#include <math.h>
#include <cmath>
#include <sstream>
#include <random>
#include <algorithm>
#include <atomic>
#include <thread>
#include <unordered_map>
#include <omp.h>
#include "ALMaSS_Random.h"
#include "../Landscape/MapErrorMsg.h"
#include "../Landscape/Configurator.h"
#include <chrono>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif


extern CfgBool cfg_Fixed_random_sequence;
extern CfgInt cfg_FixedRandomSeed;

/**
 * Random-number mode. 1 (default since 2026-11-13) = keyed random numbers: per-thread seeds are hashed rather than
 * XOR-ed with the thread number (so replicate seeds 1, 2, 3, ... no longer share streams between threads), farm and
 * landscape draws are keyed by what they are for, and every animal draws from its own stream.
 * 0 = the generator as it was before keyed random numbers: set `G_RNG_MODE (int) = 0` to reproduce older runs exactly.
 */
CfgInt cfg_RngMode("G_RNG_MODE", CFG_CUSTOM, 1);
static int g_rng_mode = 0; // copied from cfg_RngMode in g_init_random_seed_fnc()
int g_get_rng_mode_fnc() { return g_rng_mode; }


// Global seed — set once at startup or overridden by g_generator_fixed_fnc().
// Stored as a plain global so g_generator_fixed_fnc() can update it before
// any worker thread initializes its thread_local instance.
static uint32_t g_global_seed = static_cast<uint32_t>(
    std::chrono::steady_clock::now().time_since_epoch().count());

// Thread-local RNG state — trivially zero-initialized so GCC places them in
// .tbss (true TLS storage), avoiding the dynamic-init BSS misplacement that
// occurs when a runtime initializer expression is used directly.
// Each thread seeds its generator on first use via g_ensure_seeded().
thread_local std::mt19937 g_generator;
thread_local std::uniform_real_distribution<> g_uni_std_dist(0, 1);
thread_local std::uniform_int_distribution<> g_uni_dist2(0, 9999);
thread_local std::uniform_int_distribution<> g_uni_dist3(0, 999);
thread_local bool g_generator_seeded = false;

/**
 * Seeds this thread's generator. Mode 0 keeps the original seed XOR thread number. That lets nearby run
 * seeds share streams: with 32 threads, seeds 1..10 give only 32 distinct streams between them
 * (seed 3 on thread 0 == seed 1 on thread 2). Mode 1 fills the whole Mersenne Twister state from
 * std::seed_seq{seed, thread, tag}, so every (seed, thread) pair gets its own stream. (A 32-bit hash of the
 * pair would not do: 2^32 possible seeds give chance collisions, ~760 among 10,000 seeds x 256 threads.)
 */
static inline void g_seed_this_thread(const uint32_t a_seed) {
    const uint32_t thread = static_cast<uint32_t>(omp_get_thread_num());
    if (g_rng_mode == 0) {
        g_generator.seed(a_seed ^ thread);
    } else {
        std::seed_seq seq{ a_seed, thread, 0x524E4731u /* "RNG1" */ };
        g_generator.seed(seq);
    }
}

static inline void g_ensure_seeded() {
    if (!g_generator_seeded) {
        g_seed_this_thread(g_global_seed);
        g_generator_seeded = true;
    }
}

/**
 * fixed seed for the random generator
 */
void g_generator_fixed_fnc(const unsigned int s) {
    g_global_seed = s;
    // Mode 0: the calling thread uses the seed as given (as before). Mode 1: seeded like every other thread.
    if (g_rng_mode == 0) g_generator.seed(s);
    else g_seed_this_thread(s);
    g_generator_seeded = true;
}

/**
 * Current global seed. Lets callers build their own deterministic, index-seeded
 * sub-streams (e.g. per-farm draws that must be reproducible regardless of the
 * OpenMP thread count) instead of relying on the thread_local generator, whose
 * seed depends on omp_get_thread_num().
 */
uint32_t g_get_global_seed_fnc() { return g_global_seed; }

/**
 * Simulation step for keyed random numbers: +1 per simulated day, never reset. (g_date->Date() is set back to -1
 * after the start-up year by Calendar::Reset2(), so it cannot tell the start-up year from year 1.)
 */
static uint32_t g_rng_step = 0;
uint32_t g_rng_step_fnc() { return g_rng_step; }
void g_rng_advance_step_fnc() { ++g_rng_step; }


/**
 * frequently used function to return a double between [0,1) with uniform probability
 */
// ---- Keyed draws of the individual being stepped (G_RNG_MODE 1) ----
static thread_local RngAgentState* t_agent = nullptr;
/** Key for RngDomain::AnimalDraw: depends only on the run seed, set in g_init_random_seed_fnc(). */
static uint64_t g_agent_key = 0;

static void set_agent_key() {
	g_agent_key = almass_rng::mix64(static_cast<uint64_t>(g_global_seed)
		^ almass_rng::mix64(static_cast<uint64_t>(RngDomain::AnimalDraw) << 32));
}

/** Start of the individual's stream for today: xoshiro128++ state from a strong hash of (key, id, day). */
static inline void agent_seed_today(RngAgentState* a) {
	a->step = g_rng_step;
	const uint64_t h0 = almass_rng::mix64(g_agent_key ^ almass_rng::mix64(a->id ^ almass_rng::mix64(0xA6E7D0000ull + g_rng_step)));
	const uint64_t h1 = almass_rng::mix64(h0 + 0x9E3779B97F4A7C15ull);
	a->s[0] = static_cast<uint32_t>(h0); a->s[1] = static_cast<uint32_t>(h0 >> 32);
	a->s[2] = static_cast<uint32_t>(h1); a->s[3] = static_cast<uint32_t>(h1 >> 32);
	if ((a->s[0] | a->s[1] | a->s[2] | a->s[3]) == 0) a->s[0] = 1; // xoshiro must not start at zero
}
static inline uint32_t rotl32(uint32_t x, int k) { return (x << k) | (x >> (32 - k)); }
/** xoshiro128++ (Blackman & Vigna 2021) on the individual's own state */
static inline uint32_t agent_next32() {
	RngAgentState* a = t_agent;
	if (a->step != g_rng_step) agent_seed_today(a);
	uint32_t* s = a->s;
	const uint32_t r = rotl32(s[0] + s[3], 7) + s[0];
	const uint32_t t = s[1] << 9;
	s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3]; s[2] ^= t; s[3] = rotl32(s[3], 11);
	return r;
}
/** Uniform [0,1) with 53 random bits from two outputs (same precision as the old generator) */
static inline double agent_uni() {
	const uint64_t hi = agent_next32(), lo = agent_next32();
	return static_cast<double>(((hi << 32) | lo) >> 11) * (1.0 / 9007199254740992.0);
}

/** Marks the individual being stepped. Also seeds this thread's generator if needed: in mode 1 the individual's draws
 *  do not touch g_generator, so a worker thread could otherwise reach code that uses g_generator directly (e.g. the Osmia
 *  nest constructor) while still holding mt19937's default seed, the same for every run seed. */
void g_rng_set_agent_fnc(RngAgentState* a_agent) {
	t_agent = a_agent;
	if (a_agent != nullptr) g_ensure_seeded();
}

RngAgentState* g_rng_get_agent_fnc() { return t_agent; }

uint64_t g_rng_child_id_fnc(RngAgentState* a_parent) {
	return almass_rng::mix64(a_parent->id ^ almass_rng::mix64(0x5EED0000ull + ++a_parent->children));
}

/** Engine for std distributions that draws from the current individual's stream. */
struct AgentEngine {
	using result_type = uint32_t;
	static constexpr result_type min() { return 0; }
	static constexpr result_type max() { return 0xFFFFFFFFu; }
	result_type operator()() { return agent_next32(); }
};

static inline bool agent_active() { return g_rng_mode == 1 && t_agent != nullptr; }

double g_rand_uni_fnc() {
	if (agent_active()) return agent_uni();
	g_ensure_seeded(); return g_uni_std_dist(g_generator);
}

/**
 * g_rand_uni2() Return a random integer number from {0,1,...,9999} with uniform probability
 * Function implemented for old code compatibility. Ideally not to be used in new code.
 */
int g_rand_uni2_fnc() {
	if (agent_active()) return static_cast<int>(agent_uni() * 10000);
	g_ensure_seeded(); return g_uni_dist2(g_generator);
}

/**
 * g_rand_uni2() Return a random integer number from {0,1,...,999} with uniform probability
 * Function implemented for old code compatibility. Ideally not to be used in new code.
 */
int g_rand_uni3_fnc() {
	if (agent_active()) return static_cast<int>(agent_uni() * 1000);
	g_ensure_seeded(); return g_uni_dist3(g_generator);
}

/**
 * random(a_range)  Return a random integer number from {0,1,...,a_range-1} with uniform probability
 * Function implemented for old code compatibility. Ideally not to be used in new code.
 */
double g_rand_uni_keyed_fnc(RngDomain a_domain, uint64_t a_entity, uint32_t a_tag, uint32_t a_index) {
	if (g_rng_mode == 1) return KeyedStream(a_domain, a_entity, g_rng_step, a_tag, a_index).uni();
	return g_rand_uni_fnc();
}

int g_random_keyed_fnc(int a_range, RngDomain a_domain, uint64_t a_entity, uint32_t a_tag, uint32_t a_index) {
	if (g_rng_mode == 1) return KeyedStream(a_domain, a_entity, g_rng_step, a_tag, a_index).below(a_range);
	return g_random_fnc(a_range);
}

int g_random_fnc(const int a_range) {
	//old version 1: int result = (int)(((double) rand() / RAND_MAX. ) * a_range);
	//old version 2: return (int)(g_rand_uni() * a_range);
	//old version 3: int result = rand()%a_range;
	//Note: (int) rounds always down
	// Tested. This is at least as fast as any of the older versions
	return static_cast<int>(g_rand_uni_fnc() * a_range);
	//std::uniform_int_distribution<> temp_uni_dist(0, a_range-1);
	//return temp_uni_dist(g_generator);
}


/** 
 * A function to calculate binomial coefficients
*/
int g_binomial_coefficient(const int n, const int k) {
	if (k == 0 || k == n)	return 1;
   	return g_binomial_coefficient(n - 1, k - 1) + g_binomial_coefficient(n - 1, k);
}

/**
 * The beta function B(a, b). std::beta (C++17 mathematical special functions) exists in GCC's libstdc++ and in MSVC, but
 * not in LLVM's libc++, the standard library of Apple clang, so a macOS build fails on it. There it is computed from
 * log-gamma; with libstdc++ and MSVC std::beta is used as before, so those builds give exactly the same numbers.
 */
static double almass_beta_function(const double a, const double b) {
#if defined(_LIBCPP_VERSION)
	return std::exp(std::lgamma(a) + std::lgamma(b) - std::lgamma(a + b));
#else
	return std::beta(a, b);
#endif
}

/**
 * \brief Local utility function for generating the weights-vector for the beta binomial distribution from input parameters
 * \param a_n the maximum value of the random variate
 * \param a_alpha a_alpha, a_beta  parameters of the underlying beta distribution, together determine the shape/profile of the distribution
 * \param a_beta a_alpha, a_beta  parameters of the underlying beta distribution, together determine the shape/profile of the distribution
 * \param a_noZero a_noZero extra parameter to cancel out the probability for the zero value (started as quick hack for beetle feature)
 * \return The distribution
 */
std::vector<double> g_beta_binomial_probabilities_fnc(const int a_n, const double a_alpha, const double a_beta, const bool a_noZero) {
	std::vector<double> probabilities(a_n + 1);

	for (int k = 0; k <= a_n; k = k + 1)
	{
		const double cnk = g_binomial_coefficient(a_n, k);
		const double b1 = almass_beta_function(k + a_alpha, -k + a_beta + a_n);
		const double b2 = almass_beta_function(a_alpha, a_beta);
		probabilities[k] = cnk * b1 / b2;
	}
	if (a_noZero) { probabilities[0] = 0; }
	return probabilities;
}

/* type definition to be used in the probability_distribution class implementation only */
using DISCRETE_DIST = std::discrete_distribution<>;
using UNIINT_DIST = std::uniform_int_distribution<int>;
using NORMAL_DIST = std::normal_distribution<double>;
using UNIREAL_DIST = std::uniform_real_distribution<double>;
//using BETA_DIST = std::_Beta_distribution<double>;
using GAMMA_DIST = std::gamma_distribution<double>;
using CAUCHY_DIST = std::cauchy_distribution<double>;
using EXPONENTIAL_DIST = std::exponential_distribution<double>;

/** Id of each probability_distribution, the key of the per-thread copies (constant-initialised, so safe in static init). */
static std::atomic<uint64_t> s_next_distribution_id{ 1 };

/**
 * A thread's own copy of a distribution's stateful std objects (see probability_distribution::m_owner). Discrete,
 * uniform, Cauchy and exponential keep no state between draws, so all threads draw from the shared object.
 */
struct DistThreadCopy {
	NORMAL_DIST normal;
	GAMMA_DIST gamma;  ///< GAMMA, or the first gamma of a BETA
	GAMMA_DIST gamma2; ///< the second gamma of a BETA
};
static thread_local std::unordered_map<uint64_t, DistThreadCopy> t_dist_copies;

DistThreadCopy* probability_distribution::ThreadCopy() const {
	if (std::this_thread::get_id() == m_owner) return nullptr;
	auto it = t_dist_copies.find(m_id);
	if (it != t_dist_copies.end()) return &it->second;
	// Built from the parameters only (never written after construction), not by copying the shared object, whose
	// cached values the owner thread may be changing at this moment.
	DistThreadCopy c;
	switch (m_type) {
	case NORMAL_DIST_T: c.normal = NORMAL_DIST(static_cast<const NORMAL_DIST*>(m_probDistrib)->param()); break;
	case GAMMA_DIST_T: c.gamma = GAMMA_DIST(static_cast<const GAMMA_DIST*>(m_probDistrib)->param()); break;
	case BETA_DIST_T:
		c.gamma = GAMMA_DIST(static_cast<const GAMMA_DIST*>(m_probDistrib1)->param());
		c.gamma2 = GAMMA_DIST(static_cast<const GAMMA_DIST*>(m_probDistrib2)->param());
		break;
	default: break;
	}
	return &t_dist_copies.emplace(m_id, c).first->second;
}

probability_distribution::probability_distribution(const std::string& prob_type, std::string prob_params)
	: m_id(s_next_distribution_id.fetch_add(1)), m_owner(std::this_thread::get_id()) {
	// take the argument string and split it into numerical values ( make this a function )
	replace(prob_params.begin(), prob_params.end(), ',', ' '); // replace all commas with spaces (for easier parsing
	std::istringstream iss(prob_params);
	std::vector<double> number_args;

	double temp;
	while(iss >> temp) { number_args.push_back(temp); }

	int no_args = number_args.size();

	// for each supported probability distribution type, perform initialization
	if (prob_type == DISCRETE_DIST_S)
	{
		m_probDistrib = new DISCRETE_DIST(number_args.begin(), number_args.end());
		m_type = DISCRETE_DIST_T;
		return;
	}
	if (prob_type == BETABINOMIAL_DIST_S)
	{
		if (no_args != 4)
		{
			g_msg->Warn(WARN_MSG, "Number of arguments for a Beta Binomial distribution needs to be 4. It is now: ", no_args);
			exit(1);
		}
		std::vector<double> temp_weights = g_beta_binomial_probabilities_fnc(static_cast<int>(number_args[0]), number_args[1], number_args[2], static_cast<bool>(number_args[3]));
		m_probDistrib = new DISCRETE_DIST(temp_weights.begin(), temp_weights.end());

		// max value, alpha, beta, prob(outcome=0) = 0 boolean option
		m_type = DISCRETE_DIST_T;
		return;
	}
	if (prob_type == NORMAL_DIST_S)
	{
		if (no_args != 2)
		{
			g_msg->Warn(WARN_MSG, "Number of arguments for a Normal distribution needs to be 2. It is now: ", no_args);
			exit(1);
		}
		if (number_args[1] < 0)
		{
			g_msg->Warn(WARN_MSG, "Std. deviation (sigma) parameter of normal distribution is negative:", static_cast<int>(number_args[1]));
			exit(1);
		}
		m_probDistrib = new NORMAL_DIST(number_args[0], number_args[1]); //  mean, sigma>0
		m_type = NORMAL_DIST_T;
		return;
	}
	if (prob_type == UNIREAL_DIST_S)
	{
		if (no_args != 2)
		{
			g_msg->Warn(WARN_MSG, "Number of arguments for a uniform  real distribution needs to be 2. It is now: ", no_args);
			exit(1);
		}
		if (number_args[0] > number_args[1])
		{
			g_msg->Warn(WARN_MSG, "Min param > Max param of uniform real distribution :",
			            std::to_string(number_args[0]) + " " + std::to_string(number_args[1]));
			exit(1);
		}
		m_probDistrib = new UNIREAL_DIST(number_args[0], number_args[1]); // [min, max)
		m_type = UNIREAL_DIST_T;
		return;
	}
	if (prob_type == UNIINT_DIST_S)
	{
		if (no_args != 2)
		{
			g_msg->Warn(WARN_MSG, "Number of arguments for a uniform int distribution needs to be 2. It is now: ", no_args);
			exit(1);
		}
		if (number_args[0] > number_args[1])
		{
			g_msg->Warn(WARN_MSG, "Min param > Max param of uniform integer distribution :",
			            std::to_string(number_args[0]) + " " + std::to_string(number_args[1]));
			exit(1);
		}
		m_probDistrib = new UNIINT_DIST(static_cast<int>(number_args[0]), static_cast<int>(number_args[1])); // [min, max]
		m_type = UNIINT_DIST_T;
		return;
	}
	if (prob_type == BETA_DIST_S)
	{
		if (no_args != 2)
		{
			g_msg->Warn(WARN_MSG, "Number of arguments for a beta distribution needs to be 2. It is now: ", no_args);
			exit(1);
		}
		if (number_args[0] <= 0 || number_args[1] <= 0)
		{
			g_msg->Warn(WARN_MSG, "The parameters of the beta distribution need to be strictly positive values. They are now: ",
			            std::to_string(number_args[0]) + " " + std::to_string(number_args[1]));
			exit(1);
		}
		m_probDistrib1 = new GAMMA_DIST(number_args[0], 1.0); // use two gamma distributions to generate a beta distribution
		m_probDistrib2 = new GAMMA_DIST(number_args[1], 1.0);
		m_type = BETA_DIST_T;
	}
	else if (prob_type == GAMMA_DIST_S)
	{
		if (no_args != 2)
		{
			g_msg->Warn(WARN_MSG, "Number of arguments for a gamma distribution needs to be 2. It is now: ", no_args);
			exit(1);
		}
		if (number_args[0] <= 0 || number_args[1] <= 0)
		{
			g_msg->Warn(WARN_MSG, "The parameters of the gamma distribution need to be strictly positive values. They are now: ",
			            std::to_string(number_args[0]) + " " + std::to_string(number_args[1]));
			exit(1);
		}
		m_probDistrib = new GAMMA_DIST(number_args[0], number_args[1]); // alpha and beta
		m_type = GAMMA_DIST_T;
		return;
	}
	else if (prob_type == CAUCHY_DIST_S)
	{
		if (no_args != 2)
		{
			g_msg->Warn(WARN_MSG, "Number of arguments for a cauchy distribution needs to be 2. It is now: ", no_args);
			exit(1);
		}
		if (number_args[1] <= 0)
		{
			g_msg->Warn(WARN_MSG, "The scale parameters of the cauchy distribution need to be a strictly positive value. They are now: ",
			            std::to_string(number_args[1]));
			exit(1);
		}
		m_probDistrib = new CAUCHY_DIST(number_args[0], number_args[1]); // location and scale
		m_type = CAUCHY_DIST_T;
		return;
	}
	else if (prob_type == EXPONENTIAL_DIST_S)
	{
		if (no_args != 1)
		{
			g_msg->Warn(WARN_MSG, "Number of arguments for a exponential distribution needs to be 1. It is now: ", no_args);
			exit(1);
		}
		if (number_args[1] <= 0)
		{
			g_msg->Warn(WARN_MSG, "The scale parameters of the exponential distribution need to be a strictly positive value. They are now: ",
			            std::to_string(number_args[1]));
			exit(1);
		}
		m_probDistrib = new EXPONENTIAL_DIST(number_args[0]); // location and scale
		m_type = EXPONENTIAL_DIST_T;
		return;
	}
	else
	{
		g_msg->Warn(WARN_UNDEF, "Unknown distribution type string value: ", prob_type);
		exit(1);
	}
}

/**
 * G_RNG_MODE 1 draw for the individual being stepped. Each call uses a fresh copy of the distribution: the shared
 * object (one per probability_distribution, used by every thread) can carry state between calls, e.g. the spare value
 * of std::normal_distribution, which would otherwise pass one individual's randomness on to another.
 */
template <class Dist>
static inline double agent_draw(const void* a_dist) {
	Dist d = *static_cast<const Dist*>(a_dist);
	d.reset(); // the copy also carries a spare value cached by draws outside a step; drop it
	AgentEngine e;
	return static_cast<double>(d(e));
}
/** Distributions without state between calls (discrete, uniform, Cauchy, exponential) are used directly, no copy. */
template <class Dist>
static inline double agent_draw_shared(void* a_dist) {
	AgentEngine e;
	return static_cast<double>((*static_cast<Dist*>(a_dist))(e));
}

double probability_distribution::Get() const {
	if (agent_active()) {
		switch (m_type)
		{
		case DISCRETE_DIST_T: return agent_draw_shared<DISCRETE_DIST>(m_probDistrib);
		case NORMAL_DIST_T: return agent_draw<NORMAL_DIST>(m_probDistrib);
		case UNIREAL_DIST_T: return agent_draw_shared<UNIREAL_DIST>(m_probDistrib);
		case UNIINT_DIST_T: return agent_draw_shared<UNIINT_DIST>(m_probDistrib);
		case BETA_DIST_T: {
			const double x_1 = agent_draw<GAMMA_DIST>(m_probDistrib1);
			const double x_2 = agent_draw<GAMMA_DIST>(m_probDistrib2);
			return x_1 / (x_1 + x_2);
		}
		case GAMMA_DIST_T: return agent_draw<GAMMA_DIST>(m_probDistrib);
		case CAUCHY_DIST_T: return agent_draw_shared<CAUCHY_DIST>(m_probDistrib);
		case EXPONENTIAL_DIST_T: return agent_draw_shared<EXPONENTIAL_DIST>(m_probDistrib);
		default: break; // falls through to the warning below
		}
	}
	g_ensure_seeded();
	switch (m_type)
	{
	case DISCRETE_DIST_T:
		{
			const int x = (*static_cast<DISCRETE_DIST*>(m_probDistrib))(g_generator);
			return x;
		}
	case NORMAL_DIST_T:
		{
			DistThreadCopy* c = ThreadCopy();
			NORMAL_DIST& d = c ? c->normal : *static_cast<NORMAL_DIST*>(m_probDistrib);
			const double x = d(g_generator);
			return x;
		}
	case UNIREAL_DIST_T:
		{
			const double x = (*static_cast<UNIREAL_DIST*>(m_probDistrib))(g_generator);
			return x;
		}
	case UNIINT_DIST_T:
		{
			const int x = (*static_cast<UNIINT_DIST*>(m_probDistrib))(g_generator);
			return x;
		}
	case BETA_DIST_T:
		{
			DistThreadCopy* c = ThreadCopy();
			GAMMA_DIST& d1 = c ? c->gamma : *static_cast<GAMMA_DIST*>(m_probDistrib1);
			GAMMA_DIST& d2 = c ? c->gamma2 : *static_cast<GAMMA_DIST*>(m_probDistrib2);
			const double x_1 = d1(g_generator);
			const double x_2 = d2(g_generator);
			const double x = x_1 / (x_1 + x_2); // beta distribution
			return x;
		}
	case GAMMA_DIST_T:
		{
			DistThreadCopy* c = ThreadCopy();
			GAMMA_DIST& d = c ? c->gamma : *static_cast<GAMMA_DIST*>(m_probDistrib);
			const double x = d(g_generator);
			return x;
		}
	case CAUCHY_DIST_T:
		{
			const double x = (*static_cast<CAUCHY_DIST*>(m_probDistrib))(g_generator);
			return x;
		}

	case EXPONENTIAL_DIST_T:
		{
			const double x = (*static_cast<EXPONENTIAL_DIST*>(m_probDistrib))(g_generator);
			return x;
		}
	default:
		g_msg->Warn(WARN_BUG, "Unknown distribution type number: ", std::to_string(m_type));
		return 0; // should never happen, all supported types are included here
	}
}

int probability_distribution::Geti() const {
	if (agent_active()) {
		if (m_type == DISCRETE_DIST_T) return static_cast<int>(agent_draw_shared<DISCRETE_DIST>(m_probDistrib));
		if (m_type == UNIINT_DIST_T) return static_cast<int>(agent_draw_shared<UNIINT_DIST>(m_probDistrib));
		return 0;
	}
	g_ensure_seeded();
	switch (m_type)
	{
	case DISCRETE_DIST_T:
		{
			const int x = (*static_cast<DISCRETE_DIST*>(m_probDistrib))(g_generator);
			return x;
		}
	case UNIINT_DIST_T:
		{
			const int x = (*static_cast<UNIINT_DIST*>(m_probDistrib))(g_generator);
			return x;
		}
	default:
		return 0; // can happen, not all types are integer 
	}
}

probability_distribution::~probability_distribution() {
	switch (m_type)
	{
	case DISCRETE_DIST_T:
	{
		delete static_cast<DISCRETE_DIST*>(m_probDistrib);
		return;
	}
	case NORMAL_DIST_T:
	{
		delete static_cast<NORMAL_DIST*>(m_probDistrib);
		return;
	}
	case UNIREAL_DIST_T:
	{
		delete static_cast<UNIREAL_DIST*>(m_probDistrib);
		return;
	}
	case UNIINT_DIST_T:
	{
		delete static_cast<UNIINT_DIST*>(m_probDistrib);
		return;
	}
	case BETA_DIST_T:
	{
		delete static_cast<GAMMA_DIST*>(m_probDistrib1);
		delete static_cast<GAMMA_DIST*>(m_probDistrib2);
		return;
	}
	case GAMMA_DIST_T:
	{
		delete static_cast<GAMMA_DIST*>(m_probDistrib);
		return;
	}
	case CAUCHY_DIST_T:
	{
		delete static_cast<CAUCHY_DIST*>(m_probDistrib);
		return;
	}
	case EXPONENTIAL_DIST_T:
	{
		delete static_cast<EXPONENTIAL_DIST*>(m_probDistrib);
		return;
	}
	default:
		g_msg->Warn(WARN_BUG, "Unknown distribution type number: ", std::to_string(m_type));
	}
};


	/**
	 * \brief Init_random_seed() randomizes the random generator based on the configuration
	*  (either fixed seed or random seed)
	*/
	void g_init_random_seed_fnc() {
		int seed = 0;
		g_rng_mode = cfg_RngMode.value();
		if (g_rng_mode != 0 && g_rng_mode != 1) {
			g_msg->Warn(WARN_FILE, "G_RNG_MODE must be 0 (original generator) or 1 (keyed random numbers). It is: ", g_rng_mode);
			exit(1);
		}
		std::cout << "Random-number mode G_RNG_MODE = " << g_rng_mode << "\n";

		// Randomize the random generator. A non-zero G_FIXEDRANDOMSEED also fixes the sequence, so setting a seed
		// is enough (before, the seed was silently ignored unless G_FIXEDRANDOMSEQUENCE was true as well).
		if (cfg_Fixed_random_sequence.value() || cfg_FixedRandomSeed.value() != 0)
		{
			seed = cfg_FixedRandomSeed.value();
			srand(seed); // Use of rand() discouraged. use internal almass_random.h functionality
			g_generator_fixed_fnc(seed);
			set_agent_key();

			/* Logging */
			std::cout << "Setting a fixed seed for random number generation: " << seed << "\n";
			g_msg->WarnAddInfo(WARN_MSG, "Setting a fixed seed for random number generation: ", seed);
		}
		else
		{
			// Unfixed run: take the seed from system entropy mixed with the wall clock and the process id. The old
			// code kept the seed taken at program start from the time since boot, so jobs started at the same uptime
			// on similar nodes got the same seed and produced identical "replicates".
			std::random_device rd;
			uint32_t entropy = rd();
			entropy ^= static_cast<uint32_t>(std::chrono::system_clock::now().time_since_epoch().count());
			entropy ^= static_cast<uint32_t>(getpid()) * 2654435761u;
			seed = static_cast<int>(entropy & 0x7fffffff);
			srand(seed); // Use of rand() discouraged. use internal almass_random.h functionality
			g_generator_fixed_fnc(seed);
			set_agent_key();
			std::cout << "Setting a random seed for random number generation: " << seed << " (rerun with G_FIXEDRANDOMSEED = this value to repeat)\n";
			g_msg->WarnAddInfo(WARN_MSG, "Setting a random seed for random number generation: ", seed);
		}
		// Mode 1: seed every worker thread now (see g_rng_set_agent_fnc). Mode 0 keeps seeding on first use, as before.
		if (g_rng_mode == 1) {
			#pragma omp parallel
			{ g_ensure_seeded(); }
		}
	}
