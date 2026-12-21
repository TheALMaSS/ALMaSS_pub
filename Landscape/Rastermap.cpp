//
// rastermap.cpp
//
/*
*******************************************************************************************************
Copyright (c) 2011, Christopher John Topping, Aarhus University
All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided
that the following conditions are met:

Redistributions of source code must retain the above copyright notice, this list of conditions and the
following disclaimer.
Redistributions in binary form must reproduce the above copyright notice, this list of conditions and
the following disclaimer in the documentation and/or other materials provided with the distribution.
Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS
BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
********************************************************************************************************
*/

#define _CRT_SECURE_NO_DEPRECATE

#include <cstdio>
#include <stdlib.h>
#include <string>
#include <iostream>
#include <fstream>
#include "MapErrorMsg.h"
#include "Rastermap.h"
#include "Configurator.h"
#include "../Landscape/ls.h"

#ifdef ALMASS_USE_ZLIB
#include <zlib.h>
#endif

using namespace std;

/**
* \brief Returns true if a_mapfile starts with the gzip magic bytes (0x1f 0x8b).
*
* Detection is by content rather than file extension so a gzipped map loads
* whatever it is called. Uncompressed .lsb files are unaffected.
*/
static bool LsbFileIsGzipped(const char* a_mapfile)
{
	FILE* probe = fopen(a_mapfile, "rb");
	if (!probe) return false;
	unsigned char magic[2] = { 0, 0 };
	size_t got = fread(magic, 1, 2, probe);
	fclose(probe);
	return (got == 2 && magic[0] == 0x1f && magic[1] == 0x8b);
}

RasterMap::RasterMap(const char* a_mapfile, Landscape * a_landscape)
{
	m_landscape = a_landscape;

	if (LsbFileIsGzipped(a_mapfile))
	{
#ifdef ALMASS_USE_ZLIB
		gzFile gzf = gzopen(a_mapfile, "rb");
		if (!gzf) {
			g_msg->Warn(WARN_FILE, "RasterMap::RasterMap(): Unable to open file",
				a_mapfile);
			exit(1);
		}
		gzread(gzf, m_id, 12);
		gzclose(gzf);
#else
		g_msg->Warn(WARN_FILE, "RasterMap::RasterMap(): map file is gzip compressed but "
			"this build has no zlib support (rebuild with ALMASS_USE_ZLIB), file",
			a_mapfile);
		exit(1);
#endif
	}
	else
	{
		FILE * IFile;

		IFile = fopen(a_mapfile, "rb");
		if (!IFile) {
			g_msg->Warn(WARN_FILE, "RasterMap::RasterMap(): Unable to open file",
				a_mapfile);
			exit(1);
		}
		if (fread(m_id, 1, 12, IFile) != 12) {
			g_msg->Warn(WARN_FILE, "RasterMap::RasterMap(): Unable to read the map identifier from", a_mapfile);
			exit(1);
		}
		fclose(IFile);
	}
	Init(a_mapfile, a_landscape);
}

