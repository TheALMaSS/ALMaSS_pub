// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#include "pesticide.h"

#include "ls.h"
#include <vector>

/** \brief Used to turn on or off the PPP functionality of ALMaSS */
CfgBool l_pest_enable_pesticide_engine("PEST_ENABLE_PESTICIDE_ENGINE", CFG_CUSTOM, false);
/** \brief Use detailed pesticide model with all compartments including pollen, nectar, in-plant and seed coating. Otherwise used simpler version only with soil and on-plant compartments. */
CfgBool cfg_pest_detailed_model("PEST_DETAILED_MODEL", CFG_CUSTOM, true);
/** \brief Number of Plant Protection Products (eCAGs) tracked. Set from the eCAGs JSON
 * (CAGs["ecags"].size()) in Landscape's ctor after loadCAGs() -- replaces the former PEST_NO_OF_PPPS cfg. */
int g_pest_NoPPPs = 0;
/** \brief Used to turn on or off the rain washoff from plant canopy to soil */
CfgBool l_pest_enable_rain_washoff("PEST_ENABLE_RAIN_WASHOFF", CFG_CUSTOM, true);
/** \brief Empirical coefficient set to 0.25 mm/day for agricultural crops as default. Used to calculate rain washoff.
 */
CfgFloat cfg_pest_washoff_alpha("PEST_WASHOFF_ALPHA", CFG_CUSTOM, 0.25);
/** \brief Used to turn on or off the seed coating functionality of ALMaSS */
CfgBool l_pest_enable_seed_coating("PEST_ENABLE_SEED_COATING", CFG_CUSTOM, false);
/** \brief Rate of transfer between seed coating and plant */
CfgFloat cfg_pest_transfer_rate_seedcoating_to_plant("PEST_TRANSFER_RATE_SEEDCOATING_TO_PLANTS", CFG_CUSTOM, 0.1);
/** \brief Rate of transfer between seed coating and soil */
CfgFloat cfg_pest_transfer_rate_seedcoating_to_soil("PEST_TRANSFER_RATE_SEEDCOATING_TO_SOIL", CFG_CUSTOM, 0.1);
/** \brief Rate of overspray on pollen */
CfgFloat cfg_pest_overspray_rate_to_pollen("PEST_OVERSPRAY_RATE_TO_POLLEN", CFG_CUSTOM, 0.0000015, 0, 0.0005);
/** \brief Rate of overspray on nectar */
CfgFloat cfg_pest_overspray_rate_to_nectar("PEST_OVERSPRAY_RATE_TO_NECTAR", CFG_CUSTOM, 0.0000001, 0, 0.0005);
/** \brief Volumetric fraction of organic matter in soil used for Ksw calculation (Soil-water partition coefficient) */
CfgFloat cfg_pest_Ksw_foc("PEST_KSW_FOC", CFG_CUSTOM, 0.023);
/** \brief Volumetric fraction of water in soil used for Ksw calculation (Soil-water partition coefficient) */
CfgFloat cfg_pest_Ksw_fwater("PEST_KSW_FWATER", CFG_CUSTOM, 0.35);
/** \brief Density of dry soil used for Ksw calculation (Soil-water partition coefficient) */
CfgFloat cfg_pest_Ksw_rho_soil_dry("PEST_KSW_RHO_SOIL_DRY", CFG_CUSTOM, 1.6);
/** \brief Density of wet soil used for Ksw calculation (Soil-water partition coefficient) */
CfgFloat cfg_pest_Ksw_rho_soil_wet("PEST_KSW_RHO_SOIL_WET", CFG_CUSTOM, 1.95);
/** \brief Transpiration coefficient, eta, (in L/(m2 day)) used for kT calculation (transfer from soil to in plant
 * compartment) */
CfgFloat cfg_pest_kT_eta("PEST_KT_ETA", CFG_CUSTOM, 0.0025);
/** \brief Leaf area index value used for kT calculation (transfer from soil to in plant compartment) */
CfgFloat cfg_pest_kT_LAI("PEST_KT_LAI", CFG_CUSTOM, 2.0);
/** \brief Leaf mass (dry) per area (in kg/m2) used for kT calculation (transfer from soil to in plant compartment) */
CfgFloat cfg_pest_kT_LMA("PEST_KT_LMA", CFG_CUSTOM, 0.08);
/** \brief Water content of leaf used for kT calculation (transfer from soil to in plant compartment) */
CfgFloat cfg_pest_kT_Wleaf("PEST_KT_WLEAF", CFG_CUSTOM, 0.8);

