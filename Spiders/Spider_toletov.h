// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#ifndef Spider_toletov_H
#define Spider_toletov_H

#include "../Landscape/ls.h"
#include "../Spiders/Spider_BaseClasses.h"

bool spider_tole_egss_position_valid(Landscape* m_OurLandscape, int x, int y);
bool spider_tole_juvenile_maturation_valid(Landscape* m_OurLandscape, int x, int y);
bool spider_tole_lethal(Landscape* m_OurLandscape, int x, int y);
SpiderFoodQuality spider_toc_index(Landscape* m_OurLandscape, int x, int y);
unsigned spider_tole_movemap_init_Erigone(Landscape* m_OurLandscape, int x, int y);
unsigned spider_tole_movemap_init_Oedothorax(Landscape* m_OurLandscape, int x, int y);

#endif