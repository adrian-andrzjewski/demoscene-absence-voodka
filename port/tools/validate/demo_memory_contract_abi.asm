; NASM witness for the Demo C/NASM arena prefix and overlay contract.

BITS 64
DEFAULT REL
%include "demo_memory_contract.inc"

section .rdata
global voodka_demo_memory_contract_manifest
voodka_demo_memory_contract_manifest:
        dd VOODKA_DEMO_ARENA_RESERVED_PREFIX_BYTES
        dd VOODKA_DEMO_BACKBUFFER_OFFSET
        dd VOODKA_DEMO_FRAMEBUFFER_OFFSET
        dd 0xffffffff
