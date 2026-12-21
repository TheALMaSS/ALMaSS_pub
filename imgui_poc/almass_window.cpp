// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// Proof-of-concept: Main application window implementation
// This file replaces qt/mainwindow.cpp

#include "almass_window.h"
#include "map_renderer.h"
#include "plot_panel.h"
#include "habitatmap_imgui.h"
#include "animal_colours.h"
#include "../ALMaSSDefines.h"
//#include "../BatchALMaSS/ALMaSS_Setup.h"
#include "../Landscape/ls.h"

#include <fstream>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cmath>

#include "../Landscape/pesticide.h"

#include "../BatchALMaSS/BinaryMapBase.h"
#include "../BatchALMaSS/MovementMap.h"
#include "../BatchALMaSS/PopulationManager.h"
#include "../BatchALMaSS/RunSetup.h"
#include "../Vole/GeneticMaterial.h"
#include "../Skylark/skylarks_all.h"
#include "../Vole/vole_all.h"
#include "../Vole/VolePopulationManager.h"
#include "../Vole/Predators.h"
#include "../Beetles/Bembidion_All.h"
#include "../Hare/Hare_All.h"
#include "../Spiders/Spider_BaseClasses.h"
#include "../Spiders/Erigone.h"
#include "../Spiders/Erigone_Population_Manager.h"
#include "../BatchALMaSS/CurveClasses.h"
#include "../People/Farmers/Farmer.h"
#include "../People/Farmers/SocialNetworks.h"
#include "../RodenticideModelling/RodenticidePredators.h"
#include "../SubPopulation/SubPopulation.h"
#include "../SubPopulation/SubPopulation_Population_Manager.h"
#include "../Collembola/Collembola.h"
#include "../Collembola/Collembola_Population_Manager.h"
#include "../Osmia/Osmia.h"
#include "../Osmia/Osmia_Population_Manager.h"

// Config variables (same as Qt version)
CfgInt cfg_small_spot_population_size("SMALL_SPOT_POPULATION_SIZE", CFG_CUSTOM, 1000);
CfgInt cfg_tiny_spot_population_size("TINY_SPOT_POPULATION_SIZE", CFG_CUSTOM, 10000);

extern CfgBool l_pest_enable_pesticide_engine;
extern int g_pest_NoPPPs;
extern CfgBool cfg_rodenticide_enable;
extern CfgBool cfg_pollen_nectar_on;
static CfgBool cfg_dumpmap("G_DUMPMAP", CFG_CUSTOM, false);
static CfgInt cfg_dumpmapstart("G_DUMPMAPSTART", CFG_CUSTOM, 0);
static CfgInt cfg_dumpmapend("G_DUMPMAPEND", CFG_CUSTOM, 730);
static CfgInt cfg_dumpmapstep("G_DUMPMAPSTEP", CFG_CUSTOM, 15);
extern CfgBool cfg_AorOutput_used;
CfgStr cfg_AORProbeName("AOR_PROBE_NAME", CFG_CUSTOM, "AOR_Probe.txt");
CfgStr cfg_ProbeName("PROBE_NAME", CFG_CUSTOM, "Probe.res");
CfgBool cfg_OldProbeNames("OLDSTYLEPROBENAMES", CFG_CUSTOM, true);
CfgInt cfg_SimulationNoProbes("SIMULATION_NO_PROBES", CFG_CUSTOM, 0);
CfgArray_Str cfg_SimulationProbeFiles("SIMULATION_PROBE_FILES", CFG_CUSTOM, 0, {});
CfgStr cfg_SimulationResultsDir("SIMULATION_RESULTS_DIR", CFG_CUSTOM, "");
CfgInt cfg_SimulationNoPredProbes("SIMULATION_NO_PRED_PROBES", CFG_CUSTOM, 0);
CfgArray_Str cfg_SimulationPredProbeFiles("SIMULATION_PRED_PROBE_FILES", CFG_CUSTOM, 0, {});
CfgStr cfg_SimulationPredResultsDir("SIMULATION_PRED_RESULTS_DIR", CFG_CUSTOM, "");

extern TTypesOfPopulation g_Species;

std::unordered_set<TTypesOfPopulation> EggListPopulation{
    TOP_Beetle,
    TOP_Bembidion,
    TOP_Ladybird
};

ALMaSS_MathFuncs g_AlmassMathFuncs;
namespace {
const char* const MapViewNames[] = {
    "Landscape habitats", "Vegetation type", "Vegetation biomass", "Farm ownership",
    "Pesticide load", "Soil type", "Pollen", "Nectar", "Aphids", "Insect biomass"
};
static_assert(sizeof(MapViewNames) / sizeof(MapViewNames[0]) == MapViewCount);

// Species offered in the selector: "None" (landscape only) and the seven species models of this release.
// SpeciesNumbers gives the SIMULATION_SPECIES number (TTypesOfPopulation) of each entry.
const char* const SpeciesNames[] = {
    "None", "Skylark", "Field vole", "Erigone atra", "Bembidion lampros", "Brown hare", "Osmia bicornis", "Collembola"
};
const int SpeciesNumbers[] = { -1, TOP_Skylark, TOP_Vole, TOP_Erigone, TOP_Bembidion, TOP_Hare, TOP_Osmia, TOP_Collembola };
static_assert(sizeof(SpeciesNames) / sizeof(SpeciesNames[0]) == sizeof(SpeciesNumbers) / sizeof(SpeciesNumbers[0]));
}
std::shared_ptr<Population_Manager_Base> g_AManager;
int g_torun;

#include <filesystem>
#include <stdio.h>

// ImGui includes
#include "imgui.h"
#include "imgui_stdlib.h"

