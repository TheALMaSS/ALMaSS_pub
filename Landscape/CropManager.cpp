// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#include <set>
#include "ls.h"  // Must come first - brings in all ALMaSS type definitions
#include "CropManager.h"
#include <fstream>
#include <iostream>

CropManager::CropManager() {
    initFarmFuncs();
}

void CropManager::initFarmFuncs() {
    m_farmFuncs = std::map<std::string, FarmFunc>{
        { "Sleep / Wait", [](Farm* f, LE* l, double u, int d) { return f->SleepAllDay(l,u,d); } },
        { "Autumn Plough", [](Farm* f, LE* l, double u, int d) { return f->AutumnPlough(l,u,d); } },
        { "Stubble Plough", [](Farm* f, LE* l, double u, int d) { return f->StubblePlough(l,u,d); } },
        { "Stubble Cultivator Heavy", [](Farm* f, LE* l, double u, int d) { return f->StubbleCultivatorHeavy(l,u,d); } },
        { "Autumn Harrow", [](Farm* f, LE* l, double u, int d) { return f->AutumnHarrow(l,u,d); } },
        // Alias: the editor offers "Shallow Stubble Harrow" as a separate operation but
        // operations.json maps it to the same AutumnHarrow function. Both names must resolve.
        { "Shallow Stubble Harrow", [](Farm* f, LE* l, double u, int d) { return f->AutumnHarrow(l,u,d); } },
        { "Autumn Roll", [](Farm* f, LE* l, double u, int d) { return f->AutumnRoll(l,u,d); } },
        { "Preseeding Cultivator", [](Farm* f, LE* l, double u, int d) { return f->PreseedingCultivator(l,u,d); } },
        { "Preseeding Cultivator + Sow", [](Farm* f, LE* l, double u, int d) { return f->PreseedingCultivatorSow(l,u,d); } },
        { "Autumn Sow", [](Farm* f, LE* l, double u, int d) { return f->AutumnSow(l,u,d); } },
        { "Winter Plough", [](Farm* f, LE* l, double u, int d) { return f->WinterPlough(l,u,d); } },
        { "Winter Harrow", [](Farm* f, LE* l, double u, int d) { return f->WinterHarrow(l,u,d); } },
        { "Deep Plough", [](Farm* f, LE* l, double u, int d) { return f->DeepPlough(l,u,d); } },
        { "Spring Plough", [](Farm* f, LE* l, double u, int d) { return f->SpringPlough(l,u,d); } },
        { "Spring Harrow", [](Farm* f, LE* l, double u, int d) { return f->SpringHarrow(l,u,d); } },
        { "Spring Roll", [](Farm* f, LE* l, double u, int d) { return f->SpringRoll(l,u,d); } },
        { "Spring Sow", [](Farm* f, LE* l, double u, int d) { return f->SpringSow(l,u,d); } },
        { "Spring Sow With Fertilizer", [](Farm* f, LE* l, double u, int d) { return f->SpringSowWithFerti(l,u,d); } },
        { "Autumn Sow With Fertilizer", [](Farm* f, LE* l, double u, int d) { return f->AutumnSowWithFerti(l,u,d); } },
        { "Biocide Treat", [](Farm* f, LE* l, double u, int d) { return f->BiocideTreat(l,u,d); } },
        { "Organic Insecticide", [](Farm* f, LE* l, double u, int d) { return f->OrganicInsecticide(l,u,d); } },
        { "Organic Herbicide", [](Farm* f, LE* l, double u, int d) { return f->OrganicHerbicide(l,u,d); } },
        { "Organic Fungicide", [](Farm* f, LE* l, double u, int d) { return f->OrganicFungicide(l,u,d); } },
        { "Pheromone", [](Farm* f, LE* l, double u, int d) { return f->Pheromone(l,u,d); } },
        { "Row Cultivation", [](Farm* f, LE* l, double u, int d) { return f->RowCultivation(l,u,d); } },
        { "Strigling", [](Farm* f, LE* l, double u, int d) { return f->Strigling(l,u,d); } },
        { "Strigling Sow", [](Farm* f, LE* l, double u, int d) { return f->StriglingSow(l,u,d); } },
        { "Strigling Hill", [](Farm* f, LE* l, double u, int d) { return f->StriglingHill(l,u,d); } },
        { "Hilling Up", [](Farm* f, LE* l, double u, int d) { return f->HillingUp(l,u,d); } },
        { "Water", [](Farm* f, LE* l, double u, int d) { return f->Water(l,u,d); } },
        { "Swathing", [](Farm* f, LE* l, double u, int d) { return f->Swathing(l,u,d); } },
        { "Topping", [](Farm* f, LE* l, double u, int d) { return f->Topping(l,u,d); } },
        { "Harvest", [](Farm* f, LE* l, double u, int d) { return f->Harvest(l,u,d); } },
        { "Harvest Long", [](Farm* f, LE* l, double u, int d) { return f->HarvestLong(l,u,d); } },
        { "Harvest Bush Fruit", [](Farm* f, LE* l, double u, int d) { return f->HarvestBushFruit(l,u,d); } },
        { "Harvest BF Machine", [](Farm* f, LE* l, double u, int d) { return f->HarvestBF_Machine(l,u,d); } },
        { "Release Cattle", [](Farm* f, LE* l, double u, int d) { return f->CattleOut(l,u,d); } },
        { "Cattle Out Should Eat", [](Farm* f, LE* l, double u, int d) { return f->CattleOut(l,u,d,true); } },
        { "Cattle Out Low Grazing", [](Farm* f, LE* l, double u, int d) { return f->CattleOutLowGrazing(l,u,d); } },
        { "Cattle Is Out", [](Farm* f, LE* l, double u, int d) { return f->CattleIsOut(l,u,d,253); } },
        { "Cattle Is Out New", [](Farm* f, LE* l, double u, int d) { return f->CattleIsOut_new(l,u,d,253,false); } },
        { "Cattle Is Out Low", [](Farm* f, LE* l, double u, int d) { return f->CattleIsOutLow(l,u,d,253); } },
        { "Cattle Is Out Low2", [](Farm* f, LE* l, double u, int d) { return f->CattleIsOutLow2(l,u,d,253,0); } },
        { "Pigs Out", [](Farm* f, LE* l, double u, int d) { return f->PigsOut(l,u,d); } },
        { "Pigs Are Out", [](Farm* f, LE* l, double u, int d) { return f->PigsAreOut(l,u,d); } },
        // Keeps the pigs out: PigsAreOutForced does that day's grazing and always returns false,
        // because the hardcoded crops call it daily, ignore the result and stop the loop on a date
        // of their own. Here false would mean "retry tomorrow" for ever, so the step never ended.
        // Succeed on the window's last day instead, so "keep the pigs out until dd/MM" means just that.
        { "Pigs Are Out Forced", [](Farm* f, LE* l, double u, int d) { f->PigsAreOutForced(l,u,d); return d <= 0; } },
        { "Cut to Hay", [](Farm* f, LE* l, double u, int d) { return f->CutToHay(l,u,d); } },
        { "Cut Weeds", [](Farm* f, LE* l, double u, int d) { return f->CutWeeds(l,u,d); } },
        { "Cut to Silage", [](Farm* f, LE* l, double u, int d) { return f->CutToSilage(l,u,d); } },
        { "Cut Orchard Vegetation", [](Farm* f, LE* l, double u, int d) { return f->CutOrch(l,u,d); } },
        { "Straw Chopping", [](Farm* f, LE* l, double u, int d) { return f->StrawChopping(l,u,d); } },
        { "Hay Turning", [](Farm* f, LE* l, double u, int d) { return f->HayTurning(l,u,d); } },
        { "Hay Bailing", [](Farm* f, LE* l, double u, int d) { return f->HayBailing(l,u,d); } },
        { "Burn Straw Stubble", [](Farm* f, LE* l, double u, int d) { return f->BurnStrawStubble(l,u,d); } },
        { "Burn Top", [](Farm* f, LE* l, double u, int d) { return f->BurnTop(l,u,d); } },
        { "Stubble Harrowing", [](Farm* f, LE* l, double u, int d) { return f->StubbleHarrowing(l,u,d); } },
        { "Bed Forming", [](Farm* f, LE* l, double u, int d) { return f->BedForming(l,u,d); } },
        { "Shallow Harrow", [](Farm* f, LE* l, double u, int d) { return f->ShallowHarrow(l,u,d); } },
        { "Heavy Cultivator Aggregate", [](Farm* f, LE* l, double u, int d) { return f->HeavyCultivatorAggregate(l,u,d); } },
        { "Flower Cutting", [](Farm* f, LE* l, double u, int d) { return f->FlowerCutting(l,u,d); } },
        { "Bulb Harvest", [](Farm* f, LE* l, double u, int d) { return f->BulbHarvest(l,u,d); } },
        { "Straw Covering", [](Farm* f, LE* l, double u, int d) { return f->StrawCovering(l,u,d); } },
        { "Straw Removal", [](Farm* f, LE* l, double u, int d) { return f->StrawRemoval(l,u,d); } },
        { "Irrigation Start", [](Farm* f, LE* l, double u, int d) { return f->IrrigationStart(l,u,d); } },
        { "Irrigation", [](Farm* f, LE* l, double u, int d) { return f->Irrigation(l,u,d,0); } },
        { "Pruning", [](Farm* f, LE* l, double u, int d) { return f->Pruning(l,u,d); } },
        { "Shredding", [](Farm* f, LE* l, double u, int d) { return f->Shredding(l,u,d); } },
        { "Leaf Thinning", [](Farm* f, LE* l, double u, int d) { return f->LeafThinning(l,u,d); } },
        { "Green Harvest", [](Farm* f, LE* l, double u, int d) { return f->GreenHarvest(l,u,d); } },
        { "Fruit Harvest", [](Farm* f, LE* l, double u, int d) { return f->FruitHarvest(l,u,d); } },
        { "Suckering", [](Farm* f, LE* l, double u, int d) { return f->Suckering(l,u,d); } },
        { "Mowing", [](Farm* f, LE* l, double u, int d) { return f->Mowing(l,u,d); } },

        // Aliases for operations the editor offers under a different display name. The lookup is
        // by the node's display name, so both spellings must resolve or the operation is silently
        // skipped. Keep these in step with operations.json.
        { "Biocide", [](Farm* f, LE* l, double u, int d) { return f->BiocideTreat(l,u,d); } },
        { "Burn Tops", [](Farm* f, LE* l, double u, int d) { return f->BurnTop(l,u,d); } },
        { "Harvest (Long Duration)", [](Farm* f, LE* l, double u, int d) { return f->HarvestLong(l,u,d); } },
        { "Harvest Bush Fruit (Hand)", [](Farm* f, LE* l, double u, int d) { return f->HarvestBushFruit(l,u,d); } },
        { "Harvest Bush Fruit (Machine)", [](Farm* f, LE* l, double u, int d) { return f->HarvestBF_Machine(l,u,d); } },
        { "Pheromone Treatment", [](Farm* f, LE* l, double u, int d) { return f->Pheromone(l,u,d); } },
        { "Strigling + Hill", [](Farm* f, LE* l, double u, int d) { return f->StriglingHill(l,u,d); } },
        { "Strigling + Sow", [](Farm* f, LE* l, double u, int d) { return f->StriglingSow(l,u,d); } },
        { "Fiber Covering", [](Farm* f, LE* l, double u, int d) { return f->FiberCovering(l,u,d); } },
        { "Fiber Removal", [](Farm* f, LE* l, double u, int d) { return f->FiberRemoval(l,u,d); } },
        { "Harvest Shoots", [](Farm* f, LE* l, double u, int d) { return f->HarvestShoots(l,u,d); } },
        { "Manual Harvest", [](Farm* f, LE* l, double u, int d) { return f->ManualHarvest(l,u,d); } },
        { "Manual Weeding", [](Farm* f, LE* l, double u, int d) { return f->ManualWeeding(l,u,d); } },

        // Fertilizers
        { "FP NPKS", [](Farm* f, LE* l, double u, int d) { return f->FP_NPKS(l,u,d); } },
        { "FP NPK", [](Farm* f, LE* l, double u, int d) { return f->FP_NPK(l,u,d); } },
        { "FP NK", [](Farm* f, LE* l, double u, int d) { return f->FP_NK(l,u,d); } },
        { "NK", [](Farm* f, LE* l, double u, int d) { return f->NK(l,u,d); } },
        { "FP N", [](Farm* f, LE* l, double u, int d) { return f->FP_N(l,u,d); } },
        { "FP PK", [](Farm* f, LE* l, double u, int d) { return f->FP_PK(l,u,d); } },
        { "FP P", [](Farm* f, LE* l, double u, int d) { return f->FP_P(l,u,d); } },
        { "FP K", [](Farm* f, LE* l, double u, int d) { return f->FP_K(l,u,d); } },
        { "FP SK", [](Farm* f, LE* l, double u, int d) { return f->FP_SK(l,u,d); } },
        { "FP Slurry", [](Farm* f, LE* l, double u, int d) { return f->FP_Slurry(l,u,d); } },
        { "FP Manganese Sulphate", [](Farm* f, LE* l, double u, int d) { return f->FP_ManganeseSulphate(l,u,d); } },
        { "FP Boron", [](Farm* f, LE* l, double u, int d) { return f->FP_Boron(l,u,d); } },
        { "FP Ammonium Sulphate", [](Farm* f, LE* l, double u, int d) { return f->FP_AmmoniumSulphate(l,u,d); } },
        { "Ammonium Sulphate", [](Farm* f, LE* l, double u, int d) { return f->AmmoniumSulphate(l,u,d); } },
        { "FP Manure", [](Farm* f, LE* l, double u, int d) { return f->FP_Manure(l,u,d); } },
        { "Manure", [](Farm* f, LE* l, double u, int d) { return f->Manure(l,u,d); } },
        { "FP Green Manure", [](Farm* f, LE* l, double u, int d) { return f->FP_GreenManure(l,u,d); } },
        { "Green Manure", [](Farm* f, LE* l, double u, int d) { return f->GreenManure(l,u,d); } },
        { "FP Sludge", [](Farm* f, LE* l, double u, int d) { return f->FP_Sludge(l,u,d); } },
        { "Sludge", [](Farm* f, LE* l, double u, int d) { return f->Sludge(l,u,d); } },
        { "FP RSM", [](Farm* f, LE* l, double u, int d) { return f->FP_RSM(l,u,d); } },
        { "RSM", [](Farm* f, LE* l, double u, int d) { return f->RSM(l,u,d); } },
        { "FP Calcium", [](Farm* f, LE* l, double u, int d) { return f->FP_Calcium(l,u,d); } },
        { "Calcium", [](Farm* f, LE* l, double u, int d) { return f->Calcium(l,u,d); } },
        { "FA NK", [](Farm* f, LE* l, double u, int d) { return f->FA_NK(l,u,d); } },
        { "FA NPKS", [](Farm* f, LE* l, double u, int d) { return f->FA_NPKS(l,u,d); } },
        { "NPKS", [](Farm* f, LE* l, double u, int d) { return f->NPKS(l,u,d); } },
        { "FA NPK", [](Farm* f, LE* l, double u, int d) { return f->FA_NPK(l,u,d); } },
        { "NPK", [](Farm* f, LE* l, double u, int d) { return f->NPK(l,u,d); } },
        { "FA PK", [](Farm* f, LE* l, double u, int d) { return f->FA_PK(l,u,d); } },
        { "PK", [](Farm* f, LE* l, double u, int d) { return f->PK(l,u,d); } },
        { "FA P", [](Farm* f, LE* l, double u, int d) { return f->FA_P(l,u,d); } },
        { "P", [](Farm* f, LE* l, double u, int d) { return f->P(l,u,d); } },
        { "FA K", [](Farm* f, LE* l, double u, int d) { return f->FA_K(l,u,d); } },
        { "K", [](Farm* f, LE* l, double u, int d) { return f->K(l,u,d); } },
        { "FA SK", [](Farm* f, LE* l, double u, int d) { return f->FA_SK(l,u,d); } },
        { "SK", [](Farm* f, LE* l, double u, int d) { return f->SK(l,u,d); } },
        { "FA Slurry", [](Farm* f, LE* l, double u, int d) { return f->FA_Slurry(l,u,d); } },
        { "Slurry", [](Farm* f, LE* l, double u, int d) { return f->Slurry(l,u,d); } },
        { "FA Manganese Sulphate", [](Farm* f, LE* l, double u, int d) { return f->FA_ManganeseSulphate(l,u,d); } },
        { "Manganese Sulphate", [](Farm* f, LE* l, double u, int d) { return f->ManganeseSulphate(l,u,d); } },
        { "FA Ammonium Sulphate", [](Farm* f, LE* l, double u, int d) { return f->FA_AmmoniumSulphate(l,u,d); } },
        { "FA Manure", [](Farm* f, LE* l, double u, int d) { return f->FA_Manure(l,u,d); } },
        { "FA Green Manure", [](Farm* f, LE* l, double u, int d) { return f->FA_GreenManure(l,u,d); } },
        { "FA Sludge", [](Farm* f, LE* l, double u, int d) { return f->FA_Sludge(l,u,d); } },
        { "FA RSM", [](Farm* f, LE* l, double u, int d) { return f->FA_RSM(l,u,d); } },
        { "FA Calcium", [](Farm* f, LE* l, double u, int d) { return f->FA_Calcium(l,u,d); } },
        { "FP Cu", [](Farm* f, LE* l, double u, int d) { return f->FP_Cu(l,u,d); } },
        { "FA N", [](Farm* f, LE* l, double u, int d) { return f->FA_N(l,u,d); } },
        { "N", [](Farm* f, LE* l, double u, int d) { return f->N(l,u,d); } },
        { "FA Cu", [](Farm* f, LE* l, double u, int d) { return f->FA_Cu(l,u,d); } },
        { "Cu", [](Farm* f, LE* l, double u, int d) { return f->Cu(l,u,d); } },
        { "FA Boron", [](Farm* f, LE* l, double u, int d) { return f->FA_Boron(l,u,d); } },
        { "Boron", [](Farm* f, LE* l, double u, int d) { return f->Boron(l,u,d); } },
        { "FA PKS", [](Farm* f, LE* l, double u, int d) { return f->FA_PKS(l,u,d); } },
        { "PKS", [](Farm* f, LE* l, double u, int d) { return f->PKS(l,u,d); } },
        { "NC", [](Farm* f, LE* l, double u, int d) { return f->NC(l,u,d); } },
        { "NS", [](Farm* f, LE* l, double u, int d) { return f->NS(l,u,d); } },
        { "Liquid NH3", [](Farm* f, LE* l, double u, int d) { return f->LiquidNH3(l,u,d); } },
        { "FP PKS", [](Farm* f, LE* l, double u, int d) { return f->FP_PKS(l,u,d); } },
        { "FP Liquid NH3", [](Farm* f, LE* l, double u, int d) { return f->FP_LiquidNH3(l,u,d); } },
        { "FP NC", [](Farm* f, LE* l, double u, int d) { return f->FP_NC(l,u,d); } },
        { "FP NS", [](Farm* f, LE* l, double u, int d) { return f->FP_NS(l,u,d); } },

        // Pesticide operations, connected to the eCAGs implementation.
        //
        // Organic farms route through ApplyPesticideOrganic so the field is traced with the ORGANIC
        // FarmToDo code rather than product_treat. This matters because other species switch on
        // FarmToDo: Skylark groups org_* with insecticide_treat and applies direct mortality, while
        // product_treat sits in its non-mortality group. Tracing product_treat on an organic crop
        // would therefore silently remove skylark mortality there.
        //
        // Molluscicide and Growth Regulator always use the conventional entry point because no
        // org_molluscicide / org_growthregulator trace code exists. This matches the hardcoded
        // organic crops (DK_OBushFruit_Perm1/2, DK_OCabbages, DK_OFodderBeet, DK_OSugarBeets), which
        // all call ApplyPesticide() for molluscicide. The organic/conventional PRODUCT POOL is not
        // chosen here in any case -- getPreferredPesticide() keys it on Farm::IsOrganicFarm().
        { "Insecticide", [](Farm* f, LE* l, double u, int d) {
            return f->IsOrganicFarm()
                ? f->ApplyPesticideOrganic(l, u, d, PesticideType::Insecticide, org_insecticide)
                : f->ApplyPesticide(l, u, d, PesticideType::Insecticide); } },
        { "Herbicide", [](Farm* f, LE* l, double u, int d) {
            return f->IsOrganicFarm()
                ? f->ApplyPesticideOrganic(l, u, d, PesticideType::Herbicide, org_herbicide)
                : f->ApplyPesticide(l, u, d, PesticideType::Herbicide); } },
        { "Fungicide", [](Farm* f, LE* l, double u, int d) {
            return f->IsOrganicFarm()
                ? f->ApplyPesticideOrganic(l, u, d, PesticideType::Fungicide, org_fungicide)
                : f->ApplyPesticide(l, u, d, PesticideType::Fungicide); } },
        { "Molluscicide", [](Farm* f, LE* l, double u, int d) {
            return f->ApplyPesticide(l, u, d, PesticideType::Molluscicide); } },
        // A herbicide that kills the standing crop, as when a catch crop is destroyed with glyphosate
        // before the next crop: the herbicide as above, then the vegetation is removed (Farm::HerbicideBurndown).
        { "Herbicide Burn-down", [](Farm* f, LE* l, double u, int d) { return f->HerbicideBurndown(l, u, d); } },
        // A branch of the plan where the farmer does nothing. The flowchart still needs a node to
        // route through -- "if the soil is not clay, skip the row cultivation" is drawn as a step
        // that does nothing and carries on -- so this has to succeed rather than be absent.
        //
        // Returning true is the whole point. An operation that returns false means "could not be
        // done today", and ExecuteOpNode reschedules it for tomorrow; an unregistered name also
        // returns false, so leaving this out does not merely skip the step, it stalls that branch
        // of the plan for good, retrying every day for the rest of the run.
        { "Do nothing", [](Farm*, LE*, double, int) { return true; } },
        { "Growth Regulator", [](Farm* f, LE* l, double u, int d) {
            return f->ApplyPesticide(l, u, d, PesticideType::GrowthRegulator); } }
    };

    // Operations whose behaviour depends on a value the crop author supplies. Where the plain
    // entry above hardcodes a default -- 253 is 10 September, the usual last day of grazing --
    // these let a node override it with its "op_value". A node without op_value keeps using the
    // entry above, so nothing changes for plans that do not set one.
    //
    // NB the grazing functions also take a per-field "should eat" flag, which the hardcoded crops
    // maintain from the vegetation height. That is field state rather than an author choice, so
    // it is not exposed here and keeps its default.
    m_farmFuncsWithArg = std::map<std::string, FarmFuncArg>{
        // a_max: the last day of year the cattle may stay out
        { "Cattle Is Out",      [](Farm* f, LE* l, double u, int d, int v) { return f->CattleIsOut(l,u,d,v); } },
        { "Cattle Is Out New",  [](Farm* f, LE* l, double u, int d, int v) { return f->CattleIsOut_new(l,u,d,v,false); } },
        { "Cattle Is Out Low",  [](Farm* f, LE* l, double u, int d, int v) { return f->CattleIsOutLow(l,u,d,v); } },
        { "Cattle Is Out Low2", [](Farm* f, LE* l, double u, int d, int v) { return f->CattleIsOutLow2(l,u,d,v,0); } },
        // the irrigation amount
        { "Irrigation",         [](Farm* f, LE* l, double u, int d, int v) { return f->Irrigation(l,u,d,v); } },
    };

    // Grazing operations. These are told whether the sward is worth eating, via the per-field
    // latch GenericCrop maintains -- without it the animals are turned out but never reduce the
    // vegetation. Only CattleOut(...,bool) and CattleIsOut_new take that flag; the other variants
    // ignore it and are listed here purely so the latch is kept up to date whichever the author
    // chooses. v is the last day of year the animals may stay out.
    m_farmFuncsGrazing = std::map<std::string, FarmFuncGraze>{
        { "Release Cattle",         [](Farm* f, LE* l, double u, int d, int,  bool e) { return f->CattleOut(l,u,d,e); } },
        { "Cattle Out Should Eat",  [](Farm* f, LE* l, double u, int d, int,  bool)   { return f->CattleOut(l,u,d,true); } },
        { "Cattle Out Low Grazing", [](Farm* f, LE* l, double u, int d, int,  bool)   { return f->CattleOutLowGrazing(l,u,d); } },
        { "Cattle Is Out",          [](Farm* f, LE* l, double u, int d, int v, bool)  { return f->CattleIsOut(l,u,d,v); } },
        { "Cattle Is Out New",      [](Farm* f, LE* l, double u, int d, int v, bool e){ return f->CattleIsOut_new(l,u,d,v,e); } },
        { "Cattle Is Out Low",      [](Farm* f, LE* l, double u, int d, int v, bool)  { return f->CattleIsOutLow(l,u,d,v); } },
        { "Cattle Is Out Low2",     [](Farm* f, LE* l, double u, int d, int v, bool)  { return f->CattleIsOutLow2(l,u,d,v,0); } },
        { "Pigs Out",               [](Farm* f, LE* l, double u, int d, int,  bool)   { return f->PigsOut(l,u,d); } },
        { "Pigs Are Out",           [](Farm* f, LE* l, double u, int d, int,  bool)   { return f->PigsAreOut(l,u,d); } },
        { "Pigs Are Out Forced",    [](Farm* f, LE* l, double u, int d, int,  bool)   { f->PigsAreOutForced(l,u,d); return d <= 0; } },   // see above
    };
}

