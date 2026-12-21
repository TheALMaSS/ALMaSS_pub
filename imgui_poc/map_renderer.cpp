// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// Proof-of-concept: Map rendering implementation
// This file replaces qt/habitatmap.cpp

#include "map_renderer.h"

// Forward declaration only - avoids needing ALMaSS global initialization
// For full implementation, this would be replaced with actual Landscape.h include
class Landscape;

#include <stdio.h>
#include <string>
#include <string.h>
#include <algorithm>
#include <cstdint>  // For intptr_t on Windows
#include <new>      // For std::bad_alloc

// For image export
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "lib/stb/stb_image_write.h"

// For texture rendering - platform-specific
// Note: On Windows, we use DirectX 11, so OpenGL texture functions won't work
// We'll use ImGui's built-in texture handling instead
#if !defined(_WIN32) && !defined(_WIN64)
    // OpenGL headers for non-Windows platforms
    #if defined(__APPLE__)
        #include <OpenGL/gl.h>
    #else
        #include <GL/gl.h>
    #endif
#else
    // On Windows with DirectX 11, we use ImGui's texture system
    #include "d3d_helpers.h"
#endif

#include "imgui.h"

ColorPalette::ColorPalette()
{
    // Initialize with some default colors
    red.resize(256);
    green.resize(256);
    blue.resize(256);

    // Create a simple gradient as example
    for (int i = 0; i < 256; i++) {
        red[i] = i;
        green[i] = 255 - i;
        blue[i] = 128;
    }
}

MapRenderer::MapRenderer()
    : m_mapSize(10000)  // Default size, will be set by landscape
    , m_ALandscape(nullptr)
    , m_imageData(nullptr)
    , m_DisplayW(948)     // Default display size (same as Qt)
    , m_DisplayH(948)
    , m_trackOn(false)
    , m_scalingW(1.0f)
    , m_scalingH(1.0f)
    , m_TLx(0)
    , m_TLy(0)
    , m_BRx(0)
    , m_BRy(0)
    , m_Width(800)
    , m_Height(600)
    , m_Zoom(1)
    , m_SimW(10000)
    , m_SimH(10000)
    , m_degrees(0.0)
    , m_currentView(0)
    , m_texture_id(0)
    , m_texture_created(false)
#ifdef _WIN32
    , m_d3d_texture(nullptr)
    , m_d3d_srv(nullptr)
    , m_rgbaBuffer(nullptr)
    , m_rgbaBufferSize(0)
#endif
{
    // Allocate image buffer (RGB format) - size based on display resolution
    size_t buffer_size = (size_t)m_DisplayW * m_DisplayH * 3;
    m_imageData = new uint8_t[buffer_size];
    memset(m_imageData, 0, buffer_size);

    // Initialize color array (same as Qt version)
    m_colorArray[0][0] = 255; m_colorArray[1][0] = 0;   m_colorArray[2][0] = 0;
    m_colorArray[0][1] = 0;   m_colorArray[1][1] = 255; m_colorArray[2][1] = 0;
    m_colorArray[0][2] = 0;   m_colorArray[1][2] = 0;   m_colorArray[2][2] = 255;
    m_colorArray[0][3] = 128; m_colorArray[1][3] = 128; m_colorArray[2][3] = 128;
    m_colorArray[0][4] = 255; m_colorArray[1][4] = 255; m_colorArray[2][4] = 0;
    m_colorArray[0][5] = 0;   m_colorArray[1][5] = 255; m_colorArray[2][5] = 255;
    m_colorArray[0][6] = 255; m_colorArray[1][6] = 0;   m_colorArray[2][6] = 255;
    m_colorArray[0][7] = 255; m_colorArray[1][7] = 128; m_colorArray[2][7] = 128;
    m_colorArray[0][8] = 128; m_colorArray[1][8] = 255; m_colorArray[2][8] = 128;
    m_colorArray[0][9] = 128; m_colorArray[1][9] = 128; m_colorArray[2][9] = 255;
    m_colorArray[0][10] = 255; m_colorArray[1][10] = 255; m_colorArray[2][10] = 255;
    m_colorArray[0][11] = 64;  m_colorArray[1][11] = 64;  m_colorArray[2][11] = 64;
}

