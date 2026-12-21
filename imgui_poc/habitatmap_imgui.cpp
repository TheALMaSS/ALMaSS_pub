// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// ImGui-compatible HabitatMap implementation
// This preprocesses habitatmap.cpp to remove Qt dependencies

#include "habitatmap_imgui.h"
#include "animal_colours.h"
#include "almass_window.h"  // Need full definition for ALMaSSWindow methods
#include "../Landscape/ls.h"
#include <memory>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <vector>

// Implement QImage::save 
bool QImage::save(const QString& filename, const char* format, int quality) {
    std::string fname = filename.toStdString();
    std::ofstream file(fname, std::ios::binary);
    if (!file.is_open()) return false;
    // TODO: Use stb_image_write for proper image saving
    file.close();
    return true;
}

// Now include the habitatmap implementation but preprocessed
// We need to do this in a way that replaces QString references

#include "../RodenticideModelling/RodenticidePredators.h"
#include "../BatchALMaSS/PopulationManager.h"
#include "../SubPopulation/SubPopulation.h"
#include "../SubPopulation/SubPopulation_Population_Manager.h"

// The habitatmap.cpp implementation is below, preprocessed to remove Qt dependencies
// Headers are already included above, except colmap
#include "colmap.h"

extern CfgBool l_pest_enable_pesticide_engine;
extern int g_pest_NoPPPs;
extern CfgBool cfg_rodenticide_enable;
extern CfgBool cfg_pollen_nectar_on;

