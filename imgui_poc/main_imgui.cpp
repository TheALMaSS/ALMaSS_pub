// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2003-2026, Aarhus University. See LICENSE for the full licence text.
// Proof-of-concept: ImGui replacement for Qt GUI
// This file replaces qt/main.cpp
// Platform-specific: DirectX 11 on Windows, SDL2+OpenGL on Linux/Mac

#include "../BatchALMaSS/CrashHandler.h"
#include "../BatchALMaSS/RunSetup.h"
#include "almass_window.h"
#include "run_setup_window.h"

#include <stdio.h>
#include <locale.h>  // For setlocale, LC_NUMERIC
#include <memory>
#include <string>

// ImGui headers
#include "imgui.h"
#include "implot.h"

// Platform-specific includes
#ifdef _WIN32
    #include <d3d11.h>
    #include <tchar.h>
    #include "imgui_impl_win32.h"
    #include "imgui_impl_dx11.h"

    // Data for DirectX 11
    static ID3D11Device*            g_pd3dDevice = nullptr;
    static ID3D11DeviceContext*     g_pd3dDeviceContext = nullptr;
    static IDXGISwapChain*          g_pSwapChain = nullptr;
    static bool                     g_SwapChainOccluded = false;
    static UINT                     g_ResizeWidth = 0, g_ResizeHeight = 0;
    static ID3D11RenderTargetView*  g_mainRenderTargetView = nullptr;

    // Forward declarations
    bool CreateDeviceD3D(HWND hWnd);
    void CleanupDeviceD3D();
    void CreateRenderTarget();
    void CleanupRenderTarget();
    LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#else
    #include <SDL2/SDL.h>
    #if defined(__APPLE__)
        #include <OpenGL/gl.h>
    #else
        #include <GL/gl.h>
    #endif
    #include "imgui_impl_sdl2.h"
    #include "imgui_impl_opengl3.h"
#endif

char** m_argv = nullptr;

/** \brief Creates the main window; the configuration file is read here, relative to the current (run) folder. */
static std::unique_ptr<ALMaSSWindow> CreateMainWindow(const std::string& a_configurationFile, const std::string& a_errorFileName)
{
    printf("Running with config file: %s\n", a_configurationFile.c_str());
    printf("Error file: %s\n", a_errorFileName.c_str());
    printf("Run folder: %s\n", RunSetup::CurrentFolder().c_str());
    return std::make_unique<ALMaSSWindow>(a_configurationFile.c_str(), a_errorFileName.c_str());
}

#ifdef _WIN32
// Global accessor implementations for DirectX device/context (for MapRenderer)
ID3D11Device* GetD3D11Device()
{
    return g_pd3dDevice;
}

ID3D11DeviceContext* GetD3D11DeviceContext()
{
    return g_pd3dDeviceContext;
}

// Windows DirectX 11 version
int main(int argc, char* argv[])
{
    m_argv = argv;
    RunSetup::InitThreads();
    // almass_imgui [configuration file [error file]]; without them TIALMaSSConfig.cfg and ErrorFile.txt in the
    // current folder. When the configuration file is not found, a window lets the user choose the run folder and
    // configuration file before the main window opens.
    const std::string configurationFile = argc > 1 ? argv[1] : RunSetup::kDefaultConfigFile;
    const std::string errorFileName = argc > 2 ? argv[2] : RunSetup::kDefaultErrorFile;
    const bool chooseRunSetup = !RunSetup::FileExists(configurationFile);

    // Write a crash report with a stack trace if the program stops unexpectedly
    CrashHandler_Install(argc, argv);

    // Set numeric locale
    setlocale(LC_NUMERIC, "C");

    // Create application window
    WNDCLASSEXW wc = {
        sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L,
        GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr,
        L"ALMaSS", nullptr
    };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(
        wc.lpszClassName,
        L"ALMaSS - Animal Landscape and Man Simulation System",
        WS_OVERLAPPEDWINDOW,
        100, 100, 1920, 1080,
        nullptr, nullptr, wc.hInstance, nullptr
    );

    // Initialize Direct3D
    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    // Show the window
    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // Create the main application window now, or once the run folder and configuration file are chosen
    std::unique_ptr<ALMaSSWindow> app_window;
    RunSetupWindow run_setup(configurationFile);
    if (!chooseRunSetup) app_window = CreateMainWindow(configurationFile, errorFileName);

    // Main loop
    bool done = false;
    while (!done) {
        // Poll and handle messages
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        // Handle window resize
        if (g_ResizeWidth != 0 && g_ResizeHeight != 0) {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        // Start the Dear ImGui frame
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // Render application window, or the run folder chooser until a configuration file is chosen
        if (app_window) {
            app_window->render();
        }
        else {
            const RunSetupWindow::Result choice = run_setup.Draw();
            if (choice == RunSetupWindow::Result::Start) app_window = CreateMainWindow(run_setup.ConfigFile(), errorFileName);
            else if (choice == RunSetupWindow::Result::Quit) done = true;
        }

        // Rendering
        ImGui::Render();
        const float clear_color[4] = { 0.1f, 0.1f, 0.1f, 1.0f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        // Present
        HRESULT hr = g_pSwapChain->Present(1, 0);   // Present with vsync
        g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
    }

    // Cleanup
    if (app_window) app_window->shutdown();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}

// Win32 message handler
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED)
            return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam);
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) // Disable ALT application menu
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}