MapRenderer::~MapRenderer()
{
    if (m_imageData) {
        delete[] m_imageData;
        m_imageData = nullptr;
    }

#ifdef _WIN32
    if (m_rgbaBuffer) {
        delete[] m_rgbaBuffer;
        m_rgbaBuffer = nullptr;
    }
#endif

    if (m_texture_created) {
        deleteTexture();
    }
}

void MapRenderer::render(Landscape* landscape, int view_type, uint8_t* external_buffer)
{
    if (!landscape) {
        return;
    }

    m_ALandscape = landscape;
    m_currentView = view_type;

    // If external buffer provided (from HabitatMap), use it instead of drawing ourselves
    uint8_t* render_buffer = external_buffer ? external_buffer : m_imageData;

    // Validate buffer before proceeding
    if (!render_buffer) {
        return;
    }

    // If no external buffer, draw the landscape into our image buffer
    if (!external_buffer) {
        drawLandscape();
    }

    // Create/update texture if needed
    if (!m_texture_created) {
        createTexture();
        // If texture creation failed, don't try to render
        if (!m_texture_created) {
            return;
        }
    }
    updateTextureFromBuffer(render_buffer);

    // Don't try to render if texture ID is invalid
    if (m_texture_id == 0) {
        return;
    }

    // Render using ImGui with fixed aspect ratio
    ImVec2 available_size = ImGui::GetContentRegionAvail();
    if (available_size.x <= 0 || available_size.y <= 0) return;

    // Calculate aspect ratio based on simulation dimensions
    float sim_aspect = (float)m_SimW / (float)m_SimH;
    float avail_aspect = available_size.x / available_size.y;

    ImVec2 display_size;
    if (avail_aspect > sim_aspect) {
        // Available space is wider - constrain by height
        display_size.y = available_size.y;
        display_size.x = display_size.y * sim_aspect;
    } else {
        // Available space is taller - constrain by width
        display_size.x = available_size.x;
        display_size.y = display_size.x / sim_aspect;
    }

    // Center the image in the available space
    ImVec2 cursor_pos = ImGui::GetCursorPos();
    ImVec2 offset;
    offset.x = (available_size.x - display_size.x) * 0.5f;
    offset.y = (available_size.y - display_size.y) * 0.5f;
    ImGui::SetCursorPos(ImVec2(cursor_pos.x + offset.x, cursor_pos.y + offset.y));

    // Display the map as an image
    ImGui::Image(
        (void*)(intptr_t)m_texture_id,
        display_size,
        ImVec2(0, 0),
        ImVec2(1, 1)
    );

    // HabitatMap owns coordinates and interactions when it supplies the image.
    // In particular, do not open a competing right-click popup on that map.
    if (external_buffer) return;

    // Handle mouse interaction
    if (ImGui::IsItemHovered()) {
        // Zoom with mouse wheel
        float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0) {
            ImVec2 mouse_pos = ImGui::GetMousePos();
            ImVec2 image_pos = ImGui::GetItemRectMin();
            int x = (int)(mouse_pos.x - image_pos.x);
            int y = (int)(mouse_pos.y - image_pos.y);

            if (wheel > 0) {
                zoomIn(x, y);
            } else {
                zoomOut(x, y);
            }
        }

        // Pan with middle mouse button
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
            ImVec2 delta = ImGui::GetMouseDragDelta(ImGuiMouseButton_Middle);
            // Implement panning
            ImGui::ResetMouseDragDelta(ImGuiMouseButton_Middle);
        }
    }

    // Display info overlay
    if (ImGui::BeginPopupContextItem("map_context")) {
        ImGui::Text("Right-click for options");
        if (ImGui::MenuItem("Reset Zoom")) {
            m_Zoom = 1;
            m_TLx = 0;
            m_TLy = 0;
            m_BRx = m_SimW;
            m_BRy = m_SimH;
        }
        if (ImGui::MenuItem("Export Image...")) {
            saveMapImage(std::string("map_export.png"));
        }
        ImGui::EndPopup();
    }
}

