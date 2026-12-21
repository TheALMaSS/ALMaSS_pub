// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#include "BBCHPhenology.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace {

std::vector<std::string> ParseCsvRow(const std::string& line)
{
    std::vector<std::string> fields;
    std::string field;
    bool quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];
        if (ch == '"') {
            if (quoted && i + 1 < line.size() && line[i + 1] == '"') {
                field.push_back('"');
                ++i;
            }
            else {
                quoted = !quoted;
            }
        }
        else if (ch == ',' && !quoted) {
            fields.push_back(field);
            field.clear();
        }
        else {
            field.push_back(ch);
        }
    }
    fields.push_back(field);
    return fields;
}

std::unordered_map<std::string, std::size_t> HeaderIndex(const std::vector<std::string>& header)
{
    std::unordered_map<std::string, std::size_t> result;
    for (std::size_t i = 0; i < header.size(); ++i) result[header[i]] = i;
    return result;
}

bool RequireColumns(const std::unordered_map<std::string, std::size_t>& columns,
                    const std::vector<std::string>& required,
                    std::string* error)
{
    for (const std::string& name : required) {
        if (columns.find(name) == columns.end()) {
            if (error != nullptr) *error = "missing CSV column: " + name;
            return false;
        }
    }
    return true;
}

const std::string& EmptyString()
{
    static const std::string empty;
    return empty;
}

} // namespace

bool BBCHPhenologyData::LoadCurves(const std::string& path, std::string* error)
{
    std::ifstream input(path);
    if (!input.is_open()) {
        if (error != nullptr) *error = "cannot open BBCH curve file: " + path;
        return false;
    }
    std::string line;
    if (!std::getline(input, line)) {
        if (error != nullptr) *error = "empty BBCH curve file: " + path;
        return false;
    }
    const auto columns = HeaderIndex(ParseCsvRow(line));
    if (!RequireColumns(columns,
                        {"cluster_id", "timing_basis", "bbch", "fitted_q10", "fitted_median", "fitted_q90"},
                        error)) return false;

    std::unordered_map<std::string, std::vector<BBCHStagePoint>> curves;
    std::unordered_map<std::string, BBCHTimingBasis> timing_basis;
    try {
        while (std::getline(input, line)) {
            if (line.empty()) continue;
            const auto fields = ParseCsvRow(line);
            const auto get = [&](const std::string& name) -> const std::string& {
                const std::size_t index = columns.at(name);
                return index < fields.size() ? fields[index] : EmptyString();
            };
            BBCHStagePoint point;
            point.stage = std::stoi(get("bbch"));
            point.q10_day = std::stod(get("fitted_q10"));
            point.median_day = std::stod(get("fitted_median"));
            point.q90_day = std::stod(get("fitted_q90"));
            const std::string cluster = get("cluster_id");
            curves[cluster].push_back(point);
            const std::string basis = get("timing_basis");
            const BBCHTimingBasis parsed_basis = basis == "days_from_raw_planting"
                ? BBCHTimingBasis::DaysFromSowing
                : basis == "calendar_day" ? BBCHTimingBasis::CalendarDay : BBCHTimingBasis::Unknown;
            const auto previous = timing_basis.find(cluster);
            if (parsed_basis == BBCHTimingBasis::Unknown
                || (previous != timing_basis.end() && previous->second != parsed_basis)) {
                if (error != nullptr) *error = "invalid or inconsistent timing_basis for cluster: " + cluster;
                return false;
            }
            timing_basis[cluster] = parsed_basis;
        }
    }
    catch (const std::exception& exception) {
        if (error != nullptr) *error = "invalid BBCH curve row: " + std::string(exception.what());
        return false;
    }

    for (auto& entry : curves) {
        auto& points = entry.second;
        std::sort(points.begin(), points.end(), [](const BBCHStagePoint& left, const BBCHStagePoint& right) {
            if (left.median_day != right.median_day) return left.median_day < right.median_day;
            return left.stage < right.stage;
        });
    }
    m_curves = std::move(curves);
    m_cluster_timing_basis = std::move(timing_basis);
    return true;
}

