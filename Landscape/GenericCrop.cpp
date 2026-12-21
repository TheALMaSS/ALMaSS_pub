// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#include "ls.h"
#include "GenericCrop.h"
#include <fstream>
#include <iostream>
#include <algorithm>
#include <string>
#include <vector>
#include <deque>

CfgBool cfg_DebugGenericCrop("DEBUG_GENERIC_CROP", CFG_CUSTOM, false);
/** \brief Apply seed coating at sowing (see GenericCrop::ExecuteOpNode). On by default, as the
 * hardcoded crops always did; off gives runs without the seed-coating exposure route. */
CfgBool cfg_SeedCoatingEnable("SEED_COATING_ENABLE", CFG_CUSTOM, true);
/** \brief Map index of one field whose plan steps are printed as they are scheduled and run; -1 (the
 * default) prints none. Replaces a trace that was hardcoded to field 240. */
CfgInt cfg_DebugGenericCropField("DEBUG_GENERIC_CROP_FIELD", CFG_CUSTOM, -1);
extern Landscape* g_landscape_ptr;
#ifdef __SEWAGE_SLUDGE
extern CfgBool  cfg_SludgeEnable;
extern CfgFloat cfg_SludgeApplicationProb;
extern CfgInt   cfg_SludgeStartYear;
extern CfgInt   cfg_SludgeSeason;
extern CfgInt   cfg_SludgeFarmTarget;
#ifdef __SEWAGE_SLUDGE_DEBUG
extern long g_sludge_blocked_successor;
#endif
#endif
// Sward heights bounding the grazing latch: above the high mark the grass becomes worth
// eating, below the low mark it stops being so, and between them it keeps its last state.
extern CfgInt cfg_farm_cattle_grass_low;
extern CfgInt cfg_farm_cattle_grass_high;

// ============================================================================
// Node class
// ============================================================================
class Node {
public:
    int code;
    string id;
    string type;
    string name;
    string earliest;
    string latest;

    int nOutgoingArrows;

    vector<std::string> next_types;
    vector<std::string> next_ids;
    vector<int> next_codes;
    vector<std::string> next_earliest;
    vector<std::string> next_latest;
    vector<std::string> next_labels;

    // Only for condition nodes
    string condType;
    string condValue;
    /** \brief Comparison used by numeric conditions: "<", "<=", ">", ">=" or "==".
     * Empty means "==", so conditions written before this existed keep their meaning. */
    string condOp;

    // Only for operation nodes
    /** \brief Clear the field's patchiness once this operation succeeds (harvest, plough, ...). */
    bool clearsPatchy = false;

    /** \brief Author-supplied value for operations that take one -- the grazing end date, the
     * irrigation amount. Negative means "not set", so the operation keeps its own default. */
    int opValue = -1;

    // Only for catch-crop nodes
    /** \brief Which catch crop to hand off to: "conventional" or "organic". */
    string catchCrop;

    /** \brief The fixed-date window this node's successors are placed against.
     *
     * The node's own window when it has fixed dates; otherwise inherited from the nearest node
     * above it that has one (conditions and probability nodes run "+0d" and have none). Filled
     * in once the whole plan is loaded -- see GenericCrop::PlaceWindow. */
    string refEarliest;
    string refLatest;

    Node() = default;

    Node(const nlohmann::json& j)
        : code(j.value("code", 0)),
        type(j.value("type", "")),
        id(j.value("id", "")),
        name(j.value("name", "")),
        earliest(j.value("earliest", "")),
        latest(j.value("latest", "")),
        nOutgoingArrows(0),
        condType(j.value("cond_type", "")),
        condValue(j.value("cond_value", "")),
        condOp(j.value("cond_op", "")),
        clearsPatchy(j.value("clears_patchy", false)),
        opValue(j.value("op_value", -1)),
        catchCrop(j.value("catch_crop", "")) {
        if (j.contains("outgoing") && j["outgoing"].is_array()) {
            for (const auto& o : j["outgoing"]) {
                next_types.push_back(o.value("destination_type", ""));
                next_ids.push_back(o.value("destination_id", ""));
                next_codes.push_back(o.value("destination_code", 0));
                next_earliest.push_back(o.value("destination_earliest", ""));
                next_latest.push_back(o.value("destination_latest", ""));
                next_labels.push_back(o.value("branching_condition", ""));
                nOutgoingArrows++;
            }
        }
    }
};

namespace {

/** \brief True for a fixed "dd/MM" date; false for a "+Nd" offset or an empty string. */
bool IsDayMonth(const std::string& s) { return s.size() == 5 && s[2] == '/'; }

int Mod365(int x) { return ((x % 365) + 365) % 365; }

/** \brief Days of the year a spring crop may be handed its field after its START date and still
 * start this spring. Later than that, it waits for next spring. */
const int SPRING_START_GRACE = 30;

/** \brief Longest wait, in days, for a window that the plan's reference counts as missed but the
 * step that last ran on the field shows is still to come (GenericCrop::ScheduleFor). Covers a
 * season -- February to a July fungicide or a July/August harvest -- but not a year. */
const int MAX_SEASON_WAIT = 240;

/**
\brief Which year a fixed-date window belongs to, relative to the step before it.

A plan gives windows as day and month only, so a window that is not open today is either still to
come or already missed, and the dates alone do not say which. Waiting always for next year's
window (the old behaviour) postpones a step the plan only just missed by a whole year, the crop
never reaches END, and after 800 days ALMaSS stops the run. Doing it always at once would put a
winter crop's spring work in the autumn.

The step before is the reference: the plan is drawn in time order, so a step's window is the next
one *after* its predecessor's -- with one exception. A window that starts before the
predecessor's but also ends after it overlaps it, and belongs to the same season:

    herbicide 20/07-14/08 -> harvest 15/07-30/08   same season (starts earlier, ends later)
    sowing    10/08-31/08 -> harvest 15/07-15/08   next year   (starts and ends earlier)
    sowing    01/09-15/10 -> spring   25/02-15/04  next year

\param e,l      the window, as days of the year (l < e for a window over New Year)
\param re,rl    the reference window, the same way
\param ref_start the day of simulation on which the reference window's current occurrence starts
\return the day of simulation on which the chosen occurrence of the window starts. If that is
        already past, the step was missed and is due now.
*/
long PlaceWindow(int e, int l, int re, int rl, long ref_start) {
    const int span = Mod365(l - e);
    const int ref_span = Mod365(rl - re);
    const int after = Mod365(e - re);                // next start at or after the reference start
    const int overlapping = after - 365;              // the one before, if it reaches past the reference
    if (overlapping + span >= ref_span) return ref_start + overlapping;
    return ref_start + after;
}

} // namespace

// ============================================================================
// GenericCrop Implementation
// ============================================================================