void MapRenderer::drawLandscape()
{
    if (!m_ALandscape) {
        return;
    }

    // This is where the actual landscape drawing would happen
    // Similar logic to the Qt version in habitatmap.cpp

    /*
    // Example: Draw based on view type
    switch (m_currentView) {
        case 0: // Map view
            // Draw basic map
            break;
        case 1: // Vegetation type
            // Draw vegetation
            break;
        case 2: // Biomass
            // Draw biomass values
            break;
        // ... other views
    }

    // Pseudo-code for drawing landscape:
    for (int y = m_TLy; y < m_BRy; y++) {
        for (int x = m_TLx; x < m_BRx; x++) {
            // Get landscape data at this coordinate
            // int polyref = m_ALandscape->SupplyPolyRef(x, y);
            // TTypesOfLandscapeElement element_type = m_ALandscape->SupplyElementType(x, y);

            // Map to color based on view type
            uint8_t r, g, b;
            // ... determine color based on element_type and m_currentView

            // Set pixel in image
            setPixel(x - m_TLx, y - m_TLy, r, g, b);
        }
    }
    */
}

void MapRenderer::drawAnimals()
{
    // Draw animal positions on the map
    // This would query the population manager for animal positions
}

void MapRenderer::spot(int color_ref, int x, int y)
{
    // Draw a 3x3 spot at the given location
    if (color_ref < 0 || color_ref >= 12) return;

    uint8_t r = m_colorArray[0][color_ref];
    uint8_t g = m_colorArray[1][color_ref];
    uint8_t b = m_colorArray[2][color_ref];

    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            setPixel(x + dx, y + dy, r, g, b);
        }
    }
}

void MapRenderer::block(int color_ref, int x, int y)
{
    // Draw a larger block
    if (color_ref < 0 || color_ref >= 12) return;

    uint8_t r = m_colorArray[0][color_ref];
    uint8_t g = m_colorArray[1][color_ref];
    uint8_t b = m_colorArray[2][color_ref];

    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            setPixel(x + dx, y + dy, r, g, b);
        }
    }
}

void MapRenderer::smallBlock(int color_ref, int x, int y)
{
    spot(color_ref, x, y);
}

void MapRenderer::tinySpot(int color_ref, int x, int y)
{
    if (color_ref < 0 || color_ref >= 12) return;
    setPixel(x, y, m_colorArray[0][color_ref], m_colorArray[1][color_ref], m_colorArray[2][color_ref]);
}

void MapRenderer::smallSpot(int color_ref, int x, int y)
{
    spot(color_ref, x, y);
}

void MapRenderer::setScale(int width, int height)
{
    m_Width = width;
    m_Height = height;
    m_scalingW = (float)width / m_SimW;
    m_scalingH = (float)height / m_SimH;
}

void MapRenderer::setDisplaySize(int width, int height)
{
    // Update display size and reallocate buffer if changed
    if (m_DisplayW != width || m_DisplayH != height) {
        m_DisplayW = width;
        m_DisplayH = height;

        // Reallocate image buffer based on display size
        if (m_imageData) {
            delete[] m_imageData;
        }

        size_t buffer_size = (size_t)m_DisplayW * m_DisplayH * 3;
        m_imageData = new uint8_t[buffer_size];
        memset(m_imageData, 0, buffer_size);

        // Update scaling factors
        if (m_SimW > 0 && m_SimH > 0) {
            m_scalingW = (float)(m_BRx - m_TLx) / m_DisplayW;
            m_scalingH = (float)(m_BRy - m_TLy) / m_DisplayH;
        }

        // Mark texture for recreation
        if (m_texture_created) {
            deleteTexture();
            m_texture_created = false;
        }
    }
}

void MapRenderer::setSimExtent(int width, int height)
{
    // Set simulation dimensions (doesn't affect buffer size)
    m_SimW = width;
    m_SimH = height;
    m_BRx = width;
    m_BRy = height;

    // Update scaling factors
    if (m_DisplayW > 0 && m_DisplayH > 0) {
        m_scalingW = (float)width / m_DisplayW;
        m_scalingH = (float)height / m_DisplayH;
    }
}

void MapRenderer::zoomIn(int x, int y)
{
    m_Zoom *= 2;
    changeZoom(x, y);
}

void MapRenderer::zoomOut(int x, int y)
{
    m_Zoom = (std::max)(1, m_Zoom / 2);
    changeZoom(x, y);
}

