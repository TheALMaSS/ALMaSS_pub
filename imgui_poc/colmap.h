// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
#include <string>
#include <array>
#include <map>

namespace almasscmap
{
  using rgbarray = std::array<unsigned char,3>;
  using colourmap = std::map<std::string, rgbarray>;
  colourmap makeColourMap();
}
 