GenericCrop::GenericCrop(const std::string& config_file, TTypesOfVegetation a_tov, TTypesOfCrops a_toc, Landscape* a_L)
    : Crop(a_tov, a_toc, a_L)
    , m_config_file(config_file) {

    // Crop::Crop does not initialise these, and every hardcoded crop sets them in its own
    // constructor. Do it first: the config load below can fail and return early, and the rotation
    // still calls GetFirstDate() on the half-built crop. A whole-year window constrains nothing,
    // and the crop file narrows it further down.
    m_first_date = 0;
    m_last_date = 365;
    m_debug_enabled = cfg_DebugGenericCrop.value();

    m_cropManager = g_landscape_ptr->getCropManager();
    // Extract crop name from config file
    size_t last_slash = config_file.find_last_of("/\\");
    size_t last_dot = config_file.find_last_of(".");
    m_crop_name = config_file.substr(last_slash + 1, last_dot - last_slash - 1);

    // Load configuration if not already loaded and check it succeeded
    if (m_cropManager->m_crop_configs.find(m_crop_name) == m_cropManager->m_crop_configs.end()) {
        if (!m_cropManager->LoadCropConfig(m_crop_name, config_file)) {
            std::cout << "GenericCrop: The config file was not loaded correctly for: " << m_crop_name << std::endl;
            return;
        }
    }

    // Save nodes internally as a vector of Node objects
    auto it = m_cropManager->m_crop_configs.find(m_crop_name);
    const json& config = it->second;
    // Node ids are prefixed with the crop_name declared INSIDE the file, which is not always
    // spelled like the file itself: of the 71 current crop files, 4 differ (DK_T4NClovergrass1 vs
    // DK_T4NCloverGrass1, SE_WintherWheat vs SE_WinterWheat). START and END are found by matching
    // that prefix, so take it from the file and fall back to the file name only when the file
    // declares none. m_crop_name itself must stay the file name, since it keys the config map.
    m_node_prefix = config.value("crop_name", m_crop_name);

    // Crop-level attributes. Absent means false, so files written before this existed are
    // unaffected.
    m_veg_patchy = config.value("veg_patchy", false);
    // Permanent crops only: how many years between one establishment and the next. Absent or 0
    // means the crop does not age, which is correct for every rotational crop.
    m_cycle_years = config.value("cycle_years", 0);

    // Operation windows for the rotation handoff. Transcribed from the hardcoded crops, which
    // build the same table inline before calling StartUpCrop. A "dd/MM" string becomes a day of
    // year; null (or an absent entry) becomes the -1 "unused" sentinel.
    auto dayOfYear = [](const json& v) -> int {
        if (!v.is_string()) return -1;
        const std::string s = v.get<std::string>();
        if (s.size() < 5) return -1;
        return g_date->DayInYear(std::stoi(s.substr(0, 2)), std::stoi(s.substr(3, 2)));
    };
    m_is_spring = config.value("is_spring", false) ? 365 : 0;

    // Narrow the whole-year window set at the top of the constructor, where the crop file says so.
    {
        const int first = dayOfYear(config.value("first_date", json()));
        if (first >= 0) m_first_date = first;
        const int last = dayOfYear(config.value("last_date", json()));
        if (last >= 0) m_last_date = last;
    }

    if (config.contains("flexdates") && config["flexdates"].is_array()) {
        const json& fd = config["flexdates"];
        // Row 0 carries only the last possible day of harvest; rows 1..N are the operation pairs.
        m_flexdates.assign(fd.size() + 1, std::vector<int>(2, 0));
        m_flexdates[0][1] = dayOfYear(config.value("harvest_end", json()));
        for (size_t i = 0; i < fd.size(); ++i) {
            m_flexdates[i + 1][0] = dayOfYear(fd[i].value("start", json()));
            m_flexdates[i + 1][1] = dayOfYear(fd[i].value("end", json()));
        }
    }
    m_nodes.clear();
    for (const auto& node : config["nodes"]) {
        m_nodes.push_back(Node(node));
    }

    // Give every node the fixed-date window its successors are placed against (see PlaceWindow):
    // its own when it has fixed dates, otherwise the one it inherits from the node above it.
    // Walked breadth first from START, so a node reached along two paths keeps the nearer one.
    if (Node* start = GetNodeById(m_node_prefix + "_START")) {
        start->refEarliest = start->earliest;
        start->refLatest = start->earliest;
        std::deque<Node*> todo{ start };
        while (!todo.empty()) {
            Node* n = todo.front();
            todo.pop_front();
            for (int i = 0; i < n->nOutgoingArrows; i++) {
                Node* c = GetNodeById(n->next_ids[i]);
                if (c == nullptr || !c->refEarliest.empty()) continue;
                const bool own = IsDayMonth(c->earliest) && IsDayMonth(c->latest);
                c->refEarliest = own ? c->earliest : n->refEarliest;
                c->refLatest = own ? c->latest : n->refLatest;
                todo.push_back(c);
            }
        }
    }

    // Which node StartUpCrop should run in the crop's first year. Named rather than numbered in
    // the crop file, so resolve it once the nodes are loaded; falling back to START if it names
    // a node that does not exist.
    // Node ids are written with the crop name prefixed ("DK_Potato_DeepHarrow"), but the editor
    // names the first-year node without it, so accept either spelling.
    const std::string first_year_op = config.value("first_year_op", "");
    if (!first_year_op.empty()) {
        Node* n = GetNodeById(first_year_op);
        if (n == nullptr) n = GetNodeById(m_node_prefix + "_" + first_year_op);
        if (n != nullptr) m_first_year_code = n->code;
        else {
            g_msg->Warn(WARN_BUG, "GenericCrop: first_year_op names a node that does not exist: ",
                        first_year_op.c_str());
        }
    }
}

