// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#ifndef VegetationModifiersH
#define VegetationModifiersH

#include <vector>
#include <map>
#include "LandscapeFarmingEnums.h"

class Landscape;
enum TTypesOfModifierCombination { tomc_Multiplicative = 0, tomc_Minimum, tomc_foobar };

// Structural growth modifiers. Neither thermal time nor biomass is directly scaled.
class VegetationModifiers {
public:
    enum Component { Water=1, Shade=2, Slope=4, Aspect=8, Elevation=16, PH=32, All=63 };
    explicit VegetationModifiers(Landscape* landscape);
    ~VegetationModifiers() = default;
    double GetTotalModifier(int x, int y, int poly) const;
    double GetElementModifier(int poly) const;
    bool AppliesTo(int poly) const;
    int GetComponentMask(int poly) const;
    static bool IsCropElement(TTypesOfLandscapeElement type);
    static double ScalePositive(double increment, double modifier);
    /** Soil-water thresholds (m3/m3) and wet-side slope of the water modifier. */
    struct WaterThresholds { double min, crit, fc, sat, k_wet; };
    /** The configured VEG_MOD_THETA_* thresholds, or, with SOIL_WATER_SOIL_SPECIFIC, the polygon's
     * own soil limits with crit and the wet slope in the same relative position. */
    WaterThresholds GetWaterThresholds(int poly) const;
    double GetWaterModifier(double theta) const;
    double GetWaterModifier(double theta, const WaterThresholds& t) const;
    double GetTwoLayerWaterModifier(double surface_theta, double plant_available_theta) const;
    double GetTwoLayerWaterModifier(double surface_theta, double plant_available_theta,
        const WaterThresholds& t) const;
    double GetTopoModifier(double slope, double aspect, double elevation) const;
    double GetSlopeModifier(double slope) const;
    double GetAspectModifier(double aspect, double slope) const;
    double GetElevationModifier(double elevation) const;
    /** The reference elevation in use (m): VEG_MOD_H_REF, or the landscape's mean land elevation
     * when that is set to automatic (the default). */
    double GetReferenceElevation() const { return m_h_ref; }
    double GetPHModifier(double ph) const;
    double GetShadeModifier(double sigma) const;
    double GetSoilPH(int poly) const;
    // Area mean of the shade proxy within a 10 m cell; diagnostic only.
    double GetShadeFraction(int x, int y) const;
    bool IsEnabled() const { return m_enabled; }
    void InitSoilPH();
    // Rebuild after changes to landscape geometry or woody source types.
    void InitShadeMap();
private:
    void ValidateConfiguration();
    void InitReferenceElevation();
    double Combine(double water, double topo, double ph, double shade) const;
    double LocalModifier(int x, int y, int poly, int mask, double shade) const;
    struct Sample { int x, y; unsigned count; float shade; };
    Landscape* m_landscape;
    bool m_enabled;
    TTypesOfModifierCombination m_combination;
    int m_crop_mask, m_noncrop_mask;
    double m_h_ref;
    std::map<int,int> m_overrides;
    std::vector<double> m_soil_ph;
    std::vector<float> m_shade_map;
    std::vector<std::vector<Sample>> m_samples;
};
#endif
