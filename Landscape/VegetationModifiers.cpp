// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
/**
\file
\brief
<B>VegetationModifiers.cpp - environmental modifiers for daily vegetation growth</B> \n
*/
/**
\file
 by Xiaodong Duan \n
 Version of 19th September 2026 \n
 \n
 See VegetationModifiers.h for the framework description. Parameter values and their
 provenance follow the parameter table of the Modelling Methods paper draft; where the paper
 and the older v6 notes disagree the paper is followed, because it carries the newer empirical
 derivation. Two such cases are flagged in the parameter definitions below (gamma_shade and
 k_s).
*/
//---------------------------------------------------------------------------

#include <vector>
#include <cmath>
#include <algorithm>
#include <string>
#include <stdexcept>
#include <sstream>
#include <iostream>
#include <tuple>
#include "VegetationShadeGeometry.h"

#include "../Landscape/ls.h"
#include "../Landscape/VegetationModifiers.h"

using namespace std;

//---------------------------------------------------------------------------
// Configuration
//---------------------------------------------------------------------------

/** \brief Master switch for the environmental modifier framework. The accepted vegetation
 * model is now the default; legacy runs can still disable it explicitly. */
static CfgBool cfg_veg_modifiers_on("VEG_MODIFIERS_ON", CFG_CUSTOM, true);
// Bit masks: water 1, shade 2, slope 4, aspect 8, elevation 16, pH 32; zero disables.
static CfgInt cfg_crop_mask("VEG_MOD_CROP_COMPONENTS", CFG_CUSTOM, 3);
static CfgInt cfg_noncrop_mask("VEG_MOD_NONCROP_COMPONENTS", CFG_CUSTOM, 63);
// Optional comma-separated vegetation-enum:mask pairs, for crop-specific experiments.
static CfgStr cfg_veg_overrides("VEG_MOD_VEGETATION_OVERRIDES", CFG_CUSTOM, "");
// Hedge, scrub, young forest, riverside tree, mature forest heights in metres.
static CfgArray_Double cfg_shade_heights("VEG_MOD_SHADE_HEIGHTS", CFG_CUSTOM, 5,
    std::vector<double>{3.0, 2.5, 5.0, 12.0, 20.0});

/** \brief How the four modifiers are combined. 0 = multiplicative (default), 1 = minimum.
 * The product formulation allows co-occurring stresses to compound; the minimum
 * (limiting-factor) alternative, as used in the Folsomia model (Xie et al. 2026), is to be
 * tested in sensitivity analysis (specification section 8.1). */
static CfgInt cfg_veg_modifier_combination("VEG_MODIFIER_COMBINATION", CFG_CUSTOM, 0);

// Soil-water thresholds are provisional; this is not a verified single texture-class parameter set.
static CfgFloat cfg_veg_mod_theta_min("VEG_MOD_THETA_MIN", CFG_CUSTOM, 0.06);
static CfgFloat cfg_veg_mod_theta_crit("VEG_MOD_THETA_CRIT", CFG_CUSTOM, 0.15);
static CfgFloat cfg_veg_mod_theta_fc("VEG_MOD_THETA_FC", CFG_CUSTOM, 0.28);
static CfgFloat cfg_veg_mod_theta_sat("VEG_MOD_THETA_SAT", CFG_CUSTOM, 0.40);
/** \brief Rate of growth reduction above field capacity. Expert assumption supported by
 * Braun & Patton (2024) and McFarlane et al. (2003). No direct empirical source. */
static CfgFloat cfg_veg_mod_k_wet("VEG_MOD_K_WET", CFG_CUSTOM, 2.0);
/** \brief Floor on M_w under saturation: even prolonged waterlogging rarely causes complete
 * loss in the field. Susceptible swards lose 43-70% (Braun & Patton 2024). */
static CfgFloat cfg_veg_mod_mw_min_wet("VEG_MOD_MW_MIN_WET", CFG_CUSTOM, 0.5);

// ---- Slope (M_slope)
/** \brief Provisional slope penalty for structural increments; not a fitted yield response. */
static CfgFloat cfg_veg_mod_k_s("VEG_MOD_K_S", CFG_CUSTOM, 0.30);
/** \brief Reference slope for normalisation. Structural assumption. */
static CfgFloat cfg_veg_mod_s_ref("VEG_MOD_S_REF", CFG_CUSTOM, 45.0);

// ---- Aspect (M_aspect)
/** \brief Aspect penalty. Provisional: the radiation-loading mechanism (McCune & Keon 2002)
 * is well established but its magnitude is unverified for European temperate grassland.
 * Since slope-driven moisture redistribution is already in the theta input, the residual
 * radiation-mediated effect should be smaller than a gross north/south productivity contrast
 * would imply. */
static CfgFloat cfg_veg_mod_k_a("VEG_MOD_K_A", CFG_CUSTOM, 0.15);
/** \brief Folding reference for the heat-load index: SW is the hottest aspect in the Northern
 * Hemisphere. The retained 202.5-degree reference is provisional, not the 225-degree published transformation. */
