; Test-only assembly object for the same mesh group/material tables included by
; p4.asm and p8.asm. The C++ adapter test validates these emitted C records.

BITS 64
DEFAULT REL

%include "render_state.inc"
%include "demo_render_contract.inc"
%include "processor_mesh_plan.inc"
%include "red_lamp_mesh_plan.inc"