// The Do function is central: it will be cyclically called inside Farm::LeSwitch, which in turn
// is called by Farm::HandleEvents, which in turn is called by Farm::AddNewEvent, which in turn is
// called by Farm::InitiateManagement
// 
// (that's how a_ev is passed down, and the whole cycle is started)
//
// Sum up of all this: the first time the Do func is called for a new crop on the field, the code
// for the event is 1. Always 1.
bool GenericCrop::Do(Farm* a_farm, LE* a_field, FarmEvent* a_ev) {

    // Validate input parameters
    if (a_farm == nullptr) {
        std::cerr << "GenericCrop::Do: farm is null" << std::endl;
        return false;
    }
    if (a_field == nullptr) {
        std::cerr << "GenericCrop::Do: field is null" << std::endl;
        return false;
    }
    if (a_ev == nullptr) {
        std::cerr << "GenericCrop::Do: event is null" << std::endl;
        return false;
    }

    // Init class members
    // Comment TODO: why does the class crop have info about farm and field? I know it is so that
    // the do function can modify them, but I think it would be cleaner to just call members of the
    // farm/field classes from here, and then let them perform any change on themselves.
    m_farm = a_farm;
    m_field = a_field;
    m_ev = a_ev;

#ifdef __SEWAGE_SLUDGE
    // The sludge application, scheduled by ScheduleSludge rather than by the crop plan. Handled
    // before the node lookup because there is no node to look up: GC_SLUDGE_CODE is reserved and
    // deliberately matches nothing in the plan file.
    if (m_ev->m_todo == GC_SLUDGE_CODE) {
        // Before SLUDGE_START_YEAR the scheduled application is dropped, leaving no farm event and
        // no disturbance, so the burn-in years are an ordinary sludge-free run.
        if (g_date->GetYearNumber() < cfg_SludgeStartYear.value()) return false;
        const int deadline = Farm::SludgeSpreadingDeadline(m_tov);
        const int days_left = deadline - g_date->DayInYear();
        if (!m_farm->FP_Sludge(m_field, 0.0, days_left)) {
            // Rain, or the farmer could not work today. Retry tomorrow, exactly as the plan's own
            // operations do. FP_Sludge applies the load regardless once days_left reaches zero,
            // so the deadline is still honoured.
            SimpleEvent(g_date->Date() + 1, GC_SLUDGE_CODE, true);
        }
        return false;
    }
#endif

    // First-year re-entry into START: the handoff already ran when the crop was set up, so the
    // plan is picked up where a crop already in the ground would be. See FirstYearStart.
    if (m_ev->m_todo == FIRST_YEAR_START_CODE) {
        Node* start = GetNodeById(m_node_prefix + "_START");
        if (start == nullptr) {
            cerr << "GenericCrop: " << m_crop_name << " has no START node" << std::endl;
            return false;
        }
        FirstYearStart(start);
        return false;
    }

    // Get the current node from its code.
    Node* node = GetNodeByCode(m_ev->m_todo);
    if (!node) {
        cerr << "Unknown node code: " << m_ev->m_todo << std::endl;
        return false;
    }

    string node_type = node->type;
    string node_id = node->id;

    // POSSIBLE NODE TYPE: OP_NODE, COND_NODE, PROB_NODE
    if (node_type == "OpNode") {
        if (node_id == m_node_prefix + "_START") {
            return ExecuteStartNode(node);
        }
        else if (node_id == m_node_prefix + "_END") {
            if (cfg_DebugGenericCrop.value()) {
                std::cout << "Executing END node for crop: " + m_crop_name + " on field " + std::to_string(m_field->GetMapIndex()) + "\n";
            }
            // A permanent crop is handed straight back to itself by the rotation, so this is
            // the one point per year where its stand gets a year older. Doing it in START
            // instead would undo itself, which is exactly why the hardcoded version never
            // worked. Wrapping to zero at the end of the cycle is the replanting.
            AdvanceCropAge(m_field, m_cycle_years);
            // A patchy crop without a harvest (set-aside) ends its patchiness with the crop, as the
            // hardcoded crops did when they handed the field on; the next crop sets it again if it is
            // patchy itself.
            if (m_veg_patchy) m_field->SetVegPatchy(false);
            m_ev->m_forcespring = true;
            return true;
        }

        return ExecuteOpNode(node);
    }
    else if (node_type == "ProbNode") {
        return ExecuteProbNode(node);
    }
    else if (node_type == "CondNode") {
        return ExecuteCondNode(node);
    }
    else if (node_type == "CatchCropNode") {
        return ExecuteCatchCropNode(node);
    }
    else {
        std::cerr << "Unknown node type: " << node_type << std::endl;
        return false;
    }
}

// -----------------------------------------------------------------------------
// FUNCTIONS TO EXECUTE ALL THE TYPES OF NODES
// -----------------------------------------------------------------------------

Node* GenericCrop::GetNodeByCode(int code) {
    auto it = std::find_if(m_nodes.begin(), m_nodes.end(),
        [&](const Node& node) { return node.code == code; });
    if (it != m_nodes.end()) return &(*it);
    return nullptr;
}

Node* GenericCrop::GetNodeById(string id) {
    auto it = std::find_if(m_nodes.begin(), m_nodes.end(),
        [&](const Node& node) { return node.id == id; });
    if (it != m_nodes.end()) return &(*it);
    return nullptr;
}

int GenericCrop::StrToDOY(const std::string& date_str) {
    if (!date_str.empty() && date_str[0] == '+') {
        // Handle "+xxd" format
        size_t pos = date_str.find('d');
        if (pos == std::string::npos) return -1; // invalid format
        int offset_days = std::stoi(date_str.substr(1, pos - 1));
        int today_doy = g_date->DayInYear();
        return today_doy + offset_days;
    }
    else {
        // Handle "dd/MM" format
        int dd = std::stoi(date_str.substr(0, 2));
        int MM = std::stoi(date_str.substr(3, 2));
        return g_date->DayInYear(dd, MM);
    }
}

int GenericCrop::StrToDaysOffset(const std::string& date_str) {
    if (date_str.empty() || date_str[0] != '+') return 0; // an absolute date carries no offset
    size_t pos = date_str.find('d');
    if (pos == std::string::npos) return 0;
    return std::stoi(date_str.substr(1, pos - 1));
}

int GenericCrop::StrToDOS(const std::string& date_str) {
    if (!date_str.empty() && date_str[0] == '+') {
        // Handle "+xxd" format
        size_t pos = date_str.find('d');
        if (pos == std::string::npos) return -1;
        int offset_days = std::stoi(date_str.substr(1, pos - 1));
        int today_dos = g_date->Date();
        return today_dos + offset_days;
    }
    else {
        // Handle "dd/MM" format
        int dd = std::stoi(date_str.substr(0, 2));
        int MM = std::stoi(date_str.substr(3, 2));
        int today_doy = g_date->DayInYear();
        int date_doy = g_date->DayInYear(dd, MM);
        int dos = -1;
        if (today_doy <= date_doy) {
            dos = g_date->OldDays() + g_date->DayInYear(dd, MM);
        }
        else {
            dos = g_date->OldDays() + 365 + g_date->DayInYear(dd, MM);
        }
        return dos;
    }
}

int GenericCrop::GetDaysLeft(int latest_DOY) {
    return (latest_DOY - g_date->DayInYear());
}

/**
\brief The day of simulation on which to run a successor of \p from with window earliest-latest.

Inside the window: tomorrow. A window given as an offset ("+14d"): that many days on, as before.
A fixed window that is not open today is placed against \p from's reference window (PlaceWindow):
still to come, it waits for it; already missed, it runs tomorrow, and because its deadline is past
the farm function carries it out regardless -- which is what the hardcoded crops do with an
operation whose last day has gone.
*/
long GenericCrop::ScheduleFor(const Node* from, const std::string& earliest, const std::string& latest) {
    const long today = g_date->Date();
    const int t = g_date->DayInYear();
    const int e = StrToDOY(earliest);
    const int l = latest.empty() ? e : StrToDOY(latest);
    const bool fixed = IsDayMonth(earliest) && (IsDayMonth(latest) || latest.empty());
    const bool open = (fixed && e > l) ? (t >= e || t <= l) : (t >= e && t <= l);
    if (open) return today + 1;
    if (!fixed || !IsDayMonth(from->refEarliest)) return StrToDOS(earliest);

    const long placed = PlaceAfter(from, today, earliest, latest);
    // A window placed as already missed runs tomorrow. That is right when the plan only just missed
    // it, but wrong when the node's reference (refEarliest, the nearest dated step above it in the
    // plan) is not the step this field went through: a branch can run in another season than the
    // branch the reference came from (grain maize ploughed in February, its reference the April
    // cultivator sowing), or a chain can cross a season (winter rape, whose spring steps inherit
    // START, 1 July). Then a July window counts as missed in March and runs at once.
    // So check a missed window against the dated step that last ran on this field: if by that
    // reference the window is still to come within the season, wait for it. Never more than that --
    // a window the plan lists out of order (an April herbicide after a May fertiliser) would
    // otherwise wait for next year, and the crop would never finish.
    if (placed <= today + 1 && m_field->m_gc_ref_start >= 0) {
        const long ahead = PlaceAfter(from, today, earliest, latest,
                                      m_field->m_gc_ref_e, m_field->m_gc_ref_l, m_field->m_gc_ref_start);
        if (ahead > today + 1 && ahead - today <= MAX_SEASON_WAIT) return ahead;
    }
    return placed;
}