ALMaSSWindow::ALMaSSWindow(const char* configurationFile, const char* errorFileName)
    : m_show_menu_bar(true)
    , m_show_map_window(true)
    , m_show_plot_window(true)
    , m_Paused(false)
    , m_StopSignal(false)
    , m_SimInitiated(false)
    , m_SimRunning(false)
    , m_Videocount(0)
    , m_torun(0)
    , m_time(0)
    , m_Year(0)
    , m_Steps(1)
    , m_iterateIndex(0)  // Default to Year
    , m_currentSimDay(0)
    , m_NoProbes(0)
    , m_ProbesSet(false)
    , m_NoPredProbes(0)
    , m_BatchRun(false)
    , m_currentSpecies(-1)
    , m_lifestagelists(0)
    , drawingMap(true)
    , m_ALandscape(nullptr)
    , m_PopulationManagerList(nullptr)
    , m_plotmax_x(0.0)
    , m_plotmax_y(0.0)
    , m_reploty(true)
    , m_currentView(0)
    , m_currentSubValue(0)
    , m_infoText("")
    , m_show_info_window(false)
{
    // Initialize HabitatMap
    m_habMap = new HabitatMap;
    m_habMap->m_mainWindow = this; // Set the window pointer for HabitatMap callbacks

    // Must come first. Used by the configurator below.
    g_msg = CreateErrorMsg();
    g_msg->SetFilename(errorFileName);
    g_msg->SetWarnLevel(WARN_MSG);

    g_cfg = CreateConfigurator();
    g_cfg->ReadSymbols(configurationFile);

    m_PopulationManagerList = new PopulationManagerList;

    // Initialize components
    m_MapRenderer = std::make_unique<MapRenderer>();
    m_PlotPanel = std::make_unique<PlotPanel>();

    // Initialize file arrays
    for (int i = 0; i < 100; i++) {
        m_files[i] = nullptr;
        m_Predfiles[i] = nullptr;
    }
    m_ResultsDir[0] = '\0';
    m_PredResultsDir[0] = '\0';

    // Initialize life stage checkboxes
    for (int i = 0; i < 14; i++) {
        m_animalChecked[i] = true;  // All checked by default
        m_lifeStageNames[i] = "";
    }
}

ALMaSSWindow::~ALMaSSWindow()
{
    m_StopSignal = true;
    CloseDownSim();
    delete m_habMap;
    delete m_PopulationManagerList;
}

void ALMaSSWindow::render()
{
    // Run one simulation step if simulation is running and not paused
    if (m_SimRunning && !m_Paused && m_currentSimDay < m_torun) {
        RunTheSim();
    }

    // Main menu bar
    if (m_show_menu_bar) {
        renderMenuBar();
    }

    // Note: Docking requires ImGui docking branch - commented out for standard ImGui
    // For now, windows will be floating instead of docked

    /* Docking code - requires docking branch:
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDocking;
    window_flags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse;
    window_flags |= ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
    window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    ImGui::Begin("DockSpace", nullptr, window_flags);
    ImGui::PopStyleVar(3);

    ImGuiID dockspace_id = ImGui::GetID("ALMaSSDockSpace");
    ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);

    ImGui::End();
    */

    // Render individual windows
    if (m_show_map_window) {
        renderMapWindow();
    }

    if (m_show_plot_window) {
        renderPlotWindow();
    }

    // Control panel
    renderControlPanel();

    // Status bar
    renderStatusBar();

    // Info window (shows map/animal info on click)
    if (m_show_info_window) {
        renderInfoWindow();
    }
}

void ALMaSSWindow::renderMenuBar()
{
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("Simulation")) {
            if (ImGui::MenuItem("Start", "Ctrl+S", false, !m_SimInitiated || m_StopSignal)) {
                onStartSimulation();
            }
            if (ImGui::MenuItem("Pause", "Ctrl+P", m_Paused, m_SimRunning && !m_StopSignal)) {
                onPauseSimulation();
            }
            if (ImGui::MenuItem("Continue", "Ctrl+C", false, m_SimInitiated && !m_StopSignal && (m_Paused || !m_SimRunning))) {
                onContinueSimulation();
            }
            if (ImGui::MenuItem("Stop", "Ctrl+T", false, m_SimInitiated)) {
                onStopSimulation();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Screenshot", "Ctrl+Shift+S")) {
                onTakeScreenshot();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Exit", "Alt+F4")) {
                // Signal exit
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View")) {
            for (int view = 0; view < IM_ARRAYSIZE(MapViewNames); ++view) {
                if (ImGui::MenuItem(MapViewNames[view], nullptr, m_currentView == view))
                    onChangeView(view);
            }
            ImGui::EndMenu();
        }


        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("About")) {
                // Show about dialog
            }
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
}

/** \brief Draws the colour bar of HabitatMap::ResourceColour's log scale from 0 to a_upper, labelled in a_unit. */
static void DrawLogScaleLegend(const char* a_id, double a_upper, const char* a_unit)
{
    const ImVec2 legendPos = ImGui::GetCursorScreenPos();
    const float legendWidth = (std::min)(230.0f, ImGui::GetContentRegionAvail().x);
    const float legendHeight = 12.0f;
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    constexpr int legendSteps = 64;
    for (int step = 0; step < legendSteps; ++step) {
        const double fraction = static_cast<double>(step) / (legendSteps - 1);
        const double value = a_upper > 0.0 ? std::expm1(fraction * std::log1p(a_upper)) : 0.0;
        uchar red, green, blue;
        HabitatMap::ResourceColour(value, a_upper, red, green, blue);
        const float x0 = legendPos.x + legendWidth * step / legendSteps;
        const float x1 = legendPos.x + legendWidth * (step + 1) / legendSteps;
        drawList->AddRectFilled(ImVec2(x0, legendPos.y), ImVec2(x1, legendPos.y + legendHeight),
            IM_COL32(red, green, blue, 255));
    }
    drawList->AddRect(ImVec2(legendPos.x, legendPos.y),
        ImVec2(legendPos.x + legendWidth, legendPos.y + legendHeight), IM_COL32(180, 180, 180, 255));
    ImGui::InvisibleButton(a_id, ImVec2(legendWidth, legendHeight));
    ImGui::Text("0");
    ImGui::SameLine(legendWidth - 70.0f);
    ImGui::Text("%.4g %s", a_upper, a_unit);
}

