// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
/**
 * \file run_setup_window.cpp
 * \brief Choose the run folder and configuration file when almass_imgui cannot find its configuration file.
 */

#include "run_setup_window.h"
#include "../BatchALMaSS/RunSetup.h"

#include "imgui.h"
#include "imgui_stdlib.h"

#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

RunSetupWindow::RunSetupWindow(const std::string& a_missingConfig)
    : m_missingConfig(a_missingConfig)
    , m_startFolder(RunSetup::CurrentFolder())
{
    EnterFolder(m_startFolder);
}

void RunSetupWindow::EnterFolder(const std::string& a_folder)
{
    std::error_code error;
    fs::path folder = fs::absolute(fs::path(a_folder), error);
    if (!error) folder = folder.lexically_normal();
    if (error || !fs::is_directory(folder, error)) {
        m_message = "Not a folder: " + a_folder;
        m_folderInput = m_folder;
        return;
    }
    std::string path = folder.string();
    // lexically_normal() leaves a trailing separator on some paths ("/a/b/"); drop it except for a root
    if (path.size() > 1 && (path.back() == '/' || path.back() == '\\') && folder.has_relative_path()) path.pop_back();
    m_folder = path;
    m_folderInput = path;
    m_subFolders = RunSetup::ListSubFolders(m_folder);
    m_configs = RunSetup::ListConfigFiles(m_folder);
    m_selected = -1;
    for (size_t i = 0; i < m_configs.size(); ++i)
        if (m_configs[i] == RunSetup::kDefaultConfigFile) m_selected = static_cast<int>(i);
    m_message.clear();
}

RunSetupWindow::Result RunSetupWindow::Draw()
{
    Result result = Result::Open;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Choose run folder", nullptr, flags);

    ImGui::Text("ALMaSS: choose the run folder and configuration file");
    ImGui::Separator();
    ImGui::TextWrapped("The configuration file \"%s\" was not found in %s.", m_missingConfig.c_str(), m_startFolder.c_str());
    ImGui::TextWrapped("Choose the run folder (the folder with the input files; the output files are written there "
                       "too) and a configuration file (.cfg) in it.");
    ImGui::Spacing();

    // Folder path: type a path and press Enter, or browse with the list below
    ImGui::AlignTextToFramePadding();
    ImGui::Text("Run folder:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() * 6.0f);
    if (ImGui::InputText("##folder", &m_folderInput, ImGuiInputTextFlags_EnterReturnsTrue)) EnterFolder(m_folderInput);
    ImGui::SameLine();
    if (ImGui::Button("Open")) EnterFolder(m_folderInput);
    ImGui::SameLine();
    if (ImGui::Button("Up")) EnterFolder(fs::path(m_folder).parent_path().string());
    if (!m_message.empty()) ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", m_message.c_str());

    // Two lists: sub-folders (click to open) and configuration files (click to select, double-click to start)
    const float listHeight = ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() * 2.5f;
    const float halfWidth = ImGui::GetContentRegionAvail().x * 0.5f - ImGui::GetStyle().ItemSpacing.x * 0.5f;
    std::string openFolder;

    ImGui::BeginChild("folders", ImVec2(halfWidth, listHeight), ImGuiChildFlags_Borders);
    ImGui::TextDisabled("Folders");
    for (const std::string& name : m_subFolders) {
        if (ImGui::Selectable((name + "/").c_str())) openFolder = (fs::path(m_folder) / name).string();
    }
    if (m_subFolders.empty()) ImGui::TextDisabled("(no sub-folders)");
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("configs", ImVec2(0.0f, listHeight), ImGuiChildFlags_Borders);
    ImGui::TextDisabled("Configuration files (.cfg)");
    bool startNow = false;
    for (size_t i = 0; i < m_configs.size(); ++i) {
        if (ImGui::Selectable(m_configs[i].c_str(), m_selected == static_cast<int>(i), ImGuiSelectableFlags_AllowDoubleClick)) {
            m_selected = static_cast<int>(i);
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) startNow = true;
        }
    }
    if (m_configs.empty()) ImGui::TextDisabled("(no .cfg files in this folder)");
    ImGui::EndChild();

    if (!openFolder.empty()) EnterFolder(openFolder);

    // Start / Quit
    const bool haveConfig = m_selected >= 0 && m_selected < static_cast<int>(m_configs.size());
    if (haveConfig) ImGui::Text("Configuration: %s", m_configs[m_selected].c_str());
    else ImGui::TextDisabled("Select a configuration file.");
    ImGui::BeginDisabled(!haveConfig);
    if (ImGui::Button("Start", ImVec2(ImGui::GetFrameHeight() * 5.0f, 0.0f))) startNow = true;
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Quit", ImVec2(ImGui::GetFrameHeight() * 5.0f, 0.0f))) result = Result::Quit;

    if (startNow && haveConfig) {
        std::string error;
        if (RunSetup::ChangeRunFolder(m_folder, error)) {
            m_configFile = m_configs[m_selected];
            result = Result::Start;
        }
        else {
            m_message = error;
        }
    }

    ImGui::End();
    return result;
}
