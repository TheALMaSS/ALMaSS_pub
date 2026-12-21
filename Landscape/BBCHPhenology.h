// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

/** A BBCH transition read from an empirical crop-cluster curve. */
struct BBCHStagePoint {
    int stage = -1;
    double q10_day = 0.0;
    double median_day = 0.0;
    double q90_day = 0.0;
};

/** Current discrete stage plus progress towards the next observed stage. */
struct BBCHPrediction {
    bool available = false;
    int stage = -1;
    int next_stage = -1;
    double progress_to_next = 0.0;
    double stage_day = 0.0;
    double next_stage_day = 0.0;
};

enum class BBCHTimingBasis {
    Unknown,
    DaysFromSowing,
    CalendarDay
};

/**
 * Read-only empirical BBCH data.
 *
 * Mapping uses ALMaSS' stable external vegetation reference numbers rather than enum ordinals.
 * This keeps the generated data reviewable and avoids coupling it to enum declaration order.
 */
class BBCHPhenologyData {
public:
    bool LoadCurves(const std::string& path, std::string* error = nullptr);
    bool LoadMapping(const std::string& path, std::string* error = nullptr);

    bool HasCurveForReference(int tov_reference) const;
    const std::string& ClusterForReference(int tov_reference) const;
    const std::string& ConfidenceForReference(int tov_reference) const;
    BBCHTimingBasis TimingBasisForReference(int tov_reference) const;
    BBCHPrediction PredictByReference(int tov_reference, double days_from_origin) const;
    const std::vector<BBCHStagePoint>* CurveForCluster(const std::string& cluster) const;

private:
    std::unordered_map<std::string, std::vector<BBCHStagePoint>> m_curves;
    std::unordered_map<std::string, BBCHTimingBasis> m_cluster_timing_basis;
    std::unordered_map<int, std::string> m_reference_to_cluster;
    std::unordered_map<int, std::string> m_reference_to_confidence;
};