palette::palette()
{
    for (int i=0; i < 400; ++i)
    {

        /*
        red.push_back(random(255));
        green.push_back(random(255));
        blue.push_back(random(255));
    */

      red.push_back(char(255));
      green.push_back(char(255));
      blue.push_back(char(255));

    }


    almasscmap::colourmap colours = almasscmap::makeColourMap();
    almasscmap::rgbarray colour;

    colour=colours["CORAL"];
    red[tole_Hedges]=colour[0];
    green[tole_Hedges]=colour[1];
    blue[tole_Hedges]=colour[2];

    colour=colours["GOLD"];
    red[tole_RoadsideVerge]=colour[0];
    green[tole_RoadsideVerge]=colour[1];
    blue[tole_RoadsideVerge]=colour[2];

    colour=colours["DARK ORCHID"];
    red[tole_Railway]=colour[0];
    green[tole_Railway]=colour[1];
    blue[tole_Railway]=colour[2];

    colour=colours["PALE GREEN"];
    red[tole_FieldBoundary]=colour[0];
    green[tole_FieldBoundary]=colour[1];
    blue[tole_FieldBoundary]=colour[2];

    colour = colours["DARKORCHID3"];
    red[tole_FlowerStrip] = colour[0];
    green[tole_FlowerStrip] = colour[1];
    blue[tole_FlowerStrip] = colour[2];

    colour = colours["ANTIQUEWHITE4"];
    red[tole_FlowerStripWithRotation] = colour[0];
    green[tole_FlowerStripWithRotation] = colour[1];
    blue[tole_FlowerStripWithRotation] = colour[2];

    colour=colours["SIENNA"];
    red[tole_Marsh]=colour[0];
    green[tole_Marsh]=colour[1];
    blue[tole_Marsh]=colour[2];

    colour=colours["THISTLE"];
    red[tole_Scrub]=colour[0];
    green[tole_Scrub]=colour[1];
    blue[tole_Scrub]=colour[2];

    colour=colours["WHEAT"];
    red[tole_Field]=colour[0];
    green[tole_Field]=colour[1];
    blue[tole_Field]=colour[2];

    colour=colours["MEDIUM SEA GREEN"];
    red[tole_PermPastureLowYield]=colour[0];
    green[tole_PermPastureLowYield]=colour[1];
    blue[tole_PermPastureLowYield]=colour[2];

    colour=colours["SPRING GREEN"];
    red[tole_PermPastureTussocky]=colour[0];
    green[tole_PermPastureTussocky]=colour[1];
    blue[tole_PermPastureTussocky]=colour[2];

    colour=colours["KHAKI"];
    red[tole_PermanentSetaside]=colour[0];
    green[tole_PermanentSetaside]=colour[1];
    blue[tole_PermanentSetaside]=colour[2];

    colour=colours["MEDIUM FOREST GREEN"];
    red[tole_PermPasture]=colour[0];
    green[tole_PermPasture]=colour[1];
    blue[tole_PermPasture]=colour[2];

    colour=colours["YELLOW"];
    red[tole_NaturalGrassDry]=colour[0];
    green[tole_NaturalGrassDry]=colour[1];
    blue[tole_NaturalGrassDry]=colour[2];

    colour=colours["YELLOW GREEN"];
    red[tole_RiversidePlants]=colour[0];
    green[tole_RiversidePlants]=colour[1];
    blue[tole_RiversidePlants]=colour[2];

    colour=colours["FIREBRICK"];
    red[tole_PitDisused]=colour[0];
    green[tole_PitDisused]=colour[1];
    blue[tole_PitDisused]=colour[2];

    colour=colours["SEA GREEN"];
    red[tole_RiversideTrees]=colour[0];
    green[tole_RiversideTrees]=colour[1];
    blue[tole_RiversideTrees]=colour[2];

    colour=colours["FOREST GREEN"];
    red[tole_DeciduousForest]=colour[0];
    green[tole_DeciduousForest]=colour[1];
    blue[tole_DeciduousForest]=colour[2];

    colour=colours["DARK OLIVE GREEN"];
    red[tole_ConiferousForest]=colour[0];
    green[tole_ConiferousForest]=colour[1];
    blue[tole_ConiferousForest]=colour[2];

    colour=colours["DARK GREEN"];
    red[tole_MixedForest]=colour[0];
    green[tole_MixedForest]=colour[1];
    blue[tole_MixedForest]=colour[2];

    colour=colours["GREEN YELLOW"];
    red[tole_YoungForest]=colour[0];
    green[tole_YoungForest]=colour[1];
    blue[tole_YoungForest]=colour[2];

    colour=colours["GREY"];
    red[tole_StoneWall]=colour[0];
    green[tole_StoneWall]=colour[1];
    blue[tole_StoneWall]=colour[2];

    colour=colours["MEDIUM ORCHID"];
    red[tole_Garden]=colour[0];
    green[tole_Garden]=colour[1];
    blue[tole_Garden]=colour[2];

    colour=colours["ORCHID"];
    red[tole_Track]=colour[0];
    green[tole_Track]=colour[1];
    blue[tole_Track]=colour[2];

    colour=colours["INDIAN RED"];
    red[tole_SmallRoad]=colour[0];
    green[tole_SmallRoad]=colour[1];
    blue[tole_SmallRoad]=colour[2];

    colour=colours["RED"];
    red[tole_LargeRoad]=colour[0];
    green[tole_LargeRoad]=colour[1];
    blue[tole_LargeRoad]=colour[2];

    colour=colours["BLACK"];
    red[tole_Building]=colour[0];
    green[tole_Building]=colour[1];
    blue[tole_Building]=colour[2];

    colour=colours["BROWN"];
    red[tole_Saltmarsh]=colour[0];
    green[tole_Saltmarsh]=colour[1];
    blue[tole_Saltmarsh]=colour[2];

    colour=colours["DARK GREY"];
    red[tole_ActivePit]=colour[0];
    green[tole_ActivePit]=colour[1];
    blue[tole_ActivePit]=colour[2];

    colour=colours["BLUE"];
    red[tole_Freshwater]=colour[0];
    green[tole_Freshwater]=colour[1];
    blue[tole_Freshwater]=colour[2];

    colour=colours["CORNFLOWER BLUE"];
    red[tole_River]=colour[0];
    green[tole_River]=colour[1];
    blue[tole_River]=colour[2];

    colour=colours["GOLDENROD"];
    red[tole_Coast]=colour[0];
    green[tole_Coast]=colour[1];
    blue[tole_Coast]=colour[2];

    colour=colours["AQUAMARINE"];
    red[tole_Saltwater]=colour[0];
    green[tole_Saltwater]=colour[1];
    blue[tole_Saltwater]=colour[2];

    colour=colours["GREEN"];
    red[tole_HedgeBank]=colour[0];
    green[tole_HedgeBank]=colour[1];
    blue[tole_HedgeBank]=colour[2];

    colour=colours["BLUE VIOLET"];
    red[tole_Heath]=colour[0];
    green[tole_Heath]=colour[1];
    blue[tole_Heath]=colour[2];

    colour=colours["PURPLE"];
    red[tole_Orchard]=colour[0];
    green[tole_Orchard]=colour[1];
    blue[tole_Orchard]=colour[2];

    colour=colours["DARK SLATE BLUE"];
    red[tole_OrchardBand]=colour[0];
    green[tole_OrchardBand]=colour[1];
    blue[tole_OrchardBand]=colour[2];

    colour=colours["MAROON"];
    red[tole_MownGrassStrip]=colour[0];
    green[tole_MownGrassStrip]=colour[1];
    blue[tole_MownGrassStrip]=colour[2];

    colour=colours["MEDIUM SPRING GREEN"];
    red[tole_NaturalGrassWet]=colour[0];
    green[tole_NaturalGrassWet]=colour[1];
    blue[tole_NaturalGrassWet]=colour[2];

    colour=colours["LIGHT GREY"];
    red[tole_MetalledPath]=colour[0];
    green[tole_MetalledPath]=colour[1];
    blue[tole_MetalledPath]=colour[2];

    colour=colours["DARK SLATE GRAY"];
    red[tole_RoadsideSlope]=colour[0];
    green[tole_RoadsideSlope]=colour[1];
    blue[tole_RoadsideSlope]=colour[2];

    colour=colours["DIM GREY"];
    red[tole_HeritageSite]=colour[0];
    green[tole_HeritageSite]=colour[1];
    blue[tole_HeritageSite]=colour[2];

    colour=colours["CADET BLUE"];
    red[tole_Stream]=colour[0];
    green[tole_Stream]=colour[1];
    blue[tole_Stream]=colour[2];

    colour=colours["DARK TURQUOISE"];
    red[tole_Carpark]=colour[0];
    green[tole_Carpark]=colour[1];
    blue[tole_Carpark]=colour[2];

    colour=colours["MEDIUM AQUAMARINE"];
    red[tole_Churchyard]=colour[0];
    green[tole_Churchyard]=colour[1];
    blue[tole_Churchyard]=colour[2];

    colour=colours["ORANGE RED"];
    red[tole_Wasteland]=colour[0];
    green[tole_Wasteland]=colour[1];
    blue[tole_Wasteland]=colour[2];

    colour=colours["MEDIUM SEA GREEN"];
    red[tole_IndividualTree]=colour[0];
    green[tole_IndividualTree]=colour[1];
    blue[tole_IndividualTree]=colour[2];

    colour=colours["LIGHT BLUE"];
    red[tole_WindTurbine]=colour[0];
    green[tole_WindTurbine]=colour[1];
    blue[tole_WindTurbine]=colour[2];

    colour=colours["LIGHT STEEL BLUE"];
    red[tole_Vildtager]=colour[0];
    green[tole_Vildtager]=colour[1];
    blue[tole_Vildtager]=colour[2];

    colour=colours["MAGENTA"];
    red[tole_PlantNursery]=colour[0];
    green[tole_PlantNursery]=colour[1];
    blue[tole_PlantNursery]=colour[2];

    colour=colours["PINK"];
    red[tole_WoodyEnergyCrop]=colour[0];
    green[tole_WoodyEnergyCrop]=colour[1];
    blue[tole_WoodyEnergyCrop]=colour[2];

    colour=colours["PLUM"];
    red[tole_WoodlandMargin]=colour[0];
    green[tole_WoodlandMargin]=colour[1];
    blue[tole_WoodlandMargin]=colour[2];

    colour=colours["MAROON"];
    red[tole_Pylon]=colour[0];
    green[tole_Pylon]=colour[1];
    blue[tole_Pylon]=colour[2];

    colour=colours["MEDIUM BLUE"];
    red[tole_Pond]=colour[0];
    green[tole_Pond]=colour[1];
    blue[tole_Pond]=colour[2];

    colour=colours["STEEL BLUE"];
    red[tole_FishFarm]=colour[0];
    green[tole_FishFarm]=colour[1];
    blue[tole_FishFarm]=colour[2];

    colour = colours["DARKORCHID3"];
    red[tole_Vineyard] = colour[0];
    green[tole_Vineyard] = colour[1];
    blue[tole_Vineyard] = colour[2];

    colour = colours["DARKOLIVEGREEN3"];
    red[tole_OliveGrove] = colour[0];
    green[tole_OliveGrove] = colour[1];
    blue[tole_OliveGrove] = colour[2];

    colour = colours["YELLOWGREEN"];
    red[tole_RiceField] = colour[0];
    green[tole_RiceField] = colour[1];
    blue[tole_RiceField] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_MontadoCorkOak] = colour[0];
    green[tole_MontadoCorkOak] = colour[1];
    blue[tole_MontadoCorkOak] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_MontadoHolmOak] = colour[0];
    green[tole_MontadoHolmOak] = colour[1];
    blue[tole_MontadoHolmOak] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_MontadoMixed] = colour[0];
    green[tole_MontadoMixed] = colour[1];
    blue[tole_MontadoMixed] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_AgroForestrySystem] = colour[0];
    green[tole_AgroForestrySystem] = colour[1];
    blue[tole_AgroForestrySystem] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_CorkOakForest] = colour[0];
    green[tole_CorkOakForest] = colour[1];
    blue[tole_CorkOakForest] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_HolmOakForest] = colour[0];
    green[tole_HolmOakForest] = colour[1];
    blue[tole_HolmOakForest] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_OtherOakForest] = colour[0];
    green[tole_OtherOakForest] = colour[1];
    blue[tole_OtherOakForest] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_ChestnutForest] = colour[0];
    green[tole_ChestnutForest] = colour[1];
    blue[tole_ChestnutForest] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_EucalyptusForest] = colour[0];
    green[tole_EucalyptusForest] = colour[1];
    blue[tole_EucalyptusForest] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_MaritimePineForest] = colour[0];
    green[tole_MaritimePineForest] = colour[1];
    blue[tole_MaritimePineForest] = colour[2];

    colour = colours["SPRINGGREEN4"];
    red[tole_StonePineForest] = colour[0];
    green[tole_StonePineForest] = colour[1];
    blue[tole_StonePineForest] = colour[2];

    colour = colours["PALEGREEN4"];
    red[tole_InvasiveForest] = colour[0];
    green[tole_InvasiveForest] = colour[1];
    blue[tole_InvasiveForest] = colour[2];

    colour = colours["WHEAT2"];
    red[tole_Portarea] = colour[0];
    green[tole_Portarea] = colour[1];
    blue[tole_Portarea] = colour[2];

    colour = colours["SNOW3"];
    red[tole_Airport] = colour[0];
    green[tole_Airport] = colour[1];
    blue[tole_Airport] = colour[2];

    colour = colours["WHITESMOKE"];
    red[tole_Saltpans] = colour[0];
    green[tole_Saltpans] = colour[1];
    blue[tole_Saltpans] = colour[2];

    colour = colours["SEAGREEN4"];
    red[tole_SwampForest] = colour[0];
    green[tole_SwampForest] = colour[1];
    blue[tole_SwampForest] = colour[2];

    colour = colours["SLATEGRAY"];
    red[tole_Pipeline] = colour[0];
    green[tole_Pipeline] = colour[1];
    blue[tole_Pipeline] = colour[2];

    colour = colours["DARKSLATEGRAY4"];
    red[tole_SolarPanel] = colour[0];
    green[tole_SolarPanel] = colour[1];
    blue[tole_SolarPanel] = colour[2];

    colour = colours["PALEGREEN"];
    red[tole_ForestAisle] = colour[0];
    green[tole_ForestAisle] = colour[1];
    blue[tole_ForestAisle] = colour[2];
    
    //
    
    colour = colours["PURPLE"];
    red[tole_OOrchard] = colour[0];
    green[tole_OOrchard] = colour[1];
    blue[tole_OOrchard] = colour[2];

    colour = colours["MEDIUMORCHID"];
    red[tole_BushFruit] = colour[0];
    green[tole_BushFruit] = colour[1];
    blue[tole_BushFruit] = colour[2];

    colour = colours["MEDIUMORCHID"];
    red[tole_OBushFruit] = colour[0];
    green[tole_OBushFruit] = colour[1];
    blue[tole_OBushFruit] = colour[2];

    colour = colours["FORESTGREEN"];
    red[tole_ChristmasTrees] = colour[0];
    green[tole_ChristmasTrees] = colour[1];
    blue[tole_ChristmasTrees] = colour[2];

    colour = colours["FORESTGREEN"];
    red[tole_OChristmasTrees] = colour[0];
    green[tole_OChristmasTrees] = colour[1];
    blue[tole_OChristmasTrees] = colour[2];

    colour = colours["TURQUOISE1"];
    red[tole_EnergyCrop] = colour[0];
    green[tole_EnergyCrop] = colour[1];
    blue[tole_EnergyCrop] = colour[2];

    colour = colours["TURQUOISE1"];
    red[tole_OEnergyCrop] = colour[0];
    green[tole_OEnergyCrop] = colour[1];
    blue[tole_OEnergyCrop] = colour[2];

    colour = colours["GREEN2"];
    red[tole_FarmForest] = colour[0];
    green[tole_FarmForest] = colour[1];
    blue[tole_FarmForest] = colour[2];

    colour = colours["GREEN2"];
    red[tole_OFarmForest] = colour[0];
    green[tole_OFarmForest] = colour[1];
    blue[tole_OFarmForest] = colour[2];

    colour = colours["MEDIUM FOREST GREEN"];
    red[tole_PermPasturePigs] = colour[0];
    green[tole_PermPasturePigs] = colour[1];
    blue[tole_PermPasturePigs] = colour[2];

    colour = colours["MEDIUM FOREST GREEN"];
    red[tole_OPermPasturePigs] = colour[0];
    green[tole_OPermPasturePigs] = colour[1];
    blue[tole_OPermPasturePigs] = colour[2];

    colour = colours["MEDIUM FOREST GREEN"];
    red[tole_OPermPasture] = colour[0];
    green[tole_OPermPasture] = colour[1];
    blue[tole_OPermPasture] = colour[2];

    colour = colours["MEDIUM FOREST GREEN"];
    red[tole_OPermPastureLowYield] = colour[0];
    green[tole_OPermPastureLowYield] = colour[1];
    blue[tole_OPermPastureLowYield] = colour[2];

    colour = colours["MEDIUM FOREST GREEN"];
    red[tole_OPermPastureLowYield] = colour[0];
    green[tole_OPermPastureLowYield] = colour[1];
    blue[tole_OPermPastureLowYield] = colour[2];

    colour = colours["GREEN1"];
    red[tole_FarmYoungForest] = colour[0];
    green[tole_FarmYoungForest] = colour[1];
    blue[tole_FarmYoungForest] = colour[2];

    colour = colours["GREEN1"];
    red[tole_OFarmYoungForest] = colour[0];
    green[tole_OFarmYoungForest] = colour[1];
    blue[tole_OFarmYoungForest] = colour[2];

	colour = colours["PURPLE"];
	red[tole_AlmondPlantation] = colour[0];
	green[tole_AlmondPlantation] = colour[1];
	blue[tole_AlmondPlantation] = colour[2];

	colour = colours["PURPLE"];
	red[tole_WalnutPlantation] = colour[0];
	green[tole_WalnutPlantation] = colour[1];
	blue[tole_WalnutPlantation] = colour[2];

	colour = colours["MEDIUM FOREST GREEN"];
	red[tole_FarmBufferZone] = colour[0];
	green[tole_FarmBufferZone] = colour[1];
	blue[tole_FarmBufferZone] = colour[2];

	colour = colours["MEDIUM FOREST GREEN"];
	red[tole_NaturalFarmGrass] = colour[0];
	green[tole_NaturalFarmGrass] = colour[1];
	blue[tole_NaturalFarmGrass] = colour[2];

	colour = colours["MEDIUM FOREST GREEN"];
	red[tole_GreenFallow] = colour[0];
	green[tole_GreenFallow] = colour[1];
	blue[tole_GreenFallow] = colour[2];

    colour = colours["MEDIUM FOREST GREEN"];
    red[tole_FarmFeedingGround] = colour[0];
    green[tole_FarmFeedingGround] = colour[1];
    blue[tole_FarmFeedingGround] = colour[2];

    colour = colours["MEDIUM GREEN GREY"];
    red[tole_UrbanVeg] = colour[0];
    green[tole_UrbanVeg] = colour[1];
    blue[tole_UrbanVeg] = colour[2];

}

