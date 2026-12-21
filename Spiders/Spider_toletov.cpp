// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
/**
 * @file Spider_toletov.cpp
 * @brief Implementation of landscape-to-ecology translation functions for the ALMaSS spider models
 *
 * @details
 * See Spider_toletov.h for full documentation of each function. This file
 * implements: legal-position and lethality checks shared by all spider
 * species, a crop-type refinement function for "chameleon" arable
 * elements, and the two species-specific movemap classifiers
 * (spider_tole_movemap_init_Erigone, spider_tole_movemap_init_Oedothorax)
 * that translate the full TTypesOfLandscapeElement enumeration into
 * SpiderFoodQuality categories.
 *
 * @author Christopher John Topping, Aarhus University
 */

// Last modified by Chris Topping 8th July 2026
#include "../Spiders/Spider_toletov.h"

/** @brief See Spider_toletov.h for full documentation. */
bool spider_tole_egss_position_valid(Landscape* m_OurLandscape, int x, int y)
{
    /* Not on water */
    if (m_OurLandscape->SupplyAttIsWater(x, y))
        return false;

    TTypesOfLandscapeElement ele = m_OurLandscape->SupplyElementType(x, y);

    switch (ele) {
    // Edit this list to add more impossible element types
    case tole_SmallRoad:
    case tole_LargeRoad:
    case tole_Scrub:
    case tole_Track:
    // Suggestions aha 23-07-14
    case tole_Railway:
    case tole_MetalledPath:
    case tole_Pylon:
    case tole_WindTurbine:
    case tole_RefuseSite:
    case tole_Carpark:
    case tole_Airport:
    case tole_Portarea:
    case tole_RiceField: //if not on water?
    case tole_FishFarm: //This isn't on the Landscape::ClassificationWater
    case tole_UrbanNoVeg:
    case tole_SolarPanel:
    case tole_Building:
        return false;
        break;
    
    default:
        return true;
    }

}

/** @brief See Spider_toletov.h for full documentation. */
bool spider_tole_juvenile_maturation_valid(Landscape* m_OurLandscape, int x, int y)
{

    /* Not on water */
    if (m_OurLandscape->SupplyAttIsWater(x, y))
        return false;

    /*
    TTypesOfLandscapeElement ele = m_OurLandscape->SupplyElementType(x, y);
    switch (ele) {
        // Edit this list to add more impossible element types
    case tole_xxxx:
        return false;
    }
    */

    return true;
}

/** @brief See Spider_toletov.h for full documentation. */
bool spider_tole_lethal(Landscape* m_OurLandscape, int x, int y)
{
    /* Not on water */
    if (m_OurLandscape->SupplyAttIsWater(x, y))
        return true;

    return false;
}

/** @brief See Spider_toletov.h for full documentation.
 * Erigone like some open soil. Potatoes are disliked because of mounding, the others because the vegetation is
 * closing over. Other crops have soil between them and when cut bald patches.*/
SpiderFoodQuality spider_toc_index(Landscape * m_OurLandscape, int x, int y)
{
    TTypesOfCrops toc_type = m_OurLandscape->SupplyCropType(x, y);


    switch (toc_type) {
    case toc_Potatoes:
	case toc_OPotatoes:
	case toc_PotatoesIndustry:
	case toc_SetAside:
    case toc_OSetAside:
	case toc_PermanentSetAside:
	case toc_PlantNursery:
        return sfq_Ok;
    default:
        return sfq_Best;
    }
}

/**
 * @brief See Spider_toletov.h for full documentation.
 * @details Habitat quality categorisation for Erigone atra: none-habitat
 * (built/hard/forested elements), poor/ok-habitat (wet/dry grasslands and
 * margins), best-habitat (open semi-natural and perennial vegetation),
 * lethal (open water), chameleon (arable field/margin, refined by
 * spider_toc_index()).
 */