static CfgFloat cfg_veg_mod_aspect_ref("VEG_MOD_ASPECT_REF", CFG_CUSTOM, 202.5);

// ---- Elevation (M_elev)
/** \brief Standard environmental lapse rate, degrees C per metre. Well-established constant. */
static CfgFloat cfg_veg_mod_lapse_rate("VEG_MOD_LAPSE_RATE", CFG_CUSTOM, 0.0065);
/** \brief Provisional structural response to an elevation-related temperature difference. */
static CfgFloat cfg_veg_mod_beta_elev("VEG_MOD_BETA_ELEV", CFG_CUSTOM, 0.025);
/** \brief Reference elevation (m) for the elevation modifier: the elevation that the weather
 * temperatures refer to. The default (any value at or below -9000) means automatic: the mean of the
 * landscape's land cells in the elevation raster, salt water excluded. For a 10 km window this is a
 * close stand-in for the ERA5-Land grid-cell orography behind its weather file; neither the weather
 * file nor the polyref carries an elevation. An explicit value (e.g. 40, the Odum station used
 * before 2026-11-11) overrides it. With the fixed 40 m nearly every cell of a Danish lowland
 * landscape had M_elev > 1, a small hidden bonus that offset other limitations. */
static CfgFloat cfg_veg_mod_h_ref("VEG_MOD_H_REF", CFG_CUSTOM, -9999.0);
/** \brief VEG_MOD_H_REF values at or below this mean "automatic". */
static const double c_veg_mod_h_ref_auto = -9000.0;
static CfgFloat cfg_veg_mod_elev_min("VEG_MOD_ELEV_MIN", CFG_CUSTOM, 0.5);
static CfgFloat cfg_veg_mod_elev_max("VEG_MOD_ELEV_MAX", CFG_CUSTOM, 1.3);

// ---- Soil pH (M_pH)
/** \brief Aluminium toxicity threshold, Abedi et al. (2013). Reported as CaCl2 pH, which runs
 * 0.5-0.8 units below water-measured pH: the input data must use the same convention or the
 * effect of Al toxicity at low pH will be underestimated. */
static CfgFloat cfg_veg_mod_ph_min("VEG_MOD_PH_MIN", CFG_CUSTOM, 3.5);
/** \brief Lower and upper bounds of the pH optimum, Vogel et al. (2019) boundary-line analysis
 * (optimum 5.3-7.2, lower bound rounded down conservatively). */
static CfgFloat cfg_veg_mod_ph_lo("VEG_MOD_PH_LO", CFG_CUSTOM, 5.0);
static CfgFloat cfg_veg_mod_ph_hi("VEG_MOD_PH_HI", CFG_CUSTOM, 7.2);
/** \brief Structural upper bound. Rarely activated: Danish topsoils run pH 3.8-7.6
 * (Balstrom et al. 2013), so values near 9.0 are highly atypical of the rooting zone. */
static CfgFloat cfg_veg_mod_ph_max("VEG_MOD_PH_MAX", CFG_CUSTOM, 9.0);

/** \brief Default soil pH per ALMaSS soil type (0-14), used until a measured pH layer is
 * available. Values are indicative topsoil pH for Danish cultivated land, which spans
 * roughly 3.8-7.6 with a mean of 6.1 (Balstrom et al. 2013): coarse sandy soils in western
 * Jutland are the most acid, while the carbonate-rich eastern islands carry the heavier
 * textures and higher pH. Organic and peat soils are set lower to reflect their acidity.
 * Soil type 0 is the water sentinel and is never used for growth.
 * NOTE this is a texture-based proxy, not a measurement; replacing it with a real pH raster
 * is the intended next step and requires no change to callers of GetSoilPH(). */
static CfgArray_Double cfg_veg_mod_soil_ph("VEG_MOD_SOIL_PH", CFG_CUSTOM, 15, std::vector<double> {
	6.1,  //  0 Water (sentinel, unused)
	5.4,  //  1 Sand
	5.6,  //  2 Loamy sand
	5.9,  //  3 Sandy loam
	6.2,  //  4 Sandy clay loam
	6.3,  //  5 Silt loam
	6.4,  //  6 Silty clay loam
	6.5,  //  7 Clay loam
	6.4,  //  8 Loam
	6.4,  //  9 Silt
	6.5,  // 10 Sandy clay
	6.6,  // 11 Silty clay
	6.7,  // 12 Clay
	6.7,  // 13 Heavy clay
	4.8   // 14 Organic & peat
});

// ---- Shade (M_shade)
/** \brief Provisional structural shade response. Published yield ratios are not direct calibration of this exponent. */
static CfgFloat cfg_veg_mod_gamma_shade("VEG_MOD_GAMMA_SHADE", CFG_CUSTOM, 0.4);
/** \brief Maximum distance (m) over which a shading element casts shade. Beyond this the
 * shade fraction is zero. */
