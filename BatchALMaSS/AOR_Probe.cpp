// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#include <iostream>
#include <fstream>
#include <string.h>
#include "../Landscape/ls.h"
#include "PopulationManager.h"
#include "../Beetles/Beetle_BaseClasses.h"
#include "AOR_Probe.h"
#include <regex>
using namespace std;
/** \brief Flag for using the habitat location probe */
static CfgBool cfg_AOR_Habitat_Location_On("G_AOR_HABITAT_ON", CFG_CUSTOM, false);
/** \brief ALMaSS tole code for the habitat location probe to count in - default 20 = tole_Field */
static CfgInt cfg_AOR_Habitat_Location_Type("G_AOR_HABITAT_TYPE", CFG_CUSTOM, 20);
/** \brief Flag for saving detailed daily population spatial distribution.*/
CfgBool cfg_AOR_Population_Spatial_Distribution_On("G_AOR_POPULATION_SPATIAL_DISTRIBUTION_ON", CFG_CUSTOM, false);
/** \brief The file name to store the population spatial distribution. This file name will be extended with life stage number. So each life stage has its own file.*/
static CfgStr cfg_AOR_Population_Spatial_Distribution_File("G_AOR_POPULATION_SPATIAL_DISTRIBUTION_FILE", CFG_CUSTOM, "PopulationSpatialDistribution.txt");
extern int g_thread_count;

class Beetle_Egg_List;

/** \brief Also write the number of animals in each occupied 50 m cell whenever the AOR summary is written.
 *
 * The AOR file gives the landscape total and the number of occupied cells. With this on, a second file,
 * named as the AOR file with _Cells50 added, lists the counts behind that summary: one line for each 50 m
 * cell that holds animals, with the columns Year, Day, CellX, CellY, Count. CellX and CellY number the
 * cells from the map's top-left corner, so a cell covers the map coordinates CellX*50..CellX*50+49 and
 * CellY*50..CellY*50+49; any coarser grid is made by summing (the 100 m cell is CellX/2, CellY/2).
 * The life stage counted is the one the species' AOR summary uses.
 */
static CfgBool cfg_AOR_Cell_Counts_On("G_AOR_CELL_COUNTS_ON", CFG_CUSTOM, false);

