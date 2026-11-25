; demo_product_abi.inc - NASM layout for DemoProductStartupConfigV1.

%ifndef DEMO_PRODUCT_ABI_INC
%define DEMO_PRODUCT_ABI_INC

; Keep each field and the total size synchronized with demo_product_abi.h.
; The Toolset layout probe compares this table to C offsetof/sizeof results.
%define DEMO_STARTUP_CONFIG_V1_HWND                       0
%define DEMO_STARTUP_CONFIG_V1_REC_DIR                    8
%define DEMO_STARTUP_CONFIG_V1_DIAG_DIR                   16
%define DEMO_STARTUP_CONFIG_V1_TIMELINE_PATH              24
%define DEMO_STARTUP_CONFIG_V1_MUSIC_PATH                 32
%define DEMO_STARTUP_CONFIG_V1_ASM_AUDIO                  40
%define DEMO_STARTUP_CONFIG_V1_REFERENCE_AUDIO            44
%define DEMO_STARTUP_CONFIG_V1_ASM_PRESENTER              48
%define DEMO_STARTUP_CONFIG_V1_AUTO_PAUSE_MS              52
%define DEMO_STARTUP_CONFIG_V1_AUTO_CLOSE_MS              56
%define DEMO_STARTUP_CONFIG_V1_ARENA_RESERVED_PREFIX      60
%define DEMO_STARTUP_CONFIG_V1_SIZE                       64

%endif