unsigned spider_tole_movemap_init_Erigone(Landscape* m_OurLandscape, int a_x, int a_y)
{
    const TTypesOfLandscapeElement tole = m_OurLandscape->SupplyElementType(a_x, a_y);
    SpiderFoodQuality quality;
    char error_num[20];

    // Erigone
    switch (tole)
    {
        // These are none-habitat
    case tole_IndividualTree:
    case tole_WindTurbine:
    case tole_WoodyEnergyCrop:
    case tole_WoodlandMargin:
    case tole_EnergyCrop:
    case tole_OEnergyCrop:
    case tole_Pylon:
    case tole_RiceField:
    case tole_MetalledPath:
    case tole_Carpark:
    case tole_Airport:
    case tole_Saltpans:
    case tole_Hedges:
    case tole_RiversidePlants:
    case tole_RiversideTrees:
    case tole_DeciduousForest:
    case tole_ChestnutForest:
    case tole_CorkOakForest:
    case tole_EucalyptusForest:
    case tole_HolmOakForest:
    case tole_InvasiveForest:
    case tole_MaritimePineForest:
    case tole_MontadoCorkOak:
    case tole_MontadoHolmOak:
    case tole_MontadoMixed:
    case tole_OtherOakForest:
    case tole_MixedForest:
    case tole_StonePineForest:
    case tole_SwampForest:
    case tole_ConiferousForest:
    case tole_YoungForest:
    case tole_AgroForestrySystem:
    case tole_ForestAisle:
    case tole_ChristmasTrees:
    case tole_OChristmasTrees:
    case tole_AlmondPlantation:
    case tole_WalnutPlantation:
    case tole_AsparagusPerm:
    case tole_OAsparagusPerm:
    case tole_OFarmForest:
    case tole_FarmForest:
    case tole_StoneWall:
    case tole_Fence:
    case tole_FarmFeedingGround:
    case tole_Building:
    case tole_MushroomPerm:
    case tole_Pipeline:
    case tole_Portarea:
    case tole_ActivePit:
    case tole_PitDisused:
    case tole_Scrub:
    case tole_Track:
    case tole_SmallRoad:
    case tole_LargeRoad:
    case tole_BareRock:
    case tole_UrbanNoVeg:
    case tole_SandDune:
    case tole_Copse:
    case tole_OliveGrove:
    case tole_Vineyard:
    case tole_SolarPanel:
    case tole_Coast:
    case tole_DrainageDitch:
    case tole_RefuseSite:
        quality = sfq_None;
        break;

        // These are poor-habitat
    case tole_NaturalGrassWet:
    case tole_PermPastureTussockyWet:
    case tole_NaturalFarmGrass:
    case tole_Churchyard:
    case tole_Saltmarsh:
    case tole_HeritageSite:
    case tole_HedgeBank:
    case tole_BeetleBank:
    case tole_Marsh:
    case tole_PermanentSetaside:
    case tole_NaturalGrassDry:
    case tole_FarmYoungForest:
    case tole_OFarmYoungForest:
    case tole_MownGrassStrip:
    case tole_UnknownGrass:
    case tole_Orchard:
    case tole_OOrchard:
    case tole_RoadsideSlope:
    case tole_OPermPasture:
    case tole_PermPasture:
    case tole_PermPasturePigs:
    case tole_OPermPasturePigs:
    case tole_PermPastureLowYield:
    case tole_OPermPastureLowYield:
    case tole_PermPastureTussocky:
    case tole_FieldBoundary:
    case tole_RoadsideVerge:
    case tole_Railway:
        quality = sfq_Ok;
        break;
        // These are good habitat
    case tole_BushFruit:
    case tole_OrchardBand:
    case tole_OBushFruit:
    case tole_PlantNursery:
    case tole_Vildtager:
    case tole_OtherPermCrop:
    case tole_GreenFallow:
    case tole_FarmBufferZone:
    case tole_FlowerStrip:
    case tole_FlowerStripWithRotation:
    case tole_FlowersPerm:
    case tole_Garden:
    case tole_Heath:
    case tole_AmenityGrass:
    case tole_Parkland:
    case tole_BuiltUpWithParkland:
    case tole_UrbanPark:
    case tole_UrbanVeg:
    case tole_Wasteland:
    case tole_WaterBufferZone:
        quality = sfq_Best;
        break;
        // These are lethal habitats
    case tole_Pond:
    case tole_Canal:
    case tole_Freshwater:
    case tole_FishFarm:
    case tole_River:
    case tole_RiverBed:
    case tole_Saltwater:
    case tole_Stream:
        quality = sfq_Lethal;
        break;
    case tole_Field: // Special case
    case tole_UnsprayedFieldMargin:  // Special case
        quality = sfq_Chameleon;
        break;
    default:
        sprintf(error_num, "%d", tole);
        g_msg->Warn(WARN_FILE,
            "MovementMap::Init(): Unknown landscape element type:",
            error_num);
        exit(1);
    }
    // End spider

    return unsigned(quality);
}

/**
 * @brief See Spider_toletov.h for full documentation.
 * @details Habitat quality categorisation for Oedothorax spp.: same
 * none-habitat and lethal (open water) categories as Erigone, but grass
 * and permanent-pasture elements are rated sfq_Best (rather than
 * poor/ok) and arable fields/margins are fixed at sfq_Ok rather than
 * resolved via spider_toc_index() (no sfq_Chameleon case in this
 * function), reflecting Oedothorax's stronger grass association.
 */