void MapRenderer::changeZoom(int x, int y)
{
    // Recalculate visible area based on zoom level
    int view_width = m_SimW / m_Zoom;
    int view_height = m_SimH / m_Zoom;

    m_TLx = (std::max)(0, x - view_width / 2);
    m_TLy = (std::max)(0, y - view_height / 2);
    m_BRx = (std::min)(m_SimW, m_TLx + view_width);
    m_BRy = (std::min)(m_SimH, m_TLy + view_height);
}

void MapRenderer::convertForZoom(int& d_x, int& d_y, int s_x, int s_y)
{
    // Convert screen coordinates to map coordinates considering zoom
    d_x = m_TLx + (s_x * (m_BRx - m_TLx)) / m_Width;
    d_y = m_TLy + (s_y * (m_BRy - m_TLy)) / m_Height;
}

void MapRenderer::getMapInfo(const int x, const int y, char* info_buffer, size_t buffer_size)
{
    if (!m_ALandscape || !info_buffer) {
        return;
    }

    // Query landscape for information at this coordinate
    // Similar to Qt version's getMapText()
    snprintf(info_buffer, buffer_size, "Map coord: (%d, %d)", x, y);
}

void MapRenderer::getAnimalInfo(const int x, const int y, char* info_buffer, size_t buffer_size)
{
    if (!info_buffer) {
        return;
    }

    // Query for animals at this location
    snprintf(info_buffer, buffer_size, "No animals at (%d, %d)", x, y);
}

void MapRenderer::saveMapImage(const std::string& filename_str)
{
    // Use stb_image_write to save as PNG
    // Much lighter weight than Qt's QImage::save()

    int width = m_BRx - m_TLx;
    int height = m_BRy - m_TLy;

    // stbi_write_png expects RGB or RGBA data
    stbi_write_png(
        filename_str.c_str(),
        width,
        height,
        3,  // 3 channels (RGB)
        m_imageData,
        width * 3  // stride
    );
}

void MapRenderer::setPixel(int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    if (!m_imageData || x < 0 || y < 0 || x >= m_DisplayW || y >= m_DisplayH) {
        return;
    }

    size_t index = ((size_t)y * m_DisplayW + x) * 3;
    size_t buffer_size = (size_t)m_DisplayW * m_DisplayH * 3;

    if (index + 2 < buffer_size) {
        m_imageData[index + 0] = r;
        m_imageData[index + 1] = g;
        m_imageData[index + 2] = b;
    }
}

void MapRenderer::getPixel(int x, int y, uint8_t& r, uint8_t& g, uint8_t& b)
{
    if (!m_imageData || x < 0 || y < 0 || x >= m_DisplayW || y >= m_DisplayH) {
        r = g = b = 0;
        return;
    }

    size_t index = ((size_t)y * m_DisplayW + x) * 3;
    size_t buffer_size = (size_t)m_DisplayW * m_DisplayH * 3;

    if (index + 2 < buffer_size) {
        r = m_imageData[index + 0];
        g = m_imageData[index + 1];
        b = m_imageData[index + 2];
    } else {
        r = g = b = 0;
    }
}

void MapRenderer::createTexture()
{
#if !defined(_WIN32) && !defined(_WIN64)
    // Create OpenGL texture (non-Windows platforms)
    GLuint texture_id = 0;
    glGenTextures(1, &texture_id);
    m_texture_id = texture_id;  // Store in uintptr_t member
    glBindTexture(GL_TEXTURE_2D, (GLuint)m_texture_id);

    // Setup filtering parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    m_texture_created = true;
#else
    // Windows DirectX 11 texture creation
    ID3D11Device* device = GetD3D11Device();
    ID3D11DeviceContext* context = GetD3D11DeviceContext();

    if (!device || !context) {
        m_texture_created = false;
        return;
    }

    // Create a default texture for GPU rendering (not directly CPU-writable)
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = m_DisplayW;
    desc.Height = m_DisplayH;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;  // RGBA format
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;           // Default for GPU access
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;                     // No CPU access on main texture
    desc.MiscFlags = 0;

    ID3D11Texture2D* texture = nullptr;
    HRESULT hr = device->CreateTexture2D(&desc, nullptr, &texture);
    if (FAILED(hr)) {
        m_texture_created = false;
        return;
    }

    // Create shader resource view for the texture
    D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
    srv_desc.Format = desc.Format;
    srv_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srv_desc.Texture2D.MipLevels = 1;
    srv_desc.Texture2D.MostDetailedMip = 0;

    ID3D11ShaderResourceView* srv = nullptr;
    hr = device->CreateShaderResourceView(texture, &srv_desc, &srv);
    if (FAILED(hr)) {
        texture->Release();
        m_texture_created = false;
        return;
    }

    // Store the texture and SRV
    m_d3d_texture = texture;
    m_d3d_srv = srv;
    m_texture_id = (uintptr_t)srv;  // Store full 64-bit pointer
    m_texture_created = true;
#endif
}

