// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
//
// FlowerResource.cpp
//
// Implementation of the flower (pollen/nectar) resource model. See FlowerResource.h.
//

#include <fstream>
#include <sstream>
#include <cstdlib>
#include <iostream>
#include "./Configurator.h"
#include "./MapErrorMsg.h"
#include "./ls.h"

extern TTypesOfPopulation g_Species;

// cfg_pollen_nectar_on is defined in Elements.cpp.
extern CfgBool cfg_pollen_nectar_on;

// Config (relocated from the deleted PollenNectar.cpp; still referenced by the runtime crop GDD calc
// in Elements.cpp, which declares these extern).
CfgArray_Double cfg_FloweringPeriodPhasesProportionArray("FLOWERING_PERIOD_PHASES_PROPORTION_ARRAY", CFG_CUSTOM, 3, std::vector<double>{0.15, 0.7, 0.15});
CfgArray_Double cfg_FloweringPeriodPhasesLengthArray("FLOWERING_PERIOD_PHASES_LENGTH_ARRAY", CFG_CUSTOM, 3, std::vector<double>{0.275, 0.45, 0.275});
/** \brief Multiplier on all crop flower amounts (habitat tables carry the generator's own scaler). 1 since
 *  2026-10-02 (was 0.1, an uncalibrated reduction); pollen quality weights pollen by its value to each bee. */
CfgFloat cfg_FlowerPollenNectarScaler("FLOWER_POLLEN_NECTAR_SCALER", CFG_CUSTOM, 1.0);
/** \brief Time crop flowering from BBCH degree-day thresholds when the crop curve file gives them
 *  (trailing columns bbch_basis dd60 dd65 dd69). Off: every crop uses its start_DD/end_DD window. */
CfgBool cfg_CropFlowerBBCHTimingOn("CROP_FLOWER_BBCH_TIMING_ON", CFG_CUSTOM, true);
// Input file paths (per country).
static CfgStr l_map_flower_resource("MAP_FLOWER_RESOURCE_FILE", CFG_CUSTOM, "flower_resource.csv");
/** \brief Days a crop flower stays open when the crop curve file has no 'longevity' column or no value (3.0 = the
 *  median single-flower longevity of the Filipiak et al. 2022 database). Used only for flower numbers. */
static CfgFloat cfg_FlowerLongevityDefault("FLOWER_LONGEVITY_DEFAULT", CFG_CUSTOM, 3.0);
static CfgStr l_map_crop_flower_curves("MAP_CROP_FLOWER_CURVES_FILE", CFG_CUSTOM, "crop_pn_curves.csv");
static CfgStr l_map_crop_flower_mapping("MAP_CROP_FLOWER_MAPPING_FILE", CFG_CUSTOM, "crop_pn_mapping.csv");

// The global instance (declared extern as FlowerResourceData* g_nectarpollen in the landscape headers).
FlowerResourceData* g_nectarpollen = nullptr;

// ================================================================================================
// PollenNectarData
// ================================================================================================
double PollenNectarData::GetNectarSugarConc() const
{
	if (m_quality == 0 || m_quantity == 0) {
		return 0.0;
	}
	// water
	double w_mg_per_m2 = m_quantity - m_quality;
	// densities of sucrose and water
	const double s_mg_per_ul = 1.587;
	const double w_mg_per_ul = 0.997;
	double s_ul_per_m2 = m_quality / s_mg_per_ul;
	double w_ul_per_m2 = w_mg_per_m2 / w_mg_per_ul;
	double n_ul_per_m2 = s_ul_per_m2 + w_ul_per_m2;
	// sugar in vol/vol of nectar
	double PercSugar = 2.0 * s_ul_per_m2 / n_ul_per_m2;
	if (PercSugar > 1.0) PercSugar = 1.0;
	return PercSugar;
}

// ================================================================================================
// FlowerResourceData
// ================================================================================================
FlowerResourceData::FlowerResourceData()
{
	// tov lookup tables sized for all tov types (tov_Undefined+1), default no resource.
	m_tov_curve.assign(tov_Undefined + 1, 0);
	m_tov_basis.assign(tov_Undefined + 1, PNTovBasis::None);
	m_tov_wait_sow.assign(tov_Undefined + 1, 0);
}

FlowerResourceData::~FlowerResourceData()
{
	m_curves.clear();
	m_tov_curve.clear();
	m_tov_basis.clear();
}

// ---- loaders -----------------------------------------------------------------------------------