/**
\brief Remember a dated step that has just been carried out on this field, as the reference for
placing later dated steps (ScheduleFor). A step with fixed dates: its window, from the latest start
of it not after today. A step with an offset start but a fixed end: its own occurrence, as in
PlaceAfter -- [today, end] if the end is ahead, the window just closed if it has gone.
*/
void GenericCrop::RememberDatedStep(const Node* node) {
    const long today = g_date->Date();
    const int t = g_date->DayInYear();
    if (IsDayMonth(node->earliest) && IsDayMonth(node->latest)) {
        const int e = StrToDOY(node->earliest);
        m_field->m_gc_ref_e = e;
        m_field->m_gc_ref_l = StrToDOY(node->latest);
        m_field->m_gc_ref_start = today - Mod365(t - e);
    }
    else if (IsDayMonth(node->latest)) {
        const int end = StrToDOY(node->latest);
        if (Mod365(end - t) <= Mod365(t - end)) {
            m_field->m_gc_ref_e = t;
            m_field->m_gc_ref_start = today;
        }
        else {
            m_field->m_gc_ref_e = end;
            m_field->m_gc_ref_start = today - Mod365(t - end);
        }
        m_field->m_gc_ref_l = end;
    }
}

/**
\brief Day of simulation on which a successor of \p from with a fixed window runs, if \p from ran
on day \p t_from. ScheduleFor with \p t_from in place of today, so the first-year walk traces a
plan by the same rule it is run by.
*/
long GenericCrop::PlaceAfter(const Node* from, long t_from, const std::string& earliest, const std::string& latest,
                             int ref_e, int ref_l, long ref_start_given) {
    const int t = Mod365(static_cast<int>(t_from - g_date->OldDays()));
    if (!IsDayMonth(earliest)) return t_from + std::max(1, StrToDaysOffset(earliest));
    const int e = StrToDOY(earliest);
    const int l = IsDayMonth(latest) ? StrToDOY(latest) : e;
    const bool open = (e > l) ? (t >= e || t <= l) : (t >= e && t <= l);
    if (open) return t_from + 1;
    // A step with an offset start but a fixed end ("+0d - 31/12", "Sleep / Wait" until a date) has
    // an occurrence of its own: from the day it runs to its end date. Its successors are placed
    // against that, not against an older window inherited from above -- or a spring step after
    // "wait until 31/12" would be placed in the spring just gone, count as missed, and run in
    // January.
    //
    // Which end date: one still ahead means the step ran inside its window, [today, end]; one just
    // gone means it ran late -- its predecessor was late -- and its window is the one that has just
    // closed, so a following window in the same season counts as missed rather than as next year's.
    // Whichever of the two end dates is nearer decides, as for START.
    if (!IsDayMonth(from->earliest) && IsDayMonth(from->latest)) {
        const int end = StrToDOY(from->latest);
        long start;
        if (Mod365(end - t) <= Mod365(t - end)) start = PlaceWindow(e, l, t, end, t_from);
        else start = PlaceWindow(e, l, end, end, t_from - Mod365(t - end));
        return (start > t_from) ? start : t_from + 1;
    }
    if (ref_start_given >= 0) {
        // The dated step that last ran on this field (ScheduleFor); a whole year or more back, as in a
        // stand of several years, counts from its latest occurrence.
        long ref_start = ref_start_given;
        while (t_from - ref_start >= 365) ref_start += 365;
        const long start = PlaceWindow(e, l, ref_e, ref_l, ref_start);
        return (start > t_from) ? start : t_from + 1;
    }
    if (!IsDayMonth(from->refEarliest)) return t_from + Mod365(e - t);
    const int re = StrToDOY(from->refEarliest);
    const int rl = IsDayMonth(from->refLatest) ? StrToDOY(from->refLatest) : re;
    const long ref_start = t_from - Mod365(t - re);   // latest start of the reference window, not after t_from
    const long start = PlaceWindow(e, l, re, rl, ref_start);
    return (start > t_from) ? start : t_from + 1;
}

/** \brief When the i-th successor of \p n runs, if \p n ran on day \p t (START placed as in
 * ScheduleStartSuccessors, everything else as in PlaceAfter). */
long GenericCrop::ChildTime(const Node* n, long t, int i) {
    if (n->id == m_node_prefix + "_START") {
        if (IsDayMonth(n->next_earliest[i]) && IsDayMonth(n->earliest)) {
            const int e = StrToDOY(n->next_earliest[i]);
            const int l = IsDayMonth(n->next_latest[i]) ? StrToDOY(n->next_latest[i]) : e;
            const int s0 = StrToDOY(n->earliest);
            return std::max(t, PlaceWindow(e, l, s0, s0, t));
        }
        return t + StrToDaysOffset(n->next_earliest[i]);
    }
    return PlaceAfter(n, t, n->next_earliest[i], n->next_latest[i]);
}

/**
\brief Start a field's first year where a crop already in the ground would be.

In the first year StartUpCrop hands the plan over on 1 February. A winter crop is then half way
through a season that began at last year's START date -- sown, and waiting for its spring work --
while a spring crop's season has not begun. Jumping to one chosen node cannot represent the first
case: a plan often forks at START into several threads, and starting one node runs only its own.

So trace the plan from the most recent START date, placing every step by the same rule it would run
by. If some step still falls after today, that season is in progress: steps that fall before today
count as done (no operation, recorded in the field history), conditions and probabilities are
decided as the plan reaches them, and every thread continues from its first step still ahead. If
none does, last season is over and the crop starts at this year's START date as normal.
*/
void GenericCrop::FirstYearStart(Node* start) {
    const long today = g_date->Date();
    if (!IsDayMonth(start->earliest)) { ScheduleStartSuccessors(start); return; }
    const long season_start = today - Mod365(g_date->DayInYear() - StrToDOY(start->earliest));
    if (!SeasonReaches(start, season_start, today, 0)) { ScheduleStartSuccessors(start); return; }
    FastForward(start, season_start, today, 0);
}

