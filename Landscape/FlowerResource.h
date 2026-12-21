// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
//
// FlowerResource.h
//
// Flower (pollen/nectar) resource model for ALMaSS. Replaces the old PollenNectar.{h,cpp}.
//
// Design:
//   - HABITAT resources (curve < 10000, incl. the flower-mix/set-aside crop curves 22/61/62) are served
//     from a PRECOMPUTED daily table, an input file generated offline. Keyed by weather-day, wraps like the weather.
//   - CROP resources (curve >= 10000) are computed ON THE FLY at runtime (day-1 and sowing alike),
//     using GDD parameters loaded from the per-country crop files.
//
// No Eigen in this path (the old habitat GDD used Eigen and caused a nested-OpenMP hang).
//

#ifndef FLOWER_RESOURCE_H
#define FLOWER_RESOURCE_H

#include <vector>
#include <map>
#include <set>
#include <string>

// TTypesOfVegetation comes from the landscape element headers; forward-usable as int here, but the
// public tov-keyed API uses the enum, so we take it via the including TU (Elements.h is included before
// this in ls.h). To keep this header light we template nothing and accept int tov refs internally.

/** \brief A pollen or nectar data point. PUBLIC SHAPE UNCHANGED from the old PollenNectarData so the
 *  species models (HoneyBee/Bombus/Osmia) are untouched. For pollen: m_quality is the pollen quality.
 *  For nectar: m_quality is the sugar (mg); GetNectarSugarConc() derives vol/vol sugar concentration. */
class PollenNectarData {
public:
	double m_quantity = 0.0;
	double m_quality  = 0.0;
	PollenNectarData() = default;
	PollenNectarData(double a_quantity, double a_quality) : m_quantity(a_quantity), m_quality(a_quality) {}
	/** \brief Returns volume of sugar in volume of nectar (vol/vol). Unchanged math. */
	double GetNectarSugarConc() const;
};

/** \brief How a resource curve's daily value is obtained. */
enum class PNKind {
	HabitatTable,   ///< curve < 10000 (habitats + flower-mix/set-aside 22/61/62): precomputed daily table
	Crop            ///< curve >= 10000 (all crops, day-1 + sowing): runtime GDD
};

/** \brief One resource curve. HabitatTable curves carry the precomputed daily arrays; Crop curves carry
 *  the GDD parameters used to compute the flowering window on the fly. */
struct PNResourceCurve {
	int    curve   = 0;
	PNKind kind    = PNKind::HabitatTable;
	bool   no_data = false;   ///< true => no resource (served as 0)

	// ---- HabitatTable: precomputed daily curve, indexed by weather-day (length == m_datemodulus) ----
	std::vector<PollenNectarData> pollen_daily;
	std::vector<PollenNectarData> nectar_daily;
	/** Floral units OPEN per m2 on each weather-day (optional 9th table column flower_num; empty if absent). */
	std::vector<double> flowers_daily;

	// ---- Crop: runtime GDD params (from the per-country crop curve file) ----
	double dd_threshold = 0.0, max_ddeg = 0.0, start_dd = 0.0, end_dd = 0.0;
	double total_nectar = 0.0, total_sugar = 0.0, total_pollen = 0.0;  ///< per-flower * flower_num * scaler
	double pollen_quality = 0.0;                                       ///< resolved by g_Species at load
	double flower_num = 0.0;      ///< floral units per m2 per season (the crop file's flower_num, not scaled)
	double longevity = 0.0;       ///< days a flower stays open (optional 'longevity' column, else FLOWER_LONGEVITY_DEFAULT)

	// ---- Crop, BBCH-timed (optional trailing columns of the crop curve file) ----
	/** Degree-day clock for BBCH timing: 0 = not BBCH-timed (use start_dd/end_dd), 1 = from sowing,
	 *  2 = from 1 March. Degree-days are ALMaSS's development degree-days (daily mean above 0 C, no cap). */
	int    bbch_basis = 0;
	double bbch_dd[3] = {-1.0, -1.0, -1.0};                           ///< degree-days at BBCH 60, 65, 69
};