AOR_Probe::AOR_Probe(Population_Manager* a_owner, Landscape* a_Landscape, string a_filename)
{
	// Relies on a standard cfg_ to determine whether the AOR Habitat Location Probe is needed.
	m_owner = a_owner;
	m_TheLandscape = a_Landscape;
	m_target_tole = tole_Foobar;
	if (a_filename == "") a_filename = "NWordOutputPrb.txt"; // this is for backwards compatibility - this output used to be called NWord
	m_ProbeFile.open(a_filename, ios::out);
	if (!m_ProbeFile) {
		g_msg->Warn(WARN_FILE, "Population_Manager::AOR_Probe: ""Unable to open NWord probe file:", a_filename);
		exit(1);
	}
	m_ProbeFile << "Year" << '\t' << "Day" << '\t' << "Total_no" << '\t' << "Cells50" << '\t' << "Occupied50" << '\t' << "Cells100" << '\t' << "Occupied100" << '\t' << "Cells200" << '\t' << "Occupied200" << '\t' << "Cells400" << '\t' << "Occupied400" << endl;
	if (cfg_AOR_Cell_Counts_On.value())
	{
		// Named after the AOR file, before a_filename is changed for the habitat location file below.
		string cellfilename = a_filename;
		const size_t dot = cellfilename.rfind('.');
		if (dot == string::npos) cellfilename += "_Cells50"; else cellfilename.insert(dot, "_Cells50");
		m_ProbeFileCells.open(cellfilename, ios::out);
		if (!m_ProbeFileCells) {
			g_msg->Warn(WARN_FILE, "Population_Manager::AOR_Probe: ""Unable to open AOR cell count file:", cellfilename);
			exit(1);
		}
		m_ProbeFileCells << "Year" << '\t' << "Day" << '\t' << "CellX" << '\t' << "CellY" << '\t' << "Count" << endl;
	}
	if (cfg_AOR_Habitat_Location_On.value())
	{
		m_target_tole = m_TheLandscape->TranslateEleTypes(cfg_AOR_Habitat_Location_Type.value());
		a_filename = std::regex_replace(a_filename, std::regex("\\.txt"), "_HabitatLocation.txt");
		m_ProbeFileHL.open(a_filename, ios::out);
		if (!m_ProbeFileHL) {
			g_msg->Warn(WARN_FILE, "Population_Manager::AOR_Probe: ""Unable to open NWord probe file:", a_filename);
			exit(1);
		}
		m_ProbeFileHL << "Habitat counted from is ALMaSS type " << cfg_AOR_Habitat_Location_Type.value() << endl;
		m_ProbeFileHL << "Year" << '\t' << "Day" << '\t' << "Total_no" << '\t' << "Cells50" << '\t' << "Occupied50" << '\t' << "Cells100" << '\t' << "Occupied100" << '\t' << "Cells200" << '\t' << "Occupied200" << '\t' << "Cells400" << '\t' << "Occupied400" << endl;
	}
	m_thesubarray_ptr = m_owner->SupplyTheSubArrayPtr();
	if(cfg_AOR_Population_Spatial_Distribution_On.value()){
		int lifeStageCount = m_thesubarray_ptr->size();
		m_DistFileVec.resize(lifeStageCount);
		for (int i = 0; i < lifeStageCount; i++) {
			string filename = cfg_AOR_Population_Spatial_Distribution_File.value();
			filename = std::regex_replace(filename, std::regex("\\.txt"), "_"+to_string(i)+".txt");
			m_DistFileVec[i] = new ofstream(filename, ios::out);
			if (!m_DistFileVec[i]) {
				g_msg->Warn(WARN_FILE, "Population_Manager::AOR_Probe: ""Unable to open NWord probe file:", filename);
				exit(1);
			}
		}
	}
	m_gridcountsize[0] = 50;
	m_gridcountsize[1] = 100;
	m_gridcountsize[2] = 200;
	m_gridcountsize[3] = 400;
	for (int g = 0; g < 4; g++) {
		m_gridcountwidth[g] =  m_TheLandscape->SupplySimAreaWidth() / m_gridcountsize[g];
		if (m_TheLandscape->SupplySimAreaWidth() % m_gridcountsize[g] > 0) m_gridcountwidth[g]++; // add one if there is a bit of a square left
		m_gridcountheight[g] = m_TheLandscape->SupplySimAreaHeight() / m_gridcountsize[g];
		if (m_TheLandscape->SupplySimAreaHeight() % m_gridcountsize[g] > 0) m_gridcountheight[g]++; // add one if there is a bit of a square left
		m_totalcells[g] = m_gridcountwidth[g] * m_gridcountheight[g];
		m_gridcount[g] = new int[m_totalcells[g]];
		m_gridcountHLoc[g] = new int[m_totalcells[g]];
	}
}

AOR_Probe::~AOR_Probe()
{
	m_ProbeFile.close();
	if (cfg_AOR_Cell_Counts_On.value()) m_ProbeFileCells.close();
	if (cfg_AOR_Habitat_Location_On.value())
	{
		m_ProbeFileHL.close();
	}
	if (cfg_AOR_Population_Spatial_Distribution_On.value()) {
		for (int i = 0; i < m_DistFileVec.size(); i++) {
			m_DistFileVec[i]->close();
			delete m_DistFileVec[i];
		}
	}
	for (int g = 0; g < 4; g++) {
		delete[] m_gridcount[g];
		delete[] m_gridcountHLoc[g];
	}
}

void AOR_Probe::WriteDataDist(int a_lifestage){
	*(m_DistFileVec[a_lifestage])<< m_TheLandscape->SupplyYearNumber() << '\t' << (int)m_TheLandscape->SupplyDayInYear();
	for (int i = 0; i < m_totalcells[0]; i++) {
		*(m_DistFileVec[a_lifestage]) << '\t' << m_gridcount[0][i]; // only store the 50m grid
	}
	*(m_DistFileVec[a_lifestage]) << endl;
}

