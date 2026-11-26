// engine_window_win32.cpp - Engine-owned Win32 window lifecycle and dispatch.

#include "engine_window.h"
#include "engine_window_resource.h"
#include "engine_platform_settings_win32.h"

#include <windows.h>

namespace {

struct WindowState {
    WindowState* next;
    HWND native_window;
    HWND original_window;
    HINSTANCE instance;
    EngineWindowEventCallbackV1 event_callback;
    void* event_context;
    DWORD extended_style;
    uint32_t create_flags;
    ATOM class_atom;
    BOOL display_mode_changed;
    wchar_t display_device_name[CCHDEVICENAME];
    wchar_t class_name[40];
};

WindowState* g_windows = nullptr;
volatile LONG g_next_class_id = 0;

void clear_bytes(void* destination, size_t count) {
    volatile unsigned char* bytes =
        static_cast<volatile unsigned char*>(destination);
    for (size_t i = 0; i < count; ++i) bytes[i] = 0;
}

void copy_bytes(void* destination, const void* source, size_t count) {
    volatile unsigned char* out =
        static_cast<volatile unsigned char*>(destination);
    const volatile unsigned char* in =
        static_cast<const volatile unsigned char*>(source);
    for (size_t i = 0; i < count; ++i) out[i] = in[i];
}

WindowState* find_window(EngineWindowHandle handle) {
    for (WindowState* state = g_windows; state; state = state->next) {
        if (state->original_window == static_cast<HWND>(handle)) return state;
    }
    return nullptr;
}

void emit_event(WindowState* state, uint32_t event_type, uint32_t value,
                uint32_t flags) {
    if (state && state->event_callback) {
        state->event_callback(event_type, value, flags, state->event_context);
    }
}

void make_class_name(wchar_t* out, size_t capacity) {
    static const wchar_t prefix[] = L"EngineWindow_";
    static const wchar_t digits[] = L"0123456789ABCDEF";
    const size_t prefix_length = sizeof(prefix) / sizeof(prefix[0]) - 1;
    for (size_t i = 0; i < prefix_length && i + 1 < capacity; ++i)
        out[i] = prefix[i];

    const uint32_t id = static_cast<uint32_t>(InterlockedIncrement(&g_next_class_id));
    for (uint32_t i = 0; i < 8 && prefix_length + i + 1 < capacity; ++i) {
        const uint32_t shift = (7 - i) * 4;
        out[prefix_length + i] = digits[(id >> shift) & 0x0fu];
    }
    const size_t terminator = prefix_length + 8;
    if (terminator < capacity) out[terminator] = L'\0';
}

HICON load_application_icon(HINSTANCE instance, int width, int height) {
    return static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(IDI_VOODKA_APPLICATION), IMAGE_ICON,
        width, height, LR_DEFAULTCOLOR | LR_SHARED));
}

void set_dpi_application_icons(HWND window, WindowState* state, UINT dpi) {
    if (!window || !state || dpi == 0) return;
    const int large_size = MulDiv(32, static_cast<int>(dpi), 96);
    const int small_size = MulDiv(16, static_cast<int>(dpi), 96);
    const HICON large_icon = load_application_icon(
        state->instance, large_size, large_size);
    const HICON small_icon = load_application_icon(
        state->instance, small_size, small_size);
    if (large_icon) {
        SetClassLongPtrW(window, GCLP_HICON,
                         reinterpret_cast<LONG_PTR>(large_icon));
        SendMessageW(window, WM_SETICON, ICON_BIG,
                     reinterpret_cast<LPARAM>(large_icon));
    }
    if (small_icon) {
        SetClassLongPtrW(window, GCLP_HICONSM,
                         reinterpret_cast<LONG_PTR>(small_icon));
        SendMessageW(window, WM_SETICON, ICON_SMALL,
                     reinterpret_cast<LPARAM>(small_icon));
    }
}

struct MonitorBoundsSearch {
    const wchar_t* requested_device;
    RECT monitor_rect;
    RECT work_rect;
    wchar_t device[CCHDEVICENAME];
    bool found_requested;
    bool found_primary;
};

