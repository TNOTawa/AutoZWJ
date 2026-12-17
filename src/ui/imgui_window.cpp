#include "imgui_window.h"
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include "ui_components.h"
#include "ui/ui_config.h"
#include "ui/effect_chain_editor.h"
#include "ui/font_support.h"
#include "plugin.h"
#include "resources/autozwj_resource.h"
#include <d3d11.h>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cwctype>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#ifdef _MSC_VER
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#endif

static HWND g_imgui_hwnd = nullptr;
static ID3D11Device* g_d3d_device = nullptr;
static ID3D11DeviceContext* g_d3d_context = nullptr;
static IDXGISwapChain* g_swap_chain = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static bool g_visible = false;
static bool g_initialized = false;
static bool g_rendering = false;
static bool g_apply_preferences_requested = false;
static float g_dpi_scale = 1.0f;          // 当前显示器缩放（1.0 = 96 DPI）
static float g_applied_font_size = 0.0f;  // 已写入样式的字号
static bool (*g_on_generate)() = nullptr;
static WNDCLASSEXW g_wc = {};
ImFont* g_font_normal = nullptr;
ImFont* g_font_bold = nullptr;

static constexpr wchar_t k_window_class_name[] = L"AutoZWJ_Window";
static constexpr wchar_t k_window_title[] = L"AutoZWJ";

#define TIMER_RENDER 1

// ---- DPI ----
// 宿主 AviUtl2 是 Per-Monitor V2 进程，插件窗口不会被系统拉伸，
// 因此字号与内间距必须自己按显示器缩放，否则高 DPI 下整窗偏小
static float window_dpi_scale() {
    if (!g_imgui_hwnd) return 1.0f;
    const float scale = ImGui_ImplWin32_GetDpiScaleForHwnd(g_imgui_hwnd);
    return scale > 0.0f ? scale : 1.0f;
}

// 偏好中的窗口尺寸是 96 DPI 逻辑值
static int scale_px(int logical, float scale) {
    return static_cast<int>(std::lround(static_cast<double>(logical) * scale));
}

// ScaleAllSizes 是累乘的，故每次都从基准主题重新写入再缩放
static void apply_ui_scale(float scale) {
    ImGuiStyle& style = ImGui::GetStyle();
    UI::ApplyTheme(style);
    style.FontScaleDpi = scale;
    if (scale != 1.0f) style.ScaleAllSizes(scale);
}

// 用户拖动窗口后回写偏好尺寸，避免后续任何设置变更把窗口拉回陈旧大小
static void remember_window_size() {
    if (!g_initialized || !g_imgui_hwnd) return;
    if (IsIconic(g_imgui_hwnd) || IsZoomed(g_imgui_hwnd)) return;
    const float scale = window_dpi_scale();  // 以窗口所在显示器为准，避免用到过期的缩放值
    if (scale <= 0.0f) return;
    RECT rc = {};
    if (!GetWindowRect(g_imgui_hwnd, &rc)) return;
    const int logical_w = static_cast<int>(std::lround((rc.right - rc.left) / scale));
    const int logical_h = static_cast<int>(std::lround((rc.bottom - rc.top) / scale));
    if (logical_w == preferences().window_width && logical_h == preferences().window_height) return;
    preferences().window_width =
        std::clamp(logical_w, Preferences::kMinWindowWidth, Preferences::kMaxWindowWidth);
    preferences().window_height =
        std::clamp(logical_h, Preferences::kMinWindowHeight, Preferences::kMaxWindowHeight);
    preferences_save();
}

static bool path_exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static std::wstring lower_wide(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t c) { return std::towlower(c); });
    return value;
}

