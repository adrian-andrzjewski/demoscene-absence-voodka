; Engine.Audio bounded SPSC ring and live-control layouts shared by NASM.
%define RING_SAMPLES                  0
%define RING_CAPACITY                 8
%define RING_MASK                    12
%define RING_READ                    16
%define RING_WRITE                   20
%define RING_CLOSED                  24
%define RING_OVERRUN                 28
%define RING_UNDERRUN                32
%define RING_MARKERS                 36
%define RING_MARKER_CAP              44
%define RING_MARKER_MASK             48
%define RING_MARKER_READ             52
%define RING_MARKER_WRITE            56
%define RING_MARKER_OVERRUN          60

%define CONTROL_REQUESTED_STATE       0
%define CONTROL_REQUEST_SEQUENCE      4
%define CONTROL_ACK_STATE             8
%define CONTROL_ACK_SEQUENCE         12
%define CONTROL_REQUESTED_SEEK_TICK  16
%define CONTROL_SEEK_SEQUENCE        20
%define CONTROL_PRODUCER_SEEK_ACK    24
%define CONTROL_SEEK_COMMIT_SEQUENCE 28
%define CONTROL_SEEK_RING_BASE       32
%define CONTROL_WORKER_CONSUMED      36
