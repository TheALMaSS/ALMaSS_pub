// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// Proof-of-concept: Plotting panel implementation
// This demonstrates ImPlot usage (replaces qcustomplot)

#include "plot_panel.h"
#include "animal_colours.h"
#include <algorithm>
#include <limits>
#include <stdio.h>

// ImPlot headers
#include "imgui.h"
#include "implot.h"

PlotPanel::PlotPanel()
    : m_title("Population Dynamics")
    , m_xlabel("Time (days)")
    , m_ylabel("Population")
    , m_xmin(0.0)
    , m_xmax(100.0)
    , m_ymin(0.0)
    , m_ymax(100.0)
    , m_auto_scale(true)
    , m_show_legend(true)
    , m_legend_position(0)  // 0 = top-right
    , m_first_render(true)
{
}

PlotPanel::~PlotPanel()
{
}

void PlotPanel::render(const std::vector<double>& x_data,
                       const std::vector<std::vector<double>>& y_data)
{
    // Control panel for plot options
    renderControls();

    ImGui::Separator();

    // Calculate auto range based on current data if needed
    if (m_auto_scale && !x_data.empty() && !y_data.empty()) {
        // Find min/max in x data
        m_xmin = std::numeric_limits<double>::max();
        m_xmax = std::numeric_limits<double>::lowest();
        for (double val : x_data) {
            m_xmin = (std::min)(m_xmin, val);
            m_xmax = (std::max)(m_xmax, val);
        }

        // Find min/max in all y data series
        m_ymin = std::numeric_limits<double>::max();
        m_ymax = std::numeric_limits<double>::lowest();
        for (const auto& series : y_data) {
            for (double val : series) {
                m_ymin = (std::min)(m_ymin, val);
                m_ymax = (std::max)(m_ymax, val);
            }
        }

        // Add 5% padding
        double x_range = m_xmax - m_xmin;
        double y_range = m_ymax - m_ymin;

        if (x_range > 0) {
            m_xmin -= x_range * 0.05;
            m_xmax += x_range * 0.05;
        } else {
            m_xmin = 0;
            m_xmax = 100;
        }

        if (y_range > 0) {
            m_ymin -= y_range * 0.05;
            m_ymax += y_range * 0.05;
        } else {
            m_ymin = 0;
            m_ymax = 100;
        }

        // Ensure minimum is at least 0 for population counts
        if (m_ymin > 0) m_ymin = 0;
    }

    // Create the plot
    if (ImPlot::BeginPlot(m_title.c_str(), ImVec2(-1, -1))) {
        // Setup axes
        ImPlot::SetupAxisLimits(ImAxis_X1, m_xmin, m_xmax, ImGuiCond_Always);
        ImPlot::SetupAxisLimits(ImAxis_Y1, m_ymin, m_ymax, ImGuiCond_Always);
        ImPlot::SetupAxis(ImAxis_X1, m_xlabel.c_str());
        ImPlot::SetupAxis(ImAxis_Y1, m_ylabel.c_str());

        // Configure legend
        if (m_show_legend) {
            ImPlotLocation legend_loc;
            switch (m_legend_position) {
                case 0: legend_loc = ImPlotLocation_NorthEast; break;
                case 1: legend_loc = ImPlotLocation_NorthWest; break;
                case 2: legend_loc = ImPlotLocation_SouthEast; break;
                case 3: legend_loc = ImPlotLocation_SouthWest; break;
                default: legend_loc = ImPlotLocation_NorthEast;
            }
            ImPlot::SetupLegend(legend_loc);
        }

        // Plot each series
        for (size_t i = 0; i < y_data.size() && i < 14; i++) {
            if (y_data[i].size() != x_data.size() || y_data[i].empty()) {
                continue;
            }

            // Use series name from m_series_names if available
            char series_name[64];
            if (i < m_series_names.size() && !m_series_names[i].empty()) {
                snprintf(series_name, sizeof(series_name), "%s", m_series_names[i].c_str());
            } else if (i < m_series.size()) {
                snprintf(series_name, sizeof(series_name), "%s", m_series[i].name.c_str());
            } else {
                snprintf(series_name, sizeof(series_name), "Series %zu", i + 1);
            }

            // Plot line
            const auto& colour = AnimalColours[i];
            ImPlot::SetNextLineStyle(ImVec4(colour[0] / 255.0f, colour[1] / 255.0f, colour[2] / 255.0f, 1.0f));
            ImPlot::PlotLine(
                series_name,
                x_data.data(),
                y_data[i].data(),
                (int)x_data.size()
            );
        }

        ImPlot::EndPlot();
    }

    // Display statistics
    if (!x_data.empty() && !y_data.empty()) {
        ImGui::Separator();
        ImGui::Text("Statistics:");
        for (size_t i = 0; i < y_data.size() && i < 5; i++) {
            if (!y_data[i].empty()) {
                double sum = 0.0;
                for (double val : y_data[i]) {
                    sum += val;
                }
                double avg = sum / y_data[i].size();

                // Use series name if available
                const char* name = (i < m_series_names.size() && !m_series_names[i].empty())
                    ? m_series_names[i].c_str() : "Series";
                ImGui::Text("  %s: Avg = %.2f", name, avg);
            }
        }
    }
}

