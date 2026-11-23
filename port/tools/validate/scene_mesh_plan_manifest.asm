; Test-only assembly object for the same mesh group/material tables included by
; p4.asm and p8.asm. The C++ adapter test validates these emitted C records.

BITS 64
DEFAULT REL

%include "render_state.inc"
%include "demo_render_contract.inc"
%include "p4_mesh_plan.inc"
%include "p8_mesh_plan.inc"
