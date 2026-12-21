// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#ifndef GENERIC_CROP_H
#define GENERIC_CROP_H

#include <string>
#include <map>
#include <vector>
#include <functional>
#include "../lib/nlohmann/json.hpp"

using json = nlohmann::json;
//using namespace std;

// Forward declarations - full definitions come from ls.h included before this header
class Farm;
class LE;
class FarmEvent;
class Landscape;
class Crop;
class Node;

class GenericCrop : public Crop {
public:
    GenericCrop(const string& config_file, TTypesOfVegetation a_tov, TTypesOfCrops a_toc, Landscape* a_L);
    virtual bool Do(Farm* a_farm, LE* a_field, FarmEvent* a_ev) override;

    Node* GetNodeByCode(int code);
    Node* GetNodeById(string id);

private:
    CropManager* m_cropManager;
    string m_config_file;
    // Vector of objects of type Node. Each generic crop stores a list of all of its nodes, parsed from the json
    // configuration file.
    vector<Node> m_nodes;
    // The crop name is extracted from the json file name.
    string m_crop_name;
    /** \brief The crop_name declared inside the file, which prefixes every node id. Usually the
     * same as m_crop_name, but not always -- see the note in the constructor. */
    string m_node_prefix;
    /** \brief Mirrors the DEBUG_GENERIC_CROP config flag. Initialised here because nothing else
     * assigns it, and DebugLog reads it. */
    bool m_debug_enabled = false;
    /** \brief Crop-level "veg_patchy" flag: root crops and wide-row crops leave the canopy open
     * until the crop is tall. Applied once at START, mirroring the hardcoded crops, which all set
     * it in their own start case. */
    bool m_veg_patchy = false;

    /** \brief Operation windows, as the hardcoded crops declare them before calling StartUpCrop.
     * Row 0 is the harvest row: only [0][1], the last possible day of harvest, is used. Rows 1..N
     * are start/end pairs for the operations that follow the harvest. -1 means "unused", and
     * StartUpCrop moves these back as far as the next crop's start day requires. Empty when the
     * crop file declares no flexdates, in which case StartUpCrop is not called at all. */
    std::vector<std::vector<int>> m_flexdates;
    /** \brief 365 for a spring crop, 0 otherwise: the grace StartUpCrop allows on a late start. */
    int m_is_spring = 0;
    /** \brief Node to run in the crop's very first year, when StartUpCrop schedules it directly. */
    int m_first_year_code = -1;

    /** \brief Length of a permanent crop's cycle in years, from the crop file.
     *
     * Zero means the crop does not age -- which is every ordinary rotational crop, and is why
     * this defaults to off. A permanent crop sets it to the number of years between one
     * establishment and the next: 5 for a strawberry field, far more for an orchard. The age
     * wraps at this value, so the end of a cycle is the next establishment year. */
    int m_cycle_years = 0;

    /** \brief Per-field slot holding the "grass is ready to graze" latch.
     *
     * The grazing operations do not simply compare the sward against a threshold: above
     * FARM_CATTLE_GRASS_HIGH the grass becomes ready, below FARM_CATTLE_GRASS_LOW it stops being
     * ready, and between the two it keeps whatever it was. That hysteresis is what stops the
     * cattle flickering on and off from day to day, and it needs somewhere to live between days.
     *
     * The hardcoded crops keep it in m_user[2]; slots 0-4 are in use across cropprogs, so take a
     * high one to be sure of not colliding with a hardcoded crop on the same field. */
    static const int GRASS_READY_SLOT = 9;

    /** \brief Event code for re-entering START in the crop's first year.
     *
     * In a field's first year StartUpCrop skips its checks, schedules the first-year node for
     * 1 February and returns. If that node were START itself, START would call StartUpCrop a
     * second time -- and every event SimpleEvent creates is marked "not the first year", so this
     * time the checks run, find a 1 February start with no m_forcespring, and exit. START is the
     * default first-year node, so that would abort every JSON crop that names no other.
     *
     * Scheduling this code instead re-enters START without the handoff: only its successors are
     * scheduled. Node codes count up from 1, so a value this large cannot collide with one. */
    static const int FIRST_YEAR_START_CODE = 1000000;
#ifdef __SEWAGE_SLUDGE
    /** \brief Reserved code for the sludge application, which is scheduled from C++ rather than
     * from the crop plan -- see ScheduleSludge. Distinct from FIRST_YEAR_START_CODE and from any
     * node code, which come from the plan file and are small. */
    static const int GC_SLUDGE_CODE = 1000001;
    /** \brief Decide whether this field gets sludge this crop-year and schedule it. */
    void ScheduleSludge();
#endif

    bool ExecuteOpNode(Node* node);
    bool ExecuteProbNode(Node* node);
    bool ExecuteCondNode(Node* node);
    bool ExecuteStartNode(Node* node);
    /** \brief Queue the nodes START leads to, relative to START's own date. */
    void ScheduleStartSuccessors(Node* start);
    bool ExecuteCatchCropNode(Node* node);

    void DebugLog(const std::string& message);
    void DebugLogOperation(const std::string& op_name, bool success, int deadline);
    void DebugLogSchedule(const std::string& event_name, int date);

    int GetDaysLeft(int latest_DOY);
    int StrToDOY(const string& date_str);
    int StrToDOS(const string& date_str);
    /** \brief Days in a "+Nd" offset; zero for an absolute "dd/MM" date. */
    int StrToDaysOffset(const string& date_str);
    void ScheduleNextNodes(Node* node);
    /** \brief Day of simulation to run a successor of \p from with the given window. */
    long ScheduleFor(const Node* from, const std::string& earliest, const std::string& latest);
    long PlaceAfter(const Node* from, long t_from, const std::string& earliest, const std::string& latest,
                    int ref_e = -1, int ref_l = -1, long ref_start = -1);
    void RememberDatedStep(const Node* node);
    long ChildTime(const Node* n, long t, int i);
    /** \brief First-year start: pick the plan up where a crop already in the ground would be. */
    void FirstYearStart(Node* start);
    bool SeasonReaches(Node* n, long t, long today, int depth);
    void FastForward(Node* n, long t, long today, int depth);
    bool EvaluateCondition(Node* node);
    /** \brief Index of the arrow a probability node follows (see its definition). */
    int DrawBranch(const Node* node);
};

#endif // GENERIC_CROP_H