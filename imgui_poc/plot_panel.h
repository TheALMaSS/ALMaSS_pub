// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// Proof-of-concept: Plotting panel using ImPlot
// This file replaces qcustomplot functionality

#ifndef PLOT_PANEL_H
#define PLOT_PANEL_H

#include <vector>
#include <string>

// NOTE: ImPlot is a lightweight plotting library for ImGui
// Repository: https://github.com/epezent/implot
// Size: ~10,000 lines of code (vs qcustomplot's 36,887 lines)
// License: MIT

class PlotPanel
{
public:
    PlotPanel();
    ~PlotPanel();

    // Main rendering function
    void render(const std::vector<double>& x_data,
                const std::vector<std::vector<double>>& y_data);

    // Configuration
    void setTitle(const std::string& title);
    void setXLabel(const std::string& label);
    void setYLabel(const std::string& label);
    void setXRange(double min, double max);
    void setYRange(double min, double max);
    void setAutoScale(bool enable);

    // Data management
    void clearData();
    void addSeries(const std::string& name,
                   const std::vector<double>& x,
                   const std::vector<double>& y);

    // Series names
    void setSeriesNames(const std::vector<std::string>& names);

    // Legend
    void setShowLegend(bool show);
    void setLegendPosition(int position);

    // Export
    void exportToPNG(const std::string& filename);
    void exportToCSV(const std::string& filename);

private:
    struct PlotSeries {
        std::string name;
        std::vector<double> x;
        std::vector<double> y;
        bool visible;
        int color_index;
    };

    std::vector<PlotSeries> m_series;

    std::string m_title;
    std::string m_xlabel;
    std::string m_ylabel;

    double m_xmin, m_xmax;
    double m_ymin, m_ymax;
    bool m_auto_scale;
    bool m_show_legend;
    int m_legend_position;

    // Series names for legend
    std::vector<std::string> m_series_names;

    // Plot state
    bool m_first_render;

    // Helper methods
    void calculateAutoRange();
    void renderPlot();
    void renderControls();
};

#endif // PLOT_PANEL_H
