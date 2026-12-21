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
/** \file SolarTimes.cpp
\brief Sunrise and sunset from the NOAA solar calculator equations (public domain); see SolarTimes.h.
*/

#include <cmath>
#include "SolarTimes.h"

namespace
{
	constexpr double c_Pi = 3.14159265358979323846264338327950288;

	double Rad(double a_deg) { return c_Pi * a_deg / 180.0; }
	double Deg(double a_rad) { return 180.0 * a_rad / c_Pi; }

	/** Julian day number at 0 h UT of a Gregorian calendar date. */
	double JulianDay(int a_year, int a_month, int a_day)
	{
		if (a_month <= 2) { a_year -= 1; a_month += 12; }
		const double centuries = std::floor(a_year / 100);
		const double gregorian = 2.0 - centuries + std::floor(centuries / 4);
		return std::floor(365.25 * (a_year + 4716)) + std::floor(30.6001 * (a_month + 1)) + a_day + gregorian - 1524.5;
	}

	/** Solar quantities at time a_t (Julian centuries since J2000.0). */
	struct Sun
	{
		double eqTime;       ///< equation of time, minutes
		double declination;  ///< degrees
	};

	Sun SunAt(double a_t)
	{
		// Geometric mean longitude and mean anomaly of the sun, eccentricity of the earth's orbit
		const double meanLong = std::fmod(280.46646 + a_t * (36000.76983 + 0.0003032 * a_t), 360.0);
		const double meanAnom = 357.52911 + a_t * (35999.05029 - 0.0001537 * a_t);
		const double ecc = 0.016708634 - a_t * (0.000042037 + 0.0000001267 * a_t);
		// Obliquity of the ecliptic, corrected for nutation
		const double omega = 125.04 - 1934.136 * a_t;
		const double seconds = 21.448 - a_t * (46.8150 + a_t * (0.00059 - a_t * (0.001813)));
		const double obliquity = 23.0 + (26.0 + (seconds / 60.0)) / 60.0 + 0.00256 * std::cos(Rad(omega));
		// Equation of centre, true and apparent longitude, declination
		const double m = Rad(meanAnom);
		const double centre = std::sin(m) * (1.914602 - a_t * (0.004817 + 0.000014 * a_t))
			+ std::sin(m + m) * (0.019993 - 0.000101 * a_t) + std::sin(m + m + m) * 0.000289;
		const double apparentLong = meanLong + centre - 0.00569 - 0.00478 * std::sin(Rad(omega));
		Sun sun;
		sun.declination = Deg(std::asin(std::sin(Rad(obliquity)) * std::sin(Rad(apparentLong))));
		// Equation of time
		double y = std::tan(Rad(obliquity) / 2.0);
		y *= y;
		const double l2 = 2.0 * Rad(meanLong);
		const double eq = y * std::sin(l2) - 2.0 * ecc * std::sin(Rad(meanAnom))
			+ 4.0 * ecc * y * std::sin(Rad(meanAnom)) * std::cos(l2)
			- 0.5 * y * y * std::sin(4.0 * Rad(meanLong)) - 1.25 * ecc * ecc * std::sin(2.0 * Rad(meanAnom));
		sun.eqTime = Deg(eq) * 4.0;
		return sun;
	}

	/** Hour angle (radians) of the sun's centre at the official zenith angle; positive for the morning event. */
	double HourAngle(double a_latitude, double a_declination)
	{
		const double lat = Rad(a_latitude);
		const double dec = Rad(a_declination);
		return std::acos(std::cos(Rad(SolarTimes::c_OfficialZenith)) / (std::cos(lat) * std::cos(dec)) - std::tan(lat) * std::tan(dec));
	}

	/** One event in minutes after UTC midnight: a_sign +1 for sunrise, -1 for sunset. */
	double EventUTC(double a_julianDay, double a_latitude, double a_longitude, double a_sign)
	{
		const double t = (a_julianDay - 2451545.0) / 36525.0;
		// first estimate at the date's Julian day, then once more at that estimate
		Sun sun = SunAt(t);
		double minutes = 720 - 4 * (a_longitude + Deg(a_sign * HourAngle(a_latitude, sun.declination))) - sun.eqTime;
		const double t2 = ((t * 36525.0 + 2451545.0) + minutes / 1440.0 - 2451545.0) / 36525.0;
		sun = SunAt(t2);
		minutes = 720 - 4 * (a_longitude + Deg(a_sign * HourAngle(a_latitude, sun.declination))) - sun.eqTime;
		return minutes;
	}
}

void SolarTimes::SunriseSunset(double a_latitude, double a_longitude, int a_timezone, int a_year, int a_month, int a_day,
	double& a_sunrise, double& a_sunset)
{
	const double tz = (a_timezone >= -12 && a_timezone <= 14) ? a_timezone : 0.0;
	const double jd = JulianDay(a_year, a_month, a_day);
	a_sunrise = EventUTC(jd, a_latitude, a_longitude, 1.0) + 60 * tz;
	a_sunset = EventUTC(jd, a_latitude, a_longitude, -1.0) + 60 * tz;
}
