// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#pragma once

class Beetle_Population_Manager;
class AOR_Probe
{
protected:
	ofstream m_ProbeFile;
	ofstream m_ProbeFileHL;
	/** \brief The count in each occupied 50 m cell, written with the AOR summary (G_AOR_CELL_COUNTS_ON). */
	ofstream m_ProbeFileCells;
	std::vector<ofstream*> m_DistFileVec;
	int m_gridcountwidth[4];
	int m_gridcountheight[4];
	int m_gridcountsize[4];
	int m_totalcells[4];
	int* m_gridcount[4];
	int* m_gridcountHLoc[4];
	bool m_aor_on = false;

	Landscape* m_TheLandscape;
	TTypesOfLandscapeElement m_target_tole;
	Population_Manager* m_owner;
	vector<vector<forward_list<TAnimal*>*>>* m_thesubarray_ptr;
public:
	AOR_Probe(Population_Manager* a_owner, Landscape* a_TheLandscape, string a_filename);
	virtual ~AOR_Probe();

	virtual void CloseFile() {
		m_ProbeFile.close();
	}
	void WriteData();
	void WriteDataHL();
	void WriteDataDist(int a_lifestage);
	virtual void DoProbe(int a_lifestage);
	virtual void DoBeetleProbe(int a_lifestage, Beetle_Population_Manager* a_beetle_pop); // for beetles
	/** \brief Records the locations of all beetles and classifies them as to in a habitat type or not */
	virtual void DoProbeInHaitatType(int a_lifestage, TTypesOfLandscapeElement a_tole);
	/** \brief set aor on or off.*/
	void SetAOR(bool a_aor_on) { m_aor_on = a_aor_on; }
};