void ALMaSSWindow::renderMapWindow()
{
    // Set default window size on first use
    ImGui::SetNextWindowSize(ImVec2(800, 800), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(50, 50), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin("Landscape Map", &m_show_map_window)) {
        ImGui::End();
        return;
    }

    // Map rendering happens here
    ImGui::SetNextItemWidth(230);
    int selectedView = m_currentView;
    if (ImGui::Combo("Map layer", &selectedView, MapViewNames, IM_ARRAYSIZE(MapViewNames)))
        onChangeView(selectedView);
    if (m_currentView == MapViewPesticideLoad) {
        if (!l_pest_enable_pesticide_engine.value() && !cfg_rodenticide_enable.value())
            ImGui::TextWrapped("Pesticides are disabled in this configuration; this layer will be black.");
        else
            ImGui::TextWrapped("Pesticide residue: black = zero, brighter red = higher total load. Rodenticide uses magenta.");
    } else if (m_currentView == MapViewPollen || m_currentView == MapViewNectar) {
        if (!cfg_pollen_nectar_on.value())
            ImGui::TextWrapped("Pollen and nectar resources are disabled in this configuration.");
        ImGui::TextWrapped("Remaining resource at each cell. Black = zero; purple through orange to pale yellow = increasing amount.");
        m_habMap->currentView = m_currentView;
        m_habMap->PrepareResourceScale();

        bool lockScale = m_habMap->IsResourceScaleLocked();
        if (ImGui::Checkbox("Lock resource colour scale", &lockScale))
            m_habMap->SetResourceScaleLocked(lockScale);
        ImGui::SameLine();
        if (ImGui::Button("Recalculate scale"))
            m_habMap->RecalculateResourceScale();

        const double upper = m_habMap->ResourceScaleMaximum();
        ImGui::Text("Log scale, positive-resource 99th percentile: %.4g mg/m2", upper);
        DrawLogScaleLegend("##resource-scale-legend", upper, "mg/m2");
        ImGui::TextWrapped("Values above the displayed maximum use the final colour. Unlock the scale to adapt it to the current date and visible area.");
    } else if (m_currentView == MapViewVegetationType || m_currentView == MapViewFarmOwnership) {
        ImGui::TextWrapped("Colours distinguish categories. Left-click the map to inspect vegetation or ownership.");
    }
    if ((m_currentSpecies == TOP_Aphid || m_currentSpecies == TOP_Collembola) && m_AManager && m_habMap) {
        ImGui::TextWrapped("Tint over the layer: animals per grid cell of the life stages ticked in the Control Panel "
            "(log scale to the 99th percentile of the visible cells). Untick every stage to see the layer alone.");
        DrawLogScaleLegend("##grid-tint-legend", m_habMap->GridTintMaximum(), "per cell");
    }
    if (m_MapRenderer && m_ALandscape && m_habMap) {
        // Update HabitatMap view and draw
        m_habMap->currentView = m_currentView;
        m_habMap->DrawLandscape();

        // Draw animals on top of the landscape
        ShowAnimals(m_habMap);

        // Render using MapRenderer with HabitatMap's image buffer
        m_MapRenderer->render(m_ALandscape, m_currentView, m_habMap->imageData());

        // Handle mouse clicks on map for info display
        if (ImGui::IsItemHovered()) {
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                // Get mouse position relative to image
                ImVec2 mouse_pos = ImGui::GetMousePos();
                ImVec2 image_min = ImGui::GetItemRectMin();
                ImVec2 image_max = ImGui::GetItemRectMax();

                // Calculate relative position in image (0.0 to 1.0)
                float rel_x = (mouse_pos.x - image_min.x) / (image_max.x - image_min.x);
                float rel_y = (mouse_pos.y - image_min.y) / (image_max.y - image_min.y);

                // Convert to map pixel coordinates
                int map_x = (int)(rel_x * m_habMap->mapSize());
                int map_y = (int)(rel_y * m_habMap->mapSize());

                // Display map info
                if (ImGui::GetIO().KeyShift) m_habMap->ZoomOut(map_x, map_y);
                else DisplayMapInfo(map_x, map_y);
            }
            else if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                // Right click for animal info
                ImVec2 mouse_pos = ImGui::GetMousePos();
                ImVec2 image_min = ImGui::GetItemRectMin();
                ImVec2 image_max = ImGui::GetItemRectMax();

                float rel_x = (mouse_pos.x - image_min.x) / (image_max.x - image_min.x);
                float rel_y = (mouse_pos.y - image_min.y) / (image_max.y - image_min.y);

                int map_x = (int)(rel_x * m_habMap->mapSize());
                int map_y = (int)(rel_y * m_habMap->mapSize());

                // Display animal info
                if (ImGui::GetIO().KeyShift) m_habMap->ZoomIn(map_x, map_y);
                else FindAnimal(map_x, map_y);
            }
        }
    } else {
        // Show message when landscape not initialized
        ImGui::Text("Landscape not initialized.");
        ImGui::Text("Click 'Start' in the Control Panel to begin simulation.");
    }

    ImGui::End();
}

void ALMaSSWindow::renderPlotWindow()
{
    // Set default window size and position on first use
    ImGui::SetNextWindowSize(ImVec2(600, 400), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(870, 50), ImGuiCond_FirstUseEver);

    ImGui::Begin("Population Dynamics", &m_show_plot_window);

    if (m_PlotPanel) {
        m_PlotPanel->render(m_plot_x, m_plot_y);
    }

    ImGui::End();
}

