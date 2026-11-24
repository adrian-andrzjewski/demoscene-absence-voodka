; Internal Engine.Audio storage and producer handoff layouts. Keep this include
; shared by the Engine storage provider, Win32 producer, and runtime coordinator.
%define PROD_MODULE                  0
%define PROD_MODULE_SIZE             8
%define PROD_STATE_FRAMES           12
%define PROD_MAX_TICK_FRAMES        16
%define PROD_SCRATCH_FRAMES         20
%define PROD_TICK_STARTS            24
%define PROD_MODPOS_BY_TICK         32
%define PROD_RING                   40
%define PROD_CONTROL                48
%define PROD_STATES                 56
%define PROD_PCM                    64
%define PROD_HISTORY                72
%define PROD_STOP                   80
%define PROD_FAILED                 88
%define PROD_DONE                   96
%define PROD_ERROR                 104

%define CONTROL_REQUESTED_SEEK_TICK 16
%define CONTROL_SEEK_SEQUENCE       20
%define CONTROL_PRODUCER_SEEK_ACK   24
%define CONTROL_SEEK_COMMIT_SEQUENCE 28
%define CONTROL_SEEK_RING_BASE      32

%define TICK_STATE_STRIDE           41
%define CHANNEL_COUNT               14
%define TICK_STATE_BYTES            (TICK_STATE_STRIDE * CHANNEL_COUNT)
%define TICK_FRAMES_OFFSET          36
%define TICK_CHUNK                  31
%define HISTORY_QWORDS              28

%define AUDIO_STATE_CAPACITY         20000
%define AUDIO_RING_CAPACITY          16384
%define AUDIO_MARKER_CAPACITY        16384
%define AUDIO_TRACE_CAPACITY         4096
%define AUDIO_SCRATCH_FRAMES         65536
%define ENGINE_AUDIO_STORAGE_STATUS_STATE_CAPACITY 16
%define ENGINE_AUDIO_STORAGE_STATUS_TRACE_CAPACITY 17
%define ENGINE_AUDIO_STORAGE_STATUS_TIMING_STATE 18

%define STORAGE_MODULE               0
%define STORAGE_MODULE_SIZE          8
%define STORAGE_STATE_FRAMES        12
%define STORAGE_TOTAL_FRAMES        16
%define STORAGE_MAX_TICK_FRAMES     20
%define STORAGE_ORDER_COUNT         24
%define STORAGE_ROWS_PER_LOOP       28
%define STORAGE_SCRATCH_FRAMES      32
%define STORAGE_TICK_STARTS         40
%define STORAGE_MODPOS_BY_TICK      48
%define STORAGE_TICK_TIMES_MS       56
%define STORAGE_STATES              64
%define STORAGE_RING_SAMPLES        72
%define STORAGE_RING_MARKERS        80
%define STORAGE_PRODUCER_STATES     88
%define STORAGE_PRODUCER_PCM        96
%define STORAGE_PRODUCER_HISTORY   104

%define TRACE_FRAME                  0
%define TRACE_TIME_MS                4
%define TRACE_POSITION               8
%define TRACE_ROW                   16
%define TRACE_ENTRY_BYTES           36

; Producer-local state. The tracker begins after the outgoing Win64 home area.
%define LOCAL_TRACKER              0x50
%define LOCAL_STATE_FRAME          0x4F0
%define LOCAL_LAST_SEEK            0x4F4
%define LOCAL_SEGMENT_BASE         0x4F8
%define LOCAL_SEGMENT_RING_BASE    0x4FC
%define LOCAL_SEEK_SEGMENT         0x500
%define LOCAL_CHUNK_STATES         0x504
%define LOCAL_CHUNK_FRAMES         0x508
%define LOCAL_MIXED_FRAMES         0x50C
%define LOCAL_PUSHED_FRAMES        0x510
%define LOCAL_TARGET_TICK          0x514
%define LOCAL_SEEK_CHANGED         0x518
%define LOCAL_BYTES                0x528
