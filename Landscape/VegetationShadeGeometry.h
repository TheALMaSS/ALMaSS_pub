// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#ifndef VEGETATION_SHADE_GEOMETRY_H
#define VEGETATION_SHADE_GEOMETRY_H

#include <algorithm>
#include <cmath>
#include <vector>

namespace vegetation_shade {
// Squared Euclidean distance transform. The lower envelope of parabolas makes
// each row/column linear in length, independent of the configured shade range.
inline void DistanceLine(const std::vector<double>& f, std::vector<double>& d) {
    const int n = static_cast<int>(f.size());
    std::vector<int> sites(n);
    std::vector<double> cuts(n + 1);
    int k = -1;
    for (int q = 0; q < n; ++q) {
        if (f[q] >= 1e20) continue;
        double cut = -1e30;
        while (k >= 0) {
            const int p = sites[k];
            cut = ((f[q] + double(q)*q) - (f[p] + double(p)*p)) / (2.0*(q-p));
            if (cut > cuts[k]) break;
            --k;
        }
        ++k;
        sites[k] = q;
        cuts[k] = k == 0 ? -1e30 : cut;
        cuts[k+1] = 1e30;
    }
    d.assign(n, 1e20);
    if (k < 0) return;
    int active = 0;
    for (int q = 0; q < n; ++q) {
        while (active < k && cuts[active+1] < q) ++active;
        const double delta = q - sites[active];
        d[q] = delta*delta + f[sites[active]];
    }
}

inline void DistanceGrid(std::vector<double>& grid, int w, int h) {
    std::vector<double> f, d;
    f.resize(w);
    for (int y=0; y<h; ++y) {
        for (int x=0; x<w; ++x) f[x] = grid[static_cast<size_t>(y)*w+x];
        DistanceLine(f,d);
        for (int x=0; x<w; ++x) grid[static_cast<size_t>(y)*w+x] = d[x];
    }
    f.resize(h);
    for (int x=0; x<w; ++x) {
        for (int y=0; y<h; ++y) f[y] = grid[static_cast<size_t>(y)*w+x];
        DistanceLine(f,d);
        for (int y=0; y<h; ++y) grid[static_cast<size_t>(y)*w+x] = d[y];
    }
}
}
#endif