HabitatMap::HabitatMap(int a_SIZE)
{
    //std::shared_ptr<uchar[]> m_idata(new uchar[a_SIZE * a_SIZE * 3]);
    m_idata = new uchar[a_SIZE * a_SIZE * 3];
    MAPSIZE1 = a_SIZE;
}

HabitatMap::HabitatMap()
{
    int SIZE=948;
    //std::shared_ptr<uchar[]> m_idata(new uchar[a_SIZE * a_SIZE * 3]);
    m_idata = new uchar[SIZE * SIZE * 3];
    MAPSIZE1=SIZE;
    m_scalingW = 0;
    m_scalingH = 0;
    m_Zoom = 1;
    currentView=0;
}

HabitatMap::~HabitatMap()
{
	delete[] m_idata; 
}

int HabitatMap::ResourceScaleIndex() const
{
    if (currentView == MapViewPollen) return 0;
    if (currentView == MapViewNectar) return 1;
    return -1;
}

void HabitatMap::InvalidateResourceScale()
{
    m_resourceScalePrepared[0] = false;
    m_resourceScalePrepared[1] = false;
}

void HabitatMap::PrepareResourceScale()
{
    const int resourceIndex = ResourceScaleIndex();
    if (resourceIndex < 0 || !m_ALandscape || m_scalingW <= 0.0f || m_scalingH <= 0.0f)
        return;

    if (!cfg_pollen_nectar_on.value()) {
        m_resourceScaleMax[resourceIndex] = 0.0;
        m_resourceScalePrepared[resourceIndex] = true;
        return;
    }

    const long day = m_ALandscape->SupplyGlobalDate();
    if (m_resourceScalePrepared[resourceIndex]) {
        if (m_resourceScaleLocked)
            return;
        if (m_resourceScaleDay[resourceIndex] == day
            && m_resourceScaleTLx[resourceIndex] == m_TLx
            && m_resourceScaleTLy[resourceIndex] == m_TLy
            && m_resourceScaleWidth[resourceIndex] == m_Width
            && m_resourceScaleHeight[resourceIndex] == m_Height)
            return;
    }

    // Sampling at most roughly 256 x 256 display points gives a stable percentile without
    // adding another full-map pass to every rendered frame.
    const unsigned sampleStep = (std::max)(1u, MAPSIZE1 / 256u);
    std::vector<double> positiveValues;
    positiveValues.reserve((MAPSIZE1 / sampleStep + 1) * (MAPSIZE1 / sampleStep + 1));
    for (unsigned j = 0; j < MAPSIZE1; j += sampleStep) {
        const int sampleY = static_cast<int>(m_TLy + j * m_scalingH);
        for (unsigned i = 0; i < MAPSIZE1; i += sampleStep) {
            const int sampleX = static_cast<int>(m_TLx + i * m_scalingW);
            const double value = resourceIndex == 0
                ? m_ALandscape->SupplyPollenQuantity(sampleX, sampleY)
                : m_ALandscape->SupplyNectarQuantity(sampleX, sampleY);
            if (value > 0.0 && std::isfinite(value))
                positiveValues.push_back(value);
        }
    }

    double upper = 0.0;
    if (!positiveValues.empty()) {
        const size_t percentileIndex = static_cast<size_t>(
            std::floor(0.99 * static_cast<double>(positiveValues.size() - 1)));
        std::nth_element(positiveValues.begin(),
            positiveValues.begin() + percentileIndex, positiveValues.end());
        upper = positiveValues[percentileIndex];
    }

    m_resourceScaleMax[resourceIndex] = upper;
    m_resourceScalePrepared[resourceIndex] = true;
    m_resourceScaleDay[resourceIndex] = day;
    m_resourceScaleTLx[resourceIndex] = m_TLx;
    m_resourceScaleTLy[resourceIndex] = m_TLy;
    m_resourceScaleWidth[resourceIndex] = m_Width;
    m_resourceScaleHeight[resourceIndex] = m_Height;
}