void MapRenderer::updateTexture()
{
    updateTextureFromBuffer(m_imageData);
}

void MapRenderer::updateTextureFromBuffer(uint8_t* buffer)
{
    if (!m_texture_created) {
        return;
    }

    if (!buffer) {
        return;
    }

#if !defined(_WIN32) && !defined(_WIN64)
    // Upload image data to GPU (using display dimensions) - OpenGL version
    glBindTexture(GL_TEXTURE_2D, (GLuint)m_texture_id);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGB,
        m_DisplayW,
        m_DisplayH,
        0,
        GL_RGB,
        GL_UNSIGNED_BYTE,
        buffer
    );
#else
    // Windows DirectX 11 texture update using UpdateSubresource
    ID3D11DeviceContext* context = GetD3D11DeviceContext();
    ID3D11Texture2D* texture = (ID3D11Texture2D*)m_d3d_texture;

    if (!context || !texture || m_DisplayW <= 0 || m_DisplayH <= 0) {
        return;
    }

    // Convert RGB to RGBA format
    // Use a persistent buffer to avoid allocation/deallocation every frame
    size_t rgba_size = (size_t)m_DisplayW * m_DisplayH * 4;

    // Allocate RGBA buffer if needed
    if (!m_rgbaBuffer || m_rgbaBufferSize != rgba_size) {
        if (m_rgbaBuffer) {
            delete[] m_rgbaBuffer;
        }

        try {
            m_rgbaBuffer = new uint8_t[rgba_size];
            m_rgbaBufferSize = rgba_size;
        } catch (const std::bad_alloc&) {
            m_rgbaBuffer = nullptr;
            m_rgbaBufferSize = 0;
            return;
        }

        if (!m_rgbaBuffer) {
            return;
        }
    }

    uint8_t* rgba_buffer = m_rgbaBuffer;

    // Convert RGB to RGBA
    size_t src_pitch = (size_t)m_DisplayW * 3;  // RGB
    for (int y = 0; y < m_DisplayH; y++) {
        uint8_t* src_row = buffer + y * src_pitch;
        uint8_t* dst_row = rgba_buffer + y * m_DisplayW * 4;

        for (int x = 0; x < m_DisplayW; x++) {
            dst_row[x * 4 + 0] = src_row[x * 3 + 0];  // R
            dst_row[x * 4 + 1] = src_row[x * 3 + 1];  // G
            dst_row[x * 4 + 2] = src_row[x * 3 + 2];  // B
            dst_row[x * 4 + 3] = 255;                  // A (fully opaque)
        }
    }

    // Update the texture using UpdateSubresource (thread-safe, no Map/Unmap needed)
    context->UpdateSubresource(
        texture,                    // destination texture
        0,                          // subresource index
        nullptr,                    // destination box (nullptr = whole texture)
        rgba_buffer,               // source data
        (UINT)(m_DisplayW * 4),    // source row pitch (bytes per row) - cast to UINT
        0                           // source depth pitch (not used for 2D textures)
    );
#endif
}

void MapRenderer::deleteTexture()
{
    if (m_texture_created) {
#if !defined(_WIN32) && !defined(_WIN64)
        GLuint texture_id = (GLuint)m_texture_id;
        glDeleteTextures(1, &texture_id);
#else
        // Release DirectX resources
        if (m_d3d_srv) {
            ((ID3D11ShaderResourceView*)m_d3d_srv)->Release();
            m_d3d_srv = nullptr;
        }
        if (m_d3d_texture) {
            ((ID3D11Texture2D*)m_d3d_texture)->Release();
            m_d3d_texture = nullptr;
        }
#endif
        m_texture_created = false;
        m_texture_id = 0;
    }
}