/** \brief The threshold for when we consider the pesticide amount negligible (default is 1 microgram per square meter).
 */
CfgFloat l_pest_zero_threshold("PEST_ZERO_THRESHOLD", CFG_CUSTOM, 0.000001);

/** \brief Daily mortality of pesticide with type 1 */
CfgFloat l_pest_daily_mort("PEST_DAILY_MORTALITY", CFG_CUSTOM, 0.25);

/** \brief Start date for applying pesticide the first time */
CfgInt cfg_pest_productapplic_startdate("PEST_PRODUCTAPPLIC_STARTDATE", CFG_CUSTOM, -1);
/** \brief Start date for applying pesticide the second */
CfgInt cfg_pest_productapplic_startdate2("PEST_PRODUCTAPPLIC_STARTDATE_TWO", CFG_CUSTOM, -1);
/** \brief Start date for applying pesticide the third time */
CfgInt cfg_pest_productapplic_startdate3("PEST_PRODUCTAPPLIC_STARTDATE_THREE", CFG_CUSTOM, -1);
/** \brief Period for applying pesticide */
CfgInt cfg_pest_productapplic_period("PEST_PRODUCTAPPLIC_PERIOD", CFG_CUSTOM, 1);

/** \brief Use residue or rate. Used in Vole code. */
CfgBool cfg_pest_residue_or_rate("PEST_RESIDUE_OR_RATE", CFG_CUSTOM, true);

PesticideOutput::PesticideOutput(int a_startyear, int a_noyears, int a_cellsize, Landscape* a_landscape, RasterMap* a_land)
{
	m_startyear = a_startyear;
	m_endyear = a_startyear + a_noyears;
	m_cellsize = a_cellsize;
	m_OurLandscape = a_landscape;
	m_Rastermap = a_land;
	m_pmap_width = m_OurLandscape->SupplySimAreaWidth() / m_cellsize;
	m_pmap_height = m_OurLandscape->SupplySimAreaHeight() / m_cellsize; ;
}

PesticideMap::PesticideMap(int a_startyear, int a_noyears, int a_cellsize, Landscape* a_landscape, RasterMap* a_land, bool a_typeofmap)
	: PesticideOutput(a_startyear, a_noyears, a_cellsize, a_landscape, a_land)
{
	m_typeofmap = a_typeofmap;

	// Need to create the grid to fill. This grid is always used.
	m_pmap_insecticides = new vector<double>;
	m_pmap_insecticides->resize(m_pmap_width*m_pmap_height);
	fill(m_pmap_insecticides->begin(), m_pmap_insecticides->end(), 0);
	ofstream * m_PMap;
	m_PMap = new ofstream("ALMaSS_InsecticideMap.txt", ios::out);
	(*m_PMap) << "Years" << ' ' << a_noyears << ' ' << "Height" << ' ' << m_pmap_height << ' ' << "Width" << ' ' << m_pmap_width << ' ' << endl;
	m_PMap->close();
	// These two grids are used only if we want all three types recoreded.
	if (!m_typeofmap)
	{
		// We need all three in this case
		m_pmap_fungicides = new vector<double>;
		m_pmap_fungicides->resize(m_pmap_width*m_pmap_height);
		fill(m_pmap_fungicides->begin(), m_pmap_fungicides->end(), 0);
		m_PMap = new ofstream("ALMaSS_FungicideMap.txt", ios::out);
		(*m_PMap) << "Years" << ' ' << a_noyears << ' ' << "Height" << ' ' << m_pmap_height << ' ' << "Width" << ' ' << m_pmap_width << ' ' << endl;
		m_PMap->close();
		m_pmap_herbicides = new vector<double>;
		m_pmap_herbicides->resize(m_pmap_width*m_pmap_height);
		fill(m_pmap_herbicides->begin(), m_pmap_herbicides->end(), 0);
		m_PMap = new ofstream("ALMaSS_HerbicideMap.txt", ios::out);
		(*m_PMap) << "Years" << ' ' << a_noyears << ' ' << "Height" << ' ' << m_pmap_height << ' ' << "Width" << ' ' << m_pmap_width << ' ' << endl;
		m_PMap->close();
	}
	else
	{
		m_pmap_fungicides = NULL;
		m_pmap_herbicides = NULL;
	}
}

PesticideMap::~PesticideMap()
{
	delete m_pmap_insecticides;
	if (!m_typeofmap)
	{
		// We need all three in this case
		delete m_pmap_fungicides;
		delete m_pmap_herbicides;

	}
}

