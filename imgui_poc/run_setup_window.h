// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#pragma once
/**
 * \file run_setup_window.h
 * \brief The window almass_imgui shows when its configuration file is not found: the user chooses the run folder
 * (the folder with the input files) and a configuration file (.cfg) in it. Plain ImGui and std::filesystem, so it
 * works the same on Windows, Linux and macOS.
 */

#include <string>
#include <vector>

class RunSetupWindow
{
public:
    enum class Result { Open, Start, Quit };

    /** \param a_missingConfig the configuration file that was not found (shown in the explanation) */
    explicit RunSetupWindow(const std::string& a_missingConfig);

    /** \brief Draws the window for this frame. On Start the run folder is already the current folder. */
    Result Draw();

    /** \brief The chosen configuration file, relative to the run folder (valid after Start). */
    const std::string& ConfigFile() const { return m_configFile; }

private:
    void EnterFolder(const std::string& a_folder);

    std::string m_missingConfig;
    std::string m_startFolder;
    std::string m_folder;        ///< the folder being shown (absolute path)
    std::string m_folderInput;   ///< the editable path box
    std::vector<std::string> m_subFolders;
    std::vector<std::string> m_configs;
    int m_selected = -1;
    std::string m_configFile;
    std::string m_message;
};