BOOL CALLBACK find_monitor_bounds(HMONITOR monitor, HDC, LPRECT, LPARAM context) {
    auto* search = reinterpret_cast<MonitorBoundsSearch*>(context);
    if (!search) return TRUE;
    MONITORINFOEXW info;
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return TRUE;
    const bool primary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
    const bool requested = search->requested_device &&
        search->requested_device[0] &&
        CompareStringOrdinal(search->requested_device, -1, info.szDevice, -1,
                             TRUE) == CSTR_EQUAL;
    if (requested || (!search->requested_device && primary)) {
        search->monitor_rect = info.rcMonitor;
        search->work_rect = info.rcWork;
        lstrcpynW(search->device, info.szDevice, CCHDEVICENAME);
        search->found_requested = true;
        return FALSE;
    }
    if (primary) {
        search->monitor_rect = info.rcMonitor;
        search->work_rect = info.rcWork;
        lstrcpynW(search->device, info.szDevice, CCHDEVICENAME);
        search->found_primary = true;
    }
    return TRUE;
}

bool get_monitor_bounds(const wchar_t* requested_device,
                        RECT* monitor_rect, RECT* work_rect,
                        wchar_t* resolved_device) {
    if (!monitor_rect || !work_rect) return false;
    MonitorBoundsSearch search;
    clear_bytes(&search, sizeof(search));
    search.requested_device = requested_device;
    EnumDisplayMonitors(nullptr, nullptr, find_monitor_bounds,
                        reinterpret_cast<LPARAM>(&search));
    if (!search.found_requested && !search.found_primary) {
        search.monitor_rect.left = 0;
        search.monitor_rect.top = 0;
        search.monitor_rect.right = GetSystemMetrics(SM_CXSCREEN);
        search.monitor_rect.bottom = GetSystemMetrics(SM_CYSCREEN);
        search.work_rect = search.monitor_rect;
        lstrcpynW(search.device, L"\\.\\DISPLAY1", CCHDEVICENAME);
    }
    *monitor_rect = search.monitor_rect;
    *work_rect = search.work_rect;
    if (resolved_device)
        lstrcpynW(resolved_device, search.device, CCHDEVICENAME);
    return monitor_rect->right > monitor_rect->left &&
           monitor_rect->bottom > monitor_rect->top;
}

LRESULT CALLBACK engine_window_proc(HWND window, UINT message,
                                    WPARAM wparam, LPARAM lparam) {
    WindowState* state = reinterpret_cast<WindowState*>(
        GetWindowLongPtrW(window, GWLP_USERDATA));

    if (message == WM_NCCREATE) {
        const CREATESTRUCTW* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
        state = create ? static_cast<WindowState*>(create->lpCreateParams) : nullptr;
        if (!state) return FALSE;
        state->native_window = window;
        state->original_window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA,
                          reinterpret_cast<LONG_PTR>(state));
    }

    switch (message) {
    case WM_KEYDOWN: {
        const uint32_t raw_lparam = static_cast<uint32_t>(lparam);
        const uint32_t scan_code = (raw_lparam >> 16) & 0xffu;
        uint32_t flags = 0;
        if (raw_lparam & 0x40000000u) flags |= ENGINE_WINDOW_KEY_REPEAT_V1;
        if (raw_lparam & 0x01000000u) flags |= ENGINE_WINDOW_KEY_EXTENDED_V1;
        emit_event(state, ENGINE_WINDOW_EVENT_KEY_DOWN_V1,
                   scan_code & 0x7fu, flags);
        return 0;
    }
    case WM_KEYUP: {
        const uint32_t raw_lparam = static_cast<uint32_t>(lparam);
        const uint32_t scan_code = (raw_lparam >> 16) & 0xffu;
        const uint32_t flags = (raw_lparam & 0x01000000u)
                                   ? ENGINE_WINDOW_KEY_EXTENDED_V1
                                   : 0u;
        emit_event(state, ENGINE_WINDOW_EVENT_KEY_UP_V1,
                   scan_code & 0x7fu, flags);
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint;
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_DPICHANGED:
        set_dpi_application_icons(window, state, HIWORD(wparam));
        break;
    case WM_ACTIVATE:
        if (state && wparam != WA_INACTIVE &&
            (state->extended_style & WS_EX_TOPMOST) != 0) {
            SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        break;
    case WM_CLOSE:
        emit_event(state, ENGINE_WINDOW_EVENT_CLOSE_REQUESTED_V1, 0, 0);
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        emit_event(state, ENGINE_WINDOW_EVENT_DESTROYED_V1, 0, 0);
        if (state &&
            (state->create_flags &
             ENGINE_WINDOW_CREATE_POST_QUIT_ON_DESTROY_V1) != 0) {
            PostQuitMessage(0);
        }
        return 0;
    case WM_NCDESTROY: {
        const LRESULT result = DefWindowProcW(window, message, wparam, lparam);
        if (state) {
            state->native_window = nullptr;
            SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        }
        return result;
    }
    }

    return DefWindowProcW(window, message, wparam, lparam);
}

bool release_window_state(WindowState* state) {
    if (!state) return false;
    if (state->display_mode_changed) {
        ChangeDisplaySettingsExW(state->display_device_name, nullptr, nullptr,
                                 0, nullptr);
        state->display_mode_changed = FALSE;
    }
    if (state->class_atom &&
        !UnregisterClassW(state->class_name, state->instance)) return false;
    state->class_atom = 0;
    WindowState** link = &g_windows;
    while (*link && *link != state) link = &(*link)->next;
    if (*link == state) *link = state->next;
    HeapFree(GetProcessHeap(), 0, state);
    return true;
}

} // namespace