/** \brief True if, along any path from \p n (run on day \p t), a step falls on or after \p today. */
bool GenericCrop::SeasonReaches(Node* n, long t, long today, int depth) {
    if (depth > 200) return false;                      // guards against a plan that loops
    for (int i = 0; i < n->nOutgoingArrows; i++) {
        Node* c = GetNodeById(n->next_ids[i]);
        if (c == nullptr || c->id == m_node_prefix + "_END" || c->type == "CatchCropNode") continue;
        const long tc = ChildTime(n, t, i);
        if (tc >= today || SeasonReaches(c, tc, today, depth + 1)) return true;
    }
    return false;
}

/** \brief Walk the plan from \p n (run on day \p t): steps before \p today are taken as done, and
 * each thread is scheduled from its first step on or after \p today. */
void GenericCrop::FastForward(Node* n, long t, long today, int depth) {
    if (depth > 200) return;
    std::vector<int> take;
    if (n->type == "CondNode") {
        const std::string want = EvaluateCondition(n) ? "YES" : "NO";
        for (int i = 0; i < n->nOutgoingArrows; i++) if (n->next_labels[i] == want) take.push_back(i);
    }
    else if (n->type == "ProbNode") {
        const int i = DrawBranch(n);
        if (i >= 0) take.push_back(i);
    }
    else {
        for (int i = 0; i < n->nOutgoingArrows; i++) take.push_back(i);   // an operation: every thread
    }
    for (int i : take) {
        Node* c = GetNodeById(n->next_ids[i]);
        if (c == nullptr) continue;
        const long tc = ChildTime(n, t, i);
        const bool ends = (c->id == m_node_prefix + "_END" || c->type == "CatchCropNode");
        if (tc >= today || ends) {
            // The first step still ahead, or a season already over: from here the plan runs normally.
            SimpleEvent(std::max(tc, today + 1), c->code, false);
            continue;
        }
        if (c->type == "OpNode") {
            m_field->history.push_back(c->id);   // done before the simulation began
            // A sowing done before the simulation began is not executed, so SetGrowthPhase(sow) never runs and a
            // crop that flowers only after sowing ("HS") would stay flowerless all year: tell the field it was sown.
            if (CropManager::IsSowingOperation(c->name)) m_field->FlowerSownBeforeSimulation();
        }
        FastForward(c, tc, today, depth + 1);
    }
}

void GenericCrop::ScheduleNextNodes(Node* node) {
    for (int i = 0; i < node->nOutgoingArrows; i++) {
        const long scheduled_dos = ScheduleFor(node, node->next_earliest[i], node->next_latest[i]);

        if (m_field->GetMapIndex() == cfg_DebugGenericCropField.value())
            std::cout << "scheduling " << node->next_ids[i] << " for " << scheduled_dos << "\n";

        SimpleEvent(scheduled_dos, node->next_codes[i], false);
    }
}

/**
The START node carries the day the crop plan opens -- 1 August for winter wheat, 1 September for
spring barley -- and its outgoing arrow is a "+0d" offset meaning "immediately after START". The
successors must therefore be scheduled from the START node's own date, not from today: the rotation
can invoke a crop on any day, and scheduling relative to today would open the plan on whatever day
that happened to be. In the initial start-up year that is day 1, so the whole plan ran from January,
finished early, and the next crop in the rotation began before July and aborted.
*/
bool GenericCrop::ExecuteStartNode(Node* node) {
    if (m_field->GetMapIndex() == cfg_DebugGenericCropField.value())
        std::cout << "entering start\n";

    m_field->ClearManagementActionSum();
    m_field->history.clear();
    m_field->m_gc_ref_e = m_field->m_gc_ref_l = -1;
    m_field->m_gc_ref_start = -1;
    // The hardcoded crops set this in their own start case, alongside ClearManagementActionSum.
    if (m_veg_patchy) m_field->SetVegPatchy(true);

    // Nothing clears m_user between crops, so start the grazing latch from "not ready" rather
    // than inheriting whatever the previous crop on this field left behind.
    m_field->m_user[GRASS_READY_SLOT] = 0;

    // Join the rotation handoff, exactly as the hardcoded crops do at the top of their start
    // case. StartUpCrop publishes this crop's operation windows on the field (read back later
    // through GetMDates), pulls them in if the next crop starts before they would finish, and
    // rejects a start that the calendar cannot accommodate.
    //
    // Only crops whose file declares flexdates take part: without a table there is nothing to
    // publish, and calling StartUpCrop with an empty one would tell the rotation this crop
    // finishes on day zero.
    //
    // It returns true in the crop's first year, having scheduled the first-year node itself. In
    // that case the START node's own successors must NOT also be scheduled, or the plan would run
    // twice over.
    //
    // The first-year node must not be START itself, or START would run StartUpCrop again on
    // 1 February and abort (see FIRST_YEAR_START_CODE). When the file names START, or names
    // nothing, re-enter START through the reserved code so only its successors are scheduled.
    //
    // Catch crops do not take part: the hardcoded ones never call StartUpCrop. They are started by
    // a _CC crop partway through the season and set their dates from the next crop themselves, so
    // StartUpCrop's checks -- written for a crop the rotation hands a field to -- do not apply.
    const bool catch_crop = (m_tov == tov_DKCatchCrop || m_tov == tov_DKOCatchCrop);
    if (!m_flexdates.empty() && !catch_crop) {
        const bool named_other = m_first_year_code >= 0 && m_first_year_code != node->code;
        const int first_year_todo = named_other ? m_first_year_code : FIRST_YEAR_START_CODE;
        if (StartUpCrop(m_is_spring, m_flexdates, first_year_todo)) return false;
    }

#ifdef __SEWAGE_SLUDGE
    // Sludge is scheduled from here rather than from the crop plan. The JSON plans describe
    // ordinary management, and a sludge application depends on things a declarative plan cannot
    // express: the crop grown NEXT year (the successor rule), the farm being conventional, and a
    // per-field-year probability draw. Keeping it in C++ also means the rule lives in one place
    // for all carrier crops instead of being repeated in seven plan files.
    //
    // The retry that had to be hand-written into each of the deleted crop programs is now free:
    // if Farm::Sludge returns false because it rained, the operation handler below reschedules
    // the event for the next day.
    ScheduleSludge();
#endif

    ScheduleStartSuccessors(node);
    return false;
}

