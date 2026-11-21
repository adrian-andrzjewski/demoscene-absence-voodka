; p5world_test.asm - expose the real P5 world table to host-side profile tests.

BITS 64
DEFAULT REL

section .data align=16
%include "p5_world.inc"
