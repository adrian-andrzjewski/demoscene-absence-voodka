; audio_runtime_state.asm - process-singleton Engine.Audio runtime state.
;
; Fixed audio buffers live in Engine.Audio Core. This block owns only their
; runtime descriptors, synchronization state, and worker handles.

BITS 64
DEFAULT REL

%include "engine_audio_runtime_state_abi.inc"

global engine_audio_runtime_state

section .bss align=64
engine_audio_runtime_state: resb RUNTIME_STATE_BYTES

section .note.GNU-stack noalloc noexec nowrite progbits
