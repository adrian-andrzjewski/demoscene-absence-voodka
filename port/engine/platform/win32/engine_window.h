// engine_window.h - opaque Win32 window lifecycle and message services.
#ifndef VOODKA_ENGINE_WINDOW_H
#define VOODKA_ENGINE_WINDOW_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void* EngineWindowHandle;

typedef void (*EngineWindowEventCallbackV1)(uint32_t event_type,
                                             uint32_t value,
                                             uint32_t flags,
                                             void* user_context);

enum EngineWindowLayoutV1 {
    ENGINE_WINDOW_LAYOUT_CENTERED_WORK_AREA_V1 = 1,
    ENGINE_WINDOW_LAYOUT_PRIMARY_MONITOR_V1 = 2,
};

enum EngineWindowCreateFlagsV1 {
    ENGINE_WINDOW_CREATE_SHOW_V1 = 1u << 0,
    ENGINE_WINDOW_CREATE_FOCUS_V1 = 1u << 1,
    ENGINE_WINDOW_CREATE_POST_QUIT_ON_DESTROY_V1 = 1u << 2,
};

enum EngineWindowEventV1 {
    ENGINE_WINDOW_EVENT_KEY_DOWN_V1 = 1,
    ENGINE_WINDOW_EVENT_KEY_UP_V1 = 2,
    ENGINE_WINDOW_EVENT_CLOSE_REQUESTED_V1 = 3,
    ENGINE_WINDOW_EVENT_DESTROYED_V1 = 4,
};

enum EngineWindowKeyFlagsV1 {
    ENGINE_WINDOW_KEY_REPEAT_V1 = 1u << 0,
    ENGINE_WINDOW_KEY_EXTENDED_V1 = 1u << 1,
};

enum EngineWindowCreateErrorV1 {
    ENGINE_WINDOW_CREATE_ERROR_NONE_V1 = 0,
    ENGINE_WINDOW_CREATE_ERROR_INVALID_ARGUMENT_V1 = 1,
    ENGINE_WINDOW_CREATE_ERROR_ALLOCATION_V1 = 2,
    ENGINE_WINDOW_CREATE_ERROR_REGISTER_CLASS_V1 = 3,
    ENGINE_WINDOW_CREATE_ERROR_ADJUST_RECT_V1 = 4,
    ENGINE_WINDOW_CREATE_ERROR_CREATE_WINDOW_V1 = 5,
    ENGINE_WINDOW_CREATE_ERROR_UNREGISTER_CLASS_V1 = 6,
};

enum EngineWindowPumpStatusV1 {
    ENGINE_WINDOW_PUMP_STATUS_NONE_V1 = 0,
    ENGINE_WINDOW_PUMP_STATUS_QUIT_V1 = 1u << 0,
};

typedef struct EngineWindowCreateInfoV1 {
    uint32_t struct_size;
    uint32_t layout;
    void* instance;
    const wchar_t* title;
    int32_t client_width;
    int32_t client_height;
    uint32_t class_style;
    uint32_t window_style;
    uint32_t extended_style;
    uint32_t flags;
    EngineWindowEventCallbackV1 event_callback;
    void* event_context;
} EngineWindowCreateInfoV1;

typedef struct EngineWindowGeometryV1 {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
    int32_t work_area_x;
    int32_t work_area_y;
    int32_t work_area_width;
    int32_t work_area_height;
} EngineWindowGeometryV1;

// Creates one native window from caller-owned presentation policy. Create,
// dispatch, and destroy are main-thread operations. The title and callback
// context are borrowed; callbacks run synchronously during message dispatch.
// The returned opaque handle is valid until destroy_v1 succeeds. Optional
// geometry reports the placement actually used.
int32_t vk_engine_win32_window_create_v1(
    const EngineWindowCreateInfoV1* create_info,
    EngineWindowHandle* out_window,
    EngineWindowGeometryV1* out_geometry,
    uint32_t* out_error);

// Product startup variant. It applies the pre-launch monitor, resolution, and
// window mode selected through Engine.Platform.Win32 settings; generic Engine
// callers should continue to use create_v1 without application policy.
int32_t vk_engine_win32_window_create_configured_v1(
    const EngineWindowCreateInfoV1* create_info,
    EngineWindowHandle* out_window,
    EngineWindowGeometryV1* out_geometry,
    uint32_t* out_error);

// Dispatches all pending messages for the calling thread. A nonzero quit bit
// reports a removed WM_QUIT message. Returns zero for invalid/unknown handles.
int32_t vk_engine_win32_window_dispatch_v1(
    EngineWindowHandle window,
    uint32_t* out_status);

// Destroys the native window, unregisters its private class, and releases its
// Engine state. Destroying an already-destroyed or null handle is idempotent.
int32_t vk_engine_win32_window_destroy_v1(EngineWindowHandle window);

#ifdef __cplusplus
}

static_assert(sizeof(wchar_t) == 2,
              "Engine.Platform.Win32 window ABI requires UTF-16 wchar_t");
static_assert(sizeof(EngineWindowCreateInfoV1) == 64,
              "EngineWindowCreateInfoV1 ABI size changed");
static_assert(offsetof(EngineWindowCreateInfoV1, instance) == 8,
              "EngineWindowCreateInfoV1 instance offset changed");
static_assert(offsetof(EngineWindowCreateInfoV1, title) == 16,
              "EngineWindowCreateInfoV1 title offset changed");
static_assert(offsetof(EngineWindowCreateInfoV1, event_callback) == 48,
              "EngineWindowCreateInfoV1 callback offset changed");
static_assert(offsetof(EngineWindowCreateInfoV1, event_context) == 56,
              "EngineWindowCreateInfoV1 context offset changed");
static_assert(sizeof(EngineWindowGeometryV1) == 32,
              "EngineWindowGeometryV1 ABI size changed");
#endif

#endif // VOODKA_ENGINE_WINDOW_H