static std::wstring find_installed_font_path(const std::wstring& requested) {
    if (requested.empty()) return L"";
    const std::wstring wanted = lower_wide(requested);
    const HKEY roots[] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    for (HKEY root : roots) {
        HKEY key = nullptr;
        if (RegOpenKeyExW(root, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", 0, KEY_READ, &key) != ERROR_SUCCESS) continue;
        for (DWORD index = 0;; index++) {
            wchar_t value_name[512] = {};
            wchar_t value[512] = {};
            DWORD name_len = 512;
            DWORD value_len = sizeof(value);
            DWORD type = 0;
            if (RegEnumValueW(key, index, value_name, &name_len, nullptr, &type,
                              reinterpret_cast<LPBYTE>(value), &value_len) != ERROR_SUCCESS) break;
            std::wstring label = lower_wide(value_name);
            size_t suffix = label.find(L" (");
            if (label.find(wanted) == std::wstring::npos &&
                wanted.find(label.substr(0, suffix == std::wstring::npos ? label.size() : suffix)) == std::wstring::npos) continue;
            std::wstring path = value;
            if (path.find(L':') == std::wstring::npos) {
                wchar_t windir[MAX_PATH] = {};
                GetWindowsDirectoryW(windir, MAX_PATH);
                path = std::wstring(windir) + L"\\Fonts\\" + path;
            }
            RegCloseKey(key);
            if (path_exists(path)) return path;
        }
        RegCloseKey(key);
    }
    return L"";
}

static std::wstring configured_font_name() {
    if (!preferences().font_name.empty()) return preferences().font_name;
    std::wstring name;
    host_get_default_font(name);
    return name;
}

// 简体中文字形缺字时的补字字体（微软雅黑）
static std::wstring chinese_fallback_path() {
    std::wstring path = find_installed_font_path(L"Microsoft YaHei");
    if (!path.empty()) return path;
    return L"C:\\Windows\\Fonts\\msyh.ttc";
}

static void load_imgui_fonts() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->ClearFonts();
    g_font_normal = nullptr;
    g_font_bold = nullptr;
    static const ImWchar ranges[] = {
        0x0020, 0x00FF, 0x2000, 0x206F, 0x3000, 0x30FF,
        0x31F0, 0x31FF, 0xFF00, 0xFFEF, 0x4E00, 0x9FFF, 0
    };
    const float font_size = preferences().font_size;
    std::wstring configured_name = configured_font_name();
    std::wstring primary_path = find_installed_font_path(configured_name);
    const std::wstring fallback_path = chinese_fallback_path();
    if (primary_path.empty()) primary_path = fallback_path;
    if (path_exists(primary_path)) {
        const std::string primary_utf8 = wide_to_utf8(primary_path);
        g_font_normal = io.Fonts->AddFontFromFileTTF(primary_utf8.c_str(), font_size, nullptr, ranges);
        // 主字体缺少简体字形时界面会显示为问号，合并微软雅黑补字
        const bool needs_fallback = !font_covers_text(configured_name, kChineseUiProbeText);
        if (g_font_normal && needs_fallback && lower_wide(primary_path) != lower_wide(fallback_path) && path_exists(fallback_path)) {
            ImFontConfig fallback_cfg;
            fallback_cfg.MergeMode = true;
            const std::string fallback_utf8 = wide_to_utf8(fallback_path);
            io.Fonts->AddFontFromFileTTF(fallback_utf8.c_str(), font_size, &fallback_cfg, ranges);
        }
    }
    if (!g_font_normal) {
        ImFontConfig config;
        config.SizePixels = font_size;
        g_font_normal = io.Fonts->AddFontDefault(&config);
    }
    g_font_bold = g_font_normal;
    io.FontDefault = g_font_normal;
    ImGui::GetStyle().FontSizeBase = font_size;
    g_applied_font_size = font_size;
}

static bool create_render_target() {
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    ID3D11Texture2D* bb = nullptr;
    HRESULT hr = g_swap_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb);
    if (FAILED(hr) || !bb) return false;
    hr = g_d3d_device->CreateRenderTargetView(bb, nullptr, &g_rtv);
    bb->Release();
    return SUCCEEDED(hr) && g_rtv;
}

static bool create_device_and_swapchain() {
    RECT rc;
    GetClientRect(g_imgui_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0) w = 900;
    if (h <= 0) h = 650;

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = w;
    sd.BufferDesc.Height = h;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = g_imgui_hwnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL feature_level;
    const D3D_FEATURE_LEVEL feature_levels[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0,
    };

    UINT create_flags = 0;
#ifdef _DEBUG
    create_flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, create_flags,
        feature_levels, 3, D3D11_SDK_VERSION,
        &sd, &g_swap_chain, &g_d3d_device, &feature_level, &g_d3d_context);
    if (FAILED(hr)) return false;

    return create_render_target();
}

static void cleanup_device() {
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    if (g_swap_chain) { g_swap_chain->Release(); g_swap_chain = nullptr; }
    if (g_d3d_context) { g_d3d_context->Release(); g_d3d_context = nullptr; }
    if (g_d3d_device) { g_d3d_device->Release(); g_d3d_device = nullptr; }
}

static void resize_swapchain() {
    RECT rc;
    GetClientRect(g_imgui_hwnd, &rc);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return;
    // 后台缓冲仍绑在 OM 上时 ResizeBuffers 可能失败，失败会让画面被拉伸
    g_d3d_context->OMSetRenderTargets(0, nullptr, nullptr);
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    g_swap_chain->ResizeBuffers(0, (UINT)w, (UINT)h, DXGI_FORMAT_UNKNOWN, 0);
    create_render_target();
}