bool PesticideMap::DumpPMap(vector<double>* a_map)
{
	string fname;
	if (a_map == m_pmap_insecticides) fname = "ALMaSS_InsecticideMap.txt";
	else if (a_map == m_pmap_fungicides) fname = "ALMaSS_FungicideMap.txt";
	else  fname = "ALMaSS_HerbicideMap.txt";
	{
		ofstream* m_PMap = new ofstream(fname.c_str(), ios::app);
		if (!(*m_PMap).is_open())
		{
			g_msg->Warn(WARN_FILE, "PesticideMap::DumpMap Unable to open file for append: ", fname.c_str());
			exit(1);
		}
		// File is OK, save the map
		(*m_PMap) << "Year " << g_date->GetYear() << "Month " << g_date->GetMonth() << endl;
		for (int y = 0; y < m_pmap_height; y++)
		{
			for (int x = 0; x < m_pmap_width; x++)
			{
				(*m_PMap) << (*a_map)[y * m_pmap_width + x] << ' ';
			}
		}
		(*m_PMap) << endl;
		m_PMap->close();
	}
	fill(a_map->begin(), a_map->end(), 0);
	return true;
}

void PesticideMap::Spray(LE* a_element_sprayed, TTypesOfPesticideCategory a_type)
{
	/**
	* This records a 1 in the map for every m2 where pesticide is applied.
	* This does not record drift.
	*
	* Going through the whole landscape is very slow and unnecessary for small polygons.
	* Since our polygons do not extend beyond the edge of the map
	* ie do not wrap round, then we only need a measure of minx, maxx, miny, maxy.
	* This is set up at the start of the simulation.
	*
	* This method first determines what type of pesticide and selects the correct map to record on.
	*/
	vector<double>* ourmap = m_pmap_insecticides; ;
	if (a_type == fungicide) ourmap = m_pmap_fungicides;
	else if (a_type == herbicide) ourmap = m_pmap_herbicides;
	int l_large_map_index = a_element_sprayed->GetMapIndex();
	int minx = a_element_sprayed->GetMinX();
	int miny = a_element_sprayed->GetMinY();
	int maxx = a_element_sprayed->GetMaxX();
	int maxy = a_element_sprayed->GetMaxY();
	for (int y = miny; y <= maxy; y++) {
		for (int x = minx; x <= maxx; x++) {
			if (m_Rastermap->Get(x, y) == l_large_map_index)
			{
				// Add one m spray value of 1.0 per m
				(*ourmap)[(x / m_cellsize) + (y / m_cellsize) * m_pmap_width]++;
			}
		}
	}
}

PesticideTable::PesticideTable(int a_startyear, int a_noyears, int a_cellsize, Landscape* a_landscape, RasterMap* a_land) 
	: PesticideOutput(a_startyear, a_noyears, a_cellsize, a_landscape, a_land)
{
	// We need all three in this case
	int sz = m_OurLandscape->SupplyLargestPolyNumUsed();
	m_pmap_insecticides = new vector<double>;
	m_pmap_insecticides->resize(sz+1);
	fill(m_pmap_insecticides->begin(), m_pmap_insecticides->end(), 0);
	m_pmap_herbicides = new vector<double>;
	m_pmap_herbicides->resize(sz);
	fill(m_pmap_herbicides->begin(), m_pmap_herbicides->end(), 0);
	m_pmap_fungicides = new vector<double>;
	m_pmap_fungicides->resize(sz);
	fill(m_pmap_fungicides->begin(), m_pmap_fungicides->end(), 0);

	m_PTableI = new ofstream("ALMaSS_InsecticideTable.txt", ios::out);
	(*m_PTableI) << "Years" << ' ' << a_noyears  << endl;
	m_PTableH = new ofstream("ALMaSS_HerbicideTable.txt", ios::out);
	(*m_PTableH) << "Years" << ' ' << a_noyears << endl;
	m_PTableF = new ofstream("ALMaSS_FungicideTable.txt", ios::out);
	(*m_PTableF) << "Years" << ' ' << a_noyears << endl;
}

void PesticideTable::Spray(LE* a_element_sprayed, TTypesOfPesticideCategory a_type)
{
	/**
	* This records a 1 in the polygon ref table for every field where pesticide is applied.
	* This does not record drift.
	*
	* This method first determines what type of pesticide and selects the correct map to record on.
	*/
	int index = a_element_sprayed->GetPoly();
	if (a_type == fungicide) (*m_pmap_fungicides)[index]+=1.0;
	else if (a_type == herbicide) (*m_pmap_herbicides)[index] += 1.0;
	else (*m_pmap_insecticides)[index] += 1.0;
}