static int32_t create_window_impl(
    const EngineWindowCreateInfoV1* create_info,
    EngineWindowHandle* out_window,
    EngineWindowGeometryV1* out_geometry,
    uint32_t* out_error,
    const wchar_t* requested_monitor,
    BOOL change_display_mode,
    uint32_t requested_width,
    uint32_t requested_height) {
    if (out_window) *out_window = nullptr;
    if (out_error) *out_error = ENGINE_WINDOW_CREATE_ERROR_NONE_V1;
    if (!create_info || !out_window ||
        create_info->struct_size < sizeof(EngineWindowCreateInfoV1) ||
        !create_info->instance || !create_info->title ||
        !create_info->title[0] ||
        (create_info->layout != ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1 &&
         create_info->layout != ENGINE_WINDOW_LAYOUT_PRIMARY_MONITOR_V1) ||
        (create_info->layout == ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1 &&
         (create_info->client_width <= 0 || create_info->client_height <= 0))) {
        if (out_error) *out_error = ENGINE_WINDOW_CREATE_ERROR_INVALID_ARGUMENT_V1;
        return 0;
    }

    WindowState* state = static_cast<WindowState*>(
        HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(WindowState)));
    if (!state) {
        if (out_error) *out_error = ENGINE_WINDOW_CREATE_ERROR_ALLOCATION_V1;
        return 0;
    }
    state->instance = static_cast<HINSTANCE>(create_info->instance);
    state->event_callback = create_info->event_callback;
    state->event_context = create_info->event_context;
    state->extended_style = create_info->extended_style;
    state->create_flags = create_info->flags;
    make_class_name(state->class_name,
                    sizeof(state->class_name) / sizeof(state->class_name[0]));

    WNDCLASSEXW window_class;
    window_class.cbSize = sizeof(window_class);
    window_class.style = create_info->class_style;
    window_class.lpfnWndProc = engine_window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = state->instance;
    window_class.hIcon = load_application_icon(
        state->instance, GetSystemMetrics(SM_CXICON),
        GetSystemMetrics(SM_CYICON));
    window_class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    window_class.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    window_class.lpszMenuName = nullptr;
    window_class.lpszClassName = state->class_name;
    window_class.hIconSm = load_application_icon(
        state->instance, GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON));
    state->class_atom = RegisterClassExW(&window_class);
    if (!state->class_atom) {
        if (out_error) *out_error = ENGINE_WINDOW_CREATE_ERROR_REGISTER_CLASS_V1;
        HeapFree(GetProcessHeap(), 0, state);
        return 0;
    }
    state->next = g_windows;
    g_windows = state;

    RECT monitor_rect;
    RECT work_rect;
    wchar_t resolved_device[CCHDEVICENAME];
    resolved_device[0] = L'\0';
    if (!get_monitor_bounds(requested_monitor, &monitor_rect, &work_rect,
                            resolved_device)) {
        if (!release_window_state(state)) {
            if (out_error) *out_error = ENGINE_WINDOW_CREATE_ERROR_UNREGISTER_CLASS_V1;
        } else if (out_error) {
            *out_error = ENGINE_WINDOW_CREATE_ERROR_ADJUST_RECT_V1;
        }
        return 0;
    }

    if (change_display_mode && requested_width >= 320 &&
        requested_height >= 200) {
        DEVMODEW current_mode;
        current_mode.dmSize = sizeof(current_mode);
        if (EnumDisplaySettingsW(resolved_device, ENUM_CURRENT_SETTINGS,
                                 &current_mode) &&
            (current_mode.dmPelsWidth != requested_width ||
             current_mode.dmPelsHeight != requested_height)) {
            DEVMODEW requested_mode;
            copy_bytes(&requested_mode, &current_mode, sizeof(requested_mode));
            requested_mode.dmPelsWidth = requested_width;
            requested_mode.dmPelsHeight = requested_height;
            requested_mode.dmFields |= DM_PELSWIDTH | DM_PELSHEIGHT;
            LONG mode_result = ChangeDisplaySettingsExW(
                resolved_device, &requested_mode, nullptr,
                CDS_TEST | CDS_FULLSCREEN, nullptr);
            if (mode_result == DISP_CHANGE_SUCCESSFUL) {
                mode_result = ChangeDisplaySettingsExW(
                    resolved_device, &requested_mode, nullptr,
                    CDS_FULLSCREEN, nullptr);
            }
            if (mode_result == DISP_CHANGE_SUCCESSFUL) {
                state->display_mode_changed = TRUE;
                lstrcpynW(state->display_device_name, resolved_device,
                          CCHDEVICENAME);
                get_monitor_bounds(resolved_device, &monitor_rect, &work_rect,
                                   resolved_device);
            }
        }
    }

    RECT window_rect;
    int32_t window_width = 0;
    int32_t window_height = 0;
    if (create_info->layout == ENGINE_WINDOW_LAYOUT_PRIMARY_MONITOR_V1) {
        window_rect = monitor_rect;
        window_width = monitor_rect.right - monitor_rect.left;
        window_height = monitor_rect.bottom - monitor_rect.top;
        work_rect = monitor_rect;
    } else {
        window_rect.left = 0;
        window_rect.top = 0;
        window_rect.right = create_info->client_width;
        window_rect.bottom = create_info->client_height;
        if (!AdjustWindowRectEx(&window_rect,
                                create_info->window_style,
                                FALSE,
                                create_info->extended_style)) {
            if (!release_window_state(state)) {
                if (out_error) *out_error = ENGINE_WINDOW_CREATE_ERROR_UNREGISTER_CLASS_V1;
            } else if (out_error) {
                *out_error = ENGINE_WINDOW_CREATE_ERROR_ADJUST_RECT_V1;
            }
            return 0;
        }
        window_width = window_rect.right - window_rect.left;
        window_height = window_rect.bottom - window_rect.top;
        int32_t x = work_rect.left +
                    ((work_rect.right - work_rect.left - window_width) / 2);
        int32_t y = work_rect.top +
                    ((work_rect.bottom - work_rect.top - window_height) / 2);
        if (x < work_rect.left) x = work_rect.left;
        if (y < work_rect.top) y = work_rect.top;
        window_rect.left = x;
        window_rect.top = y;
        window_rect.right = x + window_width;
        window_rect.bottom = y + window_height;
    }

    HWND window = CreateWindowExW(
        create_info->extended_style, state->class_name, create_info->title,
        create_info->window_style, window_rect.left, window_rect.top,
        window_width, window_height, nullptr, nullptr, state->instance, state);
    if (!window) {
        if (!release_window_state(state)) {
            if (out_error) *out_error = ENGINE_WINDOW_CREATE_ERROR_UNREGISTER_CLASS_V1;
        } else if (out_error) {
            *out_error = ENGINE_WINDOW_CREATE_ERROR_CREATE_WINDOW_V1;
        }
        return 0;
    }

    state->native_window = window;
    state->original_window = window;
    if (window_class.hIcon) {
        SendMessageW(window, WM_SETICON, ICON_BIG,
                     reinterpret_cast<LPARAM>(window_class.hIcon));
    }
    if (window_class.hIconSm) {
        SendMessageW(window, WM_SETICON, ICON_SMALL,
                     reinterpret_cast<LPARAM>(window_class.hIconSm));
    }
    if ((create_info->flags & ENGINE_WINDOW_CREATE_SHOW_V1) != 0) {
        ShowWindow(window, SW_SHOW);
        UpdateWindow(window);
    }
    if ((create_info->extended_style & WS_EX_TOPMOST) != 0) {
        SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    if ((create_info->flags & ENGINE_WINDOW_CREATE_FOCUS_V1) != 0) {
        SetForegroundWindow(window);
        SetActiveWindow(window);
        SetFocus(window);
    }

    if (out_geometry) {
        out_geometry->x = window_rect.left;
        out_geometry->y = window_rect.top;
        out_geometry->width = window_width;
        out_geometry->height = window_height;
        out_geometry->work_area_x = work_rect.left;
        out_geometry->work_area_y = work_rect.top;
        out_geometry->work_area_width = work_rect.right - work_rect.left;
        out_geometry->work_area_height = work_rect.bottom - work_rect.top;
    }
    *out_window = window;
    return 1;
}

