// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#pragma once
//
// PesticideEngineCPU.h
//
// The ALMaSS pesticide fate engine (native CPU, OpenMP). Tracks, per pesticide (eCAG) and per raster
// cell, the residue in seven compartments (Pesticide::Layers): soil, seed coating, in-plant, on-plant,
// pollen, nectar and today's overspray. Each simulated day it applies wash-off, decay and the
// soil/plant/seed-coating transfers, then deposits that day's applications (with spray drift).
//
// The fate model follows the original ALMaSS pesticide engine; this class is the CPU implementation that
// replaced the OpenCL one. Storage is sparse: only cells that hold pesticide have a record.
//
// Owned by Landscape (Landscape::SupplyPesticideEngine()). A default-constructed engine is disabled and
// every call is a cheap no-op (GetValueGrams returns 0) until Init() is called with the engine switched
// on (PEST_ENABLE_PESTICIDE_ENGINE).
//

#include "pesticide.h"

#include <array>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <vector>

class Landscape;
class RasterMap;

class PesticideEngineCPU
{
  public:
    PesticideEngineCPU() = default;
    PesticideEngineCPU(const PesticideEngineCPU&) = delete;
    PesticideEngineCPU& operator=(const PesticideEngineCPU&) = delete;

    /** \brief Allocate and set up the engine for this landscape. Does nothing if the engine is switched off. */
    void Init(Landscape* landscape, RasterMap* rasterMap);
    /** \brief True once Init() has run with the engine switched on. */
    bool Enabled() const { return m_enabled; }

    /** \brief The daily step: wash-off, decay and transfer of the existing residue, then today's deposits. */
    void Tick();
    /** \brief Remove all pesticide and any queued applications (used at the end of the hidden year). */
    void ResetQueues();

    /**
     * \brief Record an application, deposited (with drift) at the end of today's Tick().
     * The queue gives the application method; fieldID is the polygon's map index (GetMapIndex());
     * amount is in g/ha.
     * Safe to call from parallel code: such calls are collected separately and put in a fixed order
     * before they are deposited, so the result does not depend on thread timing.
     */
    void Apply(Pesticide::Queues::Id queue, int pesticideIndex, int fieldID, double amount,
               Pesticide::DriftVectorType::Id driftVectorType);
    /** \brief Scale the plant residue of a field (e.g. harvest, cutting, grazing); applied in RunClears().
     * Safe to call from parallel code. */
    void ApplyReduction(int fieldID, double scale01, bool clearSurface = false);
    /** \brief Apply the reductions accumulated by ApplyReduction(), then reset them. */
    void RunClears();

    /** \brief True if the pesticide has any residue left in the landscape. */
    bool WorkToDo(int pesticideIndex) const;

    /** \brief Residue (g) of a pesticide in one layer of cell (x, y). */
    double GetValueGrams(int pesticideIndex, int x, int y, Pesticide::Layers::Id layer) const
    {
        const double* rec = CellRecord(pesticideIndex, x, y);
        return rec ? rec[layer] : 0.0;
    }
    /**
     * \brief All seven layers of cell (x, y) for one pesticide, indexed by Pesticide::Layers::Id, or nullptr
     * when the cell holds none of it. One lookup instead of one per layer. Valid until the next Tick(),
     * Apply deposit or reset.
     */
    const double* CellRecord(int pesticideIndex, int x, int y) const
    {
        if (!m_enabled) return nullptr;
        if (pesticideIndex < 0 || pesticideIndex >= m_P) return nullptr;
        if (x < 0 || x >= m_width || y < 0 || y >= m_height) return nullptr;
        const int32_t k = m_cellIndexOf[pesticideIndex][cellIndex(x, y)];
        if (k < 0) return nullptr;
        return m_cellData[pesticideIndex][k].v;
    }
    double GetCombinedValueGrams(int pesticideIndex, int x, int y) const;
    double GetCompletePollenGrams(int pesticideIndex, int x, int y) const;
    double GetCompleteNectarGrams(int pesticideIndex, int x, int y) const;

    /**
     * \brief Animal consumption: remove a fraction (0-1) of every pesticide's residue in one layer of one
     * cell. Kept per pesticide (never summed across chemicals).
     */
    void ConsumeAtCell(int x, int y, Pesticide::Layers::Id layer, double fraction);

    void RecordPesticideLoad(std::ofstream& output, int pesticideIndex) const;
    void RecordPesticideMap(std::ofstream& output, int pesticideIndex, Pesticide::Layers::Id layer) const;
    void RecordAllPesticideCompartments(std::ofstream& output, int x, int y, int pesticideIndex) const;
    void RecordPesticideConcentrationPollenNectar(std::ofstream& output, int x, int y, int pesticideIndex) const;

    /**
     * \brief Verification: exact fingerprint of the engine state (FNV-1a over the raw values, in
     * occupied order). Fills per-layer sums and the occupied-cell count.
     */
    uint64_t StateHash(double* layerSums, long* occupied) const;

  private:
    // Store precision of the cell records (CellRecord() hands out a pointer to them, so double).
    using PScalar = double;

    /** \brief One occupied cell's residue in the seven layers (index = Pesticide::Layers::Id). */
    struct PackedCell
    {
        PScalar v[Pesticide::Layers::Count];
    };

