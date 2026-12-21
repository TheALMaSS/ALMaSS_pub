// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#pragma once
//
// pesticide.h
//
// Shared header of the ALMaSS pesticide subsystem:
//   1. namespace Pesticide -- the fate-engine enums (Queues / Layers / DriftVectorType) and the
//      crop -> drift-vector choice. The engine itself is the class PesticideEngineCPU
//      (PesticideEngineCPU.h), owned by Landscape.
//   2. Pesticide output classes (PesticideOutput / PesticideTable / PesticideMap) + grid macros.
//   3. Config-knob externs (the CFG_* / cfg_* / l_pest_* objects defined in pesticide.cpp).
//
// pesticide_types.h (PesticideKey / PesticideType / CropTypeForPesticideApplication) is a separate,
// unrelated header and is NOT merged here.
//

#include "Configurator.h"
#include "LandscapeFarmingEnums.h"

#include <vector>
#include <ostream>
#include <fstream>
#include <cstdint>

class Landscape;
extern Landscape* g_landscape_ptr;
class Weather;
extern Weather* g_weather;
class RasterMap;
class LE;

// ================================================================================================
// 1. Pesticide fate engine enums (the engine is PesticideEngineCPU, see PesticideEngineCPU.h)
// ================================================================================================
namespace Pesticide
{
#define PESTICIDE_LIST(V) \
	V(Soil)               \
	V(SeedCoating)        \
	V(InPlant)            \
	V(OnPlant)            \
	V(Pollen)             \
	V(Nectar)             \
	V(Overspray)

	struct Queues {
		enum Id {
			Spray,
			SeedCoating,
			Granular,
			Count
		};
	};

	struct Layers {
		enum Id {
#define PESTICIDE_ITEM(EnumId) EnumId,
			PESTICIDE_LIST(PESTICIDE_ITEM)
#undef PESTICIDE_ITEM
			Count
		};
	};

	struct DriftVectorType {
		enum Id {
			RautmannField,
			RautmannOrchardEarly,
			RautmannOrchardLate,
			RautmannVineyardEarly,
			RautmannVineyardLate,
			DustDriftGranules,
			DustDriftSeedCoatingMaize,
			DustDriftSeedCoatingRape,
			DustDriftSeedCoatingCereals,
			Count
		};
	};

	// (ELENA) Comment: careful. The get function crashes if the toc is not listed in the toc enum.
	DriftVectorType::Id GetPesticideDriftVector(const TTypesOfCrops toc);
}

// ================================================================================================
// 2. Pesticide output classes (map/table recording) + grid-size macros
// ================================================================================================
#define PEST_GRIDSIZE_POW2 0
#define PEST_GRIDSIZE      1
#define PEST_GRIDAREA      1  // i.e. PEST_GRIDSIZE^2

class PesticideOutput {
  public:
    PesticideOutput(int a_startyear, int a_noyears, int a_cellsize, Landscape* a_landscape, RasterMap* a_land);
    ~PesticideOutput()
    {
    }
    virtual void Spray(LE* /* a_element_sprayed */, TTypesOfPesticideCategory /* a_type */)
    {
    }

  protected:
    /** \brief insecticide map/table data */
    std::vector<double>* m_pmap_insecticides;
    /** \brief herbicide map/table data */
    std::vector<double>* m_pmap_fungicides;
    /** \brief fungicide map/table data */
    std::vector<double>* m_pmap_herbicides;
    /** \brief first simultion year to record */
    int m_startyear;
    /** \brief last year of data to record */
    int m_endyear;
    /** \brief the size of the cell for pesticide data in m */
    int m_cellsize;
    /** \brief based on cellsize the width of the map */
    int m_pmap_width;
    /** \brief  based on cellsize the height of the map */
    int m_pmap_height;
    /** \brief pointer to the landscape  */
    Landscape* m_OurLandscape;
    /** \brief pointer to the landscape map */
    RasterMap* m_Rastermap;
};