void AOR_Probe::WriteData()
{
	int Counted[4];
	int OccupiedCells[4];
	for (int gsz = 0; gsz < 4; gsz++) {
		Counted[gsz] = 0;
		OccupiedCells[gsz] = 0;
		for (int i = 0; i < m_gridcountwidth[gsz]; i++) {
			for (int j = 0; j < m_gridcountheight[gsz]; j++) {
				int res = m_gridcount[gsz][i + j * m_gridcountwidth[gsz]];
				Counted[gsz] += res;
				if (res > 0) OccupiedCells[gsz]++;
			}
		}
	}
	m_ProbeFile << m_TheLandscape->SupplyYearNumber() << '\t' << (int)m_TheLandscape->SupplyDayInYear() << '\t' << Counted[0] << '\t';
	for (int c = 0; c < 3; c++) {
		m_ProbeFile << m_totalcells[c] << '\t' << OccupiedCells[c] << '\t';
	}
	m_ProbeFile << m_totalcells[3] << '\t' << OccupiedCells[3] << endl;
	if (cfg_AOR_Cell_Counts_On.value())
	{
		// The 50 m counts behind the line just written, occupied cells only.
		const int year = m_TheLandscape->SupplyYearNumber();
		const int day = (int)m_TheLandscape->SupplyDayInYear();
		for (int j = 0; j < m_gridcountheight[0]; j++) {
			for (int i = 0; i < m_gridcountwidth[0]; i++) {
				const int res = m_gridcount[0][i + j * m_gridcountwidth[0]];
				if (res > 0) m_ProbeFileCells << year << '\t' << day << '\t' << i << '\t' << j << '\t' << res << '\n';
			}
		}
		m_ProbeFileCells.flush();
	}
	if (cfg_AOR_Habitat_Location_On.value())
	{
		WriteDataHL();
	}
}

void AOR_Probe::WriteDataHL()
{
	int Counted[4];
	int OccupiedCells[4];
	for (int gsz = 0; gsz < 4; gsz++) {
		Counted[gsz] = 0;
		OccupiedCells[gsz] = 0;
		for (int i = 0; i < m_gridcountwidth[gsz]; i++) {
			for (int j = 0; j < m_gridcountheight[gsz]; j++) {
				int res = m_gridcountHLoc[gsz][i + j * m_gridcountwidth[gsz]];
				Counted[gsz] += res;
				if (res > 0) OccupiedCells[gsz]++;
			}
		}
	}
	m_ProbeFileHL << m_TheLandscape->SupplyYearNumber() << '\t' << (int)m_TheLandscape->SupplyDayInYear() << '\t' << Counted[0] << '\t';
	for (int c = 0; c < 3; c++) {
		m_ProbeFileHL << m_totalcells[c] << '\t' << OccupiedCells[c] << '\t';
	}
	m_ProbeFileHL << m_totalcells[3] << '\t' << OccupiedCells[3] << endl;
}