    /** \brief Per-polygon values for the day (vegetation change, cover, overspray rates). */
    struct PolyConstants
    {
        double inplantDecreaseRate = 1.0;
        double pollenDecreaseRate = 1.0;
        double nectarDecreaseRate = 1.0;
        double biomass = 0.0;
        double greenFraction = 0.0;
        double cover = 0.0;
        double rateToPollen = 0.0;
        double rateToNectar = 0.0;
        unsigned coverCat = 0; ///< cover in 1 % steps (0-99), the wash-off table column
    };

    /** \brief An application recorded by Apply() and deposited at the end of Tick(). */
    struct ApplyRequest
    {
        Pesticide::Queues::Id queue;
        int p;
        int fieldID;
        double amount;
        Pesticide::DriftVectorType::Id vec;
        int windDir; // captured when the application is made
    };

    /** \brief A field's accumulated reduction, applied in RunClears(). */
    struct Reduce
    {
        double scale01 = 1.0;
        bool clearSurface = false;
        bool used = false;
    };

    /** \brief One pesticide's rates for the day, used by decayTransferCell(). */
    struct DayRates
    {
        double r0, r1, r2, r3, r4, r5; ///< decay factors: soil, on-plant, in-plant, seed coating, pollen, nectar
        double kP, kT, sC, pC;         ///< transfer rates
        const double* washoff;         ///< today's wash-off row, indexed by cover category; nullptr = no wash-off
    };

    /** \brief A drift kernel: n entries, indexed by distance downwind from the source cell. */
    struct DriftTable
    {
        int n = 0;
        std::vector<double> t;
    };

    // ---- daily steps ----
    void computeKpKt();
    void computeDecayRates();
    PolyConstants computePolyConstants(int id) const;
    void decayTransfer();
    bool decayTransferCell(PackedCell& cell, const PolyConstants& pc, const DayRates& d, bool detailed) const;
    void runApplyQueue();
    void depositDrift(int p, bool detailed);
    void rollPrev();

    // ---- helpers ----
    void buildWashoffTables();
    void collectFieldCells(int id, std::vector<int32_t>& cells) const;
    void accumulateDrift(int fieldID, int windDir, Pesticide::DriftVectorType::Id vec, double amount);
    PackedCell& packedAt(int p, int32_t c);
    int64_t cellIndex(int x, int y) const { return (int64_t)y * m_width + x; }

    // ---- state ----
    bool m_enabled = false;
    Landscape* m_landscape = nullptr;
    int m_width = 0, m_height = 0;
    int64_t m_cells = 0;
    int m_P = 0;                      ///< number of pesticides (eCAGs)
    int m_maxID = 0;                  ///< largest polygon map index + 1
    const int32_t* m_idBase = nullptr; ///< raster -> polygon map index (owned by the RasterMap)
    double m_retireEpsilon = 1e-8;    ///< a cell is dropped once every layer is below this

    // Sparse store, per pesticide: m_cellData[p][k] is the record of raster cell m_occupiedList[p][k];
    // m_cellIndexOf[p][cell] is that k, or -1 when the cell holds nothing.
    std::vector<std::vector<PackedCell>> m_cellData;
    std::vector<std::vector<int32_t>> m_occupiedList;
    std::vector<std::vector<int32_t>> m_cellIndexOf;

    // Today's applications, deposited at the end of Tick(). Applications made inside a parallel region
    // (e.g. from the element Tick loop) go to m_parallelApplyQueue under m_queueLock.
    std::vector<ApplyRequest> m_applyQueue;
    std::vector<ApplyRequest> m_parallelApplyQueue;
    std::mutex m_queueLock;

    // Drift accumulator shared by all pesticides (one pesticide at a time), plus the cells it touched so
    // clearing it costs O(touched), never O(raster).
    std::vector<double> m_scratch;
    std::vector<int32_t> m_scratchCells;
    std::vector<uint8_t> m_scratchFlag;
    std::vector<int32_t> m_newPos; ///< depositDrift(): position of each touched cell among the new records

    // Per-pesticide daily constants.
    std::vector<std::array<double, Pesticide::Layers::Count>> m_decayRates;
    std::vector<double> m_kP, m_kT;
    std::vector<std::vector<double>> m_rainWashoff; ///< [p][rain category * 100 + cover category]
    unsigned m_rainCat = 0; ///< today's rain in 0.1 mm steps (0-99), the wash-off table row

    // Yesterday's vegetation, per polygon, and today's per-polygon constants.
    std::vector<double> m_prevDeadBiomass, m_prevGreenBiomass, m_prevPollenMass, m_prevNectarMass;
    std::vector<PolyConstants> m_polyConst;

    std::vector<Reduce> m_reduceAccum; ///< [polygon]
    std::vector<int32_t> m_clearCells;         ///< RunClears(): cells of the reduced fields, field by field
    std::vector<size_t> m_clearStart;          ///< RunClears(): start of each field in m_clearCells (+ end)
    std::vector<int> m_clearIds;               ///< RunClears(): the reduced fields

    std::array<DriftTable, Pesticide::DriftVectorType::Count> m_driftTable;
    std::array<double, Pesticide::DriftVectorType::Count> m_driftConstant{};

    double m_sC = 0.0, m_pC = 0.0; ///< seed coating -> soil / -> plant transfer rates
};
