; Engine.Platform.Win32 process-singleton audio runtime state.
; Internal layout shared by runtime providers and Toolset ABI witnesses.
%define RUNTIME_STORAGE                0
%define RUNTIME_PRODUCER_ARGS        112
%define RUNTIME_RING                 224
%define RUNTIME_CONTROL              288
%define RUNTIME_WORKER_ARGS          328
%define RUNTIME_WORKER_STATE         376
%define RUNTIME_PRODUCER_HANDLE      528
%define RUNTIME_WORKER_HANDLE        536
%define RUNTIME_PRODUCER_STOP        544
%define RUNTIME_PRODUCER_FAILED      548
%define RUNTIME_WORKER_RESULT        552
%define RUNTIME_PRODUCER_DONE        556
%define RUNTIME_PRODUCER_ERROR       560
%define RUNTIME_INITIALIZED          564
%define RUNTIME_SHUTTING_DOWN        568
%define RUNTIME_PLAYING              572
%define RUNTIME_LAST_STATE           576
%define RUNTIME_LAST_SEQUENCE        580
%define RUNTIME_SEEK_BASE            584
%define RUNTIME_SEEK_SOURCE          588
%define RUNTIME_SEEK_TIME_BASE       592
%define RUNTIME_OPERATION_LOCK       600
%define RUNTIME_DATA_BYTES           600
%define RUNTIME_STATE_BYTES          608

; AudioWorkerLifecycleArgs handoff to the Engine worker coordinator.
%define LIFECYCLE_PRODUCER_HANDLE      0
%define LIFECYCLE_PRODUCER_ENTRY       8
%define LIFECYCLE_PRODUCER_ARGS       16
%define LIFECYCLE_RING                24
%define LIFECYCLE_PRODUCER_FAILED     32
%define LIFECYCLE_WORKER_HANDLE       40
%define LIFECYCLE_WORKER_ENTRY        48
%define LIFECYCLE_WORKER_ARGS         56
%define LIFECYCLE_CONTROL             64
%define LIFECYCLE_PRODUCER_STOP       72
