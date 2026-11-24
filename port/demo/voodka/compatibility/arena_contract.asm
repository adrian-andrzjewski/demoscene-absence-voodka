; arena_contract.asm - legacy Demo arena-base storage.
;
; Demo scene data stores arena-relative 32-bit offsets. Code32_addr is the
; compatibility base used by the original-style NASM callers to resolve them.

BITS 64
DEFAULT REL

section .data
global Code32_addr
Code32_addr: dq 0
