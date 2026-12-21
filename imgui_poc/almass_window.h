// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// Proof-of-concept: Main application window
// This file replaces qt/mainwindow.h

#ifndef ALMASS_WINDOW_H
#define ALMASS_WINDOW_H

#include <memory>
#include <vector>
#include <string>
#include <atomic>

// SDL2 is only used for non-Windows platforms
// Windows uses DirectX 11 backend instead
#if !defined(_WIN32) && !defined(_WIN64)
#include <SDL2/SDL.h>
#endif

// Forward declarations (same as Qt version)
class Landscape;
class Population_Manager_Base;
class Population_Manager;
class TPredator_Population_Manager;
class PopulationManagerList;

// Forward declaration of our new classes
class MapRenderer;
class PlotPanel;
class HabitatMap;

class ALMaSSWindow
{
public:
    ALMaSSWindow(const char* configurationFile, const char* errorFileName);
    ~ALMaSSWindow();

    void render();
    void handleEvent(const void* event_ptr);  // Platform-agnostic event handler
    void shutdown();

    // Public getters for HabitatMap
    int getCurrentSpecies() { return m_currentSpecies; }
    int getSubValue() { return m_currentSubValue; }
    Population_Manager_Base* getPopManager() { return m_AManager.get(); }
    std::shared_ptr<Population_Manager_Base> getPopManager_smart() { return m_AManager; }
    bool GetSimInitiated() { return m_SimInitiated; }
    bool isAnimalChecked(const unsigned i);

private:
    // GUI state
    bool m_show_menu_bar;
    bool m_show_map_window;
    bool m_show_plot_window;

    // Simulation state (same as MainWindow)
    std::atomic<bool> m_Paused;
    std::atomic<bool> m_StopSignal;
    std::atomic<bool> m_SimInitiated;
    std::atomic<bool> m_SimRunning;      // True when simulation thread is actively running
    int m_Videocount;
    int m_torun;
    int m_time;
    int m_Year;
    int m_Steps;
    int m_iterateIndex;   // Index for iterate combo box: 0=Year, 1=Month, 2=Day, 3=Step
    int m_currentSimDay;  // Current day in simulation (for incremental stepping)
    int m_NoProbes;
    bool m_ProbesSet;
    int m_NoPredProbes;
    bool m_BatchRun;
    int m_currentSpecies;
    int m_speciesIndex = 0;
    int m_lifestagelists;
    bool drawingMap;
    bool m_autoAnimalSize = true;
    int m_animalDotRadius = 4;

    // File paths
    char* m_files[100];
    char* m_Predfiles[100];
    char m_ResultsDir[255];
    char m_PredResultsDir[255];

    // Core ALMaSS objects (same as MainWindow)
    Landscape* m_ALandscape;
    PopulationManagerList* m_PopulationManagerList;
    std::shared_ptr<Population_Manager_Base> m_AManager;
    std::shared_ptr<TPredator_Population_Manager> m_PredatorManager;

    // Our new rendering components
    std::unique_ptr<MapRenderer> m_MapRenderer;
    std::unique_ptr<PlotPanel> m_PlotPanel;
    HabitatMap* m_habMap;

    // Plot data
    std::vector<double> m_plot_x;
    std::vector<std::vector<double>> m_plot_y;
    double m_plotmax_x, m_plotmax_y;
    bool m_reploty;

    // View state
    int m_currentView;
    int m_currentSubValue;

    // Info display
    std::string m_infoText;
    bool m_show_info_window;

    // Life stage checkboxes (for animal display)
    bool m_animalChecked[14];
    std::string m_lifeStageNames[14];

    // Methods (same concepts as MainWindow)
    void renderMenuBar();
    void renderMapWindow();
    void renderPlotWindow();
    void renderControlPanel();
    void renderStatusBar();
    void renderInfoWindow();

    void DataInit();
    void Go();
    int GetTimeToRun();
    void RunTheSim();      // Run one day of simulation
    bool ParseBatchLine(char* a_line);
    void CloseDownSim();
    void GetProbeInput_ini(std::shared_ptr<Population_Manager_Base> p_PM, const std::string& ProbeName);
    bool CreatePopulationManager();
    void CreateLandscape();
    bool DumpMap(int a_day);
    void SetOutputFiles();
    void UpdateGraphics(int withinadaystep = 0);
    void DisplayMapInfo(const unsigned x, const unsigned y);
    void FindAnimal(const unsigned x, const unsigned y);
    void ShowAnimals(HabitatMap* hm);

    void MakePlots(int a_number_series);
    void Replot1(int a_x);
    void setUpForm();
    void setUIMapSize();
    void Sig_Update();

    // UI Actions
    void onStartSimulation();
    void onPauseSimulation();
    void onContinueSimulation();
    void onStopSimulation();
    void onTakeScreenshot();
    void onExportMap();
    void onChangeView(int view_type);
};

#endif // ALMASS_WINDOW_H