extern "C" int32_t vk_engine_win32_window_create_v1(
    const EngineWindowCreateInfoV1* create_info,
    EngineWindowHandle* out_window,
    EngineWindowGeometryV1* out_geometry,
    uint32_t* out_error) {
    return create_window_impl(create_info, out_window, out_geometry, out_error,
                              nullptr, FALSE, 0, 0);
}

extern "C" int32_t vk_engine_win32_window_create_configured_v1(
    const EngineWindowCreateInfoV1* create_info,
    EngineWindowHandle* out_window,
    EngineWindowGeometryV1* out_geometry,
    uint32_t* out_error) {
    EngineWin32PlatformSettingsV1 settings;
    settings.struct_size = sizeof(settings);
    if (!vk_engine_win32_platform_settings_get_v1(&settings) ||
        (settings.flags & ENGINE_WIN32_SETTINGS_APPLY_WINDOW_V1) == 0) {
        return vk_engine_win32_window_create_v1(
            create_info, out_window, out_geometry, out_error);
    }
    if (!create_info) {
        if (out_window) *out_window = nullptr;
        if (out_error)
            *out_error = ENGINE_WINDOW_CREATE_ERROR_INVALID_ARGUMENT_V1;
        return 0;
    }

    EngineWindowCreateInfoV1 configured;
    configured.struct_size = create_info->struct_size;
    configured.layout = create_info->layout;
    configured.instance = create_info->instance;
    configured.title = create_info->title;
    configured.client_width = create_info->client_width;
    configured.client_height = create_info->client_height;
    configured.class_style = create_info->class_style;
    configured.window_style = create_info->window_style;
    configured.extended_style = create_info->extended_style;
    configured.flags = create_info->flags;
    configured.event_callback = create_info->event_callback;
    configured.event_context = create_info->event_context;
    const bool fullscreen =
        settings.display_mode == ENGINE_WIN32_DISPLAY_FULLSCREEN_V1;
    if (fullscreen) {
        configured.layout = ENGINE_WINDOW_LAYOUT_PRIMARY_MONITOR_V1;
        configured.window_style = WS_POPUP;
    } else {
        configured.layout = ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1;
        configured.window_style = WS_OVERLAPPEDWINDOW;
        configured.client_width = static_cast<int32_t>(settings.display_width);
        configured.client_height = static_cast<int32_t>(settings.display_height);
    }
    return create_window_impl(
        &configured, out_window, out_geometry, out_error,
        settings.monitor_device_name[0] ? settings.monitor_device_name : nullptr,
        fullscreen ? TRUE : FALSE, settings.display_width,
        settings.display_height);
}

extern "C" int32_t vk_engine_win32_window_dispatch_v1(
    EngineWindowHandle handle,
    uint32_t* out_status) {
    if (out_status) *out_status = ENGINE_WINDOW_PUMP_STATUS_NONE_V1;
    if (!handle || !out_status || !find_window(handle)) return 0;

    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT) {
            *out_status |= ENGINE_WINDOW_PUMP_STATUS_QUIT_V1;
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 1;
}

extern "C" int32_t vk_engine_win32_window_destroy_v1(
    EngineWindowHandle handle) {
    if (!handle) return 1;
    WindowState* state = find_window(handle);
    if (!state) return IsWindow(static_cast<HWND>(handle)) ? 0 : 1;

    if (state->native_window && IsWindow(state->native_window)) {
        if (!DestroyWindow(state->native_window) &&
            IsWindow(state->native_window)) return 0;
    }
    return release_window_state(state) ? 1 : 0;
}