static CfgFloat cfg_veg_mod_shade_range("VEG_MOD_SHADE_RANGE", CFG_CUSTOM, 30.0);
/** \brief Shade cast at the foot of a shading element, i.e. the maximum sigma. Falls linearly
 * to zero at the shading range. */
static CfgFloat cfg_veg_mod_shade_max("VEG_MOD_SHADE_MAX", CFG_CUSTOM, 0.5);
/** \brief Ratio of shading distance to the height of the shading element. A hedge of height h
 * shades out to h * this value, capped by the shading range. Roughly the shadow length at the
 * mean growing-season solar elevation at Danish latitudes. */
static CfgFloat cfg_veg_mod_shade_h_ratio("VEG_MOD_SHADE_H_RATIO", CFG_CUSTOM, 2.0);

//---------------------------------------------------------------------------

/** \brief Typical mature canopy height (m) of a shading landscape element type, or 0 for types
 * that cast no external shade.
 *
 * Woody vegetation and tall linear features only: the self-shading of a herbaceous canopy is
 * already represented by the Beer-Lambert light interception of the base model.
 *
 * Heights are taken from the element type rather than from the element's current
 * m_veg_height, for two reasons. First, the shade map is built at startup, when vegetation
 * heights are still zero, so reading them would yield an empty map. Second, ALMaSS does not
 * grow woody elements on the crop growth curves, so their m_veg_height is not a reliable
 * canopy height in any case. These are structural constants of the landscape, which is also
 * why the resulting map can be static. */
static double ShadingElementHeight(TTypesOfLandscapeElement type) {
    const auto heights = cfg_shade_heights.value();
    switch (type) {
    case tole_Hedges: return heights[0];
    case tole_Scrub: return heights[1];
    case tole_YoungForest: case tole_FarmYoungForest: case tole_OFarmYoungForest: return heights[2];
    case tole_RiversideTrees: case tole_IndividualTree: return heights[3];
    case tole_DeciduousForest: case tole_MixedForest: case tole_ConiferousForest:
    case tole_FarmForest: case tole_OFarmForest: case tole_Copse: return heights[4];
    default: return 0.0;
    }
}

bool VegetationModifiers::IsCropElement(TTypesOfLandscapeElement type) {
    switch (type) {
    case tole_Field: case tole_UnsprayedFieldMargin: case tole_FlowerStripWithRotation:
    case tole_PermPasture: case tole_PermPastureLowYield: case tole_PermPastureTussocky:
    case tole_PermPastureTussockyWet: case tole_PermPasturePigs: case tole_OPermPasturePigs:
    case tole_OPermPasture: case tole_OPermPastureLowYield:
    case tole_Orchard: case tole_OOrchard: case tole_OrchardBand: case tole_Vineyard:
    case tole_BushFruit: case tole_OBushFruit: case tole_OliveGrove: case tole_RiceField:
    case tole_AlmondPlantation: case tole_WalnutPlantation: case tole_FlowersPerm:
    case tole_AsparagusPerm: case tole_OAsparagusPerm: case tole_MushroomPerm:
    case tole_OtherPermCrop: case tole_EnergyCrop: case tole_OEnergyCrop:
    case tole_ChristmasTrees: case tole_OChristmasTrees: case tole_WoodyEnergyCrop:
    case tole_PlantNursery: case tole_GreenFallow: case tole_FarmFeedingGround:
        return true;
    default: return false;
    }
}

VegetationModifiers::VegetationModifiers(Landscape* landscape)
    : m_landscape(landscape), m_enabled(cfg_veg_modifiers_on.value()),
      m_combination(static_cast<TTypesOfModifierCombination>(cfg_veg_modifier_combination.value())),
      m_crop_mask(cfg_crop_mask.value()), m_noncrop_mask(cfg_noncrop_mask.value()),
      m_h_ref(cfg_veg_mod_h_ref.value()) {
    if (!m_enabled) return; // No new validation or random draws for legacy runs.
    ValidateConfiguration();
    InitReferenceElevation();
    std::istringstream entries(cfg_veg_overrides.value());
    std::string entry;
    while (std::getline(entries, entry, ',')) {
        std::istringstream pair(entry);
        int veg, mask; char colon;
        if (!(pair >> veg >> colon >> mask) || colon != ':' || veg < 0 || veg >= tov_Undefined
            || mask < 0 || mask > All || !(pair >> std::ws).eof() || !m_overrides.emplace(veg,mask).second)
            throw std::invalid_argument("VEG_MOD_VEGETATION_OVERRIDES requires unique vegetation-enum:mask pairs");
    }
    // std::cout << "Vegetation modifiers: crop mask=" << m_crop_mask << ", non-crop mask="
    //     << m_noncrop_mask << ", combination=" << int(m_combination)
    //     << ", static 1 m shade proxy; pH is a texture proxy" << std::endl;
}