#ifdef __SEWAGE_SLUDGE
/**
Decide whether this field receives sludge this crop-year, and if so put the event in the diary.

Four conditions, all of which held in the crop programs this replaces: the module is on, the crop
is a carrier, the farm is conventional, and the crop grown after this one may legally follow a
sludge application. Only then is the probability drawn, so the draw is not consumed on fields
that were never eligible -- which keeps the realised rate interpretable.
*/
void GenericCrop::ScheduleSludge()
{
    if (!cfg_SludgeEnable.value()) return;
    if (!Farm::IsSludgeCarrierCrop(m_tov)) return;
    if (m_farm->IsOrganicFarm()) return;
    // Management scenarios (both default 0 = no restriction): spreading season and target farms.
    if (cfg_SludgeSeason.value() != 0) {
        const bool spring = Farm::SludgeSpreadingDeadline(m_tov) < g_date->DayInYear(1, 7);
        if (spring != (cfg_SludgeSeason.value() == 1)) return;
    }
    if (cfg_SludgeFarmTarget.value() == 1 && m_farm->IsStockFarmer()) return;
    if (!m_farm->SludgeSuccessorOK(m_field)) {
#ifdef __SEWAGE_SLUDGE_DEBUG
        g_sludge_blocked_successor++;
#endif
        return;
    }
    // Own key per field and day, so enabling sludge (even at probability 0) leaves every other draw unchanged in G_RNG_MODE = 1.
    if (!m_farm->DoIt_prob(cfg_SludgeApplicationProb.value(), RngDomain::Sludge,
                           static_cast<uint32_t>(m_field->GetPoly()), 0)) return;

    const int deadline = Farm::SludgeSpreadingDeadline(m_tov);
    if (deadline < 0) return;
    // Spread a fortnight before the deadline, leaving room for the weather retries to run
    // without pushing the application past the date it is allowed on.
    int day = deadline - 14;
    if (day < 1) day = 1;
    long when = g_date->OldDays() + day;
    // A spring crop starting after its own spring deadline waits for next year's window.
    if (when <= g_date->Date()) when += 365;
    SimpleEvent(when, GC_SLUDGE_CODE, false);
}
#endif

void GenericCrop::ScheduleStartSuccessors(Node* start) {
    // When the plan opens. A START date still to come this year is simply waited for. One that has
    // passed was either just missed or belongs to the coming year:
    //  - a spring crop (the plan's "Spring crop" tick) handed its field in summer or autumn waits
    //    for next spring, unless its START date passed only days ago (spring barley, START 01/03,
    //    handed the field on 9 March);
    //  - any other crop starts at once if its START date is nearer behind than ahead (winter rye,
    //    START 01/08, handed the field on 15/09: 45 days behind, 320 ahead), and otherwise waits
    //    for it (grazing pigs, START 01/01, handed the field on 1 November: 60 days ahead).
    long start_dos = StrToDOS(start->earliest);
    if (IsDayMonth(start->earliest)) {
        const int passed = g_date->DayInYear() - StrToDOY(start->earliest);  // > 0: gone this year
        const int ahead = 365 - passed;                                      // until it comes round
        const bool at_once = (m_is_spring != 0) ? (passed <= SPRING_START_GRACE) : (passed < ahead);
        // A permanent crop (placed by element type) is handed its field back by itself when it
        // finishes, so this START is the next season, never the one just ended. Starting at once
        // would run the season again at once: PermanentSetAside, which ends in July, cut its hay
        // daily until late August.
        const bool permanent = m_field->GetRotIndex() < -1;
        if (passed > 0 && at_once && !permanent) start_dos = g_date->Date();
    }

    for (int i = 0; i < start->nOutgoingArrows; i++) {
        long scheduled_dos;
        if (IsDayMonth(start->next_earliest[i]) && IsDayMonth(start->earliest)) {
            // A fixed window: the one after the plan opens, placed from START's date the way any
            // other step is placed from its predecessor. Already missed by then: at once.
            const int e = StrToDOY(start->next_earliest[i]);
            const int l = IsDayMonth(start->next_latest[i]) ? StrToDOY(start->next_latest[i]) : e;
            const int s0 = StrToDOY(start->earliest);
            const long ref_start = start_dos - Mod365(static_cast<int>(start_dos - g_date->OldDays()) - s0);
            scheduled_dos = std::max(start_dos, PlaceWindow(e, l, s0, s0, ref_start));
        }
        else {
            // Offsets on the arrows out of START are relative to the plan's opening date.
            scheduled_dos = start_dos + StrToDaysOffset(start->next_earliest[i]);
        }

        if (m_field->GetMapIndex() == cfg_DebugGenericCropField.value())
            std::cout << "scheduling " << start->next_ids[i] << " for " << scheduled_dos << "\n";

        SimpleEvent(scheduled_dos, start->next_codes[i], false);
    }
}

/**
\brief
Hand this field over to a catch crop, mid-plan.

The _CC crops do not simply end: they start a second crop on the same field and let it continue
growing after the parent's own operations are finished. Reproduces the sequence used identically
by all 11 hardcoded *_CC.cpp crops -- DK_SpringBarley_CC.cpp:386-399 is the reference:

  1. ask the rotation when the FOLLOWING crop is due, which bounds the catch crop
  2. bump the management run number, so the new events are not mistaken for this crop's
  3. clear patchiness before the next crop
  4. queue the catch crop's own start event for today
  5. swap the growth curve on the field, and on the unsprayed margin if there is one

Deliberately does NOT terminate the plan: it returns false, so the crop is not "done" and the
rotation does not advance past the catch crop.
*/
bool GenericCrop::ExecuteCatchCropNode(Node* node) {
    // The JSON carries "conventional" / "organic" rather than the C++ enum spelling, so a rename
    // of the enum cannot invalidate authored crop files.
    TTypesOfVegetation cc;
    if (node->catchCrop == "organic")           cc = tov_DKOCatchCrop;
    else if (node->catchCrop == "conventional") cc = tov_DKCatchCrop;
    else {
        g_msg->Warn(WARN_BUG, "GenericCrop::ExecuteCatchCropNode(): unknown catch_crop value, "
                    "expected \"conventional\" or \"organic\", got: ", node->catchCrop.c_str());
        return false;
    }

    TTypesOfVegetation l_tov = m_tov;
    const int l_nextcropstartdate = m_farm->GetNextCropStartDate(m_field, l_tov);
    m_field->BumpRunNum();
    m_field->SetVegPatchy(false);
    m_farm->AddNewEvent(cc, g_date->Date(), m_field, PROG_START, m_field->GetRunNum(), false,
                        l_nextcropstartdate, false, l_tov, fmc_Others, false, false);
    m_field->SetVegType(cc, tov_Undefined);   // two curves: crop, then weed

    const int pref = m_field->GetUnsprayedMarginPolyRef();
    if (pref != -1) {
        // The margin takes the same catch crop as the field.
        g_landscape_ptr->SupplyLEPointer(pref)->SetVegType(cc, tov_Undefined);
    }

    DebugLog("handed off to catch crop: " + node->catchCrop);
    return false;
}

