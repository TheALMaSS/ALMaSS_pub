// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
/**
 * \file ALMaSS_KeyedRandom.h
 * \brief Event-keyed random numbers (used when G_RNG_MODE = 1).
 *
 * Each random number is a pure function of what it is for: the run seed, a domain (which kind of decision),
 * an entity (field polygon, farm, cell or agent), the simulation step (day), a tag (which event or call site)
 * and a draw index. A draw can only ever shift draws that share all of these, so a scenario that adds a
 * decision somewhere does not change the random numbers of any other decision. This is what makes paired
 * scenario runs with the same seed comparable, and makes the draws independent of the OpenMP thread count.
 *
 * Generator: Philox4x32-10 (Salmon et al. 2011, "Parallel random numbers: as easy as 1, 2, 3", SC11), a
 * counter-based generator: output = keyed bijection of a 128-bit counter, no state to seed or advance.
 *
 * Rules for callers:
 *  - keys hold identity only (entity, step, event code), never model state such as counts or biomass;
 *  - one KeyedStream per agent/cell per step, passed by reference, not one per draw;
 *  - separate events get separate draws.
 */
#ifndef ALMASS_KEYEDRANDOM_H
#define ALMASS_KEYEDRANDOM_H

#include <cstdint>
#include <limits>

/** Which kind of decision a draw belongs to. Values are part of the key: never renumber, only append. */
enum class RngDomain : uint32_t {
	FarmEvent = 1,      ///< probability checks inside crop management plans (Farm::DoIt / DoIt_prob)
	Sludge = 2,         ///< whether sewage sludge is applied to a field
	SeedCoating = 3,    ///< whether seed is coated at sowing
	FarmInit = 4,       ///< farm and field set-up decisions outside any farm event
	FarmMisc = 5,       ///< farm draws with no event context and no explicit key (fallback)
	CropChoice = 6,     ///< crop selection in rotations
	LandscapeInit = 7,  ///< landscape set-up randomisation
	FlowerCells = 8,    ///< choice of pollen/nectar cells in Landscape::ResetFlowerLocIndex
	PesticideProduct = 9, ///< yearly pesticide product choice per farm
	CropAge = 10,       ///< starting stand age of a permanent crop on a field
	SpilledGrainYear = 11, ///< which year's spilled-grain distribution applies (drawn each 1 January)
	Landscape = 12,     ///< other landscape-level draws (see the tag at each call site)
	Element = 13,       ///< draws in landscape-element (polygon) code, keyed by polygon
	AnimalOrder = 14,   ///< daily processing order of each life-stage list (Population_Manager::KeyedShuffle)
	AnimalDraw = 15,    ///< every draw an animal makes during its own BeginStep/Step/EndStep (see g_rng_set_agent_fnc)
	Founder = 16,       ///< start-up placement of founders, keyed by (species, founder index)
	Osmia = 32,         ///< Osmia draws outside a bee's step: nest capacity per polygon (entity = polygon index, tag 1), start-up nest scan (manager site 1)
	Collembola = 33,
	Ladybird = 34,
	Aphid = 35,
	ApisRAM = 36,       ///< honey-bee colony draws outside a bee's step (sites: see HoneyBee_Colony.h)
	Hare = 37,          ///< hare manager draws outside a hare's step (sites: see THare_Population_Manager in Hare_All.cpp)
	Vole = 38,          ///< vole and vole-predator manager draws outside an animal's step (sites: VolePopulationManager.cpp, Predators.cpp)
	Skylark = 39,       ///< skylark manager draws outside a bird's step (sites: see Skylark_Population_Manager in skylarks_all.cpp)
	Partridge = 40,     ///< partridge manager draws outside a bird's step (sites: see Partridge_Population_Manager.cpp)
	Goose = 41,         ///< goose manager draws outside a goose's step: founders, immigration, weights (sites: Goose_Population_Manager.cpp)
	RoeDeer = 42,       ///< roe deer manager draws outside a deer's step (sites: Roe_Population_Manager.cpp)
	Rabbit = 43,        ///< rabbit manager and warren draws outside a rabbit's step (sites: Rabbit_Population_Manager.cpp, Rabbit.cpp)
	Newt = 44,          ///< newt manager draws outside a newt's step (sites: Newt_Population_Manager.cpp)
	Oedothorax = 45,    ///< Oedothorax manager draws outside a spider's step (sites: Oedothorax_Population_Manager.cpp)
	Disturbers = 46     ///< goose disturbers: disturber maps and daily bang intervals (sites: Disturbers_All.cpp)
};