void AOR_Probe::DoProbe(int a_lifestage) {
	int *temp_gridcount0 = m_gridcount[0];
	int *temp_gridcount1 = m_gridcount[1];
	int *temp_gridcount2 = m_gridcount[2];
	int *temp_gridcount3 = m_gridcount[3];
	int *temp_gridcountHLoc0 = m_gridcountHLoc[0];
	int *temp_gridcountHLoc1 = m_gridcountHLoc[1];
	int *temp_gridcountHLoc2 = m_gridcountHLoc[2];
	int *temp_gridcountHLoc3 = m_gridcountHLoc[3];

	for(int i = 0; i < m_thesubarray_ptr->size(); i++){
		if(i==a_lifestage || cfg_AOR_Population_Spatial_Distribution_On.value()){
			// Empty old data

			int temp_total_num = m_owner->GetLiveArraySize(i);

			for (int grid = 0; grid < 4; grid++) {
				memset(m_gridcount[grid], 0, m_totalcells[grid] * sizeof(int));
			}

			if (cfg_AOR_Habitat_Location_On.value())
			{
				for (int grid = 0; grid < 4; grid++) {
					memset(m_gridcountHLoc[grid], 0, m_totalcells[grid] * sizeof(int));
				}
			}
			#ifndef _MSC_VER
			#pragma omp parallel for reduction(+:temp_gridcount0[:m_totalcells[0]],temp_gridcount1[:m_totalcells[1]],temp_gridcount2[:m_totalcells[2]],temp_gridcount3[:m_totalcells[3]],temp_gridcountHLoc0[:m_totalcells[0]],temp_gridcountHLoc1[:m_totalcells[1]],temp_gridcountHLoc2[:m_totalcells[2]],temp_gridcountHLoc3[:m_totalcells[3]])
			#endif
			for(int j = 0; j < g_thread_count; j++){
        		for(auto it = (*m_thesubarray_ptr)[i][j]->begin(); it != (*m_thesubarray_ptr)[i][j]->end(); ++it){
					APoint pt = (*it)->SupplyPoint();
					//50
					int gx = pt.m_x / m_gridcountsize[0];
					int gy = pt.m_y / m_gridcountsize[0];
					temp_gridcount0[gx + gy * m_gridcountwidth[0]]++;
					//100
					gx = pt.m_x / m_gridcountsize[1];
					gy = pt.m_y / m_gridcountsize[1];
					temp_gridcount1[gx + gy * m_gridcountwidth[1]]++;
					//200
					gx = pt.m_x / m_gridcountsize[2];
					gy = pt.m_y / m_gridcountsize[2];
					temp_gridcount2[gx + gy * m_gridcountwidth[2]]++;
					//400
					gx = pt.m_x / m_gridcountsize[3];
					gy = pt.m_y / m_gridcountsize[3];
					temp_gridcount3[gx + gy * m_gridcountwidth[3]]++;
					if (cfg_AOR_Habitat_Location_On.value() && i==a_lifestage)
					{
						if ((*it)->SupplyPolygonType() == m_target_tole){
							//50
							gx = pt.m_x / m_gridcountsize[0];
							gy = pt.m_y / m_gridcountsize[0];
							temp_gridcountHLoc0[gx + gy * m_gridcountwidth[0]]++;
							//100
							gx = pt.m_x / m_gridcountsize[1];
							gy = pt.m_y / m_gridcountsize[1];
							temp_gridcountHLoc1[gx + gy * m_gridcountwidth[1]]++;
							//200
							gx = pt.m_x / m_gridcountsize[2];
							gy = pt.m_y / m_gridcountsize[2];
							temp_gridcountHLoc2[gx + gy * m_gridcountwidth[2]]++;
							//400
							gx = pt.m_x / m_gridcountsize[3];
							gy = pt.m_y / m_gridcountsize[3];
							temp_gridcountHLoc3[gx + gy * m_gridcountwidth[3]]++;
						}
					}
				}
			}
			if(cfg_AOR_Population_Spatial_Distribution_On.value() && temp_total_num > 0){
				WriteDataDist(i);
			}
			if(i==a_lifestage && m_aor_on){
				WriteData();
			}
		}
	}
}