unsigned spider_tole_movemap_init_Oedothorax(Landscape* m_OurLandscape, int a_x, int a_y)
{
    const TTypesOfLandscapeElement tole = m_OurLandscape->SupplyElementType(a_x, a_y);
    SpiderFoodQuality quality;
    char error_num[20];

    // Erigone
    switch (tole)
    {
        // These are none-habitat
    case tole_IndividualTree:
    case tole_WindTurbine:
    case tole_WoodyEnergyCrop:
    case tole_WoodlandMargin:
    case tole_EnergyCrop:
    case tole_OEnergyCrop:
    case tole_Pylon:
    case tole_RiceField:
    case tole_MetalledPath:
    case tole_Carpark:
    case tole_Airport:
    case tole_Saltpans:
    case tole_Hedges:
    case tole_RiversidePlants:
    case tole_RiversideTrees:
    case tole_DeciduousForest:
    case tole_ChestnutForest:
    case tole_CorkOakForest:
    case tole_EucalyptusForest:
    case tole_HolmOakForest:
    case tole_InvasiveForest:
    case tole_MaritimePineForest:
    case tole_MontadoCorkOak:
    case tole_MontadoHolmOak:
    case tole_MontadoMixed:
    case tole_OtherOakForest:
    case tole_MixedForest:
    case tole_StonePineForest:
    case tole_SwampForest:
    case tole_ConiferousForest:
    case tole_YoungForest:
    case tole_AgroForestrySystem:
    case tole_ForestAisle:
    case tole_ChristmasTrees:
    case tole_OChristmasTrees:
    case tole_AlmondPlantation:
    case tole_WalnutPlantation:
    case tole_AsparagusPerm:
    case tole_OAsparagusPerm:
    case tole_OFarmForest:
    case tole_FarmForest:
    case tole_StoneWall:
    case tole_Fence:
    case tole_FarmFeedingGround:
    case tole_Building:
    case tole_MushroomPerm:
    case tole_Pipeline:
    case tole_Portarea:
    case tole_ActivePit:
    case tole_PitDisused:
    case tole_Scrub:
    case tole_Track:
    case tole_SmallRoad:
    case tole_LargeRoad:
    case tole_BareRock:
    case tole_UrbanNoVeg:
    case tole_SandDune:
    case tole_Copse:
    case tole_OliveGrove:
    case tole_Vineyard:
    case tole_SolarPanel:
    case tole_Coast:
    case tole_DrainageDitch:
    case tole_RefuseSite:
        quality = sfq_None;
        break;

        // These are Best-habitat
    case tole_NaturalGrassWet:
    case tole_PermPastureTussockyWet:
    case tole_NaturalFarmGrass:
    case tole_Churchyard:
    case tole_Saltmarsh:
    case tole_HeritageSite:
    case tole_HedgeBank:
    case tole_BeetleBank:
    case tole_Marsh:
    case tole_PermanentSetaside:
    case tole_NaturalGrassDry:
    case tole_FarmYoungForest:
    case tole_OFarmYoungForest:
    case tole_MownGrassStrip:
    case tole_UnknownGrass:
    case tole_Orchard:
    case tole_OOrchard:
    case tole_OPermPasture:
    case tole_PermPasture:
    case tole_PermPasturePigs:
    case tole_OPermPasturePigs:
    case tole_PermPastureLowYield:
    case tole_OPermPastureLowYield:
    case tole_PermPastureTussocky:
    case tole_RoadsideVerge:
    case tole_Railway:
    case tole_FieldBoundary:
        quality = sfq_Best;
        break;
        // These are good habitat
    case tole_BushFruit:
    case tole_OrchardBand:
    case tole_OBushFruit:
    case tole_PlantNursery:
    case tole_Vildtager:
    case tole_RoadsideSlope:
    case tole_OtherPermCrop:
    case tole_GreenFallow:
    case tole_FarmBufferZone:
    case tole_FlowerStrip:
    case tole_FlowerStripWithRotation:
	case tole_FlowersPerm:
    case tole_Garden:
    case tole_Heath:
    case tole_AmenityGrass:
    case tole_Parkland:
    case tole_BuiltUpWithParkland:
    case tole_UrbanPark:
    case tole_UrbanVeg:
    case tole_Wasteland:
    case tole_WaterBufferZone:
    case tole_Field: // Special case
    case tole_UnsprayedFieldMargin:  // Special case
        quality = sfq_Ok;
        break;
        // These are lethal habitats
    case tole_Pond:
    case tole_Canal:
    case tole_Freshwater:
    case tole_FishFarm:
    case tole_River:
    case tole_RiverBed:
    case tole_Saltwater:
    case tole_Stream:
        quality = sfq_Lethal;
        break;
    default:
        sprintf(error_num, "%d", tole);
        g_msg->Warn(WARN_FILE,
            "MovementMap::Init(): Unknown landscape element type:",
            error_num);
        exit(1);
    }
    return unsigned(quality);
}