void FlowerResourceData::LoadAll()
{
	if (!cfg_pollen_nectar_on.value()) return;
	// crop params + mapping first (mapping needs no ordering vs curves); habitat table last.
	LoadCropCurves(l_map_crop_flower_curves.value());
	LoadCropMapping(l_map_crop_flower_mapping.value());
	LoadHabitatTable(l_map_flower_resource.value());
	m_loaded = true;
	// Every curve the crop mapping names must be in the inputs, or that crop silently has no flowers.
	for (int tov = 0; tov < (int)m_tov_curve.size(); tov++) {
		if (m_tov_curve[tov] <= 0) continue; // only crop types in the mapping
		CheckCurve(m_tov_curve[tov], "crop type " + std::to_string(g_letype->BackTranslateVegTypes((TTypesOfVegetation)tov)));
	}
}

bool FlowerResourceData::CheckCurve(int a_curve, const std::string& a_where)
{
	if (!m_loaded || a_curve <= 0) return true;
	const PNResourceCurve* c = GetCurve(a_curve);
	const bool ok = (c != nullptr) && (a_curve >= 10000 ? c->kind == PNKind::Crop : !c->pollen_daily.empty());
	if (!ok && m_warned_curves.insert(a_curve).second) {
		const std::string msg = "flower curve " + std::to_string(a_curve) + " used by " + a_where
			+ " is not in the flower input files; it gives no pollen or nectar";
		std::cout << "  warning: " << msg << "\n";
		g_msg->Warn(WARN_MSG, "FlowerResourceData::CheckCurve(): " + msg, "");
	}
	return ok;
}


// Habitat daily table (Python-generated). CSV, one row per (curve, weather_day):
//   # meta line (weather=... datemodulus=... scaler=... cold_adjust=...)
//   curve,day,nectar_qty,nectar_qual,pollen_qty,pollen_qual_honeybee,pollen_qual_osmia,pollen_qual_bumblebee[,flower_num]
// The pollen quality column is chosen by g_Species (honeybee default / osmia / bumblebee). The optional ninth column
// flower_num (floral units open per m2) is read when present; tables without it give no flower numbers.
void FlowerResourceData::LoadHabitatTable(const std::string& a_path)
{
	std::cout << "Reading flower resource habitat table " << a_path << "\n";
	std::ifstream f(a_path);
	if (!f.is_open()) {
		g_msg->Warn("FlowerResourceData::LoadHabitatTable() cannot open the file", a_path);
		exit(1);
	}
	// pollen-quality column index (0-based among the 3): honeybee=0, osmia=1, bumblebee=2
	int qcol = 0;
	if (g_Species == TOP_Osmia)  qcol = 1;

	std::string line;
	while (std::getline(f, line)) {
		if (line.empty() || line[0] == '#') continue;                 // skip meta line(s)
		if (line.compare(0, 5, "curve") == 0) continue;               // skip header row
		std::stringstream ss(line);
		std::string tok;
		auto next = [&](double& out) -> bool {
			if (!std::getline(ss, tok, ',')) return false;
			out = tok.empty() ? 0.0 : std::stod(tok);
			return true;
		};
		double curve_d, day_d, nqty, nqual, pqty, ph, po, pb;
		if (!next(curve_d) || !next(day_d) || !next(nqty) || !next(nqual) || !next(pqty)
		    || !next(ph) || !next(po) || !next(pb)) continue;
		int curve = (int)curve_d;
		int day   = (int)day_d;
		double pqual = (qcol == 0) ? ph : (qcol == 1) ? po : pb;
		double flowers = 0.0;
		const bool has_flowers = next(flowers);

		PNResourceCurve& c = m_curves[curve];
		c.curve = curve;
		c.kind  = PNKind::HabitatTable;
		if ((int)c.pollen_daily.size() <= day) {
			c.pollen_daily.resize(day + 1);
			c.nectar_daily.resize(day + 1);
		}
		c.pollen_daily[day] = PollenNectarData(pqty, pqual);
		c.nectar_daily[day] = PollenNectarData(nqty, nqual);
		if (has_flowers) {
			m_has_flower_number = true;
			if ((int)c.flowers_daily.size() <= day) c.flowers_daily.resize(day + 1, 0.0);
			c.flowers_daily[day] = flowers;
		}
	}
	f.close();
	if (m_has_flower_number) std::cout << "  the habitat table has flower numbers (flower_num)\n";

	// hard-check every loaded habitat curve spans exactly m_datemodulus days.
	for (auto& kv : m_curves) {
		PNResourceCurve& c = kv.second;
		if (c.kind != PNKind::HabitatTable) continue;
		if (m_datemodulus > 0 && (long)c.pollen_daily.size() != m_datemodulus) {
			char buf[128];
			snprintf(buf, sizeof(buf), "curve %d: %ld days vs datemodulus %ld",
			         c.curve, (long)c.pollen_daily.size(), m_datemodulus);
			g_msg->Warn("FlowerResourceData::LoadHabitatTable() length mismatch", buf);
		}
	}
}

