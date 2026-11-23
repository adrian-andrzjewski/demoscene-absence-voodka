; Shared arena-offset slots used by P2, P5, and P7 water effects.
;
; The scenes execute sequentially and each writes the offsets it allocates
; into these legacy-compatible slots. The state remains shared to preserve
; page parity and allocation behavior across scene transitions.

BITS 64
DEFAULT REL

section .data
global _obrazek, _bufor1, _bufor2, nPage

_obrazek:   dd 0
_bufor1:    dd 0
_bufor2:    dd 0
nPage:      dd 0
