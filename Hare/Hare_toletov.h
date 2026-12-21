// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#ifndef Hare_toletov_H
#define Hare_toletov_H

/**
 * \file Hare_toletov.h
 * \brief Landscape-element helpers for the hare model: habitat suitability,
 *        traversability, and per-crop forage palatability.
 *
 * Maps ALMaSS landscape-element and crop types onto hare-relevant properties:
 * whether a location is suitable for placing/initialising a hare, whether it can
 * be walked across, and the relative palatability of each crop type used to
 * weight forage quality during foraging.
 * \see THare::Forage, THare::loadVegPalatability
 */

/** \brief True if (x,y) is suitable hare habitat for initial placement (excludes water, urban, barren, wet types). */
bool hare_tole_init_friendly(Landscape * m_TheLandscape, int x, int y);
/** \brief True if a hare can walk across the landscape element at (x,y) (excludes water and impassable types). */
bool hare_tole_can_walkacross(Landscape* m_TheLandscape, int x, int y);
/** \brief True if the given landscape-element type is suitable hare habitat. */
bool hare_tole_init_friendly(TTypesOfLandscapeElement a_tole);

/** \brief Fill the per-crop forage palatability table (indexed by crop type). */
void hare_tov_SetVegPalatability(double *vp);

#endif