void HabitatMap::RecalculateResourceScale()
{
    const int resourceIndex = ResourceScaleIndex();
    if (resourceIndex < 0) return;
    m_resourceScalePrepared[resourceIndex] = false;
    PrepareResourceScale();
}

void HabitatMap::SetResourceScaleLocked(bool locked)
{
    if (locked == m_resourceScaleLocked) return;
    if (locked) PrepareResourceScale();
    m_resourceScaleLocked = locked;
    if (!locked) InvalidateResourceScale();
}

double HabitatMap::ResourceScaleMaximum() const
{
    const int resourceIndex = ResourceScaleIndex();
    return resourceIndex < 0 ? 0.0 : m_resourceScaleMax[resourceIndex];
}

void HabitatMap::ResourceColour(double value, double upper, uchar& red, uchar& green, uchar& blue)
{
    if (!(value > 0.0) || !(upper > 0.0) || !std::isfinite(value)) {
        red = green = blue = 0;
        return;
    }

    double fraction = std::log1p((std::min)(value, upper)) / std::log1p(upper);
    fraction = 0.08 + 0.92 * (std::max)(0.0, (std::min)(1.0, fraction));

    struct ColourStop { double position; int red; int green; int blue; };
    static constexpr ColourStop stops[] = {
        { 0.00,   0,   0,   4 },
        { 0.22,  59,  15, 112 },
        { 0.44, 140,  41, 129 },
        { 0.66, 221,  73, 104 },
        { 0.84, 254, 159, 109 },
        { 1.00, 252, 253, 191 }
    };

    size_t high = 1;
    while (high < sizeof(stops) / sizeof(stops[0]) && fraction > stops[high].position)
        ++high;
    if (high >= sizeof(stops) / sizeof(stops[0])) high = sizeof(stops) / sizeof(stops[0]) - 1;
    const ColourStop& lowStop = stops[high - 1];
    const ColourStop& highStop = stops[high];
    const double local = (fraction - lowStop.position) / (highStop.position - lowStop.position);
    const auto interpolate = [local](int low, int highValue) -> uchar {
        return static_cast<uchar>(std::lround(low + local * (highValue - low)));
    };
    red = interpolate(lowStop.red, highStop.red);
    green = interpolate(lowStop.green, highStop.green);
    blue = interpolate(lowStop.blue, highStop.blue);
}

void HabitatMap::TintByGrid(const SubPopulation_Population_Manager& a_grid, const bool* a_stageShown, int a_noStages)
{
    const size_t pixels = static_cast<size_t>(MAPSIZE1) * MAPSIZE1;
    GridTintKey key;
    key.grid = &a_grid;
    key.date = m_ALandscape ? m_ALandscape->SupplyGlobalDate() : -1;
    key.TLx = m_TLx;
    key.TLy = m_TLy;
    key.scalingW = m_scalingW;
    key.scalingH = m_scalingH;
    key.size = MAPSIZE1;
    for (int stage = 0; stage < a_noStages && stage < 32; ++stage)
        if (a_stageShown[stage]) key.stages |= 1u << stage;
    if (!(key == m_gridTintKey) || m_gridTint.size() != 3 * pixels) {
        m_gridTintKey = key;
        ComputeGridTint(a_grid, a_stageShown, a_noStages);
    }
    // Half and half: the cached tint over the layer just drawn
    for (size_t k = 0; k < pixels; ++k) {
        if (!m_gridTinted[k]) continue;
        for (size_t channel = 3 * k; channel < 3 * k + 3; ++channel)
            m_idata[channel] = static_cast<uchar>((m_idata[channel] + m_gridTint[channel] + 1) / 2);
    }
}

void HabitatMap::ComputeGridTint(const SubPopulation_Population_Manager& a_grid, const bool* a_stageShown, int a_noStages)
{
    const size_t pixels = static_cast<size_t>(MAPSIZE1) * MAPSIZE1;
    m_gridTint.assign(3 * pixels, 0);
    m_gridTinted.assign(pixels, 0);
    m_gridTintMax = 0.0;
    const double cellWidth = a_grid.supplyCellWidth();
    const double cellHeight = a_grid.supplyCellHeight();
    const int cellsX = a_grid.supplyCellNumX();
    const int cellsY = a_grid.supplyCellNumY();
    if (cellWidth <= 0.0 || cellHeight <= 0.0 || cellsX <= 0 || cellsY <= 0) return;

    // The grid column and row under each display column and row, at the map position DrawLandscape samples.
    std::vector<int> column(MAPSIZE1), row(MAPSIZE1);
    for (unsigned i = 0; i < MAPSIZE1; ++i) {
        column[i] = static_cast<int>(static_cast<int>(m_TLx + i * m_scalingW) / cellWidth);
        row[i] = static_cast<int>(static_cast<int>(m_TLy + i * m_scalingH) / cellHeight);
    }

    m_gridValues.assign(pixels, 0.0);
    m_gridPositive.clear();
    m_gridPositive.reserve(pixels);
    for (unsigned j = 0; j < MAPSIZE1; ++j) {
        if (row[j] < 0 || row[j] >= cellsY) continue;
        int lastColumn = -1;
        double value = 0.0;
        for (unsigned i = 0; i < MAPSIZE1; ++i) {
            if (column[i] < 0 || column[i] >= cellsX) continue;
            if (column[i] != lastColumn) { // zoomed in, neighbouring pixels share a cell
                lastColumn = column[i];
                value = 0.0;
                for (int stage = 0; stage < a_noStages; ++stage)
                    if (a_stageShown[stage]) value += a_grid.getSubpopulationInCellLifeStage(column[i], row[j], stage);
            }
            if (value > 0.0 && std::isfinite(value)) {
                m_gridValues[static_cast<size_t>(j) * MAPSIZE1 + i] = value;
                m_gridPositive.push_back(value);
            }
        }
    }
    if (m_gridPositive.empty()) return;

    const size_t percentileIndex = static_cast<size_t>(std::floor(0.99 * static_cast<double>(m_gridPositive.size() - 1)));
    std::nth_element(m_gridPositive.begin(), m_gridPositive.begin() + percentileIndex, m_gridPositive.end());
    m_gridTintMax = m_gridPositive[percentileIndex];

    double lastValue = -1.0;
    uchar tint[3] = { 0, 0, 0 };
    for (size_t k = 0; k < pixels; ++k) {
        const double value = m_gridValues[k];
        if (value <= 0.0) continue;
        if (value != lastValue) { // neighbouring cells often hold the same number
            lastValue = value;
            ResourceColour(value, m_gridTintMax, tint[0], tint[1], tint[2]);
        }
        m_gridTinted[k] = 1;
        m_gridTint[3 * k] = tint[0];
        m_gridTint[3 * k + 1] = tint[1];
        m_gridTint[3 * k + 2] = tint[2];
    }
}

