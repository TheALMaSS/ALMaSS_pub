// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.

/**
 * \file ALMaSS_Random.h
 * \author Luminita C. Totu
 * \version August 2023
 *
 * \brief Implementing almass specific random number generation and probability distribution classes, based on/wrapping c ++ std library functionality. Boost library is not used anymore.
 * 
 * \section LICENSE
 *
 * \section DESCRIPTION
 * This files make it possible to use a simple syntax for generating random numbers from a specified distribution
 *
 * \section USAGE-A
 * Steps needed to use an almass probability distribution object  
 *
 * (1) Include the module header file
 *
 *            #include "ALMaSS_Random.h"
 *
 * (2) Define a "probability_distribution" object. Here are some examples:
 *
 *			  probability_distribution p1("DISCRETE", "1.0 2.5 4 5.1 7"); // weights for the variable number of outcomes {0,1,2,...}
 *			  probability_distribution p1("NORMAL", "1.0 3.0"); // mean and standard deviation 
 *			  probability_distribution p3("BETABINOMIAL", "14 2 1 0"); // Outcome max value, alpha, beta from binomial distribution, and the no_zero flag
 *			  probability_distribution p4("UNIREAL", "0 1");  // // [min,max)
 *			  probability_distribution p5("UNIREAL", "0 1");  // // [min.max]
 *
 *  (3) Use the probability distribution to make an random extraction. Here are some examples: 
 *
 *			  int x = p1.geti();   // or  int x = p1.get(); the casting from double to int is automatic
 *			  double x = p2.get();
 *	
 * \section USAGE-B
 * Steps needed to one of the generic random functions g_rand_uni(), g_rand_uni2() or g_rand_uni3() ( backward compatibility for some of the code, also common used distributions )
 *
 * (1) Include the module header file
 *
 *            #include "ALMaSS_Random.h"
 *
 * (2) Use the g_rand_uni()
 *
 *           double x = g_rand_uni();   // random real number between [0,1)
 */

#ifndef ALMASS_RANDOM_H
#define ALMASS_RANDOM_H

#include <algorithm>
#include <cstdint>
#include <random>
#include <thread>
#include "ALMaSS_KeyedRandom.h"

/**
 * Frequently used function to return a double between [0,1) with uniform probability
 */
double g_rand_uni_fnc();
/**
 *  The following three functions are for code backward compatibility. Preferably not use for new code.
 */
int g_rand_uni2_fnc();
int g_rand_uni3_fnc();
int g_random_fnc(int a_range);


/**
 *  Function to reset the seed of the generator
 */
void g_generator_fixed_fnc(unsigned int s = 42);

/**
 *  Current global seed, for building deterministic index-seeded sub-streams that
 *  must not depend on the OpenMP thread count. See g_get_global_seed_fnc() in the .cpp.
 */
uint32_t g_get_global_seed_fnc();

/**
 *  Random-number mode from G_RNG_MODE: 0 = original generator, 1 = hashed thread seeds + keyed draws.
 */
int g_get_rng_mode_fnc();

/**
 *  Mode-aware draws for code converted to keyed random numbers. G_RNG_MODE = 0: exactly the old call
 *  (g_rand_uni_fnc() / g_random_fnc(a_range)), so old runs reproduce. G_RNG_MODE = 1: the number for
 *  (a_domain, a_entity, today's step, a_tag, a_index). Callers pick a_tag per call site and a_index when the
 *  same site can draw more than once for the same entity on the same day.
 */
double g_rand_uni_keyed_fnc(RngDomain a_domain, uint64_t a_entity, uint32_t a_tag, uint32_t a_index = 0);
int g_random_keyed_fnc(int a_range, RngDomain a_domain, uint64_t a_entity, uint32_t a_tag, uint32_t a_index = 0);

/**
 *  Keyed random numbers of one individual (G_RNG_MODE 1). Lives in TALMaSSObject. id: stable identity (0 = not set).
 *  Each day the individual's stream is a xoshiro128++ generator whose state s is set from a strong hash of
 *  (run seed, id, day), so the stream is a pure function of what it is for; the state is kept here, so draws continue
 *  across the passes of a day. (Philox per draw was measured at +14 % run time for Erigone; xoshiro128++ is cheaper
 *  than the old generator.) children: births so far.
 */
