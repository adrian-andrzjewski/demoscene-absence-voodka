; torus_village_world_test.asm - expose the real P5 world table to host-side profile tests.

BITS 64
DEFAULT REL

section .data align=16
%include "torus_village_world_records.inc"