/** \brief Per-tov DD-accumulation basis (for crops). */
enum class PNTovBasis {
	None,        ///< tov has no flower resource
	Habitat,     ///< tov maps to a HabitatTable curve (< 10000): the crops on habitat curves 22/61/62
	CropDay1,    ///< crop, DD from Jan 1 (sowing_flag < 0)
	CropSowing   ///< crop, DD from the sow event (sowing_flag >= 0)
};

/** \brief Manages all flower resource curves and the tov->curve mapping. Replaces the old
 *  PollenNectarDevelopmentData. A single global instance (g_nectarpollen). */
class FlowerResourceData {
public:
	FlowerResourceData();
	~FlowerResourceData();

	// -------- loaders (called once at startup, after weather so m_datemodulus is known) --------
	/** \brief Set the weather span (== g_weather->m_datemodulus). Must be set before loading. */
	void SetDateModulus(long a_mod) { m_datemodulus = a_mod; }
	/** \brief Load all three input files (habitat table + crop curves + crop mapping) from cfg paths. */
	void LoadAll();
	/** \brief Load the Python-generated habitat daily table (habitat curves + 22/61/62). */
	void LoadHabitatTable(const std::string& a_path);
	/** \brief Load the per-country crop curve params (curve >= 10000). */
	void LoadCropCurves(const std::string& a_path);
	/** \brief Load the per-country tov->curve mapping + per-tov sowing basis. */
	void LoadCropMapping(const std::string& a_path);

	// -------- lookup --------
	/** \brief The resource curve by number, or nullptr. */
	const PNResourceCurve* GetCurve(int a_curve) const;
	/** \brief tov -> curve number (0 = none). a_tov is the TTypesOfVegetation enum value. */
	int  GetTovCurve(int a_tov) const;
	/** \brief tov -> DD-accumulation basis (Habitat/CropDay1/CropSowing/None). */
	PNTovBasis GetTovBasis(int a_tov) const;
	/** \brief Convenience: is this tov a sowing-basis crop? (matches the old sowing flag) */
	bool GetTovSowingFlag(int a_tov) const;
	/** \brief tov -> true for a sown ley mapped to a habitat curve ("HS"): no flowers until it is sown. */
	bool GetTovWaitSow(int a_tov) const;

	// -------- serve (HabitatTable curves): daily value by weather-day, with wrap --------
	PollenNectarData SupplyPollen(int a_curve, int a_weather_day) const;
	PollenNectarData SupplyNectar(int a_curve, int a_weather_day) const;
	/** \brief Floral units open per m2 on a weather-day (habitat table column flower_num); 0 if the table has none. */
	double SupplyFlowers(int a_curve, int a_weather_day) const;
	/** \brief True if the habitat table carries the flower_num column (flower numbers are then available). */
	bool HasFlowerNumber() const { return m_has_flower_number; }

	long DateModulus() const { return m_datemodulus; }

	/** \brief True if a curve used by a crop type or polygon exists in the loaded flower inputs (crop curves
	 *  for >= 10000, daily habitat table otherwise). A missing curve gives no pollen or nectar, so it is
	 *  reported once, with a_where naming who uses it (console and error file). */
	bool CheckCurve(int a_curve, const std::string& a_where);

private:
	std::map<int, PNResourceCurve> m_curves;      ///< by curve number
	std::vector<int>               m_tov_curve;   ///< tov -> curve (0 = none)
	std::vector<PNTovBasis>        m_tov_basis;    ///< tov -> basis
	std::vector<char>              m_tov_wait_sow;     ///< tov -> habitat curve that starts at sowing ("HS")
	std::set<int>                  m_warned_curves;   ///< missing curves already reported
	bool m_loaded = false;                         ///< LoadAll() has read the inputs
	bool m_has_flower_number = false;              ///< the habitat table has the flower_num column
	long m_datemodulus = 0;                        ///< == g_weather->m_datemodulus (weather span)
};

/** \brief Factory + accessor for the global instance. */
FlowerResourceData* CreateFlowerResourceData();

#endif // FLOWER_RESOURCE_H