void VegetationModifiers::ValidateConfiguration() {
    auto require = [](bool valid, const char* message) {
        if (!valid) { std::cerr << "Vegetation configuration error: " << message << std::endl; throw std::invalid_argument(message); }
    };
    auto finite = [](double x) { return std::isfinite(x); };
    require(m_crop_mask >= 0 && m_crop_mask <= All && m_noncrop_mask >= 0 && m_noncrop_mask <= All,
        "Vegetation component masks must be between 0 and 63");
    require(m_combination == tomc_Multiplicative || m_combination == tomc_Minimum,
        "VEG_MODIFIER_COMBINATION must be 0 or 1");
    const double lo=cfg_veg_mod_theta_min.value(), crit=cfg_veg_mod_theta_crit.value();
    const double fc=cfg_veg_mod_theta_fc.value(), sat=cfg_veg_mod_theta_sat.value();
    require(finite(lo) && finite(crit) && finite(fc) && finite(sat) && 0 <= lo && lo < crit
        && crit <= fc && fc < sat && sat <= 1, "Vegetation water thresholds require 0 <= min < crit <= fc < sat <= 1");
    require(finite(cfg_veg_mod_k_wet.value()) && cfg_veg_mod_k_wet.value() >= 0,
        "VEG_MOD_K_WET must be finite and non-negative");
    require(finite(cfg_veg_mod_mw_min_wet.value()) && cfg_veg_mod_mw_min_wet.value() >= 0
        && cfg_veg_mod_mw_min_wet.value() <= 1, "VEG_MOD_MW_MIN_WET must be in [0,1]");
    const double p0=cfg_veg_mod_ph_min.value(), p1=cfg_veg_mod_ph_lo.value();
    const double p2=cfg_veg_mod_ph_hi.value(), p3=cfg_veg_mod_ph_max.value();
    require(finite(p0) && finite(p1) && finite(p2) && finite(p3) && 0 <= p0 && p0 < p1
        && p1 <= p2 && p2 < p3 && p3 <= 14, "Vegetation pH thresholds must be ordered within [0,14]");
    require(cfg_veg_mod_soil_ph.value().size() == 15, "VEG_MOD_SOIL_PH requires 15 values");
    for (double ph : cfg_veg_mod_soil_ph.value()) require(finite(ph) && ph>=0 && ph<=14, "Invalid soil pH proxy");
    for (double v : {cfg_veg_mod_k_s.value(), cfg_veg_mod_k_a.value()})
        require(finite(v) && v>=0 && v<=1, "Slope/aspect penalties must be in [0,1]");
    require(finite(cfg_veg_mod_s_ref.value()) && cfg_veg_mod_s_ref.value()>0 && cfg_veg_mod_s_ref.value()<=90,
        "VEG_MOD_S_REF must be in (0,90]");
    require(finite(cfg_veg_mod_aspect_ref.value()) && cfg_veg_mod_aspect_ref.value()>=0
        && cfg_veg_mod_aspect_ref.value()<360, "VEG_MOD_ASPECT_REF must be in [0,360)");
    require(finite(cfg_veg_mod_h_ref.value()), "Invalid reference elevation");
    for (double v : {cfg_veg_mod_beta_elev.value(), cfg_veg_mod_lapse_rate.value()})
        require(finite(v) && v>=0, "Elevation sensitivities must be finite and non-negative");
    require(finite(cfg_veg_mod_elev_min.value()) && finite(cfg_veg_mod_elev_max.value())
        && cfg_veg_mod_elev_min.value()>=0 && cfg_veg_mod_elev_min.value()<=1
        && cfg_veg_mod_elev_max.value()>=1, "Elevation bounds must enclose 1 and be non-negative");
    require(finite(cfg_veg_mod_gamma_shade.value()) && cfg_veg_mod_gamma_shade.value()>0,
        "VEG_MOD_GAMMA_SHADE must be finite and positive");
    require(finite(cfg_veg_mod_shade_max.value()) && cfg_veg_mod_shade_max.value()>=0
        && cfg_veg_mod_shade_max.value()<=1, "VEG_MOD_SHADE_MAX must be in [0,1]");
    require(finite(cfg_veg_mod_shade_range.value()) && cfg_veg_mod_shade_range.value()>=0
        && cfg_veg_mod_shade_range.value()<=1000, "VEG_MOD_SHADE_RANGE must be in [0,1000] metres");
    require(finite(cfg_veg_mod_shade_h_ratio.value()) && cfg_veg_mod_shade_h_ratio.value()>=0,
        "VEG_MOD_SHADE_H_RATIO must be finite and non-negative");
    require(cfg_shade_heights.value().size()==5, "VEG_MOD_SHADE_HEIGHTS requires five values");
    for (double h : cfg_shade_heights.value()) require(finite(h) && h>=0 && h<=200, "Shade heights must be in [0,200] metres");
}