bool BBCHPhenologyData::LoadMapping(const std::string& path, std::string* error)
{
    std::ifstream input(path);
    if (!input.is_open()) {
        if (error != nullptr) *error = "cannot open BBCH mapping file: " + path;
        return false;
    }
    std::string line;
    if (!std::getline(input, line)) {
        if (error != nullptr) *error = "empty BBCH mapping file: " + path;
        return false;
    }
    const auto columns = HeaderIndex(ParseCsvRow(line));
    if (!RequireColumns(columns, {"tov_reference", "cluster_id", "fit_status", "fit_confidence"}, error)) return false;

    std::unordered_map<int, std::string> mapping;
    std::unordered_map<int, std::string> confidence;
    try {
        while (std::getline(input, line)) {
            if (line.empty()) continue;
            const auto fields = ParseCsvRow(line);
            const auto get = [&](const std::string& name) -> const std::string& {
                const std::size_t index = columns.at(name);
                return index < fields.size() ? fields[index] : EmptyString();
            };
            if (get("fit_status") != "fitted") continue;
            const int reference = std::stoi(get("tov_reference"));
            const std::string cluster = get("cluster_id");
            if (m_curves.find(cluster) != m_curves.end()) {
                mapping[reference] = cluster;
                confidence[reference] = get("fit_confidence");
            }
        }
    }
    catch (const std::exception& exception) {
        if (error != nullptr) *error = "invalid BBCH mapping row: " + std::string(exception.what());
        return false;
    }
    m_reference_to_cluster = std::move(mapping);
    m_reference_to_confidence = std::move(confidence);
    return true;
}

bool BBCHPhenologyData::HasCurveForReference(int tov_reference) const
{
    return m_reference_to_cluster.find(tov_reference) != m_reference_to_cluster.end();
}

const std::string& BBCHPhenologyData::ClusterForReference(int tov_reference) const
{
    const auto found = m_reference_to_cluster.find(tov_reference);
    return found == m_reference_to_cluster.end() ? EmptyString() : found->second;
}

const std::string& BBCHPhenologyData::ConfidenceForReference(int tov_reference) const
{
    const auto found = m_reference_to_confidence.find(tov_reference);
    return found == m_reference_to_confidence.end() ? EmptyString() : found->second;
}

BBCHTimingBasis BBCHPhenologyData::TimingBasisForReference(int tov_reference) const
{
    const auto mapping = m_reference_to_cluster.find(tov_reference);
    if (mapping == m_reference_to_cluster.end()) return BBCHTimingBasis::Unknown;
    const auto found = m_cluster_timing_basis.find(mapping->second);
    return found == m_cluster_timing_basis.end() ? BBCHTimingBasis::Unknown : found->second;
}

const std::vector<BBCHStagePoint>* BBCHPhenologyData::CurveForCluster(const std::string& cluster) const
{
    const auto found = m_curves.find(cluster);
    return found == m_curves.end() ? nullptr : &found->second;
}

BBCHPrediction BBCHPhenologyData::PredictByReference(int tov_reference, double days_from_origin) const
{
    BBCHPrediction prediction;
    const auto mapping = m_reference_to_cluster.find(tov_reference);
    if (mapping == m_reference_to_cluster.end()) return prediction;
    const auto curve = m_curves.find(mapping->second);
    if (curve == m_curves.end() || curve->second.empty()) return prediction;

    const auto& points = curve->second;
    prediction.available = true;
    const auto next = std::upper_bound(
        points.begin(), points.end(), days_from_origin,
        [](double day, const BBCHStagePoint& point) { return day < point.median_day; });

    if (next == points.begin()) {
        prediction.next_stage = next->stage;
        prediction.next_stage_day = next->median_day;
        return prediction;
    }

    const auto current = next - 1;
    prediction.stage = current->stage;
    prediction.stage_day = current->median_day;
    if (next == points.end()) {
        prediction.progress_to_next = 1.0;
        return prediction;
    }

    prediction.next_stage = next->stage;
    prediction.next_stage_day = next->median_day;
    const double span = next->median_day - current->median_day;
    prediction.progress_to_next = span > 0.0
        ? (days_from_origin - current->median_day) / span
        : 1.0;
    prediction.progress_to_next = std::max(0.0, std::min(1.0, prediction.progress_to_next));
    return prediction;
}