void HabitatMap::DrawLandscape()
{
    float x, y;
    // show pesticide load ?
    
    int yy;
    int k = 0;
    y = m_TLy;

    RodenticidePredators_Population_Manager* RPM = NULL;
    if (cfg_rodenticide_enable.value())
        RPM = m_ALandscape->SupplyRodenticidePredatoryManager();

    // for code in the for loops below is especially time sensitive

    if (currentView == MapViewPesticideLoad) // show pesticides
    {
        for (unsigned j = 0; j < MAPSIZE1; j++)
        {
            yy = int(y);
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++)
            {
                if (l_pest_enable_pesticide_engine.value())
                {
                    // Total pesticide residue summed over all eCAGs.
                    int col = (int)(m_ALandscape->SupplyPesticideTotal(int(x), yy) * 250 * 10000/10000.0);
                    if (col > 255) col = 255;
                    m_idata[k++] = col;
                    m_idata[k++] = 0;
                    m_idata[k++] = 0;
                }
                else if (cfg_rodenticide_enable.value()) // For rodenticide
                {
                    int col = (int)(m_ALandscape->SupplyRodenticide(int(x), yy) * 250);
                    if (col > 255) col = 255;
                    m_idata[k++] = col;
                    m_idata[k++] = 0;
                    m_idata[k++] = col;
                    // Draw predator territories
                    if (m_idata[k-3] < 10)
                    {
                        col = RPM->HowManyTerritoriesHere(int(x), yy);
                        m_idata[k-3] += col;
                        m_idata[k-2] += 64 * col;
                        m_idata[k-1] += 24 * col;
                    }
                }
                else
                {
                    m_idata[k++] = 0;
                    m_idata[k++] = 0;
                    m_idata[k++] = 0;
                }
                x += m_scalingW;
            }
            y += m_scalingH;
        }
    }
    else  if (currentView == MapViewVegetationBiomass) { // Show Biomass
        int col;
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = int(y);
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
                col = (int)m_ALandscape->SupplyVegBiomass(int(x), yy);
                if (col > 255) col = 255;
                m_idata[k++] = 64;
                m_idata[k++] = col;
                m_idata[k++] = 64;
                x += m_scalingW;
            }
            y += m_scalingH;
        }
    }
    else if (currentView == MapViewFarmOwnership) { // Show farm ownership
        int owner;
        int red, green, blue;
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = int(y);
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
                owner = m_ALandscape->SupplyFarmOwnerIndex(int(x), yy);
                if (owner != -1) {
                    red = ((owner * 17) % 255);
                    green = (red + (owner * 19) % 255);
                    blue = (green + (owner * 29) % 255);
                    m_idata[k++] = red;
                    m_idata[k++] = green;
                    m_idata[k++] = blue;
                }
                else {
                    m_idata[k++] = 0;
                    m_idata[k++] = 0;
                    m_idata[k++] = 0;
                }
                x += m_scalingW;
            }
            y += m_scalingH;
        }
    }
    else if (currentView == MapViewVegetationType) { // tov show
        int red, green, blue;
        unsigned ref;
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = int(y);
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
                ref = m_ALandscape->SupplyVegType(int(x), yy);
                red = ((ref * 17) % 255);
                green = (red + (ref * 19) % 255);
                blue = (green + (ref * 29) % 255);
                m_idata[k++] = red;
                m_idata[k++] = green;
                m_idata[k++] = blue;
                x += m_scalingW;
            }
            y += m_scalingH;
        }
    }
    else if (currentView == MapViewSoilType) {
        double soil;
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = static_cast<int>(y);
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
                soil = m_ALandscape->SupplySoilTypeR(static_cast<int>(x), yy) * 16;
                if (soil > 255) soil = 255;
                m_idata[k++] = 64;
                m_idata[k++] = static_cast<uchar>(soil);
                m_idata[k++] = static_cast<uchar>(soil);
                x += m_scalingW;
            }
            y += m_scalingH;
        }
    }
    else if (currentView == MapViewPollen) {
        PrepareResourceScale();
        const double upper = ResourceScaleMaximum();
        if (!cfg_pollen_nectar_on.value()) {
            std::fill(m_idata, m_idata + MAPSIZE1 * MAPSIZE1 * 3, 0);
        }
        else {
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = (int)y;
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
                uchar red, green, blue;
                ResourceColour(m_ALandscape->SupplyPollenQuantity(int(x), yy), upper,
                    red, green, blue);
                m_idata[k++] = red;
                m_idata[k++] = green;
                m_idata[k++] = blue;
                x += m_scalingW;
            }
            y += m_scalingH;
        }
        }
    }
    else if (currentView == MapViewNectar) {
        PrepareResourceScale();
        const double upper = ResourceScaleMaximum();
        if (!cfg_pollen_nectar_on.value()) {
            std::fill(m_idata, m_idata + MAPSIZE1 * MAPSIZE1 * 3, 0);
        }
        else {
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = (int)y;
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
                uchar red, green, blue;
                ResourceColour(m_ALandscape->SupplyNectarQuantity(int(x), yy), upper,
                    red, green, blue);
                m_idata[k++] = red;
                m_idata[k++] = green;
                m_idata[k++] = blue;
                x += m_scalingW;
            }
            y += m_scalingH;
        }
        }
    }
    else if (currentView == MapViewAphids) {
        // Aphid map: aphid populations are not part of this release, so the view stays empty (black). It must
        // still be cleared, or it would keep showing whichever layer was drawn before it.
        std::fill(m_idata, m_idata + MAPSIZE1 * MAPSIZE1 * 3, 0);
    }
    else if (currentView == MapViewInsectBiomass) {
        int col;
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = int(y);
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
                col = (int)m_ALandscape->SupplyInsects(int(x), yy);
                if (col > 255) col = 255;
                m_idata[k++] = col;
                m_idata[k++] = 0;
                m_idata[k++] = col;
                x += m_scalingW;
            }
            y += m_scalingH;
        }
    }
    else {    // default
        unsigned ref;
        int col;
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = (int)y;
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
                // Note that because of the way the data is stored, we have to reverse
                // the x,y co-ords
                ref = m_ALandscape->SupplyElementType(int(x), yy);
                if (ref == tole_Building)  // 24 is tole_Building
                {
                    if (m_ALandscape->SupplyCountryDesig(int(x), yy) == 1) // Country residence
                    {
                        m_idata[k++] = 255;
                        m_idata[k++] = 0;
                        m_idata[k++] = 0;
                    }
                    else
                    {
                        m_idata[k++] = 0;
                        m_idata[k++] = 0;
                        m_idata[k++] = 0;
                    }
                }
                else
                {
                    if (ref > 400) ref = 399; // The max number of colours
                    m_idata[k++] = colours.red[ref];
                    m_idata[k++] = colours.green[ref];
                    m_idata[k++] = colours.blue[ref];
                }
                if (cfg_rodenticide_enable.value()) // For rodenticide
                {
                    // Draw predator territories
                    col = RPM->HowManyTerritoriesHere(int(x), yy);
                    m_idata[k++] += 64 * col;
                    m_idata[k++] += col;
                    m_idata[k++] += col;
                }
                x += m_scalingW;
            }
            y += m_scalingH;
        }
    }
    #ifdef __FLOWERTESTING
    if(m_ALandscape->SupplyDayInMonth()==15){
        int month_in_num = m_ALandscape->SupplyMonth();
        QVariant var(month_in_num);

        int Pollen;
        k = 0;
        y = m_TLy;
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = (int)y;
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
				Pollen = (int)(m_ALandscape->SupplyPollenQuantity(int(x), yy) * 1000);
                if (Pollen > 255) Pollen = 255;
                m_idata[k++] = 0;
                m_idata[k++] = Pollen;
                m_idata[k++] = Pollen;
                x += m_scalingW;
            }
            y += m_scalingH;
        }
        QImage img(m_idata, MAPSIZE1, MAPSIZE1, QImage::Format_RGB888);
        img.save("pollen"+var.toString()+".png", "png", 100);

        int Nectar;
        k = 0;
        y = m_TLy;
        for (unsigned j = 0; j < MAPSIZE1; j++) {
            yy = (int)y;
            x = m_TLx;
            for (unsigned i = 0; i < MAPSIZE1; i++) {
				Nectar = (int)(m_ALandscape->SupplyNectarQuantity(int(x), yy) * 1000);
                if (Nectar > 255) Nectar = 255;
                m_idata[k++] = Nectar;
                m_idata[k++] = Nectar;
                m_idata[k++] = 0;
                x += m_scalingW;
            }
            y += m_scalingH;
        }
        QImage img1(m_idata, MAPSIZE1, MAPSIZE1, QImage::Format_RGB888);
        img1.save("nectar"+var.toString()+".png", "png", 100);
    }
    #endif
}

