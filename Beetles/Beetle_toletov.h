// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
//
// Created by andrey on 2/5/21.
//

/**
 * @file Beetle_toletov.h
 * @brief Beetle habitat-suitability lists and the movement-map classifier.
 *
 * Defines, for the generic beetle, the sets of landscape-element types ("tole" =
 * Type Of Landscape Element) and vegetation types ("tov" = Type Of Vegetation)
 * that count as start habitat, hibernation habitat, and full/half reproduction
 * landscape, plus the function that classifies a tole for the movement map.
 * The species toletov files (Poecilus, Ladybird) follow the same pattern.
 */
#ifndef ALMASS_BEETLE_TOLETOV_H
#define ALMASS_BEETLE_TOLETOV_H
#include <Landscape/ls.h>
# include <unordered_set>
#include <utility>
using namespace std;
/** \brief A set of landscape-element types (tole = Type Of Landscape Element). */
using TToleList=std::unordered_set<TTypesOfLandscapeElement>;
/** \brief A set of vegetation types (tov = Type Of Vegetation). */
using TTovList=std::unordered_set<TTypesOfVegetation> ;

/**
 * @class BeetleTovParams
 * @brief Named holder for a set of vegetation (tov) types, exposed via getList().
 */
class BeetleTovParams{
public:
    TTovList getList();
    explicit BeetleTovParams(TTovList);
private:
    TTovList BeetleTovList;
};

/**
 * @class BeetleToleParams
 * @brief Named holder for a set of landscape-element (tole) types, exposed via getList().
 */
class BeetleToleParams{
public:
    TToleList getList();
    explicit BeetleToleParams(TToleList);
private:
    TToleList BeetleToleList;
};

/**
 * @struct BeetleToleTovs
 * @brief Collects the beetle habitat-suitability lists in one place for tidiness.
 */
typedef struct BeetleToleTovs{
    /** \brief Landscape-element types on which beetles are placed at simulation start. */
    BeetleToleParams BeetleStartHabitats{TToleList{
            tole_Field,
            tole_Orchard,
            tole_Vineyard,
            tole_PermPasture,
            tole_PermPastureLowYield,
            tole_PermPastureTussocky,
            tole_RoadsideVerge,
            tole_NaturalGrassDry,
            tole_NaturalGrassWet,
            tole_FieldBoundary,
            tole_UnsprayedFieldMargin,
            tole_YoungForest,
            tole_WaterBufferZone,
            tole_OPermPasture,
            tole_OPermPastureLowYield,
            tole_OPermPasturePigs,
            tole_OBushFruit,
            tole_OOrchard, 
            tole_BushFruit, 
            tole_Wasteland, 
            tole_Garden, 
            tole_PermanentSetaside,
            tole_FlowerStrip,
            tole_FlowerStripWithRotation
  }};
    /** \brief Vegetation types in which adults may overwinter / hibernate. */
    BeetleTovParams BeetleSuitableForHibernation{TTovList{
            tov_Wasteland,
            tov_PermanentGrassGrazed,
            tov_PermanentGrassLowYield, // 35
            tov_PermanentGrassTussocky, // 35
            tov_DKGrassTussocky_Perm,
            tov_OPermanentGrassGrazed, // 35
            tov_NaturalGrass, // 110
            tov_BoundaryOpenShort,
            tov_BoundaryShelteredHerb,
            tov_BoundaryWoodlandShadeHerb,
            tov_BoundaryWetHerb,
            tov_Heath,
            tov_PermanentSetAside,
            tov_OSetAside,
            tov_WaterBufferZone,
            tov_NLPermanentGrassGrazed,
			tov_DEPermanentGrassGrazed,
			tov_DEPermanentGrassLowYield,
            tov_DEOPermanentGrassGrazed,
            tov_DEOPermanentGrassLowYield,
            tov_FlowerStrip1,
            tov_FlowerStrip2,
            tov_FlowerStrip3,
            tov_DKOptimalFlowerMix1,
            tov_DKOptimalFlowerMix2,
            tov_DKOptimalFlowerMix3,
            tov_DKOSetAside_AnnualFlower,
            tov_DKSetAside_AnnualFlower,
            tov_DKOSetAside_PerennialFlower,
            tov_DKOSetAside_SummerMow,
            tov_DKOSetAside,
    }};
    /** \brief Landscape-element types giving full reproductive output. */
    BeetleToleParams BeetleReproductionLandscape{TToleList{
            tole_Field,
            tole_Orchard,
            tole_Vineyard,
            tole_OBushFruit,
            tole_OOrchard,
            tole_BushFruit,
            tole_Wasteland,
            tole_UnsprayedFieldMargin,
            tole_GreenFallow
    }};
    /** \brief Landscape-element types giving half the normal reproductive output. */
    BeetleToleParams BeetleHalfReproductionLandscape{TToleList{
            tole_PermPasture,
            tole_PermPastureLowYield,
            tole_PermPastureTussocky,
            tole_RoadsideVerge,
            tole_NaturalGrassDry, // 110
            tole_NaturalGrassWet,
            tole_YoungForest,
            tole_MownGrassStrip,
            tole_BeetleBank,
            tole_WaterBufferZone,
            tole_FieldBoundary,
            tole_OPermPasture,
            tole_OPermPastureLowYield,
            tole_OPermPasturePigs,
            tole_Garden,
            tole_FlowerStrip,
            tole_FlowerStripWithRotation,
            tole_FarmForest,
            tole_PermPasturePigs,
            tole_FarmYoungForest,
            tole_OFarmYoungForest,
            tole_NaturalFarmGrass,
            tole_FlowersPerm,
            tole_AsparagusPerm,
            tole_OtherPermCrop,
            tole_OAsparagusPerm
    }};
} tBeetleToleTovs;

/** \brief Movement-map colour classifier for a beetle (see the .cpp for the code meanings). */
int beetle_tole_movemap_init(Landscape* m_OurLandscape, int x, int y);

#endif //ALMASS_BEETLE_TOLETOV_H