void RasterMap::Init(const char* a_mapfile, Landscape* a_landscape)
{
	m_landscape = a_landscape;
	char error_num[20];
	int   mx;
	int   my;

	// The map may be a plain .lsb or the same content gzip compressed. The
	// compressed form is typically ~50x smaller (a 10x10 km map is 400MB raw),
	// which matters when hundreds of landscapes are stored or read over a
	// shared filesystem. Layout is identical in both cases:
	//   12 byte id, int width, int height, width*height ints.
	const bool gzipped = LsbFileIsGzipped(a_mapfile);

	if (gzipped)
	{
#ifdef ALMASS_USE_ZLIB
		gzFile gzf = gzopen(a_mapfile, "rb");
		if (!gzf) {
			g_msg->Warn(WARN_FILE, "RasterMap::RasterMap(): Unable to open file",
				a_mapfile);
			exit(1);
		}
		cout << "Reading gzip compressed map " << a_mapfile << endl;

		gzread(gzf, m_id, 12);
		gzread(gzf, (char*)&m_width, sizeof(int));
		gzread(gzf, (char*)&m_height, sizeof(int));

		m_map = new int[m_width * m_height];
		if (m_map == NULL) {
			gzclose(gzf);
			g_msg->Warn(WARN_FATAL,
				"RasterMap::RasterMap(): Out of memory.", "");
			exit(1);
		}

		// gzread takes an unsigned int length, so a map larger than 2GB must be
		// read in chunks rather than one call.
		char* dest = (char*)m_map;
		size_t remaining = (size_t)m_width * (size_t)m_height * sizeof(int);
		const unsigned chunk = 64u * 1024u * 1024u;
		while (remaining > 0) {
			unsigned want = (remaining > (size_t)chunk) ? chunk : (unsigned)remaining;
			int got = gzread(gzf, dest, want);
			if (got <= 0) {
				gzclose(gzf);
				g_msg->Warn(WARN_FILE, "RasterMap::RasterMap(): Truncated or corrupt "
					"compressed map file", a_mapfile);
				exit(1);
			}
			dest += got;
			remaining -= (size_t)got;
		}
		gzclose(gzf);
#else
		g_msg->Warn(WARN_FILE, "RasterMap::RasterMap(): map file is gzip compressed but "
			"this build has no zlib support (rebuild with ALMASS_USE_ZLIB), file",
			a_mapfile);
		exit(1);
#endif
	}
	else
	{
		ifstream IFile(a_mapfile, ios::binary);
		if (!IFile.is_open()) {
			g_msg->Warn(WARN_FILE, "RasterMap::RasterMap(): Unable to open file",
				a_mapfile);
			exit(1);
		}

		IFile.read(m_id, 12); // Needs smth that is 12 characters

		IFile.read((char*)&m_width, sizeof(int));
		IFile.read((char*)&m_height, sizeof(int));

		m_map = new int[m_width * m_height];
		if (m_map == NULL) {
			g_msg->Warn(WARN_FATAL,
				"RasterMap::RasterMap(): Out of memory.", "");
			exit(1);
		}

		IFile.read((char*)m_map, m_width * m_height * sizeof(int));
		IFile.close();
	}

	mx = m_width;
	my = m_height;

	int pref = -1;
	int lastref = -1; // the first "last reference" is not good 

	for (int x = 0; x < mx; x++)
	{
		for (int y = 0; y < my; y++)
		{
			pref = Get(x, y);

			if (pref < 0)
			{
				// This fills in holes caused by negative polyrefs, but if two consequetive holes are found, then it will exit
				sprintf(error_num, "%d", pref);
				g_msg->Warn(WARN_FILE, "RasterMap::RasterMap(): Unknown/Negative polygon map number (could be a hole):", error_num);
				g_msg->WarnAddInfo(WARN_FILE, "X:", x);
				g_msg->WarnAddInfo(WARN_FILE, "Y:", y);

				if (lastref >= 0)
				{
					sprintf(error_num, "%d", lastref);
					g_msg->Warn(WARN_FILE, "Last polygon map number was good though, using it:", error_num);
					Put(x, y, lastref);
				}
				else
				{
					g_msg->Warn(WARN_FILE, "Last polygon map number was bad also, exiting","");
					exit(1);
				}
			}

			lastref = pref;

			if (m_landscape->SupplyPolymapping(Get(x, y)) == -1)
			{
				// Tripping out here means that the lsb file has a polygon that is not
				// listed in the polygonrefs file
				sprintf(error_num, "%d", Get(x, y));
				g_msg->Warn(WARN_FILE, "RasterMap::RasterMap():" " Unknown polygon ref number:", error_num);
				exit(1);
			}

			if (m_landscape->SupplyPolymapping(Get(x, y)) == -1)
			{
				// Tripping out here means that the lsb file has a polygon that is not
				// listed in the polygonrefs file
				sprintf(error_num, "%d", Get(x, y));
				g_msg->Warn(WARN_FILE, "RasterMap::RasterMap():" " Unknown polygon ref number:", error_num);
				exit(1);
			}

		}
	}
}


RasterMap::~RasterMap( void )
{
  delete[] m_map;
}


int RasterMap::CellReplacementNeighbour(int a_x, int a_y, int a_polyref)
{
	/** 
	* Replaces a cell value with the most common value from the surrounding 8 cells. 
	* If near the edge nothing is done. 
	* Return value is the new value of the cell or -1 if nothing is done.
	* First tests to make sure that the polygon we are removing is at these coords.
	*/
	if ((a_x < 1) || (a_x > m_width - 2) || (a_y < 1) || (a_y > m_height - 2)) return -1;
	int toreplace = Get(a_x, a_y);
	if (toreplace != a_polyref)
	{
		g_msg->Warn("RasterMap::CellReplacementNeighbour: x,y pair does not match polyref ", a_polyref);
		exit(1);
	}
	int surroundingcells[8];
	surroundingcells[0] = Get(a_x - 1, a_y - 1);
	surroundingcells[1] = Get(a_x    , a_y - 1);
	surroundingcells[2] = Get(a_x + 1, a_y - 1);
	surroundingcells[3] = Get(a_x - 1, a_y);
	surroundingcells[4] = Get(a_x + 1, a_y);
	surroundingcells[5] = Get(a_x - 1, a_y + 1);
	surroundingcells[6] = Get(a_x    , a_y + 1);
	surroundingcells[7] = Get(a_x + 1, a_y + 1);
	// Find out how many duplicates we have
	int count[8];
	for (int i = 0; i < 8; i++)
	{
		count[i] = 0;
		for (int j = 0; j < 8; j++)
		{
			if (surroundingcells[j] == surroundingcells[i]) count[i]++;
		}
	}
	int found = -1;
	int index = 0;
	for (int i = 0; i < 8; i++)
	{
		if (count[i]>found) index = i;
		found = count[i];
	}
	// Here we just make sure that we have not chosen another illegal. If so quietly ignore this replacement
	if (m_landscape->SupplyPolygonArea(surroundingcells[index]) < 2) return -1;
	// All OK so replace
	Put(a_x, a_y, surroundingcells[index]);
	return 1; // Signals that replacement occured
}