void AOR_Probe::DoBeetleProbe(int a_lifestage, Beetle_Population_Manager* a_beetle_pop) {

	int *temp_gridcount0 = m_gridcount[0];
	int *temp_gridcount1 = m_gridcount[1];
	int *temp_gridcount2 = m_gridcount[2];
	int *temp_gridcount3 = m_gridcount[3];
	int *temp_gridcountHLoc0 = m_gridcountHLoc[0];
	int *temp_gridcountHLoc1 = m_gridcountHLoc[1];
	int *temp_gridcountHLoc2 = m_gridcountHLoc[2];
	int *temp_gridcountHLoc3 = m_gridcountHLoc[3];

	for(int i = 0; i < m_thesubarray_ptr->size(); i++){
		if(i==0){
			if(i==a_lifestage || cfg_AOR_Population_Spatial_Distribution_On.value()){
				// Empty old data
				for (int grid = 0; grid < 4; grid++) {
					memset(m_gridcount[grid], 0, m_totalcells[grid] * sizeof(int));
				}

				if (cfg_AOR_Habitat_Location_On.value())
				{
					for (int grid = 0; grid < 4; grid++) {
						memset(m_gridcountHLoc[grid], 0, m_totalcells[grid] * sizeof(int));
					}
				}

				int temp_total_egg_num = a_beetle_pop->SupplyEggPopSize();
				int temp_max_x = m_TheLandscape->SupplySimAreaWidth();
				int temp_max_y = m_TheLandscape->SupplySimAreaHeight();
				int temp_pixel_num = m_TheLandscape->SupplySimArea();

				if(temp_total_egg_num > temp_pixel_num){ //too many eggs, we loop the density map
					#ifndef _MSC_VER
					#pragma omp parallel for collapse(2) reduction(+:temp_gridcount0[:m_totalcells[0]],temp_gridcount1[:m_totalcells[1]],temp_gridcount2[:m_totalcells[2]],temp_gridcount3[:m_totalcells[3]],temp_gridcountHLoc0[:m_totalcells[0]],temp_gridcountHLoc1[:m_totalcells[1]],temp_gridcountHLoc2[:m_totalcells[2]],temp_gridcountHLoc3[:m_totalcells[3]])
					#endif
					for(int x = 0; x < temp_max_x; x++){
						for(int y = 0; y < temp_max_y; y++){
							int temp_num = a_beetle_pop->GetDensity(x, y, i);
							//50
							int gx = x / m_gridcountsize[0];
							int gy = y / m_gridcountsize[0];
							temp_gridcount0[gx + gy * m_gridcountwidth[0]]+=temp_num;
							//100
							gx = x / m_gridcountsize[1];
							gy = y / m_gridcountsize[1];
							temp_gridcount1[gx + gy * m_gridcountwidth[1]]+=temp_num;
							//200
							gx = x / m_gridcountsize[2];
							gy = y / m_gridcountsize[2];
							temp_gridcount2[gx + gy * m_gridcountwidth[2]]+=temp_num;
							//400
							gx = x / m_gridcountsize[3];
							gy = y / m_gridcountsize[3];
							temp_gridcount3[gx + gy * m_gridcountwidth[3]]+=temp_num;
							if (cfg_AOR_Habitat_Location_On.value() && i==a_lifestage)
							{
								if (m_TheLandscape->SupplyElementType(x,y) == m_target_tole){
									//50
									gx = x / m_gridcountsize[0];
									gy = y / m_gridcountsize[0];
									temp_gridcountHLoc0[gx + gy * m_gridcountwidth[0]]+=temp_num;
									//100
									gx = x / m_gridcountsize[1];
									gy = y / m_gridcountsize[1];
									temp_gridcountHLoc1[gx + gy * m_gridcountwidth[1]]+=temp_num;
									//200
									gx = x / m_gridcountsize[2];
									gy = y / m_gridcountsize[2];
									temp_gridcountHLoc2[gx + gy * m_gridcountwidth[2]]+=temp_num;
									//400
									gx = x / m_gridcountsize[3];
									gy = y / m_gridcountsize[3];
									temp_gridcountHLoc3[gx + gy * m_gridcountwidth[3]]+=temp_num;
								}
							}
						}
					}
				}

				if(temp_total_egg_num > 0 && temp_total_egg_num <= temp_pixel_num){//loop the egg list

					std::vector<Beetle_Egg_List*>* temp_egg_list = a_beetle_pop->GetEggList();
					int today = m_TheLandscape->SupplyDayInYear();
					#ifndef _MSC_VER
					#pragma omp parallel for reduction(+:temp_gridcount0[:m_totalcells[0]],temp_gridcount1[:m_totalcells[1]],temp_gridcount2[:m_totalcells[2]],temp_gridcount3[:m_totalcells[3]],temp_gridcountHLoc0[:m_totalcells[0]],temp_gridcountHLoc1[:m_totalcells[1]],temp_gridcountHLoc2[:m_totalcells[2]],temp_gridcountHLoc3[:m_totalcells[3]])
					#endif
					for(int k = 0; k <= today; k++){
						TListOfEggs* temp_egg_point_list = (*temp_egg_list)[k]->GetEggPointList();
						for(int j = 0; j < g_thread_count; j++){
							for(auto it = (*temp_egg_point_list)[j].begin(); it != (*temp_egg_point_list)[j].end(); ++it){
								APoint pt = (*it);
								//50
								int gx = pt.m_x / m_gridcountsize[0];
								int gy = pt.m_y / m_gridcountsize[0];
								temp_gridcount0[gx + gy * m_gridcountwidth[0]]++;
								//100
								gx = pt.m_x / m_gridcountsize[1];
								gy = pt.m_y / m_gridcountsize[1];
								temp_gridcount1[gx + gy * m_gridcountwidth[1]]++;
								//200
								gx = pt.m_x / m_gridcountsize[2];
								gy = pt.m_y / m_gridcountsize[2];
								temp_gridcount2[gx + gy * m_gridcountwidth[2]]++;
								//400
								gx = pt.m_x / m_gridcountsize[3];
								gy = pt.m_y / m_gridcountsize[3];
								temp_gridcount3[gx + gy * m_gridcountwidth[3]]++;
								if (cfg_AOR_Habitat_Location_On.value() && i==a_lifestage)
								{
									if (m_TheLandscape->SupplyElementType(pt.m_x, pt.m_y) == m_target_tole){
										//50
										gx = pt.m_x / m_gridcountsize[0];
										gy = pt.m_y / m_gridcountsize[0];
										temp_gridcountHLoc0[gx + gy * m_gridcountwidth[0]]++;
										//100
										gx = pt.m_x / m_gridcountsize[1];
										gy = pt.m_y / m_gridcountsize[1];
										temp_gridcountHLoc1[gx + gy * m_gridcountwidth[1]]++;
										//200
										gx = pt.m_x / m_gridcountsize[2];
										gy = pt.m_y / m_gridcountsize[2];
										temp_gridcountHLoc2[gx + gy * m_gridcountwidth[2]]++;
										//400
										gx = pt.m_x / m_gridcountsize[3];
										gy = pt.m_y / m_gridcountsize[3];
										temp_gridcountHLoc3[gx + gy * m_gridcountwidth[3]]++;
									}
								}
							}
						}
					}
				}
				if(cfg_AOR_Population_Spatial_Distribution_On.value() && temp_total_egg_num > 0){
					WriteDataDist(i);
				}
				if(i==a_lifestage && m_aor_on){
					WriteData();
				}
			}
		}
		else{
			if(i==a_lifestage || cfg_AOR_Population_Spatial_Distribution_On.value()){
				// Empty old data
				for (int grid = 0; grid < 4; grid++) {
					memset(m_gridcount[grid], 0, m_totalcells[grid] * sizeof(int));
				}

				if (cfg_AOR_Habitat_Location_On.value())
				{
					for (int grid = 0; grid < 4; grid++) {
						memset(m_gridcountHLoc[grid], 0, m_totalcells[grid] * sizeof(int));
					}
				}

				int temp_total_num = a_beetle_pop->GetPopulationSize(i);
				int temp_max_x = m_TheLandscape->SupplySimAreaWidth();
				int temp_max_y = m_TheLandscape->SupplySimAreaHeight();
				int temp_pixel_num = temp_max_y * temp_max_y;

				if(temp_total_num > temp_pixel_num){ //too many beetles, we loop the density map
					#ifndef _MSC_VER
					#pragma omp parallel for collapse(2) reduction(+:temp_gridcount0[:m_totalcells[0]],temp_gridcount1[:m_totalcells[1]],temp_gridcount2[:m_totalcells[2]],temp_gridcount3[:m_totalcells[3]],temp_gridcountHLoc0[:m_totalcells[0]],temp_gridcountHLoc1[:m_totalcells[1]],temp_gridcountHLoc2[:m_totalcells[2]],temp_gridcountHLoc3[:m_totalcells[3]])
					#endif
					for(int x = 0; x < temp_max_x; x++){
						for(int y = 0; y < temp_max_y; y++){
							int temp_num = a_beetle_pop->GetDensity(x, y, i);
							//50
							int gx = x / m_gridcountsize[0];
							int gy = y / m_gridcountsize[0];
							temp_gridcount0[gx + gy * m_gridcountwidth[0]]+=temp_num;
							//100
							gx = x / m_gridcountsize[1];
							gy = y / m_gridcountsize[1];
							temp_gridcount1[gx + gy * m_gridcountwidth[1]]+=temp_num;
							//200
							gx = x / m_gridcountsize[2];
							gy = y / m_gridcountsize[2];
							temp_gridcount2[gx + gy * m_gridcountwidth[2]]+=temp_num;
							//400
							gx = x / m_gridcountsize[3];
							gy = y / m_gridcountsize[3];
							temp_gridcount3[gx + gy * m_gridcountwidth[3]]+=temp_num;
							if (cfg_AOR_Habitat_Location_On.value() && i==a_lifestage)
							{
								if (m_TheLandscape->SupplyElementType(x,y) == m_target_tole){
									//50
									gx = x / m_gridcountsize[0];
									gy = y / m_gridcountsize[0];
									temp_gridcountHLoc0[gx + gy * m_gridcountwidth[0]]+=temp_num;
									//100
									gx = x / m_gridcountsize[1];
									gy = y / m_gridcountsize[1];
									temp_gridcountHLoc1[gx + gy * m_gridcountwidth[1]]+=temp_num;
									//200
									gx = x / m_gridcountsize[2];
									gy = y / m_gridcountsize[2];
									temp_gridcountHLoc2[gx + gy * m_gridcountwidth[2]]+=temp_num;
									//400
									gx = x / m_gridcountsize[3];
									gy = y / m_gridcountsize[3];
									temp_gridcountHLoc3[gx + gy * m_gridcountwidth[3]]+=temp_num;
								}
							}
						}
					}
				}

				if(temp_total_num <= temp_pixel_num && temp_total_num > 0){//loop the beetle list

					#ifndef _MSC_VER
					#pragma omp parallel for reduction(+:temp_gridcount0[:m_totalcells[0]],temp_gridcount1[:m_totalcells[1]],temp_gridcount2[:m_totalcells[2]],temp_gridcount3[:m_totalcells[3]],temp_gridcountHLoc0[:m_totalcells[0]],temp_gridcountHLoc1[:m_totalcells[1]],temp_gridcountHLoc2[:m_totalcells[2]],temp_gridcountHLoc3[:m_totalcells[3]])
					#endif
					for(int j = 0; j < g_thread_count; j++){
						for(auto it = (*m_thesubarray_ptr)[i][j]->begin(); it != (*m_thesubarray_ptr)[i][j]->end(); ++it){
							APoint pt = (*it)->SupplyPoint();
							//50
							int gx = pt.m_x / m_gridcountsize[0];
							int gy = pt.m_y / m_gridcountsize[0];
							temp_gridcount0[gx + gy * m_gridcountwidth[0]]++;
							//100
							gx = pt.m_x / m_gridcountsize[1];
							gy = pt.m_y / m_gridcountsize[1];
							temp_gridcount1[gx + gy * m_gridcountwidth[1]]++;
							//200
							gx = pt.m_x / m_gridcountsize[2];
							gy = pt.m_y / m_gridcountsize[2];
							temp_gridcount2[gx + gy * m_gridcountwidth[2]]++;
							//400
							gx = pt.m_x / m_gridcountsize[3];
							gy = pt.m_y / m_gridcountsize[3];
							temp_gridcount3[gx + gy * m_gridcountwidth[3]]++;
							if (cfg_AOR_Habitat_Location_On.value() && i==a_lifestage)
							{
								if ((*it)->SupplyPolygonType() == m_target_tole){
									//50
									gx = pt.m_x / m_gridcountsize[0];
									gy = pt.m_y / m_gridcountsize[0];
									temp_gridcountHLoc0[gx + gy * m_gridcountwidth[0]]++;
									//100
									gx = pt.m_x / m_gridcountsize[1];
									gy = pt.m_y / m_gridcountsize[1];
									temp_gridcountHLoc1[gx + gy * m_gridcountwidth[1]]++;
									//200
									gx = pt.m_x / m_gridcountsize[2];
									gy = pt.m_y / m_gridcountsize[2];
									temp_gridcountHLoc2[gx + gy * m_gridcountwidth[2]]++;
									//400
									gx = pt.m_x / m_gridcountsize[3];
									gy = pt.m_y / m_gridcountsize[3];
									temp_gridcountHLoc3[gx + gy * m_gridcountwidth[3]]++;
								}
							}
						}
					}
				}
				if(cfg_AOR_Population_Spatial_Distribution_On.value() && temp_total_num > 0){
					WriteDataDist(i);
				}
				if(i==a_lifestage && m_aor_on){
					WriteData();
				}
			}
		}
	}
}
//-----------------------------------------------------------------------------

void AOR_Probe::DoProbeInHaitatType(int a_lifestage,TTypesOfLandscapeElement a_tole)
{
	/** Counts all a_lifestage animals in each grid of each size */
	unsigned int total = (unsigned)m_owner->GetLiveArraySize(a_lifestage);
	// Empty old data
	for (int grid = 0; grid < 4; grid++) {
		for (int i = 0; i < m_totalcells[grid]; i++) m_gridcountHLoc[grid][i] = 0;
	}
	// For each animal get the location and place it in each of the (4) grids
	for (unsigned j = 0; j < total; j++)      
	{
		APoint pt = m_owner->SupplyAnimalPtr(a_lifestage, j)->SupplyPoint();
		for (int grid = 0; grid < 4; grid++) {
			int gx = pt.m_x / m_gridcountsize[grid];
			int gy = pt.m_y / m_gridcountsize[grid];
			m_gridcountHLoc[grid][gx + gy * m_gridcountwidth[grid]]++;
		}
	}
	WriteData();
}