bool GenericCrop::ExecuteOpNode(Node* node) {
    // Dates are chaotic and could use some refactoring/commenting.
    // olddays is basically the number of years of simulation times 365.
    // date is the day of simulation.
    // dayinyear is the DOY.
    //
    // The farm funcs require the amount of days left before the earliest scheduling time.
    // The SimpleEvent (future event scheduler func) require the earliest day of simulation.
    //
    // Here I will use the acronyms:
    // DOS -> Day Of Simulation
    // DOY -> Day Of Year

    // Processing data for current node
    const std::string& opName = node->name;
    const std::string& id = node->id;
    int code = node->code;

    if (m_field->GetMapIndex() == cfg_DebugGenericCropField.value()) {
        std::cout << "entering " << id << "\n";
    }

    int latest_doy = StrToDOY(node->latest);
    int days_left = GetDaysLeft(latest_doy); // days between today and the latest possible to perform the operation
    // A window over New Year (01/11-31/01) run in its autumn part ends next year, not in the past.
    if (IsDayMonth(node->earliest) && IsDayMonth(node->latest)) {
        const int earliest_doy = StrToDOY(node->earliest);
        if (earliest_doy > latest_doy && g_date->DayInYear() >= earliest_doy) days_left += 365;
    }

    // Find the pointer to the farm func associated to the current operation
    if (opName != "Do nothing") {
        // Grazing operations need to know whether the sward is worth eating. The hardcoded crops
        // keep a per-field latch for this, updated before every grazing call:
        //
        //   above FARM_CATTLE_GRASS_HIGH -> ready;  below FARM_CATTLE_GRASS_LOW -> not ready;
        //   between the two -> unchanged.
        //
        // The gap is deliberate: a plain threshold would have the cattle grazing and stopping on
        // alternate days as the sward crossed a single line. Without this the JSON path passed
        // "false" always, so cattle went out but never actually reduced the vegetation.
        const bool grazing_op = m_cropManager->m_farmFuncsGrazing.count(opName) > 0;
        if (grazing_op) {
            const double h = m_field->GetVegHeight();
            if (h > cfg_farm_cattle_grass_high.value())     m_field->m_user[GRASS_READY_SLOT] = 1;
            else if (h < cfg_farm_cattle_grass_low.value()) m_field->m_user[GRASS_READY_SLOT] = 0;
        }
        const bool should_eat = (m_field->m_user[GRASS_READY_SLOT] != 0);

        // An operation that takes an author-supplied value uses it only when the node actually
        // sets one; otherwise the ordinary entry applies the operation's own default.
        bool performed = false;
        bool resolved = false;
        // Grazing operations take the latch, and the author's value where there is one; the
        // default end date matches the hardcoded crops (253 = 10 September).
        if (grazing_op) {
            auto itg = m_cropManager->m_farmFuncsGrazing.find(opName);
            const int end_day = (node->opValue >= 0) ? node->opValue : 253;
            performed = itg->second(m_farm, m_field, 0.0, days_left, end_day, should_eat);
            resolved = true;
        }

        if (!resolved && node->opValue >= 0) {
            auto ita = m_cropManager->m_farmFuncsWithArg.find(opName);
            if (ita != m_cropManager->m_farmFuncsWithArg.end()) {
                performed = ita->second(m_farm, m_field, 0.0, days_left, node->opValue);
                resolved = true;
            }
            else {
                // Better to say so than to silently ignore what the author asked for.
                std::cout << "GenericCrop: operation '" << opName
                          << "' does not take a value; ignoring op_value " << node->opValue << ".\n";
            }
        }

        if (!resolved) {
            auto it = m_cropManager->m_farmFuncs.find(opName);
            if (it == m_cropManager->m_farmFuncs.end()) {
                std::cout << "No farm function found associated to: " << opName << std::endl;
                return false;
            }
            auto& farmFunc = it->second; // std::function<bool(Farm*, LE*, double, int)>
            performed = farmFunc(m_farm, m_field, 0.0, days_left);
        }

        // If the operation could not be carried out, reschedule it for tomorrow.
        if (!performed) {
            SimpleEvent(g_date->Date() + 1, code, true);
            return false;
        }
        if (m_field->GetMapIndex() == cfg_DebugGenericCropField.value()) {
            std::cout << "performed " << id << "\n";
        }

        // Register the op id (i.e. DK_Cabbage_14A) in the field history
        m_field->history.push_back(id);
        RememberDatedStep(node);

        // Some operations end the crop's patchiness -- harvest, ploughing, topping. In the
        // hardcoded crops this is a SetVegPatchy(false) call sitting inside the operation's own
        // case, so it is a rider on the operation rather than a step of its own. A plan can say so
        // with clears_patchy; otherwise a patchy crop stops being patchy at its harvest, as every
        // hardcoded patchy crop did (Harvest, HarvestLong, ManualHarvest). Without this the flag
        // outlived the crop for good (none of the JSON plans sets clears_patchy), so a field that
        // once grew beets, legumes or potatoes stayed patchy for skylarks and hares ever after.
        if (node->clearsPatchy || (m_veg_patchy && CropManager::IsHarvestOperation(opName)))
            m_field->SetVegPatchy(false);

        // Seed coating, on the sowing day, as the hardcoded crops applied it: after a successful
        // sowing of a coated crop on a conventional farm, with the crop type's probability. It is
        // part of the sowing, so it is applied here rather than drawn in each plan -- the plans stay
        // as they are and the rule lives in one place. days = 0 makes
        // ApplyPesticide act at once whatever the weather; with the pesticide engine off it does
        // nothing.
        if (cfg_SeedCoatingEnable.value() && CropManager::IsSowingOperation(opName)
            && Farm::IsSeedCoatedCrop(m_tov) && !m_farm->IsOrganicFarm()
            && m_farm->DoIt_prob(m_farm->GetSeedCoatingProbability(m_toc), RngDomain::SeedCoating,
                                 static_cast<uint32_t>(m_field->GetPoly()), static_cast<uint32_t>(m_toc))) {
            m_farm->ApplyPesticide(m_field, 0.0, 0, PesticideType::SeedCoating);
        }
    }

    // Schedule next nodes if the current operation has succeeded.
    ScheduleNextNodes(node);
    return false;
}

/**
\brief Apply a node's comparison operator to two numbers.

Conditions were originally string equality only, so an absent operator has to keep meaning "==".
*/
static bool CompareWithOp(double a_lhs, double a_rhs, const std::string& a_op) {
    if (a_op == "<")  return a_lhs < a_rhs;
    if (a_op == "<=") return a_lhs <= a_rhs;
    if (a_op == ">")  return a_lhs > a_rhs;
    if (a_op == ">=") return a_lhs >= a_rhs;
    if (a_op == "==" || a_op.empty()) return a_lhs == a_rhs;
    std::cout << "GenericCrop: comparison operator " << a_op << " not recognized.\n";
    return false;
}