void HabitatMap::ChangeZoom( int X, int Y ) {
  // Now place the TL corner
  m_TLx = X - ( m_Width / 2 );
  if ( m_TLx > m_SimW - m_Width ) m_TLx = m_SimW - m_Width;
  if ( m_TLx < 0 ) m_TLx = 0;
  m_TLy = Y - ( m_Height / 2 );
  if ( m_TLy > m_SimH - m_Height ) m_TLy = m_SimH - m_Height;
  if ( m_TLy < 0 ) m_TLy = 0;
  // Place the BL corner
  m_BRx = m_TLx + m_Width;
  m_BRy = m_TLy + m_Height;
  SetScale( m_Width, m_Height );
  //  DrawLandscape();
  //  m_AManager->DisplayLocations();
  //  if (RadioButton1->Checked)  {
  //    PredatorManager->DisplayLocations();
  //  }

}

void HabitatMap::SetSimExtent( int Width, int Height ) {
  m_Zoom = 1;
  // This function must be called before the form can be used
  m_SimW = Width;
  m_SimH = Height;
  m_TLx = 0;
  m_TLy = 0;
  m_BRx = m_SimW;
  m_BRy = m_SimH;
  m_Width = m_SimW;
  m_Height = m_SimH;
  SetScale( m_SimW, m_SimH );
}

void HabitatMap::SetScale( int Width, int Height ) {
  // This function must be called before the form can be used
  // It determines the multiplier for the display i.e how many pixels map to
  // one unit of the track area
  m_scalingW = Width / ( float )MAPSIZE1;
  m_scalingH = Height / ( float )MAPSIZE1;
}

void HabitatMap::SetUpMapImage() {
  //wxIm->LoadFile( _T( __TITLEBMP ), wxBITMAP_TYPE_BMP );
  //m_idata = wxIm->GetData();
}

void HabitatMap::SaveMapImage(const std::string& a_name) {
    QImage img(m_idata, MAPSIZE1, MAPSIZE1, QImage::Format_RGB888);
    img.save("ALMaSSpng_" + a_name + ".png", "png", 100);
}

void HabitatMap::Block(int cref, int x, int y) {
    if ((x >= m_TLx) && (x < m_BRx) && (y >= m_TLy) && (y < m_BRy)) {
        int i = (int)((x - m_TLx) / m_scalingW);
        int j = (int)((y - m_TLy) / m_scalingH);
        int row[5];
        row[2] = j * MAPSIZE1;
        row[1] = row[2] - MAPSIZE1;
        row[0] = row[1] - MAPSIZE1;
        row[3] = row[2] + MAPSIZE1;
        row[4] = row[3] + MAPSIZE1;

        if (row[0] < 1) return;
        if (row[1] < 0) return;
        if (row[4] > int(MAPSIZE1 * (MAPSIZE1 - 1))) return;
        if (row[3] > int(MAPSIZE1 * MAPSIZE1)) return;

        for (int r = 0; r < 5; r++) {
            for (int c = -2; c < 3; c++) {
                m_idata[3 * (row[r] + i + c) + 1] = cref;
                m_idata[3 * (row[r] + i + c) + 0] = cref;
                m_idata[3 * (row[r] + i + c) + 2] = cref;
            }
        }
    }
}

void HabitatMap::SmallBlock(int cref, int x, int y) {
    if ((x >= m_TLx) && (x < m_BRx) && (y >= m_TLy) && (y < m_BRy)) {
        int i = (int)((x - m_TLx) / m_scalingW);
        int j = (int)((y - m_TLy) / m_scalingH);
        int row[5];
        row[1] = j * MAPSIZE1;
        row[0] = row[1] - MAPSIZE1;
        row[2] = row[1] + MAPSIZE1;

        if (row[0] < 1) return;
        if (row[1] < 0) return;
        for (int r = 0; r < 3; r++) {
            for (int c = -1; c < 2; c++) {
                m_idata[3 * (row[r] + i + c) + 0] = AnimalColours[cref][0];
                m_idata[3 * (row[r] + i + c) + 1] = AnimalColours[cref][1];
                m_idata[3 * (row[r] + i + c) + 2] = AnimalColours[cref][2];
            }
        }
    }
}

void HabitatMap::AnimalSpot(int cref, int x, int y, int radius) {
    if (cref < 0 || cref >= 12 || x < m_TLx || x >= m_BRx || y < m_TLy || y >= m_BRy) return;
    const int cx = static_cast<int>((x - m_TLx) / m_scalingW);
    const int cy = static_cast<int>((y - m_TLy) / m_scalingH);
    radius = (std::max)(0, (std::min)(12, radius));
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            const int px = cx + dx, py = cy + dy;
            if (dx * dx + dy * dy > radius * radius || px < 0 || py < 0 ||
                px >= static_cast<int>(MAPSIZE1) || py >= static_cast<int>(MAPSIZE1)) continue;
            const int offset = 3 * (py * MAPSIZE1 + px);
            // A coloured centre alone can disappear against matching habitat
            // colours (notably the grey Eristalis adult marker). Give larger
            // markers both a light and a dark edge so they remain visible on
            // either a light or dark map without changing their stage colour.
            const int distanceSquared = dx * dx + dy * dy;
            const bool outerEdge = radius >= 3 && distanceSquared > (radius - 1) * (radius - 1);
            const bool innerEdge = radius >= 3 && distanceSquared > (radius - 2) * (radius - 2);
            for (int channel = 0; channel < 3; ++channel)
                m_idata[offset + channel] = outerEdge ? 255 : innerEdge ? 0 : AnimalColours[cref][channel];
        }
    }
}

void HabitatMap::TinySpot(int cref, int x, int y) {
    if ((x >= m_TLx) && (x < m_BRx) && (y >= m_TLy) && (y < m_BRy)) {
        int i = (int)((x - m_TLx) / m_scalingW);
        int j = (int)((y - m_TLy) / m_scalingH);
        int row;
        row = j * MAPSIZE1;

        m_idata[3 * (row + i) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row + i) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row + i) + 2] = AnimalColours[cref][2];
    }
}

void HabitatMap::SmallSpot(int cref, int x, int y) {
    if ((x >= m_TLx) && (x < m_BRx) && (y >= m_TLy) && (y < m_BRy)) {
        int i = (int)((x - m_TLx) / m_scalingW);
        int j = (int)((y - m_TLy) / m_scalingH);
        int row[3];
        row[1] = j * MAPSIZE1;
        row[0] = row[1] - MAPSIZE1;
        row[2] = row[1] + MAPSIZE1;

        if (row[0] < 0) return;
        if (row[2] > int(MAPSIZE1 * (MAPSIZE1 - 1))) return;

        //m_idata[3 * (row[0] + i + 0) + 0] = AnimalColours[cref][0];
        //m_idata[3 * (row[0] + i + 0) + 1] = AnimalColours[cref][1];
        //m_idata[3 * (row[0] + i + 0) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[0] + i + 1) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[0] + i + 1) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[0] + i + 1) + 2] = AnimalColours[cref][2];
        //m_idata[3 * (row[0] + i + 2) + 0] = AnimalColours[cref][0];
        //m_idata[3 * (row[0] + i + 2) + 1] = AnimalColours[cref][1];
        //m_idata[3 * (row[0] + i + 2) + 2] = AnimalColours[cref][2];

        m_idata[3 * (row[1] + i + 0) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[1] + i + 0) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[1] + i + 0) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[1] + i + 1) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[1] + i + 1) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[1] + i + 1) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[1] + i + 2) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[1] + i + 2) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[1] + i + 2) + 2] = AnimalColours[cref][2];

        //m_idata[3 * (row[2] + i + 0) + 0] = AnimalColours[cref][0];
        //m_idata[3 * (row[2] + i + 0) + 1] = AnimalColours[cref][1];
        //m_idata[3 * (row[2] + i + 0) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[2] + i + 1) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[2] + i + 1) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[2] + i + 1) + 2] = AnimalColours[cref][2];
        //m_idata[3 * (row[2] + i + 2) + 0] = AnimalColours[cref][0];
        //m_idata[3 * (row[2] + i + 2) + 1] = AnimalColours[cref][1];
        //m_idata[3 * (row[2] + i + 2) + 2] = AnimalColours[cref][2];
    }
}