/** Resolve the reference elevation. An explicit VEG_MOD_H_REF is used as given. Otherwise (the
 * default) it is the mean elevation of the landscape's 10 m land cells: cells whose polygon is salt
 * water are skipped, because ERA5-Land temperatures describe the land part of a grid cell, and
 * non-finite (no-data) values are skipped. Without an elevation raster the elevation component is
 * never evaluated, so the value does not matter. */
void VegetationModifiers::InitReferenceElevation() {
    m_h_ref = cfg_veg_mod_h_ref.value();
    if (m_h_ref > c_veg_mod_h_ref_auto) {
        // std::cout << "Vegetation modifiers: reference elevation " << m_h_ref << " m (VEG_MOD_H_REF)" << std::endl;
        return;
    }
    m_h_ref = 0.0;
    if (!m_landscape || !m_landscape->SupplyElevationAvailable()) return;
    const int w = m_landscape->SupplySimAreaWidth(), h = m_landscape->SupplySimAreaHeight();
    double sum = 0.0;
    long cells = 0, sea = 0;
    for (int y = 0; y < h; y += 10) for (int x = 0; x < w; x += 10) {
        const double elevation = m_landscape->SupplyElevation(x, y);
        if (!std::isfinite(elevation)) continue;
        const int poly = m_landscape->SupplyPolyRefIndex(x, y);
        if (poly >= 0 && m_landscape->SupplyElementTypeFromVector(poly) == tole_Saltwater) { ++sea; continue; }
        sum += elevation; ++cells;
    }
    if (cells > 0) m_h_ref = sum / cells;
    // std::cout << "Vegetation modifiers: reference elevation " << m_h_ref << " m, mean of " << cells
    //     << " land cells of the elevation raster (" << sea << " salt-water cells skipped)" << std::endl;
}

int VegetationModifiers::GetComponentMask(int poly) const {
    if (!m_enabled || !m_landscape || poly < 0 || poly >= int(m_landscape->SupplyNumberOfPolygons())) return 0;
    const int veg = int(m_landscape->SupplyVegTypeVector(poly));
    const auto override = m_overrides.find(veg);
    if (override != m_overrides.end()) return override->second;
    if (veg == tov_None || veg == tov_NoGrowth) return 0;
    return IsCropElement(m_landscape->SupplyElementTypeFromVector(poly)) ? m_crop_mask : m_noncrop_mask;
}

bool VegetationModifiers::AppliesTo(int poly) const { return GetComponentMask(poly) != 0; }

double VegetationModifiers::ScalePositive(double increment, double modifier) {
    if (!std::isfinite(modifier)) throw std::runtime_error("Non-finite vegetation growth modifier");
    return increment > 0 ? increment * std::clamp(modifier,0.0,1.0) : increment;
}

//---------------------------------------------------------------------------
// Individual modifiers
//---------------------------------------------------------------------------

/**
Piecewise response to volumetric soil water content:
\code
         0                                        if theta <= theta_min
         (theta-theta_min)/(theta_crit-theta_min) if theta_min < theta <= theta_crit
 M_w =   1                                        if theta_crit < theta <= theta_fc
         max(M_w_min_wet, 1-k_wet*(theta-theta_fc)) if theta > theta_fc
\endcode
Note the waterlogging branch is not normalised by a range, so with the default k_wet = 2.0 a
soil at saturation (0.40) retains M_w = 1 - 2.0*0.12 = 0.76, and the M_w_min_wet floor of 0.5
only binds beyond saturation.
*/
VegetationModifiers::WaterThresholds VegetationModifiers::GetWaterThresholds(int poly) const {
	WaterThresholds t{cfg_veg_mod_theta_min.value(), cfg_veg_mod_theta_crit.value(),
		cfg_veg_mod_theta_fc.value(), cfg_veg_mod_theta_sat.value(), cfg_veg_mod_k_wet.value()};
	double lo, fc, sat;
	if (!m_landscape || !m_landscape->SupplySoilWaterLimits(poly, lo, fc, sat)) return t;
	// Keep crit at the same fraction of the available-water range, and the penalty at saturation
	// the same, as the configured single-soil thresholds give.
	const double crit_fraction = (t.crit - t.min) / (t.fc - t.min);
	const double k_wet = t.k_wet * (t.sat - t.fc) / (sat - fc);
	return {lo, lo + crit_fraction * (fc - lo), fc, sat, k_wet};
}

double VegetationModifiers::GetWaterModifier(double a_theta) const {
	return GetWaterModifier(a_theta, GetWaterThresholds(-1));
}

double VegetationModifiers::GetWaterModifier(double a_theta, const WaterThresholds& a_t) const {
	const double th_min = a_t.min;
	const double th_crit = a_t.crit;
	const double th_fc = a_t.fc;

	if (a_theta <= th_min) return 0.0;
	if (a_theta <= th_crit) {
		const double range = th_crit - th_min;
		if (range <= 0.0) return 1.0; // degenerate configuration, do not divide by zero
		return (a_theta - th_min) / range;
	}
	if (a_theta <= th_fc) return 1.0;
	const double wet = 1.0 - a_t.k_wet * (a_theta - th_fc);
	// The same floor applies on both sides of nominal saturation.
	return std::max(cfg_veg_mod_mw_min_wet.value(), wet);
}