struct RngAgentState {
	uint64_t id = 0;
	uint32_t step = 0xFFFFFFFFu;
	uint32_t children = 0;
	uint32_t s[4] = { 0, 0, 0, 0 };
};
/**
 *  Marks a_agent as the individual being stepped on this thread (nullptr ends it). In G_RNG_MODE 1, while an individual
 *  is marked, g_rand_uni_fnc, g_random_fnc, g_rand_uni2/3_fnc and probability_distribution draw from its own keyed stream
 *  (individual, day, draw number), so its numbers do not depend on the thread or on other individuals. Mode 0 ignores it.
 */
void g_rng_set_agent_fnc(RngAgentState* a_agent);
RngAgentState* g_rng_get_agent_fnc();
/** Identity for the next child of a_parent: hash(parent id, birth count). */
uint64_t g_rng_child_id_fnc(RngAgentState* a_parent);

/**
 *  G_RNG_MODE 1: while this object lives, every draw on this thread comes from a_state's keyed stream -- an
 *  individual's (for draws a manager makes on its behalf outside its step, including draws in functions it calls), or
 *  a manager's own state for serial manager-level draws (see g_rng_manager_state). The previous mark is restored at the
 *  end. Mode 0: no effect, the code draws exactly as before.
 */
class RngAgentScope {
public:
	explicit RngAgentScope(RngAgentState* a_state) : m_active(g_get_rng_mode_fnc() == 1), m_previous(nullptr) {
		if (m_active) { m_previous = g_rng_get_agent_fnc(); g_rng_set_agent_fnc(a_state); }
	}
	~RngAgentScope() { if (m_active) g_rng_set_agent_fnc(m_previous); }
	RngAgentScope(const RngAgentScope&) = delete;
	RngAgentScope& operator=(const RngAgentScope&) = delete;
private:
	bool m_active;
	RngAgentState* m_previous;
};
/**
 *  Keyed state for serial draws made by a manager (e.g. a colony's daily Varroa pass), identified by a domain and a
 *  site number. Keep it as a member so its stream continues within a day (it restarts from (id, day) each new day).
 */
inline RngAgentState g_rng_manager_state(RngDomain a_domain, uint32_t a_site) {
	RngAgentState s;
	s.id = almass_rng::mix64((static_cast<uint64_t>(a_domain) << 40) ^ almass_rng::mix64(0x4D414E00ull + a_site)); // "MAN"
	return s;
}

/** Shuffle: std::shuffle with the thread's generator in mode 0 (as before), with a keyed stream in mode 1. */
extern thread_local std::mt19937 g_generator;
template <class RandomIt>
void g_shuffle_keyed_fnc(RandomIt a_first, RandomIt a_last, RngDomain a_domain, uint64_t a_entity, uint32_t a_tag) {
	if (g_get_rng_mode_fnc() == 1) {
		KeyedStream stream(a_domain, a_entity, g_rng_step_fnc(), a_tag);
		std::shuffle(a_first, a_last, stream);
	}
	else {
		std::shuffle(a_first, a_last, g_generator);
	}
}

struct DistThreadCopy;

/**
	ALMaSS Probability Distribution class, wrapping around the Boost-library random distributions classes
*/
class probability_distribution {

private:

	/**
	 *  DISCRETE, custom build distribution with outcomes {0,1,2,..}
	 *
	 *  Needs as parameters a (not necesarilly normalized) set of weights (real numbers).
	 *  The weights correspond to the outcomes {0,1,2,...} 
	 *  Therefore the number of weights give the number of outcomes, where zero is included 
	 */
	const std::string DISCRETE_DIST_S{ "DISCRETE" };  

	/**
	 *  BETABINOMIAL, a beta-binomial discrete distribution with outcomes {0,1,2,..,N}
	 *
	 *  It needs 4 parameters:
	 *  N (int) - max value of the outcome
	 *  alpha, beta (real) - the beta binomial parameters, determine the shape of probabilities over the outcome space
	 *  no_zero (numerical boolean) - extra parameter to cancel out the probability for the zero value 
	 */
	const std::string BETABINOMIAL_DIST_S{ "BETABINOMIAL" };