namespace almass_rng {

struct Block { uint32_t v[4]; };

/** Philox4x32 with 10 rounds (Random123 constants). Known answer: counter 0, key 0 -> 6627e8d5 e169c58d bc57ac4c 9b00dbd8. */
inline Block philox4x32_10(Block c, uint32_t k0, uint32_t k1) {
	for (int r = 0; r < 10; ++r) {
		const uint64_t p0 = static_cast<uint64_t>(0xD2511F53u) * c.v[0];
		const uint64_t p1 = static_cast<uint64_t>(0xCD9E8D57u) * c.v[2];
		const uint32_t hi0 = static_cast<uint32_t>(p0 >> 32), lo0 = static_cast<uint32_t>(p0);
		const uint32_t hi1 = static_cast<uint32_t>(p1 >> 32), lo1 = static_cast<uint32_t>(p1);
		c = Block{ { hi1 ^ c.v[1] ^ k0, lo1, hi0 ^ c.v[3] ^ k1, lo0 } };
		k0 += 0x9E3779B9u;
		k1 += 0xBB67AE85u;
	}
	return c;
}

/** SplitMix64 finaliser: used only to mix key material, never as the generator. */
inline uint64_t mix64(uint64_t z) {
	z += 0x9E3779B97F4A7C15ull;
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return z ^ (z >> 31);
}

/** Combines two values into a tag or entity id (e.g. vegetation type and management step). */
inline uint32_t combine32(uint32_t a, uint32_t b) {
	return static_cast<uint32_t>(mix64((static_cast<uint64_t>(a) << 32) | b) >> 32);
}

} // namespace almass_rng

/** Root seed for keyed draws (the run seed, G_FIXEDRANDOMSEED or the printed entropy seed). Defined in ALMaSS_Random.cpp. */
uint32_t g_get_global_seed_fnc();
/** Simulation step: +1 per simulated day (Calendar::Tick), never reset, unlike g_date->Date() which restarts after the start-up year. */
uint32_t g_rng_step_fnc();
void g_rng_advance_step_fnc();

/**
 * A short sequence of random numbers belonging to one (domain, entity, step, tag). Lives on the stack; costs one
 * Philox block (~10 ns) to start and ~3 ns per further draw, the same as the old generator.
 */
class KeyedStream {
public:
	using result_type = uint32_t;
	KeyedStream() : m_k0(0), m_k1(0), m_ctr{ { 0, 0, 0, 0 } } {}
	KeyedStream(RngDomain a_domain, uint64_t a_entity, uint32_t a_step, uint32_t a_tag, uint32_t a_first_block = 0) {
		const uint64_t k = almass_rng::mix64(static_cast<uint64_t>(g_get_global_seed_fnc())
			^ almass_rng::mix64((static_cast<uint64_t>(a_domain) << 32) | a_tag));
		m_k0 = static_cast<uint32_t>(k);
		m_k1 = static_cast<uint32_t>(k >> 32);
		m_ctr = almass_rng::Block{ { static_cast<uint32_t>(a_entity), static_cast<uint32_t>(a_entity >> 32), a_step, a_first_block } };
	}
	/** Next 32 random bits. */
	uint32_t next32() {
		if (m_pos > 3) Refill();
		return m_buf.v[m_pos++];
	}
	/** Uniform double in [0,1) with 53 random bits. */
	double uni() {
		if (m_pos > 2) Refill();
		const uint64_t x = (static_cast<uint64_t>(m_buf.v[m_pos]) << 32) | m_buf.v[m_pos + 1];
		m_pos += 2;
		return static_cast<double>(x >> 11) * (1.0 / 9007199254740992.0);
	}
	/** Integer in [0, a_range); 0 if a_range <= 0 (the old g_random_fnc(0) would return 0 too). */
	int below(int a_range) { return a_range > 0 ? static_cast<int>(uni() * a_range) : 0; }
	/** UniformRandomBitGenerator interface, so std distributions can draw from the stream. */
	static constexpr result_type min() { return 0; }
	static constexpr result_type max() { return std::numeric_limits<uint32_t>::max(); }
	result_type operator()() { return next32(); }
	/** Position in the stream (next block, word within the loaded block), to suspend and later Resume() exactly. */
	uint64_t Cursor() const { return (static_cast<uint64_t>(m_ctr.v[3]) << 3) | static_cast<uint32_t>(m_pos); }
	void Resume(uint64_t a_cursor) {
		const uint32_t next_block = static_cast<uint32_t>(a_cursor >> 3);
		const int pos = static_cast<int>(a_cursor & 7u);
		if (pos >= 4 || next_block == 0) { m_ctr.v[3] = next_block; m_pos = 4; }
		else { m_ctr.v[3] = next_block - 1; Refill(); m_pos = pos; }
	}
private:
	void Refill() { m_buf = almass_rng::philox4x32_10(m_ctr, m_k0, m_k1); m_ctr.v[3]++; m_pos = 0; }
	uint32_t m_k0, m_k1;
	almass_rng::Block m_ctr;
	almass_rng::Block m_buf{ { 0, 0, 0, 0 } };
	int m_pos = 4;
};

#endif // ALMASS_KEYEDRANDOM_H