void PesticideTable::PrintPTable()
{
	PrintITable();
	PrintHTable();
	PrintFTable();
}

void PesticideTable::PrintITable()
{
	string fname = "ALMaSS_InsecticideTable.txt";
	{
		if (!(*m_PTableI).is_open())
		{
			g_msg->Warn(WARN_FILE, "PesticideTable::TableFile Unable to open file for append: ", fname.c_str());
			exit(1);
		}
		// File is OK, save the table
		(*m_PTableI) << "Year " << g_date->GetYearNumber() << " Month " << g_date->GetMonth() << " Day " << g_date->GetDayInMonth() << endl;
		for (int i = 0; i < m_pmap_insecticides->size(); i++)
		{
			if ((*m_pmap_insecticides)[i] > 0.0)
			{
				(*m_PTableI) << i << '\t' << (*m_pmap_insecticides)[i] << endl;
			}
		}
	}
	fill(m_pmap_insecticides->begin(), m_pmap_insecticides->end(), 0);
}

void PesticideTable::PrintHTable()
{
	string fname = "ALMaSS_HerbicideTable.txt";
	{
		if (!(*m_PTableH).is_open())
		{
			g_msg->Warn(WARN_FILE, "HerbicideTable::TableFile Unable to open file for append: ", fname.c_str());
			exit(1);
		}
		// File is OK, save the table
		(*m_PTableH) << "Year " << g_date->GetYearNumber() << " Month " << g_date->GetMonth() << " Day " << g_date->GetDayInMonth() << endl;
		for (int i = 0; i < m_pmap_herbicides->size(); i++)
		{
			if ((*m_pmap_herbicides)[i] > 0.0)
			{
				(*m_PTableH) << i << '\t' << (*m_pmap_herbicides)[i] << endl;
			}
		}
	}
	fill(m_pmap_herbicides->begin(), m_pmap_herbicides->end(), 0);
}

void PesticideTable::PrintFTable()
{
	string fname = "ALMaSS_FungicideTable.txt";
	{
		if (!(*m_PTableF).is_open())
		{
			g_msg->Warn(WARN_FILE, "FungicideTable::TableFile Unable to open file for append: ", fname.c_str());
			exit(1);
		}
		// File is OK, save the table
		(*m_PTableF) << "Year " << g_date->GetYearNumber() << " Month " << g_date->GetMonth() << " Day " << g_date->GetDayInMonth() << endl;
		for (int i = 0; i < m_pmap_fungicides->size(); i++)
		{
			if ((*m_pmap_fungicides)[i] > 0.0)
			{
				(*m_PTableF) << i << '\t' << (*m_pmap_fungicides)[i] << endl;
			}
		}
	}
	fill(m_pmap_fungicides->begin(), m_pmap_fungicides->end(), 0);
}

// ================================================================================================
// Drift-vector choice per crop. The fate engine itself is PesticideEngineCPU (PesticideEngineCPU.{h,cpp}).
// ================================================================================================
namespace Pesticide {

Pesticide::DriftVectorType::Id GetPesticideDriftVector(const TTypesOfCrops toc) {
  switch (toc) {
  case toc_Maize:
  case toc_MaizeSilage:
  case toc_MaizeSpring:
  case toc_MaizeStrigling: {
    return Pesticide::DriftVectorType::DustDriftSeedCoatingMaize;
  } break;
  case toc_SpringRape:
  case toc_WinterRape:
  case toc_SugarBeet: {
    return Pesticide::DriftVectorType::DustDriftSeedCoatingRape;
  } break;
  case toc_Sorghum:
  case toc_SpringBarley:
  case toc_SpringBarleyCloverGrass:
  case toc_SpringBarleyPeaCloverGrass:
  case toc_SpringBarleySeed:
  case toc_SpringBarleySilage:
  case toc_WinterBarley:
  case toc_WinterWheat:
  case toc_SpringWheat:
  case toc_WinterRye:
  case toc_SpringRye:
  case toc_WinterTriticale:
  case toc_Triticale: {
    return Pesticide::DriftVectorType::DustDriftSeedCoatingCereals;
  } break;
  default: {
      return Pesticide::DriftVectorType::RautmannField;
    //Sys_FatalError("couldn't find a toc to drift vector mapping");
  } break;
  }
  return Pesticide::DriftVectorType::RautmannField;
}

} // namespace Pesticide