double VegetationModifiers::GetTwoLayerWaterModifier(double surface_theta, double plant_available_theta) const {
	return GetTwoLayerWaterModifier(surface_theta, plant_available_theta, GetWaterThresholds(-1));
}

double VegetationModifiers::GetTwoLayerWaterModifier(double surface_theta, double plant_available_theta,
	const WaterThresholds& a_t) const {
	const double th_min = a_t.min;
	const double th_crit = a_t.crit;
	const double th_fc = a_t.fc;
	const double dry = plant_available_theta <= th_min ? 0.0
		: th_crit <= th_min ? 1.0
		: std::clamp((plant_available_theta - th_min) / (th_crit - th_min), 0.0, 1.0);
	const double wet = surface_theta <= th_fc ? 1.0
		: std::max(cfg_veg_mod_mw_min_wet.value(),
			1.0 - a_t.k_wet * (surface_theta - th_fc));
	return dry * wet;
}

/** M_slope = 1 - k_s * (S / S_ref). Steep slopes shed runoff and carry shallower soils,
 * reducing effective rooting volume independently of water availability. */
double VegetationModifiers::GetSlopeModifier(double a_slope_deg) const {
	if (a_slope_deg <= 0.0) return 1.0;
	const double s_ref = cfg_veg_mod_s_ref.value();
	if (s_ref <= 0.0) return 1.0;
	const double m = 1.0 - cfg_veg_mod_k_s.value() * (a_slope_deg / s_ref);
	return std::clamp(m, 0.0, 1.0);
}

/** M_aspect = 1 - k_a * cos(|aspect - 202.5|) * sin(S), after the heat-load index of
 * McCune & Keon (2002). The effect is zero on flat ground and maximal on steep SW-facing
 * slopes. */
double VegetationModifiers::GetAspectModifier(double a_aspect_deg, double a_slope_deg) const {
	if (a_slope_deg <= 0.0) return 1.0;
	const double deg2rad = 3.14159265358979323846 / 180.0;
	const double folded = std::fabs(a_aspect_deg - cfg_veg_mod_aspect_ref.value());
	const double m = 1.0 - cfg_veg_mod_k_a.value()
		* std::cos(folded * deg2rad) * std::sin(a_slope_deg * deg2rad);
	return std::clamp(m, 0.0, 1.0);
}

/** M_elev = 1 + beta_elev * dT, with dT = -lapse_rate * (H - H_ref), capped at [0.5, 1.3].
 * Relevant where one weather station drives a landscape with meaningful altitude variation.
 * The effect is small in Danish landscapes: 500 m of relief gives only ~8%. */
double VegetationModifiers::GetElevationModifier(double a_elevation_m) const {
	const double dT = -cfg_veg_mod_lapse_rate.value() * (a_elevation_m - m_h_ref);
	const double m = 1.0 + cfg_veg_mod_beta_elev.value() * dT;
	return std::clamp(m, cfg_veg_mod_elev_min.value(), cfg_veg_mod_elev_max.value());
}

double VegetationModifiers::GetTopoModifier(double a_slope_deg, double a_aspect_deg,
	double a_elevation_m) const {
	return GetSlopeModifier(a_slope_deg)
		* GetAspectModifier(a_aspect_deg, a_slope_deg)
		* GetElevationModifier(a_elevation_m);
}

/**
Trapezoidal response to soil pH:
\code
          0                                    if pH <= pH_min (3.5)
          (pH-pH_min)/(pH_lo-pH_min)           if pH_min < pH <= pH_lo (5.0)
 M_pH =   1                                    if pH_lo < pH <= pH_hi (7.2)
          1-(pH-pH_hi)/(pH_max-pH_hi)          if pH_hi < pH < pH_max (9.0)
          0                                    if pH >= pH_max
\endcode
Below pH_min aluminium solubility rises sharply and root survival collapses (Abedi et al. 2013).
*/
double VegetationModifiers::GetPHModifier(double a_ph) const {
	const double ph_min = cfg_veg_mod_ph_min.value();
	const double ph_lo = cfg_veg_mod_ph_lo.value();
	const double ph_hi = cfg_veg_mod_ph_hi.value();
	const double ph_max = cfg_veg_mod_ph_max.value();
	if (a_ph <= ph_min) return 0.0;
	if (a_ph <= ph_lo) {
		const double range = ph_lo - ph_min;
		if (range <= 0.0) return 1.0;
		return (a_ph - ph_min) / range;
	}
	if (a_ph <= ph_hi) return 1.0;
	if (a_ph < ph_max) {
		const double range = ph_max - ph_hi;
		if (range <= 0.0) return 0.0;
		return 1.0 - (a_ph - ph_hi) / range;
	}
	return 0.0;
}

