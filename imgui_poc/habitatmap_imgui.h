// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// ImGui-compatible HabitatMap wrapper
// This provides QString/QImage stubs for non-Qt builds

#ifndef HABITATMAP_IMGUI_H
#define HABITATMAP_IMGUI_H

#include <string>
#include <cstring>
#include <cstdint>
#include <vector>

// Define uchar for non-Qt builds
typedef unsigned char uchar;

// Minimal QString compatibility for non-Qt builds
class QString {
    std::string str;
public:
    QString() = default;
    QString(const char* s) : str(s ? s : "") {}
    QString(const std::string& s) : str(s) {}

    static QString fromStdString(const std::string& s) { return QString(s); }

    QString& operator+=(const QString& other) { str += other.str; return *this; }
    QString& operator+=(const char* s) { if(s) str += s; return *this; }
    QString& operator+=(const std::string& s) { str += s; return *this; }
    QString operator+(const QString& other) const { QString result = *this; result += other; return result; }
    QString operator+(const char* s) const { QString result = *this; result += s; return result; }

    std::string toStdString() const { return str; }
    const char* c_str() const { return str.c_str(); }
    std::string toStdStr() const { return str; }
};

// Minimal QImage stub for compatibility
class QImage {
public:
    enum Format { Format_RGB888 };
    unsigned char* m_data;
    int m_width, m_height;

    QImage(unsigned char* data, int w, int h, Format fmt)
        : m_data(data), m_width(w), m_height(h) {}

    bool save(const QString& filename, const char* format = nullptr, int quality = -1);
};

// Forward declarations for habitatmap
class Landscape;
class ALMaSSWindow;
class SubPopulation_Population_Manager;

enum LandscapeMapView : int
{
    MapViewLandscapeHabitats = 0,
    MapViewVegetationType,
    MapViewVegetationBiomass,
    MapViewFarmOwnership,
    MapViewPesticideLoad,
    MapViewSoilType,
    MapViewPollen,
    MapViewNectar,
    MapViewAphids,
    MapViewInsectBiomass,
    MapViewCount
};

struct palette
{
    palette();
    std::vector<uchar> red;
    std::vector<uchar> green;
    std::vector<uchar> blue;
};

// HabitatMap class definition (modified from qt/habitatmap.h for ImGui)
class HabitatMap
{
protected:
    unsigned MAPSIZE1;
    Landscape* m_ALandscape;
    uchar* m_idata;
    bool m_TrackOn;
    float m_scalingW, m_scalingH;
    int m_TLx, m_TLy, m_BRx, m_BRy, m_Width, m_Height, m_Zoom;
    int m_SimW;
    int m_SimH;
    double m_ddegs;
    palette colours;
    bool m_resourceScaleLocked = false;
    double m_resourceScaleMax[2] = { 0.0, 0.0 };
    bool m_resourceScalePrepared[2] = { false, false };
    long m_resourceScaleDay[2] = { -1, -1 };
    int m_resourceScaleTLx[2] = { -1, -1 };
    int m_resourceScaleTLy[2] = { -1, -1 };
    int m_resourceScaleWidth[2] = { -1, -1 };
    int m_resourceScaleHeight[2] = { -1, -1 };
    /** \brief What TintByGrid's cached tint was computed for: it is reused until one of these changes. */
    struct GridTintKey {
        const void* grid = nullptr;
        long date = -1;
        int TLx = 0, TLy = 0;
        float scalingW = 0.0f, scalingH = 0.0f;
        unsigned size = 0;
        unsigned stages = 0;
        bool operator==(const GridTintKey& o) const {
            return grid == o.grid && date == o.date && TLx == o.TLx && TLy == o.TLy && scalingW == o.scalingW
                && scalingH == o.scalingH && size == o.size && stages == o.stages;
        }
    };
    GridTintKey m_gridTintKey;
    double m_gridTintMax = 0.0;
    std::vector<double> m_gridValues;    ///< Work space: animals in the grid cell under each display pixel
    std::vector<double> m_gridPositive;  ///< Work space for the percentile
    std::vector<uchar> m_gridTint;       ///< Cached tint colour of each display pixel (RGB)
    std::vector<uchar> m_gridTinted;     ///< Cached: 1 where the pixel's cell holds animals, 0 where it keeps the layer

    int ResourceScaleIndex() const;
    /** \brief Reads the grid and fills TintByGrid's cache: the tint colour of each display pixel and its scale. */
    void ComputeGridTint(const SubPopulation_Population_Manager& a_grid, const bool* a_stageShown, int a_noStages);

public:
    HabitatMap(int SIZE);
    HabitatMap();
    ~HabitatMap();
    std::string getMapText(const int x, const int y);      // Changed from QString to std::string
    std::string getAnimalText(const int x, const int y);   // Changed from QString to std::string

    void DrawLandscape();
    void ChangeZoom( int X, int Y );
    void SetScale( int Width, int Height );
    void SetSimExtent( int Width, int Height );
    void SetUpMapImage();
    void SaveMapImage(const std::string& a_name);
    void SetLandscape(Landscape* l) { m_ALandscape = l; InvalidateResourceScale(); m_gridTintKey = GridTintKey(); }
    void PrepareResourceScale();
    void InvalidateResourceScale();
    void RecalculateResourceScale();
    void SetResourceScaleLocked(bool locked);
    bool IsResourceScaleLocked() const { return m_resourceScaleLocked; }
    double ResourceScaleMaximum() const;
    static void ResourceColour(double value, double upper, uchar& red, uchar& green, uchar& blue);
    /** \brief Tints the drawn layer by the animals of a sub-population grid (Collembola, aphids).
        Each display pixel takes the grid cell under it, coloured on a log scale up to the 99th percentile of the
        visible cells and blended half and half with the layer, so that the layer stays visible. Cells without
        animals keep the layer's colour. Only the life stages flagged in a_stageShown are counted. The tint is
        cached and read from the grid again only when the date, the visible area or the stages shown change, so
        a paused map redraws quickly; call it after the layer has been drawn. */
    void TintByGrid(const SubPopulation_Population_Manager& a_grid, const bool* a_stageShown, int a_noStages);
    /** \brief The top of TintByGrid's colour scale (animals per grid cell) when it last drew. */
    double GridTintMaximum() const { return m_gridTintMax; }
    void ZoomIn( int X, int Y);
    void ZoomOut( int X, int Y);
    unsigned mapSize() {return MAPSIZE1;}
    uchar* imageData() { return &m_idata[0]; }
    void Spot(int cref, int x, int y);
    void AnimalSpot(int cref, int x, int y, int radius);
    void Block(int cref, int x, int y);
    void SmallBlock(int cref, int x, int y);
    void TinySpot(int cref, int x, int y);
    void SmallSpot(int cref, int x, int y);
    int currentView;
    void ConvertForZoom(int &d_x, int &d_y, int s_x, int s_y);
    ALMaSSWindow* m_mainWindow;  // Changed from MainWindow* to ALMaSSWindow* for ImGui
};

#endif // HABITATMAP_IMGUI_H