    /**
	 *  NORMAL, a continuous normal distribution 
	 *
	 *  It needs two parameters: the mean (real number)  and the standard deviation (real number, >=0)
	 */
	const std::string NORMAL_DIST_S{ "NORMAL" };

    /**
     *  UNIREAL, a continuous uniform distribution
     *
     *  Parametres are min and max, both real values. The outcomes belong to [min,max)
     */
	const std::string UNIREAL_DIST_S{ "UNIREAL" };

	/**
     *  UNIINT, a discrete uniform distribution
     *
     *  Parametres are min and max, both integer values. The outcomes belong to {min, min+1, ... , max}
     */
	const std::string UNIINT_DIST_S{ "UNIINT" };


    /**
     *  BETA, the continuous/real-valued beta distribution. BETA distribution is implemented using two gamma distributions since it is not included in the standard library.
     *
     *  Parametres are alpha and beta. The outcomes belong to [0,1]
     */
    const std::string BETA_DIST_S{ "BETA" };


	/**
	*  GAMMA, the continuous/real-valued cauchy distribution
	*
	*  Parametres are location and scale. The outcomes belong to [0,max]
	*/
	const std::string GAMMA_DIST_S{ "GAMMA" };


	/**
	*  CAUCHY, the continuous/real-valued gamma distribution
	*
	*  Parametres are alpha and beta. The outcomes is any real number.
	*/
	const std::string CAUCHY_DIST_S{ "CAUCHY" };


	/**
	*  EXPONENTIAL, the continuous/real-valued exponential distribution
	*
	*  Parametres are lamda. The outcomes is any real number.
	*/
	const std::string EXPONENTIAL_DIST_S{ "EXPONENTIAL" };

	static const int DISCRETE_DIST_T = 1;
	static const int NORMAL_DIST_T = 2;
	static const int UNIREAL_DIST_T = 3;
	static const int UNIINT_DIST_T = 4;
    static const int BETA_DIST_T = 5;
	static const int GAMMA_DIST_T = 6;
	static const int CAUCHY_DIST_T = 7;
	static const int EXPONENTIAL_DIST_T = 8;

	void* m_probDistrib; /* Alternatively could use boost:variant as a union of different distribution types, and a visitor syntax; To test which is faster, classic or variant */
	void* m_probDistrib1;
	void* m_probDistrib2;
	int m_type; 
	/**
	 * Thread safety of Get(). Normal, gamma and beta keep state between draws (std::normal_distribution caches a spare
	 * value, and std::gamma_distribution holds a normal_distribution), so one object shared by several threads (e.g. the
	 * static Osmia distributions) races. The thread that built the object (m_owner; for static objects the main thread,
	 * which is the only thread in a 1-thread run) draws from the object itself, exactly as before; every other thread
	 * draws from its own copy, made from the parameters on its first draw and keyed by m_id.
	 */
	uint64_t m_id;
	std::thread::id m_owner;
	/** nullptr on the owner thread, else this thread's copy of the stateful std distributions (created on first use) */
	DistThreadCopy* ThreadCopy() const;

public:

	/** 
	 *  Constructor of the class, version 1
	 *
	 * \param[in] prob_type a string containing the label of the distribution, must match the supported/predefined values
	 * \param[in] prob_params a string containing space,comma, or tab separated numerical values of the required parameters associated with the distribution type
	 */
	probability_distribution(const std::string& prob_type, std::string prob_params);

	//  
	//   Constructor of the class, version 2
	// 
    //  \param[in] prob_type a string containing the label of the distribution, must match the supported/predefined values
	//  \param[in] prob_params a vector of numerical values associated with the distribution type
	// 
	// probability_distribution(std::string prob_type, std::vector<double> prob_params);

	/** 
	 * Returns a numerical random variate extracted from the defined probability distribution
	 *
	 * \return the random number, returned as a double type 
	 */
	double Get() const;
	
	/**
	 * Returns an integer random variate extracted from the defined probability distribution
	 * Maybe marginally faster than get(), as it has less types to check
	 *
	 * \return the random number, returned as an integer; returns zero if the underlying prob is a continuous and not a discrete one
	 */
	int Geti() const;

	~probability_distribution();

};

void g_init_random_seed_fnc();


#endif // ALMASS_RANDOM_H