// Helper functions for DirectX 11
bool CreateDeviceD3D(HWND hWnd)
{
    // Setup swap chain
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    #ifdef _DEBUG
    createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
    #endif

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags,
        featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain,
        &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext
    );
    if (res == DXGI_ERROR_UNSUPPORTED) // Try high-performance WARP software driver if hardware is not available.
        res = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags,
            featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain,
            &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext
        );
    // HRESULT can report a successful status other than S_OK.  Treat only
    // actual failures as initialization errors.
    if (FAILED(res)) {
        char message[160];
        snprintf(message, sizeof(message),
            "Unable to initialize Direct3D 11 (HRESULT 0x%08lX).",
            static_cast<unsigned long>(res));
        fprintf(stderr, "%s\n", message);
        ::OutputDebugStringA(message);
        ::OutputDebugStringA("\n");
        ::MessageBoxA(nullptr, message, "ALMaSS graphics initialization failed", MB_OK | MB_ICONERROR);
        return false;
    }

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

#else
// Linux/Mac SDL2 + OpenGL version
int main(int argc, char* argv[])
{
    m_argv = argv;
    RunSetup::InitThreads();
    // almass_imgui [configuration file [error file]]; without them TIALMaSSConfig.cfg and ErrorFile.txt in the
    // current folder. When the configuration file is not found, a window lets the user choose the run folder and
    // configuration file before the main window opens.
    const std::string configurationFile = argc > 1 ? argv[1] : RunSetup::kDefaultConfigFile;
    const std::string errorFileName = argc > 2 ? argv[2] : RunSetup::kDefaultErrorFile;
    const bool chooseRunSetup = !RunSetup::FileExists(configurationFile);

    // Write a crash report with a stack trace if the program stops unexpectedly
    CrashHandler_Install(argc, argv);

    // Set numeric locale (same as Qt version)
    setlocale(LC_NUMERIC, "C");

    // Initialize SDL2
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        printf("Error: SDL_Init(): %s\n", SDL_GetError());
        return -1;
    }

    // Setup OpenGL context for ImGui
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    // Create window
    SDL_WindowFlags window_flags = (SDL_WindowFlags)(
        SDL_WINDOW_OPENGL |
        SDL_WINDOW_RESIZABLE |
        SDL_WINDOW_ALLOW_HIGHDPI
    );

    SDL_Window* window = SDL_CreateWindow(
        "ALMaSS - Animal Landscape and Man Simulation System",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1920, 1080,
        window_flags
    );

    if (!window) {
        printf("Error: SDL_CreateWindow(): %s\n", SDL_GetError());
        return -1;
    }

    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1); // Enable vsync

    // Initialize ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Setup ImGui style
    ImGui::StyleColorsDark();

    // Setup Platform/Renderer backends
    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init("#version 330");

    // Create the main application window now, or once the run folder and configuration file are chosen
    std::unique_ptr<ALMaSSWindow> app_window;
    RunSetupWindow run_setup(configurationFile);
    if (!chooseRunSetup) app_window = CreateMainWindow(configurationFile, errorFileName);

    // Main loop
    bool running = true;
    SDL_Event event;

    while (running) {
        // Poll events
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);

            if (event.type == SDL_QUIT) {
                running = false;
            }

            if (event.type == SDL_WINDOWEVENT &&
                event.window.event == SDL_WINDOWEVENT_CLOSE) {
                running = false;
            }

            // Pass events to application window (cast to void* for platform independence)
            if (app_window) app_window->handleEvent(&event);
        }

        // Start ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        // Render application window, or the run folder chooser until a configuration file is chosen
        if (app_window) {
            app_window->render();
        }
        else {
            const RunSetupWindow::Result choice = run_setup.Draw();
            if (choice == RunSetupWindow::Result::Start) app_window = CreateMainWindow(run_setup.ConfigFile(), errorFileName);
            else if (choice == RunSetupWindow::Result::Quit) running = false;
        }

        // ImGui Rendering
        ImGui::Render();
        glViewport(0, 0, (int)io.DisplaySize.x, (int)io.DisplaySize.y);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        SDL_GL_SwapWindow(window);
    }

    // Cleanup
    if (app_window) app_window->shutdown();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();

    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
#endif