void HabitatMap::Spot(int cref, int x, int y) {
    if ((x >= m_TLx) && (x < m_BRx) && (y >= m_TLy) && (y < m_BRy)) {
        int i = (int)((x - m_TLx) / m_scalingW);
        int j = (int)((y - m_TLy) / m_scalingH);
        int row[5];
        const int mapsize = static_cast<int>(MAPSIZE1);
        row[2] = j * mapsize;
        row[1] = row[2] - mapsize;
        row[0] = row[1] - mapsize;
        row[3] = row[2] + mapsize;
        row[4] = row[3] + mapsize;

        if (row[0] < 0) return;
        if (row[4] > static_cast<int>(MAPSIZE1 * (MAPSIZE1 - 1))) return;

        //m_idata[3 * (row[0] + i + 0) + 0] = AnimalColours[cref][0];
        //m_idata[3 * (row[0] + i + 0) + 1] = AnimalColours[cref][1];
        //m_idata[3 * (row[0] + i + 0) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[0] + i + 1) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[0] + i + 1) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[0] + i + 1) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[0] + i + 2) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[0] + i + 2) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[0] + i + 2) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[0] + i + 3) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[0] + i + 3) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[0] + i + 3) + 2] = AnimalColours[cref][2];
        //m_idata[3 * (row[0] + i + 4) + 0] = AnimalColours[cref][0];
        //m_idata[3 * (row[0] + i + 4) + 1] = AnimalColours[cref][1];
        //m_idata[3 * (row[0] + i + 4) + 2] = AnimalColours[cref][2];

        m_idata[3 * (row[1] + i + 0) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[1] + i + 0) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[1] + i + 0) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[1] + i + 1) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[1] + i + 1) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[1] + i + 1) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[1] + i + 2) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[1] + i + 2) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[1] + i + 2) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[1] + i + 3) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[1] + i + 3) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[1] + i + 3) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[1] + i + 4) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[1] + i + 4) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[1] + i + 4) + 2] = AnimalColours[cref][2];

        m_idata[3 * (row[2] + i + 0) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[2] + i + 0) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[2] + i + 0) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[2] + i + 1) + 0] = 255;
        m_idata[3 * (row[2] + i + 1) + 1] = 255;
        m_idata[3 * (row[2] + i + 1) + 2] = 255;
        m_idata[3 * (row[2] + i + 2) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[2] + i + 2) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[2] + i + 2) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[2] + i + 3) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[2] + i + 3) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[2] + i + 3) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[2] + i + 4) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[2] + i + 4) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[2] + i + 4) + 2] = AnimalColours[cref][2];

        m_idata[3 * (row[3] + i + 0) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[3] + i + 0) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[3] + i + 0) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[3] + i + 1) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[3] + i + 1) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[3] + i + 1) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[3] + i + 2) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[3] + i + 2) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[3] + i + 2) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[3] + i + 3) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[3] + i + 3) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[3] + i + 3) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[3] + i + 4) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[3] + i + 4) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[3] + i + 4) + 2] = AnimalColours[cref][2];

        //m_idata[3 * (row[4] + i + 0) + 0] = AnimalColours[cref][0];
        //m_idata[3 * (row[4] + i + 0) + 1] = AnimalColours[cref][1];
        //m_idata[3 * (row[4] + i + 0) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[4] + i + 1) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[4] + i + 1) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[4] + i + 1) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[4] + i + 2) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[4] + i + 2) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[4] + i + 2) + 2] = AnimalColours[cref][2];
        m_idata[3 * (row[4] + i + 3) + 0] = AnimalColours[cref][0];
        m_idata[3 * (row[4] + i + 3) + 1] = AnimalColours[cref][1];
        m_idata[3 * (row[4] + i + 3) + 2] = AnimalColours[cref][2];
        //m_idata[3 * (row[4] + i + 4) + 0] = AnimalColours[cref][0];
        //m_idata[3 * (row[4] + i + 4) + 1] = AnimalColours[cref][1];
        //m_idata[3 * (row[4] + i + 4) + 2] = AnimalColours[cref][2];
    }
}

void HabitatMap::ZoomIn( int X, int Y ) {
  // First back transform X & Y by the scaling factors
  X = (int) (m_TLx + X * m_scalingW);
  Y = (int) (m_TLy + Y * m_scalingH);
  // Zoom in
  if (m_Width < 200 || m_Height < 200) return;
  int NewZoom = m_Zoom + m_Zoom;
  m_Width = m_SimW / NewZoom;
  m_Height = m_SimH / NewZoom;
  m_Zoom = NewZoom;
  ChangeZoom( X, Y );
}

void HabitatMap::ZoomOut(int X, int Y) {
    // First back transform X & Y by the scaling factors
    X = (int)(m_TLx + X * m_scalingW);
    Y = (int)(m_TLy + Y * m_scalingH);
    // Zoom out
    m_Zoom /= 2;
    if (m_Zoom < 1) m_Zoom = 1; // don't go bigger than SimW
    m_Width = m_SimW / m_Zoom;
    m_Height = m_SimH / m_Zoom;
    ChangeZoom(X, Y);
}