bool RasterMap::MissingCellReplace(int a_x, int a_y, bool a_fieldsonly)
{
	int surroundingcells[8];
	surroundingcells[0] = Get(a_x - 1, a_y - 1);
	surroundingcells[1] = Get(a_x, a_y - 1);
	surroundingcells[2] = Get(a_x + 1, a_y - 1);
	surroundingcells[3] = Get(a_x - 1, a_y);
	surroundingcells[4] = Get(a_x + 1, a_y);
	surroundingcells[5] = Get(a_x - 1, a_y + 1);
	surroundingcells[6] = Get(a_x, a_y + 1);
	surroundingcells[7] = Get(a_x + 1, a_y + 1);
	// If we prefer fields then check if we have any
	if (a_fieldsonly)
	{
		unsigned offset = unsigned(g_random_fnc(8) + 8); // [8,9,..,15)
		for (unsigned i = 0; i < 8; i++)
		{
			if (m_landscape->IsFieldType(m_landscape->SupplyElementType(surroundingcells[(i + offset) % 8])))
			{
				// We have a next door field, so use this
				Put(a_x, a_y, surroundingcells[(i + offset) % 8]);
				return true;
			}
		}

	}
	return false;
}

bool RasterMap::MissingCellReplaceWrap(int a_x, int a_y, bool a_fieldsonly)
{
	int surroundingcells[8];
	if (a_x >= 1 && a_y >= 1) surroundingcells[0] = Get(a_x - 1, a_y - 1); else surroundingcells[0] = Get(a_x, a_y);
	if (a_y >= 1) surroundingcells[1] = Get(a_x, a_y - 1); else surroundingcells[1] = Get(a_x, a_y);
	if (a_x < m_width-1 && a_y >= 1) surroundingcells[2] = Get(a_x + 1, a_y - 1); else surroundingcells[2] = Get(a_x, a_y);
	if (a_x >= 1) surroundingcells[3] = Get(a_x - 1, a_y); else surroundingcells[3] = Get(a_x, a_y);
	if (a_x < m_width-1) surroundingcells[4] = Get(a_x + 1, a_y); else surroundingcells[4] = Get(a_x, a_y);
	if (a_x >= 1 && a_y < m_height-1) surroundingcells[5] = Get(a_x - 1, a_y + 1); else surroundingcells[5] = Get(a_x, a_y);
	if (a_y < m_height-1) surroundingcells[6] = Get(a_x, a_y + 1); else surroundingcells[6] = Get(a_x, a_y);
	if (a_x < m_width-1 && a_y < m_height-1) surroundingcells[7] = Get(a_x + 1, a_y + 1); else surroundingcells[7] = Get(a_x, a_y);
	// If we prefer fields then check if we have any
	if (a_fieldsonly)
	{
		unsigned offset = unsigned(g_random_fnc(8) + 8); // [8,9,..,15)
		for (unsigned i = 0; i < 8; i++)
		{
			TTypesOfLandscapeElement tole = m_landscape->SupplyElementType(surroundingcells[(i + offset) % 8]);
			if ((tole == tole_Field) || (tole == tole_Orchard) || (tole == tole_PermanentSetaside) || (tole == tole_PermPasture) || (tole == tole_PermPastureLowYield)
				|| (tole == tole_PermPastureTussocky) || (tole == tole_PermPastureTussockyWet) || (tole == tole_Vildtager))
			{
				// We have a next door field, so use this
				Put(a_x, a_y, surroundingcells[(i + offset) % 8]);
				return true;
			}
		}

	}
/*	else
	{
		unsigned offset = unsigned(random(8) + 8); // [8,9,..,15)
		for (unsigned i = 0; i < 8; i++)
		{
			TTypesOfLandscapeElement tole = m_landscape->SupplyElementType(surroundingcells[(i + offset) % 8]);
			if ((tole != tole_Missing))
			{
				// We have a next door useful polygon, so use this
				Put(a_x, a_y, surroundingcells[(i + offset) % 8]);
				return true;
			}
		}
	}
*/
	return false;
}

int RasterMap::Get( int a_x, int a_y ) {
#ifndef DNDEBUG
    if (a_x<0 || a_x>=m_width ||
      a_y<0 || a_y>=m_height ) {
    g_msg->Warn( WARN_BUG, "RasterMap::Get(): Coordinates out of range!", "" );
    g_msg->WarnAddInfo(WARN_BUG, "X Coord ", a_x);
    g_msg->WarnAddInfo(WARN_BUG, "Y Coord ", a_y);
    g_msg->WarnAddInfo(WARN_BUG, "X max ", m_width);
    g_msg->WarnAddInfo(WARN_BUG, "Y max ", m_height);
    exit(1);
  }
#endif
  return m_map[ a_y * m_width + a_x ];
}