/** \brief Whether a condition node's test holds for the current field, farm and date. */
bool GenericCrop::EvaluateCondition(Node* node) {
    bool condition = false;

    const std::unordered_map<std::string, std::function<bool()>> condCheck = {
        {"farm_intensity", [this, node]() { return std::to_string(m_farm->GetIntensity()) == node->condValue; }},
        {"farm_size",      [this, node]() { return std::to_string(m_farm->GetFarmSizeBin()) == node->condValue; }},
        // Soil is tested as a GROUP, not as an individual type. Every soil test in the hardcoded
        // crops is one of exactly two shapes (65 and 55 occurrences respectively, and no crop ever
        // tests a single type):
        //   sandy: GetSoilType() == tos_Sand || == tos_LoamySand || == tos_SandyLoam || == tos_SandyClayLoam
        //   clay : the same four with != and &&, i.e. the complement ("clay soils" in the comments)
        // so "clay" here means NOT-sandy -- it includes Loam, Silt, Peat and Water, not just tos_Clay.
        // Legacy numeric cond_values are still accepted so pre-existing files keep working.
        {"field_soil",     [this, node]() {
            const int soil = m_field->GetSoilType();
            const bool is_sandy = (soil == tos_Sand || soil == tos_LoamySand
                                || soil == tos_SandyLoam || soil == tos_SandyClayLoam);
            // Case-insensitive so the editor's display labels ("Sandy"/"Clay") work as well as
            // the codes it now writes ("sandy"/"clay"). This also rescues the pre-existing files,
            // where 49 of the 57 soil nodes carry the literal label "Clay".
            std::string v = node->condValue;
            std::transform(v.begin(), v.end(), v.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (v == "sandy") return is_sandy;
            if (v == "clay")  return !is_sandy;
            return std::to_string(soil) == node->condValue;
        }},
        {"field_history",  [this, node]() { return std::find(m_field->history.begin(), m_field->history.end(), node->condValue) != m_field->history.end(); }},
        // Stock farmer (livestock) vs arable. Some crops apply slurry on stock farms where an arable
        // farm would apply NPKS. Mirrors farm_intensity / farm_size above; cond_value is ignored
        // because the question is boolean.
        {"farm_stock",     [this]() { return m_farm->IsStockFarmer(); }},
        // Years since this stand was established, 0 in the establishment year. Only meaningful
        // for a permanent crop, which declares cycle_years; anything else always reads 0, so a
        // "crop_age == 0" branch in a rotational crop simply always takes the establishment side.
        {"crop_age", [this, node]() {
            try {
                return CompareWithOp(GetCropAge(m_field, m_cycle_years),
                                     std::stod(node->condValue), node->condOp);
            } catch (const std::exception&) {
                std::cout << "GenericCrop: crop_age needs a numeric cond_value, got '"
                          << node->condValue << "'.\n";
                return false;
            }
        }},
        // Vegetation height in cm, compared using the node's cond_op. The hardcoded crops test
        // height rather than biomass for their vegetation decisions -- see the grazing crops,
        // which compare GetVegHeight() against cfg_farm_cattle_grass_high / _low.
        {"field_vegheight", [this, node]() {
            try {
                return CompareWithOp(m_field->GetVegHeight(), std::stod(node->condValue), node->condOp);
            } catch (const std::exception&) {
                std::cout << "GenericCrop: field_vegheight needs a numeric cond_value, got '"
                          << node->condValue << "'.\n";
                return false;
            }
        }},
        // Is today on or before the given day of year? Every calendar_date node in the crop
        // configurations asks this same question ("Is today's DOY <= N?"), so one comparison serves.
        {"calendar_date",  [this, node]() { return g_date->DayInYear() <= std::stoi(node->condValue); }}
    };

    auto it = condCheck.find(node->condType);
    if (it != condCheck.end()) condition = it->second();
    else std::cout << "GenericCrop: condition type " << node->condType << " not recognized.\n";
    return condition;
}

bool GenericCrop::ExecuteCondNode(Node* node) {
    const bool condition = EvaluateCondition(node);

    // Assign YES/NO nodes
    std::string yes_id, no_id, yes_earliest, yes_latest, no_earliest, no_latest;
    int yes_code = -1, no_code = -1;
    for (int i = 0; i < node->nOutgoingArrows; i++) {
        if (node->next_labels[i] == "YES") {
            yes_id = node->next_ids[i];
            yes_code = node->next_codes[i];
            yes_earliest = node->next_earliest[i];
            yes_latest = node->next_latest[i];
        }
        else if (node->next_labels[i] == "NO") {
            no_id = node->next_ids[i];
            no_code = node->next_codes[i];
            no_earliest = node->next_earliest[i];
            no_latest = node->next_latest[i];
        }
    }

    // Branching
    const std::string& target_id = condition ? yes_id : no_id;
    int target_code = condition ? yes_code : no_code;
    const std::string& target_earliest = condition ? yes_earliest : no_earliest;
    const std::string& target_latest = condition ? yes_latest : no_latest;

    const long scheduled_dos = ScheduleFor(node, target_earliest, target_latest);

    if (m_field->GetMapIndex() == cfg_DebugGenericCropField.value())
        std::cout << "(cond branching) scheduling " << target_id << " for " << scheduled_dos << "\n";

    SimpleEvent(scheduled_dos, target_code, false);
    // Never report the crop as finished from here. Do() hands this value to the farm, where true
    // means "the crop is done, start the next one" -- so returning the condition ended the crop
    // at the first YES, handing the field over mid-season while the chosen branch was still
    // queued. A condition only picks a branch; only END finishes the crop.
    return false;
}

/**
\brief Which arrow of a probability node to follow, drawn by the arrows' percentages.

The draw and the running total are kept in double. They were float, and a draw within ~3e-8 of 1
rounded to exactly 1.0f, which no running total exceeds, so no arrow was followed and that field's
crop stopped for good -- seen as DK_MixedVeg stuck after its herbicide choice. If rounding in the
percentages still leaves the draw above the total, the last arrow is taken.
*/
int GenericCrop::DrawBranch(const Node* node) {
    // Keyed to this field and management step in G_RNG_MODE = 1; the old global draw in mode 0.
    const double r = m_farm->DrawUniform();
    double acc = 0.0;
    for (int i = 0; i < node->nOutgoingArrows; ++i) {
        std::string label = node->next_labels[i];
        if (!label.empty() && label.back() == '%') label.pop_back();
        acc += std::stod(label) / 100.0;
        if (r < acc) return i;
    }
    return node->nOutgoingArrows - 1;
}

bool GenericCrop::ExecuteProbNode(Node* node) {
    const int i = DrawBranch(node);
    if (i < 0) return false;
    const long scheduled_dos = ScheduleFor(node, node->next_earliest[i], node->next_latest[i]);

    if (m_field->GetMapIndex() == cfg_DebugGenericCropField.value())
        std::cout << "(prob branching) scheduling " << node->next_ids[i] << " for " << scheduled_dos << "\n";

    SimpleEvent(scheduled_dos, node->next_codes[i], false);
    return false;
}

// ============================================================================
// Debug Logging Implementation
// ============================================================================

void GenericCrop::DebugLog(const std::string& message) {
    if (m_debug_enabled) {
        std::cout << "[GenericCrop] " << message << std::endl;
    }
}

void GenericCrop::DebugLogOperation(const std::string& op_name, bool success, int deadline) {
    if (m_debug_enabled) {
        std::cout << "[GenericCrop] Operation: " << op_name
            << " | Deadline: " << deadline
            << " | Result: " << (success ? "SUCCESS" : "FAIL")
            << " | Date: " << g_date->Date()
            << std::endl;
    }
}

void GenericCrop::DebugLogSchedule(const std::string& event_name, int date) {
    if (m_debug_enabled) {
        std::cout << "[GenericCrop] Scheduled: " << event_name
            << " | Date: " << date
            << " | Current: " << g_date->Date()
            << std::endl;
    }
}