static void render_frame() {
    if (!g_visible || !g_initialized || !g_rtv) return;
    if (g_rendering) return;
    g_rendering = true;

    MSG msg;
    while (PeekMessageW(&msg, g_imgui_hwnd, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    // 显示器缩放与字号：1.92+ 的动态字体图集按需栅格化，
    // 改字号只需更新 FontSizeBase，不必重建字体集
    const float dpi_scale = window_dpi_scale();
    if (dpi_scale != g_dpi_scale) {
        g_dpi_scale = dpi_scale;
        apply_ui_scale(g_dpi_scale);
    }
    if (preferences().font_size != g_applied_font_size) {
        g_applied_font_size = preferences().font_size;
        ImGui::GetStyle().FontSizeBase = g_applied_font_size;
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImGuiIO& io = ImGui::GetIO();
    RECT crc;
    if (GetClientRect(g_imgui_hwnd, &crc)) {
        io.DisplaySize.x = (float)(crc.right - crc.left);
        io.DisplaySize.y = (float)(crc.bottom - crc.top);
    }
    if (io.DisplaySize.x <= 0) io.DisplaySize.x = 900;
    if (io.DisplaySize.y <= 0) io.DisplaySize.y = 650;

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::Begin("AutoZWJ_Main", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_MenuBar);

    render_nav_bar();

    if (g_current_page == AppPage::Import) {
        render_import_page();
    } else {
        render_config_page();
    }

    ImGui::End();
    ImGui::Render();

    float clear_color[4] = { UI::COL_BG_DEEPEST.x, UI::COL_BG_DEEPEST.y, UI::COL_BG_DEEPEST.z, 1.0f };
    g_d3d_context->OMSetRenderTargets(1, &g_rtv, nullptr);
    g_d3d_context->ClearRenderTargetView(g_rtv, clear_color);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    g_swap_chain->Present(1, 0);

    if (g_apply_preferences_requested) {
        g_apply_preferences_requested = false;
        load_imgui_fonts();  // 仅字体名/主题变化需要重建字体集
    }

    g_rendering = false;
}

LRESULT CALLBACK imgui_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (g_initialized) {
        ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp);
    }

    switch (msg) {
    case WM_SIZE:
        if (g_swap_chain && g_d3d_device && wp != SIZE_MINIMIZED) {
            resize_swapchain();
        }
        // 最大化/最小化不覆盖偏好尺寸
        if (wp == SIZE_RESTORED) remember_window_size();
        return 0;

    case WM_EXITSIZEMOVE:
        remember_window_size();
        break;

    case WM_DPICHANGED:
        // Per-Monitor V2 下系统不替窗口换算尺寸，需按建议矩形重排，
        // 否则窗口在不同缩放的显示器之间移动后逻辑尺寸会变化
        if (g_initialized) {
            const UINT new_dpi = LOWORD(wp);  // 先更新缩放值，随后的回写才是逻辑尺寸
            if (new_dpi > 0) g_dpi_scale = static_cast<float>(new_dpi) / 96.0f;
            const RECT* suggested = reinterpret_cast<const RECT*>(lp);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                suggested->right - suggested->left, suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;

    case WM_TIMER:
        if (wp == TIMER_RENDER) {
            render_frame();
            return 0;
        }
        break;

    case WM_PAINT:
        render_frame();
        ValidateRect(hwnd, nullptr);
        return 0;

    case WM_CLOSE:
        imgui_window_hide();
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_RENDER);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool imgui_window_init(HINSTANCE hinst, HWND host_window) {
    if (g_initialized) return true;

    g_wc.cbSize = sizeof(WNDCLASSEXW);
    g_wc.lpszClassName = k_window_class_name;
    g_wc.lpfnWndProc = imgui_wnd_proc;
    g_wc.hInstance = hinst;
    g_wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    g_wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    g_wc.hIcon = (HICON)LoadImageW(hinst, MAKEINTRESOURCEW(IDI_AUTOZWJ), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    g_wc.hIconSm = (HICON)LoadImageW(hinst, MAKEINTRESOURCEW(IDI_AUTOZWJ), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    if (!RegisterClassExW(&g_wc)) return false;

    g_imgui_hwnd = CreateWindowExW(
        0, k_window_class_name, k_window_title,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, preferences().window_width, preferences().window_height,
        host_window, nullptr, hinst, nullptr);
    if (!g_imgui_hwnd) return false;

    SetWindowTextW(g_imgui_hwnd, k_window_title);
    SendMessageW(g_imgui_hwnd, WM_SETICON, ICON_BIG, (LPARAM)g_wc.hIcon);
    SendMessageW(g_imgui_hwnd, WM_SETICON, ICON_SMALL, (LPARAM)g_wc.hIconSm);

    // 偏好尺寸是 96 DPI 逻辑值，窗口按当前显示器缩放创建（显示前修正，避免闪烁）
    g_dpi_scale = window_dpi_scale();
    SetWindowPos(g_imgui_hwnd, nullptr, 0, 0,
        scale_px(preferences().window_width, g_dpi_scale),
        scale_px(preferences().window_height, g_dpi_scale),
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    ShowWindow(g_imgui_hwnd, SW_SHOW);
    UpdateWindow(g_imgui_hwnd);

    if (!create_device_and_swapchain()) {
        DestroyWindow(g_imgui_hwnd);
        g_imgui_hwnd = nullptr;
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;

    load_imgui_fonts();

    apply_ui_scale(g_dpi_scale);

    ImGui_ImplWin32_Init(g_imgui_hwnd);
    ImGui_ImplDX11_Init(g_d3d_device, g_d3d_context);

    SetTimer(g_imgui_hwnd, TIMER_RENDER, 16, nullptr);

    ShowWindow(g_imgui_hwnd, SW_HIDE);

    g_initialized = true;
    return true;
}

void imgui_window_show() {
    if (!g_initialized) return;
    if (!g_app.scene.valid) sync_scene_info();
    g_current_page = AppPage::Config;
    g_show_effect_editor = preferences().effect_editor_default;
    g_app.current_template_index = 0;
    if (!g_app.templates.empty()) {
        load_template_data(0);
    } else {
        g_param_bakes.clear();
        g_presets.clear();
        g_template_effects.clear();
    }
    refresh_template_effects();
    sync_presets_from_config();
    ShowWindow(g_imgui_hwnd, SW_SHOW);
    SetForegroundWindow(g_imgui_hwnd);
    g_visible = true;
    InvalidateRect(g_imgui_hwnd, nullptr, FALSE);
    SetWindowTextW(g_imgui_hwnd, k_window_title);
    render_frame();
}

void imgui_window_reload_fonts() {
    if (!g_initialized) return;
    g_apply_preferences_requested = true;
}

void imgui_window_apply_window_size() {
    if (!g_initialized) return;
    SetWindowPos(g_imgui_hwnd, nullptr, 0, 0,
        scale_px(preferences().window_width, g_dpi_scale),
        scale_px(preferences().window_height, g_dpi_scale),
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void imgui_window_show_import_page() {
    if (!g_initialized) return;
    if (!g_app.scene.valid) sync_scene_info();
    g_current_page = AppPage::Import;
    ShowWindow(g_imgui_hwnd, SW_SHOW);
    SetForegroundWindow(g_imgui_hwnd);
    g_visible = true;
    InvalidateRect(g_imgui_hwnd, nullptr, FALSE);
    SetWindowTextW(g_imgui_hwnd, k_window_title);
    render_frame();
}

void imgui_window_discard_project() {
    g_visible = false;
    if (g_imgui_hwnd) ShowWindow(g_imgui_hwnd, SW_HIDE);
    g_template_effects.clear();
    g_param_bakes.clear();
    g_presets.clear();
    g_template_effects_dirty = true;
    g_highlight_timer = 0;
    g_highlight_param_id.clear();
}

void imgui_window_hide() {
    if (!g_visible) return;
    save_current_template_data();
    for (const auto& template_session : g_app.templates) {
        capture_template_memory(g_app.config_memory, template_session);
    }
    if (g_host.edit_handle) {
        g_host.edit_handle->call_edit_section_param(nullptr, [](void*, EDIT_SECTION* edit) {
            flush_project_file_state(edit, g_app, g_host);
        });
    }
    g_visible = false;
    if (g_imgui_hwnd) ShowWindow(g_imgui_hwnd, SW_HIDE);
}

bool imgui_window_is_visible() { return g_visible; }

void imgui_window_set_generate_callback(bool (*cb)()) { g_on_generate = cb; }

bool imgui_window_trigger_generate() {
    if (g_on_generate) return g_on_generate();
    return false;
}

void imgui_window_shutdown() {
    g_visible = false;
    if (g_imgui_hwnd) {
        KillTimer(g_imgui_hwnd, TIMER_RENDER);
    }
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    cleanup_device();
    if (g_imgui_hwnd) { DestroyWindow(g_imgui_hwnd); g_imgui_hwnd = nullptr; }
    UnregisterClassW(k_window_class_name, g_wc.hInstance);
    g_initialized = false;
}

void imgui_window_pump_messages() {
    if (!g_visible || !g_initialized) return;
    MSG msg;
    while (PeekMessageW(&msg, g_imgui_hwnd, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}
