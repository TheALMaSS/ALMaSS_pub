/*
*******************************************************************************************************
Copyright (c) 2026, Xiaodong Duan, Aarhus University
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
/** \file SolarTimes.h
\brief <B>Local sunrise and sunset times for the calendar's day-length table.</B>

The times follow the NOAA solar calculator equations (NOAA Global Monitoring Laboratory, public domain; after
J. Meeus, Astronomical Algorithms, 1991): Julian century from the date, the sun's geometric mean longitude and
anomaly, equation of centre, apparent longitude, obliquity, declination and equation of time, and the hour
angle at which the sun's centre is at a zenith angle of 90.833 degrees (refraction and solar radius included).
Each event is computed twice: once for local noon of the date and once more at the first estimate of the event.

Calendar::CreateDaylength() uses these times to fill its 365-day sunrise, sunset and day-length table.
*/

#ifndef SolarTimesH
#define SolarTimesH

namespace SolarTimes
{
	/** \brief Zenith angle (degrees) of official sunrise and sunset. */
	constexpr double c_OfficialZenith = 90.833;

	/** \brief Sunrise and sunset in minutes after local midnight.
	 * \param a_latitude Latitude in degrees, north positive.
	 * \param a_longitude Longitude in degrees, east positive.
	 * \param a_timezone Hours from UTC (-12 to 14; any other value is taken as 0).
	 * \param a_year, a_month, a_day Calendar date (Gregorian).
	 * \param a_sunrise, a_sunset Results in minutes after local midnight; NaN when the sun does not rise or set
	 *        that day (polar day or night). */
	void SunriseSunset(double a_latitude, double a_longitude, int a_timezone, int a_year, int a_month, int a_day,
		double& a_sunrise, double& a_sunset);
}

#endif
