// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#include "../Landscape/ls.h"
#include "Hare_toletov.h"

/**
 * \file Hare_toletov.cpp
 * \brief Landscape-element and crop-type helpers for the hare model.
 *
 * Implements the habitat-suitability, traversability and crop-palatability
 * mappings declared in Hare_toletov.h. These translate ALMaSS landscape/crop
 * types into the hare-relevant properties used during placement and foraging.
 */

/**
 * \brief True if (x,y) is suitable hare habitat for initial placement.
 * \details Excludes open water and land types that hares do not occupy
 * (urban/built, wet, and barren elements). Used when seeding the population.
 * \return false for unsuitable elements, true otherwise.
 */
bool hare_tole_init_friendly(Landscape *m_TheLandscape, int x, int y)
{

	if (m_TheLandscape->SupplyAttIsWater(x, y))
		return false;

	TTypesOfLandscapeElement te = m_TheLandscape->SupplyElementType(x, y);
	
	switch (te)
	{
	// Sort of Urban No Veg
	case tole_Building:
	case tole_Parkland:
	case tole_UrbanPark:
	case tole_BuiltUpWithParkland:
	case tole_AmenityGrass:
	case tole_Carpark:
	case tole_Churchyard:
	case tole_UrbanNoVeg:
	// Wet Landscape 		
	case tole_FishFarm:
	case tole_SwampForest: // new
	case tole_RiceField: // new
	case tole_Copse:
	case tole_MetalledPath:
	// Barren 		
	case tole_Coast:
	case tole_BareRock:
	case tole_Saltpans: // new
	case tole_HeritageSite:
	case tole_SandDune:
		return false;
	}

	return true;
}

bool hare_tole_can_walkacross(Landscape* m_TheLandscape, int x, int y)
{
	TTypesOfLandscapeElement tole = m_TheLandscape->SupplyElementType(x, y);

	if (m_TheLandscape->SupplyAttIsWater(x, y))
		return false;

	switch (tole) {
	case tole_Building:
	case tole_Coast:
	case tole_BareRock:
	case tole_UrbanNoVeg:
	case tole_UrbanPark:
	case tole_SandDune:
		return false;
	}

	return true;
}

/**
 * \brief Fill the per-crop forage palatability table used to weight forage quality.
 * \details All crops default to 1.0 (neutral). Exceptions reflect known dietary
 * preferences/avoidances of the brown hare on farmland (cf. \ref HareRef_Andersen1947 "Andersen 1947"):
 * potatoes are little eaten (0.1), sugar beet is favoured (1.25), and bare/ornamental
 * types (none, plant nursery, tulips) contribute no forage (0.0). Multiplied into
 * GetHareFoodQuality during foraging.
 * \param vp Palatability array, indexed by crop type (TTypesOfCrops), length toc_Foobar.
 * \see THare::Forage, \ref hare_references "References"
 */
void hare_tov_SetVegPalatability(double* vp)
{
	// First fill in default value
	for (int i = 0; i < toc_Foobar; i++)
		vp[i] = 1.0;
	// Now set any special values
	vp[toc_None] = 0.0;
	vp[toc_Potatoes] = 0.1;
	vp[toc_OPotatoes] = 0.1;
	vp[toc_PotatoesIndustry] = 0.1;
	vp[toc_PotatoesSeed] = 0.1;
	vp[toc_PotatoesSpring] = 0.1;
	vp[toc_OPotatoesIndustry] = 0.1;
	vp[toc_OPotatoesSeed] = 0.1;
	vp[toc_OStarchPotato] = 0.1;
	vp[toc_SugarBeet] = 1.25;
	vp[toc_OSugarBeet] = 1.25;
	vp[toc_PlantNursery] = 0.0;
	vp[toc_Tulips] = 0.0;
}
/** Used as an example of seeting userdefine attribute bool for LEs */
bool hare_tole_init_friendly(TTypesOfLandscapeElement a_tole)
{
	switch (a_tole)
	{
		// Sort of Urban No Veg
	case tole_Building:
	case tole_Parkland:
	case tole_UrbanPark:
	case tole_BuiltUpWithParkland:
	case tole_AmenityGrass:
	case tole_Carpark:
	case tole_Churchyard:
	case tole_UrbanNoVeg:
		// Wet Landscape 		
	case tole_Saltwater:
	case tole_River:
	case tole_Pond:
	case tole_RiverBed:
	case tole_Freshwater:
	case tole_Canal:
	case tole_Stream:
	case tole_DrainageDitch:
	case tole_FishFarm:
	case tole_SwampForest: // new
	case tole_RiceField: // new
	case tole_Copse:
	case tole_MetalledPath:
		// Barren 		
	case tole_Coast:
	case tole_BareRock:
	case tole_Saltpans: // new
	case tole_HeritageSite:
	case tole_SandDune:
		return false;
	}
	return true;
}