/** M_shade = (1 - sigma)^gamma_shade, applied identically to leaf area and height. */
double VegetationModifiers::GetShadeModifier(double a_sigma) const {
	if (a_sigma <= 0.0) return 1.0;
	const double s = std::clamp(a_sigma, 0.0, 1.0);
	if (s >= 1.0) return 0.0;
	return std::pow(1.0 - s, cfg_veg_mod_gamma_shade.value());
}

//---------------------------------------------------------------------------
// Inputs
//---------------------------------------------------------------------------

/**
Fills the per-polygon soil pH table from the per-soil-type defaults. This mirrors the way the
soil water retention curve parameters are expanded per polygon from soil type, and is the seam
at which a measured pH layer would be substituted.
*/
void VegetationModifiers::InitSoilPH() {
	if (!m_enabled) return;
	const std::vector<double>& ph = cfg_veg_mod_soil_ph.value();
	const int npolys = (int)m_landscape->SupplyNumberOfPolygons();
	m_soil_ph.resize(npolys);
	for (int i = 0; i < npolys; ++i) {
		int st = m_landscape->SupplySoilTypeVector(i);
		if (st < 0 || st > 14) st = 0;
		m_soil_ph[i] = ph[st];
	}
}

double VegetationModifiers::GetSoilPH(int a_poly) const {
	if (a_poly < 0 || a_poly >= static_cast<int>(m_soil_ph.size()))
		return cfg_veg_mod_soil_ph.value()[0];
	return m_soil_ph[a_poly];
}

// Rebuild cached geometry using bounded-memory 100 m tiles with a shade-range halo.
// Source/receptor locations are centres of 1 m pixels. No toroidal edge wrap is used.
void VegetationModifiers::InitShadeMap() {
    m_samples.clear(); m_shade_map.clear();
    if (!m_enabled || !m_landscape) return;
    const int w=m_landscape->SupplySimAreaWidth(), h=m_landscape->SupplySimAreaHeight();
    const int cw=(w+9)/10, ch=(h+9)/10;
    const int np=int(m_landscape->SupplyNumberOfPolygons());
    m_samples.resize(np);
    m_shade_map.assign(static_cast<size_t>(cw)*ch,0);
    std::vector<double> heights(np);
    for (int p=0;p<np;++p) heights[p]=ShadingElementHeight(m_landscape->SupplyElementTypeFromVector(p));
    std::vector<double> reaches;
    for (double height: heights) {
        double r=std::min(cfg_veg_mod_shade_range.value(),height*cfg_veg_mod_shade_h_ratio.value());
        if (r>0 && std::find(reaches.begin(),reaches.end(),r)==reaches.end()) reaches.push_back(r);
    }
    const int halo=reaches.empty()?0:int(std::ceil(*std::max_element(reaches.begin(),reaches.end())));
    size_t sample_count=0;
    for (int ty=0;ty<h;ty+=100) for (int tx=0;tx<w;tx+=100) {
        const int tw=std::min(100,w-tx), th=std::min(100,h-ty);
        const int x0=std::max(0,tx-halo), y0=std::max(0,ty-halo);
        const int x1=std::min(w,tx+tw+halo), y1=std::min(h,ty+th+halo);
        const int ew=x1-x0, eh=y1-y0;
        std::vector<int> polys(static_cast<size_t>(ew)*eh);
        for(int y=y0;y<y1;++y) for(int x=x0;x<x1;++x)
            polys[static_cast<size_t>(y-y0)*ew+x-x0]=m_landscape->SupplyPolyRefIndex(x,y);
        std::vector<float> shade(static_cast<size_t>(tw)*th,0);
        for(double reach: reaches) {
            std::vector<double> dist(static_cast<size_t>(ew)*eh,1e20);
            bool any=false;
            for(size_t i=0;i<polys.size();++i) {
                const int p=polys[i];
                if(p>=0 && p<np && heights[p]>0 &&
                    std::min(cfg_veg_mod_shade_range.value(),heights[p]*cfg_veg_mod_shade_h_ratio.value())==reach) {
                    dist[i]=0; any=true;
                }
            }
            if(!any) continue;
            vegetation_shade::DistanceGrid(dist,ew,eh);
            for(int y=0;y<th;++y) for(int x=0;x<tw;++x) {
                const double d=std::sqrt(dist[static_cast<size_t>(ty+y-y0)*ew+tx+x-x0]);
                const float sigma=static_cast<float>(cfg_veg_mod_shade_max.value()*std::max(0.0,1.0-d/reach));
                auto& target=shade[static_cast<size_t>(y)*tw+x];
                target=std::max(target,sigma);
            }
        }
        // Preserve the shade distribution, not merely mean sigma, within each
        // polygon/coarse-cell intersection. Thus both combination rules are exact
        // for the represented 1 m inputs, including the cap at one.
        for(int cy=0;cy<th;cy+=10) for(int cx=0;cx<tw;cx+=10) {
            std::map<std::pair<int,float>,unsigned> counts;
            double sigma_sum=0; int pixels=0;
            for(int y=cy;y<std::min(cy+10,th);++y) for(int x=cx;x<std::min(cx+10,tw);++x) {
                const int p=polys[static_cast<size_t>(ty+y-y0)*ew+tx+x-x0];
                const float sigma=shade[static_cast<size_t>(y)*tw+x];
                sigma_sum+=sigma; ++pixels;
                if(p>=0 && p<np) ++counts[{p,static_cast<float>(GetShadeModifier(sigma))}];
            }
            m_shade_map[static_cast<size_t>((ty+cy)/10)*cw+(tx+cx)/10]=static_cast<float>(sigma_sum/pixels);
            for(const auto& entry: counts) {
                m_samples[entry.first.first].push_back({tx+cx,ty+cy,entry.second,entry.first.second});
                ++sample_count;
            }
        }
    }
    // std::cout << "Vegetation geometry: " << sample_count << " response samples, "
    //     << sample_count*sizeof(Sample) << " sample bytes; water/terrain on existing 10 m inputs" << std::endl;
}

