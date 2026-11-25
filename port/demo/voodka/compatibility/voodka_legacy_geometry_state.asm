; Mutable VOODKA geometry and draw-order compatibility state.
; Values ending in _addr remain 32-bit offsets relative to Code32_addr.

BITS 64
DEFAULT REL

section .bss align=16
global shape_addr
global srot_addr
global n_addr
global nrot_addr
global inc_addr
global con_addr
global sort_addr
global points
global faces

shape_addr:  resd 1
srot_addr:   resd 1
n_addr:      resd 1
nrot_addr:   resd 1
inc_addr:    resd 1
con_addr:    resd 1
sort_addr:   resd 1
points:      resd 1
faces:       resd 1
sort_mem:    resd 1
global addr_tab
global sort_mem
addr_tab:    resq 16           ; Demo P2/P5 painter-sort bucket pointers