void PlotPanel::renderControls()
{
    ImGui::Text("Plot Controls:");

    // Title input
    char title_buf[256];
    strncpy(title_buf, m_title.c_str(), sizeof(title_buf));
    if (ImGui::InputText("Title", title_buf, sizeof(title_buf))) {
        m_title = title_buf;
    }

    // Auto-scale checkbox
    ImGui::Checkbox("Auto Scale", &m_auto_scale);

    // Manual range inputs (disabled if auto-scale is on)
    if (!m_auto_scale) {
        ImGui::PushItemWidth(100);
        ImGui::InputDouble("X Min", &m_xmin);
        ImGui::SameLine();
        ImGui::InputDouble("X Max", &m_xmax);
        ImGui::InputDouble("Y Min", &m_ymin);
        ImGui::SameLine();
        ImGui::InputDouble("Y Max", &m_ymax);
        ImGui::PopItemWidth();
    }

    // Legend options
    ImGui::Checkbox("Show Legend", &m_show_legend);
    if (m_show_legend) {
        ImGui::SameLine();
        const char* legend_positions[] = {"Top-Right", "Top-Left", "Bottom-Right", "Bottom-Left"};
        ImGui::Combo("Position", &m_legend_position, legend_positions, 4);
    }

    // Export buttons
    if (ImGui::Button("Export PNG")) {
        exportToPNG("plot.png");
    }
    ImGui::SameLine();
    if (ImGui::Button("Export CSV")) {
        exportToCSV("plot.csv");
    }
}

void PlotPanel::setTitle(const std::string& title)
{
    m_title = title;
}

void PlotPanel::setXLabel(const std::string& label)
{
    m_xlabel = label;
}

void PlotPanel::setYLabel(const std::string& label)
{
    m_ylabel = label;
}

void PlotPanel::setXRange(double min, double max)
{
    m_xmin = min;
    m_xmax = max;
    m_auto_scale = false;
}

void PlotPanel::setYRange(double min, double max)
{
    m_ymin = min;
    m_ymax = max;
    m_auto_scale = false;
}

void PlotPanel::setAutoScale(bool enable)
{
    m_auto_scale = enable;
}

void PlotPanel::clearData()
{
    m_series.clear();
}

void PlotPanel::addSeries(const std::string& name,
                          const std::vector<double>& x,
                          const std::vector<double>& y)
{
    PlotSeries series;
    series.name = name;
    series.x = x;
    series.y = y;
    series.visible = true;
    series.color_index = (int)m_series.size();
    m_series.push_back(series);
}

void PlotPanel::setShowLegend(bool show)
{
    m_show_legend = show;
}

void PlotPanel::setLegendPosition(int position)
{
    m_legend_position = position;
}

void PlotPanel::setSeriesNames(const std::vector<std::string>& names)
{
    m_series_names = names;
}

void PlotPanel::calculateAutoRange()
{
    if (m_series.empty()) {
        return;
    }

    // Calculate min/max across all series
    m_xmin = std::numeric_limits<double>::max();
    m_xmax = std::numeric_limits<double>::lowest();
    m_ymin = std::numeric_limits<double>::max();
    m_ymax = std::numeric_limits<double>::lowest();

    for (const auto& series : m_series) {
        if (!series.visible) {
            continue;
        }

        for (double val : series.x) {
            m_xmin = (std::min)(m_xmin, val);
            m_xmax = (std::max)(m_xmax, val);
        }

        for (double val : series.y) {
            m_ymin = (std::min)(m_ymin, val);
            m_ymax = (std::max)(m_ymax, val);
        }
    }

    // Add 5% padding
    double x_range = m_xmax - m_xmin;
    double y_range = m_ymax - m_ymin;

    if (x_range > 0) {
        m_xmin -= x_range * 0.05;
        m_xmax += x_range * 0.05;
    }

    if (y_range > 0) {
        m_ymin -= y_range * 0.05;
        m_ymax += y_range * 0.05;
    }
}

void PlotPanel::exportToPNG(const std::string& filename)
{
    // ImPlot doesn't have built-in PNG export, but you can:
    // 1. Render to framebuffer
    // 2. Use stb_image_write to save
    printf("Exporting plot to %s (not implemented in POC)\n", filename.c_str());
}

void PlotPanel::exportToCSV(const std::string& filename)
{
    FILE* fp = fopen(filename.c_str(), "w");
    if (!fp) {
        printf("Failed to open %s for writing\n", filename.c_str());
        return;
    }

    // Write CSV header
    fprintf(fp, "X");
    for (const auto& series : m_series) {
        fprintf(fp, ",%s", series.name.c_str());
    }
    fprintf(fp, "\n");

    // Find max length
    size_t max_len = 0;
    for (const auto& series : m_series) {
        max_len = (std::max)(max_len, series.x.size());
    }

    // Write data rows
    for (size_t i = 0; i < max_len; i++) {
        if (i < m_series[0].x.size()) {
            fprintf(fp, "%.6f", m_series[0].x[i]);
        } else {
            fprintf(fp, " ");
        }

        for (const auto& series : m_series) {
            if (i < series.y.size()) {
                fprintf(fp, ",%.6f", series.y[i]);
            } else {
                fprintf(fp, ",");
            }
        }
        fprintf(fp, "\n");
    }

    fclose(fp);
    printf("Plot data exported to %s\n", filename.c_str());
}