double VegetationModifiers::GetShadeFraction(int x, int y) const {
    if (!m_landscape || m_shade_map.empty() || x<0 || y<0 || x>=m_landscape->SupplySimAreaWidth()
        || y>=m_landscape->SupplySimAreaHeight()) return 0;
    return m_shade_map[static_cast<size_t>(y/10)*((m_landscape->SupplySimAreaWidth()+9)/10)+x/10];
}

double VegetationModifiers::Combine(double w, double topo, double ph, double shade) const {
    if (m_combination==tomc_Minimum) return std::min(std::min(w,topo),std::min(ph,shade));
    return w*topo*ph*shade;
}

double VegetationModifiers::LocalModifier(int x, int y, int poly, int mask, double shade) const {
    double water=1, topo=1;
    const bool raster_cell=x/10<m_landscape->SupplyRaster10Width() && y/10<m_landscape->SupplyRaster10Height();
    if ((mask&Water) && raster_cell && m_landscape->SupplySoilThetaAvailable()) {
        const double theta=m_landscape->SupplySoilTheta(x,y);
        if(std::isfinite(theta) && theta>=0) {
            const WaterThresholds thresholds=GetWaterThresholds(poly);
            if (m_landscape->SupplyRootZoneThetaAvailable()) {
                const double available=m_landscape->SupplyPlantAvailableTheta(x,y);
                if(std::isfinite(available) && available>=0)
                    water=GetTwoLayerWaterModifier(theta,available,thresholds);
            } else water=GetWaterModifier(theta,thresholds);
			// Irrigation is represented deliberately simply: it removes only the dry-side
			// response. A saturated irrigated field still retains the waterlogging penalty.
			if (m_landscape->SupplyIrrigationActive(poly))
				water=theta<=thresholds.fc?1.0:GetWaterModifier(theta,thresholds);
        }
    }
    if(raster_cell) {
        const double slope=m_landscape->SupplySlope(x,y), aspect=m_landscape->SupplyAspect(x,y);
        if(std::isfinite(slope) && slope>=0 && slope<=90) {
            if(mask&Slope) topo*=GetSlopeModifier(slope);
            if((mask&Aspect) && std::isfinite(aspect) && aspect>=0 && aspect<=360)
                topo*=GetAspectModifier(aspect,slope);
        }
        if((mask&Elevation) && m_landscape->SupplyElevationAvailable()) {
            const double elevation=m_landscape->SupplyElevation(x,y);
            if(std::isfinite(elevation)) topo*=GetElevationModifier(elevation);
        }
    }
    const double ph=(mask&PH)?GetPHModifier(GetSoilPH(poly)):1;
    return std::clamp(Combine(water,topo,ph,(mask&Shade)?shade:1),0.0,1.0);
}

double VegetationModifiers::GetTotalModifier(int x, int y, int poly) const {
    const int mask=GetComponentMask(poly);
    if(!mask) return 1;
    if(x<0 || y<0 || x>=m_landscape->SupplySimAreaWidth() || y>=m_landscape->SupplySimAreaHeight()) return 1;
    return LocalModifier(x,y,poly,mask,GetShadeModifier(GetShadeFraction(x,y)));
}

double VegetationModifiers::GetElementModifier(int poly) const {
    const int mask=GetComponentMask(poly);
    if(!mask) return 1;
    if(poly>=int(m_samples.size())) throw std::logic_error("Vegetation geometry has not been initialised");
    double total=0, count=0;
    for(const auto& sample:m_samples[poly]) {
        total+=sample.count*LocalModifier(sample.x,sample.y,poly,mask,sample.shade);
        count+=sample.count;
    }
    return count>0?total/count:1;
}
