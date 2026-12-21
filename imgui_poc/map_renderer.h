// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// Proof-of-concept: Map rendering component
// This file replaces qt/habitatmap.h

#ifndef MAP_RENDERER_H
#define MAP_RENDERER_H

#include <memory>
#include <vector>
#include <string>  // For std::string
#include <stdint.h>

class Landscape;

// Color palette structure (same as Qt version)
struct ColorPalette
{
    ColorPalette();
    std::vector<uint8_t> red;
    std::vector<uint8_t> green;
    std::vector<uint8_t> blue;
};

class MapRenderer
{
public:
    MapRenderer();
    ~MapRenderer();

    // Main rendering function
    void render(Landscape* landscape, int view_type, uint8_t* external_buffer = nullptr);

    // Map manipulation
    void setLandscape(Landscape* l) { m_ALandscape = l; }
    void setDisplaySize(int width, int height);  // Set the display/render resolution
    void setScale(int width, int height);
    void setSimExtent(int width, int height);   // Set the simulation dimensions
    void zoomIn(int x, int y);
    void zoomOut(int x, int y);
    void changeZoom(int x, int y);

    // Drawing functions
    void drawLandscape();
    void drawAnimals();
    void spot(int color_ref, int x, int y);
    void block(int color_ref, int x, int y);
    void smallBlock(int color_ref, int x, int y);
    void tinySpot(int color_ref, int x, int y);
    void smallSpot(int color_ref, int x, int y);

    // Map queries
    void getMapInfo(const int x, const int y, char* info_buffer, size_t buffer_size);
    void getAnimalInfo(const int x, const int y, char* info_buffer, size_t buffer_size);
    void convertForZoom(int& d_x, int& d_y, int s_x, int s_y);

    // Export
    void saveMapImage(const std::string& filename);  // Requires std::string

    // Accessors
    unsigned mapSize() const { return m_mapSize; }
    uint8_t* imageData() { return m_imageData; }
    int currentView() const { return m_currentView; }

private:
    // Map data
    unsigned m_mapSize;
    Landscape* m_ALandscape;
    uint8_t* m_imageData;  // RGB image data

    // Display dimensions (the rendered image size)
    int m_DisplayW, m_DisplayH;

    // Zoom and view state
    bool m_trackOn;
    float m_scalingW, m_scalingH;
    int m_TLx, m_TLy;      // Top-left corner
    int m_BRx, m_BRy;      // Bottom-right corner
    int m_Width, m_Height;
    int m_Zoom;
    int m_SimW, m_SimH;    // Simulation dimensions
    double m_degrees;

    // Color palette
    ColorPalette m_colors;
    int m_colorArray[3][12];

    // Current view mode
    int m_currentView;

    // Texture for rendering (OpenGL on Linux, DirectX on Windows)
    uintptr_t m_texture_id;  // Changed from unsigned int to uintptr_t for 64-bit pointer storage
    bool m_texture_created;

#ifdef _WIN32
    // DirectX 11 texture resources (Windows only)
    void* m_d3d_texture;        // ID3D11Texture2D* (void* to avoid including d3d11.h in header)
    void* m_d3d_srv;            // ID3D11ShaderResourceView*
    uint8_t* m_rgbaBuffer;      // Persistent RGBA buffer for texture updates
    size_t m_rgbaBufferSize;    // Size of RGBA buffer
#endif

    // Helper methods
    void updateTexture();
    void updateTextureFromBuffer(uint8_t* buffer);
    void createTexture();
    void deleteTexture();
    void setPixel(int x, int y, uint8_t r, uint8_t g, uint8_t b);
    void getPixel(int x, int y, uint8_t& r, uint8_t& g, uint8_t& b);
};

#endif // MAP_RENDERER_H
