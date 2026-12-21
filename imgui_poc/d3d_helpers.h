// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// Helper functions to access DirectX 11 device and context
// These are defined in main_imgui.cpp for Windows builds

#ifndef D3D_HELPERS_H
#define D3D_HELPERS_H

#ifdef _WIN32
#include <d3d11.h>

// Forward declarations
ID3D11Device* GetD3D11Device();
ID3D11DeviceContext* GetD3D11DeviceContext();

#endif // _WIN32

#endif // D3D_HELPERS_H