class PesticideTable : public PesticideOutput {
  public:
    PesticideTable(int a_startyear, int a_noyears, int a_cellsize, Landscape* a_landscape, RasterMap* a_land);
    ~PesticideTable()
    {
        m_PTableI->close();
        m_PTableH->close();
        m_PTableF->close();
    }
    virtual void Spray(LE* a_element_sprayed, TTypesOfPesticideCategory a_type);
    virtual void PrintPTable();
    void PrintITable();
    void PrintHTable();
    void PrintFTable();
    void Clear()
    {
        fill(m_pmap_insecticides->begin(), m_pmap_insecticides->end(), 0.0);
        fill(m_pmap_herbicides->begin(), m_pmap_herbicides->end(), 0.0);
        fill(m_pmap_fungicides->begin(), m_pmap_fungicides->end(), 0.0);
    }

  protected:
    std::ofstream* m_PTableI;
    std::ofstream* m_PTableH;
    std::ofstream* m_PTableF;
};

class PesticideMap : public PesticideOutput {
    /**
     * PesticideMap is a class for handling pesticide mapping output. This can be used to sum up pesticide
     * concentrations over time. It works currently for general pesticides split into insecticides, herbicides, and
     * fungicides, but also for the primary test pesticide if one is being used.
     */
  protected:
    /** \brief true if using test pesticide, false for general pesticides */
    bool m_typeofmap;

  public:
    PesticideMap(int a_startyear, int a_noyears, int a_cellsize, Landscape* a_landscape, RasterMap* a_land,
                 bool a_typeofmap);
    ~PesticideMap();
    bool DumpPMap(std::vector<double>* a_map);
    bool DumpPMapI()
    {
        return DumpPMap(m_pmap_insecticides);
    }
    bool DumpPMapH()
    {
        return DumpPMap(m_pmap_herbicides);
    }
    bool DumpPMapF()
    {
        return DumpPMap(m_pmap_fungicides);
    }
    virtual void Spray(LE* a_element_sprayed, TTypesOfPesticideCategory a_type);
};

// ================================================================================================
// 3. Config-knob externs (objects defined in pesticide.cpp)
// ================================================================================================
extern CfgBool l_pest_enable_pesticide_engine;
extern CfgBool cfg_pest_detailed_model;
/** \brief Number of Plant Protection Products (eCAGs) tracked. Single source of truth = the loaded
 * eCAGs JSON (CAGs["ecags"].size()); set once in Landscape's ctor right after loadCAGs(). Replaces the
 * former PEST_NO_OF_PPPS cfg so the count can never disagree with the JSON. */
extern int g_pest_NoPPPs;
extern CfgBool l_pest_enable_rain_washoff;
extern CfgBool l_pest_enable_seed_coating;
extern CfgFloat cfg_pest_transfer_rate_seedcoating_to_plant;
extern CfgFloat cfg_pest_transfer_rate_seedcoating_to_soil;
extern CfgFloat cfg_pest_overspray_rate_to_pollen;
extern CfgFloat cfg_pest_overspray_rate_to_nectar;

extern CfgInt l_map_dump_veg_x;
extern CfgInt l_map_dump_veg_y;

extern CfgFloat l_pest_zero_threshold;

extern CfgFloat l_pest_daily_mort;

extern CfgInt cfg_pest_productapplic_startdate;
extern CfgInt cfg_pest_productapplic_startdate2;
extern CfgInt cfg_pest_productapplic_startdate3;
extern CfgInt cfg_pest_productapplic_period;

extern CfgBool cfg_pest_residue_or_rate;

extern CfgFloat cfg_pest_washoff_alpha;
extern CfgFloat cfg_pest_Ksw_foc;
extern CfgFloat cfg_pest_Ksw_fwater;
extern CfgFloat cfg_pest_Ksw_rho_soil_dry;
extern CfgFloat cfg_pest_Ksw_rho_soil_wet;
extern CfgFloat cfg_pest_kT_eta;
extern CfgFloat cfg_pest_kT_LAI;
extern CfgFloat cfg_pest_kT_LMA;
extern CfgFloat cfg_pest_kT_Wleaf;