std::string HabitatMap::getMapText(const int x, const int y) {
    std::string mytext;
    int xx, yy;
    xx = (int)(m_TLx + x * m_scalingW);
    yy = (int)(m_TLy + y * m_scalingH);
    int apolyref = m_ALandscape->SupplyPolyRef(xx, yy);
    int aUMref = m_ALandscape->SupplyUMRef(xx, yy);
    int a_ownertole = m_ALandscape->SupplyOwner_tole(xx, yy);

    mytext += "USED FOR DEBUGGING\n";
    mytext += "YOU CAN GET WHATEVER YOU\n";
    mytext += "WANT IN TERMS OF INFORMATION\n";
    mytext += "PRESENTED HERE\n";
    mytext += "x: " + std::to_string(xx) + "\n";
    mytext += "y: " + std::to_string(yy) + "\n";
    mytext += "Polygon Ref: : " + std::to_string(apolyref) + "\n";
    mytext += "UM Ref: " + std::to_string(aUMref) + "\n";
    mytext += "Owner_tole: " + std::to_string(a_ownertole) + "\n";
    std::string astr = m_ALandscape->PolytypeToString(m_ALandscape->SupplyElementType(apolyref));
    mytext += "Element Type: " + astr + "\n";
    double polyarea = m_ALandscape->SupplyPolygonArea(apolyref) / 10000.0;
    mytext += "Polygon Area (ha): " + std::to_string(polyarea) + "\n";
    astr = m_ALandscape->VegtypeToString(m_ALandscape->SupplyVegType(apolyref));
    mytext += "Veg Type: " + astr + "\n";
    astr = m_ALandscape->CropTypeToString(m_ALandscape->SupplyCropType(apolyref));
    mytext += "Crop Type: " + astr + "\n";
    mytext += "Veg. Total Biomass: " + std::to_string(m_ALandscape->SupplyVegBiomass(apolyref)) + "\n";
    mytext += "LAI Green: " + std::to_string(m_ALandscape->SupplyLAGreen(apolyref)) + "\n";
    mytext += "Veg. Dead Biomass: " + std::to_string(m_ALandscape->SupplyVegBiomass(apolyref) - m_ALandscape->SupplyGreenBiomass(apolyref)) + "\n";
    mytext += "Veg Height: " +std::to_string(m_ALandscape->SupplyVegHeight(apolyref)) + "\n";
    mytext += "Veg. Digestibility: " + std::to_string(m_ALandscape->SupplyVegDigestibility(apolyref)) + "\n";
    mytext += "Veg Density: " + std::to_string(m_ALandscape->SupplyVegDensity(apolyref)) + "\n";
    mytext += "Veg Cover: " + std::to_string(m_ALandscape->SupplyVegCover(apolyref)) + "\n";
    mytext += "Weed Biomass: " + std::to_string(m_ALandscape->SupplyWeedBiomass(apolyref)) + "\n";
    mytext += "Insect Biomass: " + std::to_string(m_ALandscape->SupplyInsects(apolyref)) + "\n";
    mytext += "Is Grazed: " + std::to_string(m_ALandscape->SupplyGrazingPressure(apolyref)) + "\n";
    mytext += "Is Patchy: ";

    if (m_ALandscape->SupplyVegPatchy(apolyref))
        mytext += "True";
    else
        mytext += "False";
    mytext += "Centroid x: " + std::to_string(m_ALandscape->SupplyCentroidX(apolyref)) + "\n";
    mytext += "Centroid y: " + std::to_string(m_ALandscape->SupplyCentroidY(apolyref)) + "\n";
    mytext += "Veg Phase: " + std::to_string(m_ALandscape->SupplyVegPhase(apolyref)) + "\n";
    //mytext += "Last Treatment: " + std::to_string(m_ALandscape->SupplyLastTreatment(apolyref,0))) + "\n";
    mytext += "Latest Sown Crop: " + std::to_string(m_ALandscape->SupplyLastSownVeg(apolyref)) + "\n";
    mytext += "Valid x: " + std::to_string(m_ALandscape->SupplyValidX(apolyref)) + "\n";
    mytext += "Valid y: " + std::to_string(m_ALandscape->SupplyValidY(apolyref)) + "\n";
    int fref = m_ALandscape->SupplyFarmOwner(apolyref);
    mytext += "Farm Owner Ref: " + std::to_string(fref) + "\n"; // lct: this might be renumbered, cannot be trusted to matched with the input file
    if (fref != -1)
    {
        mytext += "Farm Area Total (ha): " + std::to_string(m_ALandscape->SupplyFarmArea(apolyref) / 10000.0) + "\n";
        mytext += "Farm Type: " + m_ALandscape->FarmtypeToString(m_ALandscape->SupplyFarmType(apolyref)) + "\n";
        mytext += "Farm Rotation: " + m_ALandscape->SupplyFarmRotFilename(apolyref) + "\n";
    }
    else
        mytext += "Not belonging to a Farm Owner\n";
    if (cfg_pollen_nectar_on.value())
    {
        mytext += "Pollen at cell (mg/m2): " + std::to_string(round((m_ALandscape->SupplyPollenQuantity(xx, yy) * 10000)) / 10000.0) + "\n";
        mytext += "Pollen nominal for polygon (mg/m2): " + std::to_string(round((m_ALandscape->SupplyPollen(apolyref).m_quantity * 10000)) / 10000.0) + "\n";
        mytext += "Total pollen in polygon (mg): " + std::to_string(round((m_ALandscape->SupplyTotalPollen(apolyref) * 10000)) / 10000.0) + "\n";
        mytext += "Nectar at cell (mg/m2): " + std::to_string(round((m_ALandscape->SupplyNectarQuantity(xx, yy) * 10000)) / 10000.0) + "\n";
        mytext += "Nectar nominal for polygon (mg/m2): " + std::to_string(round((m_ALandscape->SupplyNectar(apolyref).m_quantity * 10000)) / 10000.0) + "\n";
        mytext += "Total nectar in polygon (mg): " + std::to_string(round((m_ALandscape->SupplyTotalNectar(apolyref) * 10000)) / 10000.0) + "\n";
    }
    if (l_pest_enable_pesticide_engine.value())
    {
        // Total pesticide load summed over all eCAGs.
        mytext += "Pesticide Load: " + std::to_string(m_ALandscape->SupplyPesticideTotal(xx, yy)) + "\n";
        mytext += "Pesticide residue in pollen: " + std::to_string(m_ALandscape->SupplyPesticidePollenTotal(xx, yy)) + "\n";
        mytext += "Pesticide residue in nectar: " + std::to_string(m_ALandscape->SupplyPesticideNectarTotal(xx, yy)) + "\n";
    }
    if (m_mainWindow->getCurrentSpecies() == TOP_Goose) {
        mytext += "Currenty Day Degrees: " + std::to_string(m_ALandscape->SupplyDayDegrees(apolyref)) + "\n";
        mytext += "Openness: " + std::to_string(m_ALandscape->SupplyOpenness(apolyref)) + "\n";
        double goosefood = m_ALandscape->SupplyBirdSeedForage(apolyref);
        mytext += "Grain food density: " + std::to_string(goosefood) + "\n";
        mytext += "Grazing food density in Kj m2: " + std::to_string(m_ALandscape->GetActualGooseGrazingForage(apolyref, gs_Pinkfoot)) + "\n";
        mytext += "Maximum goose nnumbers: " + std::to_string(m_ALandscape->GetGooseNumbers(apolyref)) + "\n";
        int goosenums = m_ALandscape->GetGooseNumbers(apolyref);
        mytext += "Max. goose density in geese/ha: " + std::to_string((double)goosenums / polyarea) + "\n";
    }
    if (m_mainWindow->getCurrentSpecies() == TOP_Hare) {
        mytext += "Hare Forage: " + std::to_string(m_ALandscape->GetHareFoodQuality(apolyref)) + "\n";
    }
    mytext += "Is Grass: ";

    if (m_ALandscape->SupplyAttIsVegGrass(apolyref))
        mytext += "True";
    else
        mytext += "False";
    mytext += "\n";
    mytext += "\n";

    return std::string(mytext.c_str());
}

std::string HabitatMap::getAnimalText(const int x, const int y) {
    std::string mytext;
    int X = (int)(m_TLx + x * m_scalingW);
    int Y = (int)(m_TLy + y * m_scalingH);

    TAnimal* animal = NULL;
    TAnimal* animal_closest = NULL;
    double dist, dist2 = 99999999999999999999.0;

    for (int i=1; i <= 6; ++i) {
        if (m_mainWindow->isAnimalChecked(i)) {
            animal = NULL;
            animal = m_mainWindow->getPopManager()->FindClosest(X, Y, i-1);
            if (animal) {
                dist = sqrt(((animal->Supply_m_Location_x() - X)* (animal->Supply_m_Location_x() - X)) + ((animal->Supply_m_Location_y() - Y)* (animal->Supply_m_Location_y() - Y)));
                if (dist < dist2)
                {
                    dist2 = dist;
                    animal_closest = animal;
                }
            }
        }
    }
    if (animal_closest != NULL) {
        mytext += "ANIMAL INFORMATION AVAILABLE FROM THE TAnimal*\n";
        mytext += "x: " + std::to_string(animal_closest->Supply_m_Location_x()) + "\n";
        mytext += "y: " + std::to_string(animal_closest->Supply_m_Location_y()) + "\n";
        mytext += "Polygon ref: " + std::to_string(animal_closest->SupplyPolygonRef()) + "\n";
        mytext += "Current State No: " + std::to_string(animal_closest->GetCurrentStateNo()) + "\n";
        mytext += "WhatState returns: " + std::to_string(animal_closest->WhatState()) + "\n";
    }
    return mytext;
}


void HabitatMap::ConvertForZoom(int &d_x, int &d_y, int x, int y)
{
    if ( ( x >= m_TLx ) && ( x < m_BRx ) && ( y >= m_TLy ) && ( y < m_BRy ) ) 
    {
        d_x = (int) (( x - m_TLx ) / m_scalingW);
        d_y = (int) (( y - m_TLy ) / m_scalingH);
    }
}
// End of preprocessed habitatmap.cpp