void ALMaSSWindow::renderControlPanel()
{
    // Set default window size and position on first use
    ImGui::SetNextWindowSize(ImVec2(400, 400), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(870, 470), ImGuiCond_FirstUseEver);

    ImGui::Begin("Control Panel");

    // Steps input (matches Qt: max 999, default 1, step 1)
    ImGui::InputInt("Steps", &m_Steps, 1, 10);
    if (m_Steps < 1) m_Steps = 1;
    if (m_Steps > 999) m_Steps = 999;

    // Iterate combo box (matches Qt: Year, Month, Day, Step)
    const char* iterate_options[] = { "Year", "Month", "Day", "Step" };
    ImGui::Combo("Iterate", &m_iterateIndex, iterate_options, IM_ARRAYSIZE(iterate_options));

    // Animal species selector: the seven species models of this release (SpeciesNames, SpeciesNumbers above)
    ImGui::BeginDisabled(m_SimInitiated && !m_StopSignal);
    ImGui::Combo("Species", &m_speciesIndex, SpeciesNames, IM_ARRAYSIZE(SpeciesNames));
    ImGui::EndDisabled();

    // Simulation controls
    ImGui::BeginDisabled(m_SimInitiated && !m_StopSignal);
    if (ImGui::Button("Start", ImVec2(120, 0))) {
        onStartSimulation();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_SimRunning || m_Paused || m_StopSignal);
    if (ImGui::Button("Pause", ImVec2(120, 0))) {
        onPauseSimulation();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_SimInitiated || m_StopSignal);
    if (ImGui::Button("Stop", ImVec2(120, 0))) {
        onStopSimulation();
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!m_SimInitiated || m_StopSignal || (m_SimRunning && !m_Paused));
    if (ImGui::Button("Continue", ImVec2(120, 0))) onContinueSimulation();
    ImGui::EndDisabled();
    ImGui::TextWrapped("Continue resumes a pause or runs the next selected interval. Stop ends continuation; Start begins a new simulation.");
    ImGui::Checkbox("Automatic animal dot size", &m_autoAnimalSize);
    ImGui::SliderInt("Dot radius", &m_animalDotRadius, 1, 12, "%d px");
    ImGui::TextWrapped("Automatic sizing enlarges sparse populations. Dot radius sets their maximum size. Shift + right click: zoom in; Shift + left click: zoom out.");

    // Map update checkbox
    ImGui::Checkbox("Update Map", &drawingMap);

    // Life stage checkboxes (show when species has life stages)
    if (m_lifestagelists > 0) {
        ImGui::Separator();
        ImGui::Text("Life Stages to Display:");
        ImGui::BeginChild("LifeStages", ImVec2(0, 200), true);
        for (int i = 0; i < m_lifestagelists; ++i) {
            if (!m_lifeStageNames[i].empty()) {
                ImGui::PushID(i);
                const auto& colour = AnimalColours[i];
                ImGui::ColorButton("Stage colour", ImVec4(colour[0] / 255.0f, colour[1] / 255.0f, colour[2] / 255.0f, 1.0f),
                    ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop, ImVec2(16, 16));
                ImGui::SameLine();
                ImGui::Checkbox(m_lifeStageNames[i].c_str(), &m_animalChecked[i]);
                if (m_AManager) {
                    ImGui::SameLine();
                    ImGui::Text("(%u)", m_AManager->GetPopulationSize(i));
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
    }

    ImGui::End();
}

void ALMaSSWindow::renderStatusBar()
{
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x, viewport->Pos.y + viewport->Size.y - 25));
    ImGui::SetNextWindowSize(ImVec2(viewport->Size.x, 25));

    ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDecoration |
                                    ImGuiWindowFlags_NoMove |
                                    ImGuiWindowFlags_NoResize |
                                    ImGuiWindowFlags_NoSavedSettings;

    ImGui::Begin("StatusBar", nullptr, window_flags);

    if (m_ALandscape) {
        ImGui::Text("Date: %02d-%02d-%04d | Days run: %d",
            m_ALandscape->SupplyDayInMonth(), m_ALandscape->SupplyMonth(),
            m_ALandscape->SupplyYearNumber(), m_time);
    } else {
        ImGui::TextUnformatted("No simulation started");
    }
    ImGui::SameLine(ImGui::GetWindowWidth() - 200);
    if (m_SimInitiated) {
        ImGui::Text("Status: %s", m_StopSignal ? "STOPPED" : m_Paused ? "PAUSED" : m_SimRunning ? "RUNNING" : "INTERVAL COMPLETE");
    } else {
        ImGui::Text("Status: READY");
    }

    ImGui::End();
}

void ALMaSSWindow::renderInfoWindow()
{
    ImGui::Begin("Map Info", &m_show_info_window);

    // Display the info text
    ImGui::TextUnformatted(m_infoText.c_str());

    if (ImGui::Button("Close")) {
        m_show_info_window = false;
    }

    ImGui::End();
}

void ALMaSSWindow::handleEvent(const void* event_ptr)
{
#if !defined(_WIN32) && !defined(_WIN64)
    // Handle custom events (map clicks, etc.)
    // Cast event_ptr to SDL_Event on non-Windows platforms
    // On Windows, event handling is done in WndProc
#endif
}

void ALMaSSWindow::shutdown()
{
    CloseDownSim();
}

// Simulation control methods (same logic as MainWindow)
void ALMaSSWindow::onStartSimulation()
{
    if (m_StopSignal && m_SimInitiated) CloseDownSim();
    if (!m_SimInitiated) {
        m_currentSpecies = SpeciesNumbers[m_speciesIndex];
        DataInit();
        m_Paused = false;
        Go();
    }
}

void ALMaSSWindow::onPauseSimulation()
{
    if (m_SimRunning && !m_StopSignal) m_Paused = true;
}

void ALMaSSWindow::onContinueSimulation()
{
    if (!m_SimInitiated || m_StopSignal) return;
    if (m_Paused) m_Paused = false;
    else if (!m_SimRunning) Go();
}

void ALMaSSWindow::onStopSimulation()
{
    m_StopSignal = true;
    m_SimRunning = false;
    m_Paused = false;
}

void ALMaSSWindow::onTakeScreenshot()
{
    // Use stb_image_write to save screenshot
    // DumpMap(-1);
}

void ALMaSSWindow::onExportMap()
{
    // Export current map view
}

void ALMaSSWindow::onChangeView(int view_type)
{
    m_currentView = view_type;
    if (m_habMap && m_ALandscape) {
        m_habMap->currentView = view_type;
        m_habMap->DrawLandscape();
        ShowAnimals(m_habMap);
        UpdateGraphics();
    }
}

// Actual implementations ported from Qt mainwindow.cpp

void ALMaSSWindow::DataInit()
{
    // Application flags and data
    m_ProbesSet = false;
    m_NoProbes = 0;
    m_time = 0;
    m_Year = 0;
    // m_Steps should NOT be reset here - it contains user input from the UI
    m_SimInitiated = false;
    // End application data & flags
}

void ALMaSSWindow::Sig_Update()
{
    // Process events to keep UI responsive
    // On Windows (DirectX), event handling is done in WndProc
    // On Linux/Mac (SDL), it's done in the main loop
    // This function is called from RunTheSim to periodically check for stop signals
}

bool ALMaSSWindow::isAnimalChecked(const unsigned i)
{
    if (i >= 14) return false;
    return m_animalChecked[i];
}

void ALMaSSWindow::setUIMapSize()
{
    // Map size is handled by ImGui window size
}

void ALMaSSWindow::setUpForm()
{
    // Give the species checkboxes proper names, taken from SupplyListName() and enable disable form widgets as needed
    m_lifestagelists = m_AManager->SupplyListNameLength();
    if (m_lifestagelists > 0)
    {
        // Populate life stage names from population manager
        for (int i = 0; i < m_lifestagelists; ++i)
        {
            m_animalChecked[i] = true;
            m_lifeStageNames[i] = m_AManager->SupplyListName(i);
        }
        // Disable unused checkboxes
        for (int i = m_lifestagelists; i < 14; ++i)
        {
            m_animalChecked[i] = false;
            m_lifeStageNames[i] = "";
        }
        // Create chart but don't show it yet
        MakePlots(m_lifestagelists);
    }
}

int ALMaSSWindow::GetTimeToRun()
{
    // Convert Steps + Iterate selection to days (matches Qt implementation)
    int torun = 0;
    int anum = m_Steps;  // Number of units to run

    static const int daysinmonths[13] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    switch (m_iterateIndex) {
        case 0: // Year
            torun = anum * 365;
            break;
        case 1: // Month
            {
                int month;
                if (m_SimInitiated && m_ALandscape) {
                    month = m_ALandscape->SupplyMonth();
                } else {
                    month = 1; // if we have not started it must be January
                }
                for (int i = 0; i < anum; i++) {
                    torun += daysinmonths[month];
                    if (++month == 13) month = 1;
                }
            }
            break;
        case 2: // Day
            torun = anum;
            break;
        case 3: // Step (TimeStep)
            torun = anum;
            break;
        default:
            torun = anum;
            break;
    }

    return torun;
}

void ALMaSSWindow::SetOutputFiles()
{
    const std::string resultsDir = m_ResultsDir;
    if (cfg_OldProbeNames.value()) {
        for (int i = 0; i < TOP_foobar; i++) {
            auto PM = m_PopulationManagerList->GetPopulation_smart(i);
            if (PM != nullptr) {
                if (cfg_AorOutput_used.value()) {
                    PM->OpenTheAOROutputProbe(resultsDir + cfg_AORProbeName.value());
                }
                GetProbeInput_ini(PM, cfg_ProbeName.value());
            }
        }
    }
    else {
        for (int i = 0; i < TOP_foobar; i++) {
            auto PM = m_PopulationManagerList->GetPopulation_smart(i);
            if (PM != nullptr) {
                if (cfg_AorOutput_used.value()) {
                    PM->OpenTheAOROutputProbe(resultsDir + PM->SupplySimulationName() + "_" + cfg_AORProbeName.value());
                }
                GetProbeInput_ini(PM, PM->SupplySimulationName() + "_" + cfg_ProbeName.value());
            }
        }
    }
}

void ALMaSSWindow::GetProbeInput_ini(std::shared_ptr<Population_Manager_Base> p_PM, const std::string& ProbeName)
{
    std::ofstream* AFile = NULL;
    std::string NoProbes_String;

    NoProbes_String.append(m_ResultsDir);

    for (int NProbes = 0; NProbes < m_NoProbes; NProbes++) {
        // Must read the probe from a file
        p_PM->TheProbe[NProbes] = new Probe_Data;
        p_PM->ProbeFileInput((char*)m_files[NProbes], NProbes);

        NoProbes_String.append(ProbeName);
        if (NProbes == 0) {
            AFile = p_PM->TheProbe[NProbes]->OpenFile(NoProbes_String);
            if (!AFile) {
                g_msg->Warn("BatchALMSS - cannot open Probe File", "");
                exit(1);
            }
        }
        else
            p_PM->TheProbe[NProbes]->SetFile(AFile);
    }
    if (p_PM->SupplySimulationName() == "Vole Predator") {
        for (int NProbes = 0; NProbes < (int)m_NoPredProbes; NProbes++) {
            m_PredatorManager->TheProbe[NProbes] = new Probe_Data;
            m_PredatorManager->ProbeFileInput((char*)m_Predfiles[NProbes], NProbes);
            std::string nme = m_ResultsDir;
            nme.append("PredProbe");
            nme.append(std::to_string(NProbes + 1));
            nme.append(".res");
            if (NProbes == 0) {
                AFile = m_PredatorManager->TheProbe[NProbes]->OpenFile(nme);
                if (!AFile) {
                    m_ALandscape->Warn("BatchALMSS - cannot open Probe File", nme);
                    exit(1);
                }
            }
            else
                m_PredatorManager->TheProbe[NProbes]->SetFile(AFile);
        }
    }
}

void ALMaSSWindow::CreateLandscape()
{
    // Create the landscape
    m_ALandscape = new Landscape();

    // Configure HabitatMap
    m_habMap->SetSimExtent(m_ALandscape->SupplySimAreaWidth(), m_ALandscape->SupplySimAreaHeight());
    m_habMap->SetLandscape(m_ALandscape);
    m_habMap->SetUpMapImage();

    // Configure MapRenderer to match HabitatMap dimensions
    if (m_MapRenderer) {
        m_MapRenderer->setSimExtent(m_ALandscape->SupplySimAreaWidth(), m_ALandscape->SupplySimAreaHeight());
        m_MapRenderer->setDisplaySize(m_habMap->mapSize(), m_habMap->mapSize());
        m_MapRenderer->setLandscape(m_ALandscape);
    }

    setUIMapSize();
}

bool ALMaSSWindow::DumpMap(const int a_day)
{
    if ((cfg_dumpmapstart.value() <= a_day) && (cfg_dumpmapend.value() >= a_day) && ((a_day - cfg_dumpmapstart.value()) % cfg_dumpmapstep.value() == 0))
    {
        std::string ref = std::to_string(m_Videocount);
        int rl = ref.length();
        std::string new_str = std::string(5 - (std::min)(5, rl), '0') + ref;
        const int year = m_ALandscape->SupplyYearNumber();
        const int day = m_ALandscape->SupplyDayInMonth();
        const std::string month = m_ALandscape->SupplyMonthName();
        const std::string name = new_str + "_"+ std::to_string(day) + "_" + std::to_string(day) + month + std::to_string(year);
        m_habMap->SaveMapImage(name);
        m_Videocount++;
        return true; // Saved
    }
    return false; // Not saved
}

void ALMaSSWindow::CloseDownSim()
{
    if (m_SimInitiated)
    {
        m_ALandscape->SimulationClosingActions();
        if (m_AManager) {
            // Close the probe file
            if (m_AManager->TheProbe[0] != NULL) m_AManager->TheProbe[0]->CloseFile();
            // delete all probes
            for (int i = 0; i < m_NoProbes; i++) delete m_AManager->TheProbe[i];
        }
        // Release populations while their landscape is still available.
        g_AManager.reset();
        m_AManager.reset();
        m_PredatorManager.reset();
        delete m_PopulationManagerList;
        m_PopulationManagerList = new PopulationManagerList;
        delete m_ALandscape;
        m_ALandscape = nullptr;
        m_habMap->SetLandscape(nullptr);
        m_MapRenderer->setLandscape(nullptr);
        for (int i = 0; i < m_NoProbes; ++i) {
            delete[] m_files[i];
            m_files[i] = nullptr;
        }
        for (int i = 0; i < m_NoPredProbes; ++i) {
            delete[] m_Predfiles[i];
            m_Predfiles[i] = nullptr;
        }
        m_NoProbes = m_NoPredProbes = 0;
        m_time = 0;
    }
    m_Year = 0;
    m_SimInitiated = false; // so we can run another if we want to later
    m_SimRunning = false;
    m_Paused = false;
}

void ALMaSSWindow::MakePlots(int a_no_series)
{
    m_plot_x.clear();
    m_plot_y.assign(a_no_series, {});
    m_plotmax_x = -1;
    m_plotmax_y = -1;

    // Pass life stage names to plot panel for legend
    if (m_PlotPanel) {
        std::vector<std::string> series_names;
        for (int i = 0; i < a_no_series; ++i) {
            series_names.push_back(m_lifeStageNames[i]);
        }
        m_PlotPanel->setSeriesNames(series_names);
        m_PlotPanel->setAutoScale(true);  // Enable autoscaling
        m_PlotPanel->setShowLegend(true);  // Show legend with life stage names
    }
}

void ALMaSSWindow::Replot1(int a_x)
{
    // add the data
    m_plot_x.push_back(a_x);
    // rescale axes if needed
    if (m_plotmax_x < a_x)
    {
        m_plotmax_x = a_x + 10; // jump in steps of 10 days to avoid doing this every step
    }
    if (m_reploty)
    {
        // Axes will be rescaled
    }
    // Add data to plot arrays
    for (int s = 0; s < m_lifestagelists; s++)
    {
        // Data already added to m_plot_y in RunTheSim
    }
    m_reploty = false;
}

void ALMaSSWindow::DisplayMapInfo(const unsigned x, const unsigned y)
{
    if (m_habMap) {
        std::string text = m_habMap->getMapText(x, y);
        m_infoText = text;
        m_show_info_window = true;
    }
}

void ALMaSSWindow::FindAnimal(const unsigned x, const unsigned y)
{
    if (m_habMap) {
        std::string text = m_habMap->getAnimalText(x, y);
        m_infoText = text;
        m_show_info_window = true;
    }
}
// This file contains the large Go() and RunTheSim() methods
// Include this in almass_window.cpp

void ALMaSSWindow::Go()
{
    std::cout << "Start triggered\n";
    const char* species_names[] = {
        "Skylark", "Vole", "Erigone", "Bembidion", "Hare", "Partridge",
        "Goose Management", "Roe Deer", "Rabbit", "Newt", "Osmia rufa",
        "Honey Bee", "Oedothorax", "Bombus",
        "Aphid", "Ladybird", "Poecilus cupreus", "Collembola"
    };
    if (m_currentSpecies == -1) {
        std::cout << "Selected species: Only landscape" << std::endl;
    } else if (m_currentSpecies >= 0 && m_currentSpecies < 18) {
        std::cout << "Selected species: " << species_names[m_currentSpecies] << std::endl;
    } else {
        std::cout << "Selected species: Unknown (index " << m_currentSpecies << ")" << std::endl;
    }
    // Go figures out whether the simulation is already running, and if not
    // starts a new one, otherwise it runs for however long the form says
    if (!m_SimInitiated)
    {
        // Randomize the random generator.
        g_init_random_seed_fnc();

        m_torun = GetTimeToRun();
        if (m_torun > 0)
        {
            // Load probe files and results dir from cfg
            m_NoProbes = cfg_SimulationNoProbes.value();
            {
                auto probefiles = cfg_SimulationProbeFiles.value();
                for (int i = 0; i < m_NoProbes; i++) {
                    m_files[i] = new char[255];
                    strncpy(m_files[i], probefiles[i].c_str(), 254);
                    m_files[i][254] = '\0';
                }
            }
            {
                std::string rdir = cfg_SimulationResultsDir.value();
                if (rdir.empty()) rdir = std::filesystem::current_path().string();
                strncpy(m_ResultsDir, rdir.c_str(), 254);
                m_ResultsDir[254] = '\0';
            }
            if (m_currentSpecies == TOP_Vole) {
                m_NoPredProbes = cfg_SimulationNoPredProbes.value();
                auto predfiles = cfg_SimulationPredProbeFiles.value();
                for (int i = 0; i < m_NoPredProbes; i++) {
                    m_Predfiles[i] = new char[255];
                    strncpy(m_Predfiles[i], predfiles[i].c_str(), 254);
                    m_Predfiles[i][254] = '\0';
                }
                {
                    std::string pdir = cfg_SimulationPredResultsDir.value();
                    if (pdir.empty()) pdir = std::filesystem::current_path().string();
                    strncpy(m_PredResultsDir, pdir.c_str(), 254);
                    m_PredResultsDir[254] = '\0';
                }
            }
            // Set the species BEFORE any setup that reads g_Species (as ALMaSS_CmdLine does): the flower
            // resource table picks its pollen-quality column from it, and the Landscape ctor calls
            // TAnimalToxicity::InitTKTDParams(), which is a no-op unless g_Species == TOP_Osmia. Setting it
            // only in CreatePopulationManager() left the TKTD parameter rows null -> SIGSEGV in
            // calMortalityHourlyBufferBased().
            g_Species = TTypesOfPopulation(m_currentSpecies);

            printf("Creating the landscape. This may take a while...\n");
            RunSetup::UseLandscapeThreads();

            g_date = new Calendar;
            std::cout << "Created Calendar Object" << std::endl;

            g_weather = new Weather;
            std::cout << "Created Weather Object " << std::endl;

            g_letype = new LE_TypeClass;
            std::cout << "Created LE_TypeClass Object" << std::endl;

            g_crops = new PlantGrowthData;
            std::cout << "Created PlantGrowthData Object " << std::endl;

            g_nectarpollen = CreateFlowerResourceData();
            std::cout << "Created PollenNectarDevelopmentData Object" << std::endl;

            printf("Creating Landscape Object ... \n");
            CreateLandscape();
            printf("Landscape Object Done\n");

            /* Now latitude and longitude given, or using DK as default. Calculate daylength */
            g_date->CreateDaylength(m_ALandscape->SupplyLatitude(), m_ALandscape->SupplyLongitude(), m_ALandscape->SupplyTimezone());

            if (l_pest_enable_pesticide_engine.value()) {
                m_ALandscape->InitPesticideEngine();
                std::cout << "Created Pesticide Object" << std::endl;
            }

            m_ALandscape->SetThePopManagerList(m_PopulationManagerList);
            m_ALandscape->RunHiddenYear();

            std::cout << "Creating the Population Manager" << std::endl;
            RunSetup::SetupThreadsForSpecies(TTypesOfPopulation(m_currentSpecies));
            RunSetup::UseSpeciesThreads();
            if (!CreatePopulationManager())
            {
                g_msg->Warn("Population Manager Not Created! ", m_currentSpecies);
                exit(1);
            }
            RunSetup::UseLandscapeThreads();

            setUpForm();
            SetOutputFiles();
            // Ready to go
            m_time = 0;
            m_currentSimDay = 0;  // Reset day counter for incremental stepping
            m_SimInitiated = true;
            m_StopSignal = false;
        }
    }
    else
    {
        m_torun = GetTimeToRun();
    }
    if (m_SimInitiated)
    {
        // Start simulation - will run in render loop
        m_SimRunning = true;
        m_currentSimDay = 0;
    }
}

void ALMaSSWindow::RunTheSim()
{
    // Run one day of simulation (non-blocking for UI updates)
    if (!m_SimInitiated || m_currentSimDay >= m_torun) {
        return;
    }

    // Add species with non-1 day timestep below
    int stepsize = 1;
    if (m_currentSpecies == TOP_RoeDeer) stepsize = 144;
    if (m_currentSpecies == TOP_Goose) stepsize = 144;
    if (m_currentSpecies == TOP_ApisRAM) stepsize = 144;

    if (m_Paused) {
        // Don't advance if paused
        return;
    }

    Sig_Update();

    printf("Turning the world.\n");

    RunSetup::UseLandscapeThreads();
    m_ALandscape->TurnTheWorld();
    RunSetup::UseSpeciesThreads();

    m_time++;
    printf("Date: %02d-%02d-%04d\n",
           m_ALandscape->SupplyDayInMonth(),
           m_ALandscape->SupplyMonth(),
           m_ALandscape->SupplyYearNumber());

    printf("Running the main model.\n");

    for (int withindaystep = 0; withindaystep < stepsize; ++withindaystep)
    {
        for (int p = 0; p < TOP_foobar; p++)
        {
            int popu_num = m_PopulationManagerList->GetPopulationManagerNum(p);
            if (popu_num < 1) continue;
            for (int i = 0; i < popu_num; i++) {
                if (m_PopulationManagerList->GetPopulation(p, i) != nullptr) {
                    m_PopulationManagerList->GetPopulation(p, i)->Run(1);
                    m_PopulationManagerList->GetPopulation(p, i)->SetStepCounterInADay(withindaystep);
                    m_PopulationManagerList->GetPopulation(p, i)->IncreaseStepCounterInAnHour();
                }
            }
        }

        UpdateGraphics(withindaystep);
        double nAnimals;
        // Display population counts
        for (int ac = 0; ac < m_lifestagelists; ++ac)
        {
            nAnimals = m_AManager->GetPopulationSize(ac);
            // In full implementation, would update GUI
        }

        /* ? */
        if (g_date->TickMinute10())
            g_date->TickHour();
    }

    if (m_currentSpecies != TOP_Aphid && m_currentSpecies != TOP_Collembola) {
        m_AManager->SpeciesSpecificReporting(m_currentSpecies, m_time);
    }

    for (int ac = 0; ac < m_lifestagelists; ++ac)
    {
        double nAnimals = m_AManager->GetLiveArraySize(ac);
        m_plot_y[ac].push_back(nAnimals);
        if (nAnimals > m_plotmax_y) {
            m_reploty = true;
            m_plotmax_y = round(nAnimals * 1.05);
        }
    }
    Replot1(m_ALandscape->SupplyGlobalDate() - 364);

    // If we want to dump the bmp map to a file then we need to do it here.
    if (cfg_dumpmap.value()) DumpMap(g_date->Date());

    if (m_currentSpecies == TOP_Vole) m_PredatorManager->ProbeReport(m_time);

    m_ALandscape->DumpVegAreaData(m_time);

    m_currentSimDay++;

    if (m_currentSimDay >= m_torun)
    {
        printf("Requested interval complete. Continue to run another interval.\n");
        m_currentSimDay = m_torun; // Mark as complete
        m_SimRunning = false;
    }
}

bool ALMaSSWindow::CreatePopulationManager()
{
    // SET UP THE ANIMAL POPULATION
    // THE LANDSCAPE MUST BE SETUP BEFORE THE CALL HERE
    if (!m_ALandscape) {
        printf("Landscape not created - Quit? (y/n): ");
        char answer;
        std::cin >> answer;
        if (answer == 'y' || answer == 'Y') exit(1);
        return false;
    }
    g_Species = TTypesOfPopulation(m_currentSpecies);
    // This release contains seven species models (the species list and its numbers are unchanged).
    switch (g_Species) {
    case TOP_NoSpecies: case TOP_Skylark: case TOP_Vole: case TOP_Erigone: case TOP_Bembidion:
    case TOP_Hare: case TOP_Osmia: case TOP_Collembola:
        break;
    default:
        std::cerr << "Species " << m_currentSpecies << " is not part of this release of ALMaSS. Available: none (landscape "
            "only), skylark, field vole, Erigone atra, Bembidion lampros, brown hare, Osmia bicornis, Collembola." << std::endl;
        return false;
    }

    m_ALandscape->SetThePopManagerList(m_PopulationManagerList);
    if (m_currentSpecies == -1) // None
    {
        m_AManager = std::make_shared<None_Population_Manager>(m_ALandscape);
        // Do not add it to the g_PopulationManagerList
    }

    if (m_currentSpecies == TOP_Skylark) {
        m_AManager = std::make_shared<Skylark_Population_Manager>(m_ALandscape);
        m_PopulationManagerList->SetPopulation(m_AManager, TOP_Skylark);
    }

    if (m_currentSpecies == TOP_Vole) {
        m_AManager = std::make_shared<Vole_Population_Manager>(m_ALandscape);
        m_PopulationManagerList->SetPopulation(m_AManager, TOP_Vole);
        m_PredatorManager = std::make_shared<TPredator_Population_Manager>(m_ALandscape, static_cast<Vole_Population_Manager*>(m_AManager.get()));
        m_PopulationManagerList->SetPopulation(m_PredatorManager, TOP_Predators);
    }

    if (m_currentSpecies == TOP_Erigone) {
        m_AManager = std::make_shared<Erigone_Population_Manager>(m_ALandscape);
        m_PopulationManagerList->SetPopulation(m_AManager, TOP_Erigone);
    }

    if (m_currentSpecies == TOP_Bembidion) {
        m_AManager = std::make_shared<Bembidion_Population_Manager>(m_ALandscape);
        m_PopulationManagerList->SetPopulation(m_AManager, TOP_Bembidion);
    }

    if (m_currentSpecies == TOP_Hare) { // Hare
        m_AManager = std::make_shared<THare_Population_Manager>(m_ALandscape);
        m_PopulationManagerList->SetPopulation(m_AManager, TOP_Hare);
    }

    if (m_currentSpecies == TOP_Osmia)
    {
        m_AManager = std::make_shared<Osmia_Population_Manager>(m_ALandscape);
        m_PopulationManagerList->SetPopulation(m_AManager, TOP_Osmia);
    }

    if (m_currentSpecies == TOP_Collembola)
    {
        std::cout << "Making Collembola\n";
        m_AManager = std::make_shared<Collembola_Population_Manager>(m_ALandscape);
        m_PopulationManagerList->SetPopulation(m_AManager, TOP_Collembola);
    }

    m_AManager->SetNoProbesAndSpeciesSpecificFunctions(m_NoProbes);

#ifdef __FLOWERTESTING
    m_ALandscape->SetSpeciesFunctions(TOP_ApisRAM);
#endif
    g_AManager = m_AManager;
    return true;
}

void ALMaSSWindow::UpdateGraphics(int withinadaystep)
{
    if (drawingMap)
    {
        // Only if the first time in the day
        if (withinadaystep == 0) {
            m_habMap->DrawLandscape();
        }

        ShowAnimals(m_habMap);

        // Note: In ImGui version, we would render the image data to an ImGui texture
        // For now, the map is drawn but not displayed in ImGui
        // This would need SDL texture creation and ImGui::Image() to display

        // If we want to dump the bmp map to a file then we need to do it here.
        if (cfg_dumpmap.value()) DumpMap(m_ALandscape->SupplyGlobalDate() - 365);
    }
}

void ALMaSSWindow::ShowAnimals(HabitatMap* hm)
{
    // Don't draw animals if no species is selected or population manager not created
    if (m_currentSpecies == -1 || !m_AManager) {
        return;
    }

    int x, y;
    if (m_currentSpecies == TOP_Vole)
    {
        // Special code for genetic demo - simplified for ImGui
        // Full implementation would track checkbox state
    }

    // Sub-population species live in a grid whose cells (10 m for Collembola) can be smaller than a display pixel,
    // and in almost every cell. A solid square per cell covered the whole map in one grey, hiding every layer and
    // every change; instead tint each pixel by its cell, blended with the layer so that the layer stays visible.
    if (m_currentSpecies == TOP_Aphid || m_currentSpecies == TOP_Collembola) {
        const auto grid = std::static_pointer_cast<SubPopulation_Population_Manager>(m_AManager);
        hm->TintByGrid(*grid, m_animalChecked, (std::min)(m_lifestagelists, 14));
        return;
    }
    {
        unsigned long long visiblePopulation = 0;
        for (int i = 0; i < 12; ++i)
            if (isAnimalChecked(i)) visiblePopulation += m_AManager->GetLiveArraySize(i);
        int radius = m_animalDotRadius;
        if (m_autoAnimalSize) {
            if (visiblePopulation > cfg_tiny_spot_population_size.value()) radius = 0;
            else if (visiblePopulation > cfg_small_spot_population_size.value()) radius = (std::min)(radius, 1);
        }
        for (int i = 0; i < 12; ++i)
        {
            if (isAnimalChecked(i))
            {
                unsigned noInList = m_AManager->GetLiveArraySize(i);
                // Use direct calls instead of function pointers for MSVC compatibility
                for (unsigned anAnimalRef = 0; anAnimalRef < noInList; anAnimalRef++)
                {
                    TAnimal* a_an_ptr = m_AManager->SupplyAnimalPtr(i, anAnimalRef);
                    x = a_an_ptr->Supply_m_Location_x();
                    y = a_an_ptr->Supply_m_Location_y();

                    hm->AnimalSpot(i, x, y, radius);
                }
            }
        }
    }
}