// Per-country crop curve params. Whitespace/tab separated:
//   # comment
//   count
//   curve threshold MaxDDeg nectar sugar pollen honeybee_q osmia_q bumblebee_q start_DD end_DD flower_num
void FlowerResourceData::LoadCropCurves(const std::string& a_path)
{
	std::cout << "Reading crop flower curves " << a_path << "\n";
	std::ifstream f(a_path);
	if (!f.is_open()) {
		g_msg->Warn("FlowerResourceData::LoadCropCurves() cannot open the file", a_path);
		exit(1);
	}
	const double scaler = cfg_FlowerPollenNectarScaler.value();
	std::string line;
	int count = -1, read = 0;
	int lon_col = -1;   // optional column 'longevity' (days a flower stays open), found by name in the header row
	while (std::getline(f, line)) {
		if (line.empty() || line[0] == '#') continue;
		std::stringstream ss(line);
		if (count < 0) { ss >> count; continue; }                     // count line
		if (line.compare(0, 5, "curve") == 0) {                       // header row
			std::string tok; int k = 0;
			while (ss >> tok) { if (tok == "longevity") lon_col = k; ++k; }
			continue;
		}
		double lon = -1.0;
		if (lon_col >= 0) {
			std::stringstream ts(line); std::string tok; int k = 0;
			while (ts >> tok) { if (k == lon_col) { lon = std::atof(tok.c_str()); break; } ++k; }
		}
		int curve; double thr, maxdd, nectar, sugar, pollen, hb, os, bb, start_dd, end_dd, fnum;
		if (!(ss >> curve >> thr >> maxdd >> nectar >> sugar >> pollen >> hb >> os >> bb
		         >> start_dd >> end_dd >> fnum)) continue;
		double qual = hb;
		if (g_Species == TOP_Osmia)  qual = os;

		PNResourceCurve& c = m_curves[curve];
		c.curve = curve;
		c.kind  = PNKind::Crop;
		c.dd_threshold = thr;
		c.max_ddeg = maxdd;
		c.start_dd = start_dd;
		c.end_dd = end_dd;
		c.pollen_quality = qual;
		double fn = (fnum > 0 ? fnum : 0.0);
		c.flower_num = fn;
		c.longevity = (lon > 0.0) ? lon : cfg_FlowerLongevityDefault.value();
		c.total_nectar = (nectar > 0 ? nectar : 0.0) * fn * scaler;
		c.total_sugar  = (sugar  > 0 ? sugar  : 0.0) * fn * scaler;
		c.total_pollen = (pollen > 0 ? pollen : 0.0) * fn * scaler;
		c.no_data = (start_dd <= -1 || end_dd <= -1
		             || (nectar == -1 && sugar == -1 && pollen == -1));
		// Optional trailing columns: bbch_basis (sow | mar1 | -) and the degree-days at BBCH 60, 65, 69.
		std::string basis; double d60, d65, d69;
		if (cfg_CropFlowerBBCHTimingOn.value() && ss >> basis >> d60 >> d65 >> d69
		    && d60 > 0 && d60 <= d65 && d65 <= d69) {
			if (basis == "sow")       c.bbch_basis = 1;
			else if (basis == "mar1") c.bbch_basis = 2;
			if (c.bbch_basis != 0) { c.bbch_dd[0] = d60; c.bbch_dd[1] = d65; c.bbch_dd[2] = d69; }
		}
		++read;
	}
	f.close();
	if (count >= 0 && read != count)
		std::cout << "  warning: crop curve count " << count << " but read " << read << "\n";
}

