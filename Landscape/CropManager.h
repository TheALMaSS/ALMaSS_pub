// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#ifndef CROP_MANAGER_H
#define CROP_MANAGER_H

#include <string>
#include <map>
#include "../lib/nlohmann/json.hpp"

using json = nlohmann::json;
using FarmFunc = std::function<bool(Farm*, LE*, double, int)>;
/** \brief A farm function that also takes an author-supplied value from the crop plan -- the
 * grazing end date, the irrigation amount. Kept separate from FarmFunc so the 140-odd ordinary
 * operations need no change. */
using FarmFuncArg = std::function<bool(Farm*, LE*, double, int, int)>;
/** \brief A grazing function: as FarmFuncArg, plus whether the sward is tall enough to be worth
 * grazing. The last argument is the "grass ready" latch GenericCrop maintains per field. */
using FarmFuncGraze = std::function<bool(Farm*, LE*, double, int, int, bool)>;

class CropManager {
public:
    /** \brief Whether an operation (by its editor name) sows the crop -- where seed coating goes. */
    static bool IsSowingOperation(const std::string& a_name);
    /** \brief Whether an operation (by its editor name) harvests the crop -- where a patchy crop stops being patchy. */
    static bool IsHarvestOperation(const std::string& a_name);
public:
    CropManager();
    bool LoadCropConfig(const std::string& crop_name, const std::string& json_file);
    map<std::string, json> m_crop_configs;
    std::map<std::string, FarmFunc> m_farmFuncs;
    /** \brief Operations that accept an "op_value" from the crop plan. Consulted first: an entry
     * here is used when the node supplies a value, otherwise the m_farmFuncs entry applies its
     * own default, so plans written without op_value are unaffected. */
    std::map<std::string, FarmFuncArg> m_farmFuncsWithArg;
    /** \brief Grazing operations, which additionally need to be told whether the sward is worth
     * eating. GenericCrop keeps that latch per field and passes it in; the value the crop plan
     * supplies, where there is one, is still the last day of year the animals may stay out. */
    std::map<std::string, FarmFuncGraze> m_farmFuncsGrazing;

private:
    void initFarmFuncs();
};

#endif // CROP_MANAGER_H