bool CropManager::LoadCropConfig(const std::string& crop_name, const std::string& json_file) {
    std::ifstream file(json_file);
    if (!file.is_open()) {
        std::cerr << "Failed to open crop config: " << json_file << std::endl;
        return false;
    }

    try {
        json config;
        file >> config;
        m_crop_configs[crop_name] = config;
        // std::cout << "Loaded crop config: " << crop_name << std::endl;
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "Error parsing JSON config: " << e.what() << std::endl;
        return false;
    }
}
/**
\brief Whether the operation named a_name sows the crop.

An explicit list rather than "the name contains Sow", so that a new operation counts as a sowing only
by a deliberate choice. GenericCrop applies seed coating after these (see Farm::IsSeedCoatedCrop).
The hardcoded crops coated after Autumn Sow, Spring Sow, Spring Sow With Fertilizer and Preseeding
Cultivator + Sow; the other three sow as well.
*/
bool CropManager::IsSowingOperation(const std::string& a_name)
{
    static const std::set<std::string> sowing = {
        "Autumn Sow", "Autumn Sow With Fertilizer", "Preseeding Cultivator + Sow",
        "Spring Sow", "Spring Sow With Fertilizer", "Strigling + Sow", "Strigling Sow" };
    return sowing.count(a_name) > 0;
}

/**
\brief Whether the operation named a_name harvests the crop -- where a patchy crop stops being patchy.

An explicit list for the same reason as IsSowingOperation(). The hardcoded patchy crops (beets, legumes, potatoes,
carrots, cabbage) cleared patchiness after Harvest, HarvestLong or ManualHarvest; the bush-fruit harvests are the
hand and machine pickings of peas and berries, and the bulb harvest lifts the crop.
*/
bool CropManager::IsHarvestOperation(const std::string& a_name)
{
    static const std::set<std::string> harvest = {
        "Harvest", "Harvest Long", "Harvest (Long Duration)", "Manual Harvest", "Bulb Harvest",
        "Harvest Bush Fruit", "Harvest Bush Fruit (Hand)", "Harvest BF Machine", "Harvest Bush Fruit (Machine)" };
    return harvest.count(a_name) > 0;
}