// Per-country tov->curve mapping. Whitespace/tab separated:
//   # comment(s)
//   count
//   tov tovname curve sowing_flag        (sowing_flag: <0 day-1, >=0 sowing, H = habitat-table curve)
//   (HS = habitat-table curve for a sown ley: no flowers until the field is sown)
void FlowerResourceData::LoadCropMapping(const std::string& a_path)
{
	std::cout << "Reading crop flower mapping " << a_path << "\n";
	std::ifstream f(a_path);
	if (!f.is_open()) {
		g_msg->Warn("FlowerResourceData::LoadCropMapping() cannot open the file", a_path);
		exit(1);
	}
	std::string line;
	int count = -1;
	while (std::getline(f, line)) {
		if (line.empty() || line[0] == '#') continue;
		std::stringstream ss(line);
		if (count < 0) { ss >> count; continue; }                     // count line
		if (line.compare(0, 3, "tov") == 0) continue;                 // header row
		int tovref; std::string tovname; int curve; std::string flag;
		if (!(ss >> tovref >> tovname >> curve >> flag)) continue;
		int realtov = g_letype->TranslateVegTypes(tovref);
		if (realtov < 0 || realtov >= (int)m_tov_curve.size()) continue;
		m_tov_curve[realtov] = curve;
		if (flag == "H" || flag == "HS" || curve < 10000) {
			m_tov_basis[realtov] = PNTovBasis::Habitat;    // served from the habitat table
			m_tov_wait_sow[realtov] = (flag == "HS");
		} else {
			int flagn = std::atoi(flag.c_str());
			m_tov_basis[realtov] = (flagn >= 0) ? PNTovBasis::CropSowing : PNTovBasis::CropDay1;
		}
	}
	f.close();
}

// ---- lookup ------------------------------------------------------------------------------------
const PNResourceCurve* FlowerResourceData::GetCurve(int a_curve) const
{
	auto it = m_curves.find(a_curve);
	return (it == m_curves.end()) ? nullptr : &it->second;
}

int FlowerResourceData::GetTovCurve(int a_tov) const
{
	if (a_tov < 0 || a_tov >= (int)m_tov_curve.size()) return 0;
	return m_tov_curve[a_tov];
}

PNTovBasis FlowerResourceData::GetTovBasis(int a_tov) const
{
	if (a_tov < 0 || a_tov >= (int)m_tov_basis.size()) return PNTovBasis::None;
	return m_tov_basis[a_tov];
}

bool FlowerResourceData::GetTovSowingFlag(int a_tov) const
{
	return GetTovBasis(a_tov) == PNTovBasis::CropSowing;
}

bool FlowerResourceData::GetTovWaitSow(int a_tov) const
{
	if (a_tov < 0 || a_tov >= (int)m_tov_wait_sow.size()) return false;
	return m_tov_wait_sow[a_tov] != 0;
}

// ---- serve (HabitatTable) ----------------------------------------------------------------------
PollenNectarData FlowerResourceData::SupplyPollen(int a_curve, int a_weather_day) const
{
	const PNResourceCurve* c = GetCurve(a_curve);
	if (c == nullptr || c->no_data || c->pollen_daily.empty()) return PollenNectarData(0.0, 0.0);
	long idx = (m_datemodulus > 0) ? ((a_weather_day % m_datemodulus + m_datemodulus) % m_datemodulus)
	                               : a_weather_day;
	if (idx < 0 || idx >= (long)c->pollen_daily.size()) return PollenNectarData(0.0, 0.0);
	return c->pollen_daily[idx];
}

PollenNectarData FlowerResourceData::SupplyNectar(int a_curve, int a_weather_day) const
{
	const PNResourceCurve* c = GetCurve(a_curve);
	if (c == nullptr || c->no_data || c->nectar_daily.empty()) return PollenNectarData(0.0, 0.0);
	long idx = (m_datemodulus > 0) ? ((a_weather_day % m_datemodulus + m_datemodulus) % m_datemodulus)
	                               : a_weather_day;
	if (idx < 0 || idx >= (long)c->nectar_daily.size()) return PollenNectarData(0.0, 0.0);
	return c->nectar_daily[idx];
}

double FlowerResourceData::SupplyFlowers(int a_curve, int a_weather_day) const
{
	const PNResourceCurve* c = GetCurve(a_curve);
	if (c == nullptr || c->no_data || c->flowers_daily.empty()) return 0.0;
	long idx = (m_datemodulus > 0) ? ((a_weather_day % m_datemodulus + m_datemodulus) % m_datemodulus)
	                               : a_weather_day;
	if (idx < 0 || idx >= (long)c->flowers_daily.size()) return 0.0;
	return c->flowers_daily[idx];
}

// ---- factory -----------------------------------------------------------------------------------
FlowerResourceData* CreateFlowerResourceData()
{
	if (g_nectarpollen == nullptr) {
		g_nectarpollen = new FlowerResourceData;
	}
	return g_nectarpollen;
}
