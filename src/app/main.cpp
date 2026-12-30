#include "ui.h"
#include "core/util.h"
#include "core/policy.h"
#include "core/process.h"
#include <d3d11.h>
#include <dwmapi.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <shellapi.h>
// The Quest programs use this same window with their own names.
#ifndef APP_NAME
#define APP_NAME "Anarchy Checker"
#define APP_TITLE L"Anarchy Checker v3"
#define APP_CLASS L"AnarchyChecker"
#define APP_MUTEX L"Global\\AnarchyCheckerV3"
#define APP_VERSION anarchy::policy::kVersion
#endif
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
static ID3D11Device* dev; static ID3D11DeviceContext* ctx; static IDXGISwapChain* chain; static ID3D11RenderTargetView* rtv; static UINT newW, newH; static float newScale; static double lastInput;
static void target() { ID3D11Texture2D* b = nullptr; if (SUCCEEDED(chain->GetBuffer(0, IID_PPV_ARGS(&b))) && b) { dev->CreateRenderTargetView(b, nullptr, &rtv); b->Release(); } }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN || (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST)) lastInput = anarchy::nowSeconds(); if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
    switch (m) { case WM_SIZE: if (w != SIZE_MINIMIZED) { newW = LOWORD(l); newH = HIWORD(l); } return 0; case WM_CLOSE: if (anarchy::ui::confirmClose()) DestroyWindow(h); return 0; case WM_DESTROY: PostQuitMessage(0); return 0; case WM_GETMINMAXINFO: { float s = GetDpiForWindow(h) / 96.f; ((MINMAXINFO*)l)->ptMinTrackSize = { (LONG)(960 * s), (LONG)(620 * s) }; return 0; }
        case WM_DPICHANGED: { newScale = LOWORD(w) / 96.f; auto r = (RECT*)l; SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; } } return DefWindowProcW(h, m, w, l);
}
static LONG WINAPI crashed(EXCEPTION_POINTERS* e) { auto t = anarchy::fmt(APP_NAME " %s stopped working\r\ncode %08lx at %p (program starts at %p)\r\n%s UTC\r\n", APP_VERSION, e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress, (void*)GetModuleHandleW(nullptr), anarchy::timeText(anarchy::unixNow()).c_str()); anarchy::writeText(anarchy::join(anarchy::dataDir(), L"last-crash.txt"), t); return EXCEPTION_CONTINUE_SEARCH; }
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    SetDllDirectoryW(L""); SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS); SetUnhandledExceptionFilter(crashed);
#ifdef APP_FOLDER
    anarchy::overrideDataDir(anarchy::join(anarchy::env(L"LOCALAPPDATA"), APP_FOLDER));
#endif
    CreateDirectoryW(anarchy::dataDir().c_str(), nullptr); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HANDLE one = CreateMutexW(nullptr, FALSE, APP_MUTEX); if (GetLastError() == ERROR_ALREADY_EXISTS || (!one && GetLastError() == ERROR_ACCESS_DENIED)) { if (HWND h = FindWindowW(APP_CLASS, nullptr)) { ShowWindow(h, SW_RESTORE); SetForegroundWindow(h); } return 0; }
    int page = 0, argc = 0; if (auto a = CommandLineToArgvW(GetCommandLineW(), &argc)) { for (int i = 1; i + 1 < argc; i++) if (!wcscmp(a[i], L"--page")) page = _wtoi(a[i + 1]); LocalFree(a); }
    WNDCLASSEXW wc{}; wc.cbSize = sizeof wc; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); wc.hIconSm = wc.hIcon; wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW); wc.lpszClassName = APP_CLASS; wc.hbrBackground = CreateSolidBrush(RGB(7, 16, 31)); RegisterClassExW(&wc); float scale = std::max(1.f, GetDpiForSystem() / 96.f);
    HWND h = CreateWindowExW(0, wc.lpszClassName, APP_TITLE, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, (int)(1180 * scale), (int)(780 * scale), nullptr, nullptr, inst, nullptr); BOOL dark = TRUE; DwmSetWindowAttribute(h, 20, &dark, sizeof dark); COLORREF cap = RGB(10, 22, 41); DwmSetWindowAttribute(h, 35, &cap, sizeof cap);
    DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount = 2; sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow = h; sd.SampleDesc.Count = 1; sd.Windowed = TRUE; sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD; const D3D_FEATURE_LEVEL lv[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 }; HRESULT hr = E_FAIL; for (auto t : { D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP }) if (SUCCEEDED(hr = D3D11CreateDeviceAndSwapChain(nullptr, t, nullptr, 0, lv, 2, D3D11_SDK_VERSION, &sd, &chain, &dev, nullptr, &ctx))) break;
    if (FAILED(hr)) { MessageBoxW(h, L"Direct3D 11 could not be started. Update the graphics driver and try again.", APP_TITLE, MB_ICONERROR); return 1; } target(); IMGUI_CHECKVERSION(); ImGui::CreateContext(); ImGui::GetIO().IniFilename = nullptr; ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; ImGui_ImplWin32_Init(h); ImGui_ImplDX11_Init(dev, ctx); anarchy::hardenSelf(); anarchy::ui::init(scale, page); ShowWindow(h, SW_SHOW); lastInput = anarchy::nowSeconds(); bool run = true;
    while (run) {
        // Draw only as often as somebody can see it. While the game has the screen this is twice a second, so the GPU stays free.
        bool front = GetForegroundWindow() == h, recent = anarchy::nowSeconds() - lastInput < 1.5; DWORD wait = IsIconic(h) ? 1000 : !front ? 500 : recent || anarchy::ui::wantsAnimation() ? 0 : 120; if (wait) MsgWaitForMultipleObjects(0, nullptr, FALSE, wait, QS_ALLINPUT);
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); if (m.message == WM_QUIT) run = false; } if (!run) break; if (IsIconic(h)) continue;
        if (newScale) { ImGui_ImplDX11_InvalidateDeviceObjects(); anarchy::ui::loadFonts(newScale); anarchy::ui::style(newScale); newScale = 0; } if (newW && newH) { if (rtv) { rtv->Release(); rtv = nullptr; } chain->ResizeBuffers(0, newW, newH, DXGI_FORMAT_UNKNOWN, 0); newW = newH = 0; target(); }
        ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame(); anarchy::ui::frame(); ImGui::Render(); const float bg[4] = { .027f, .063f, .122f, 1 }; ctx->OMSetRenderTargets(1, &rtv, nullptr); ctx->ClearRenderTargetView(rtv, bg); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); if (chain->Present(1, 0) == DXGI_STATUS_OCCLUDED) Sleep(100); }
    anarchy::ui::shutdown(); ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(); if (rtv) rtv->Release(); chain->Release(); ctx->Release(); dev->Release(); return 0;
}
