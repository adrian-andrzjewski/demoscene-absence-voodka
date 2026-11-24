; Demo-owned state retained by the legacy P2/P5 VR traversal and its adapters.
; Engine kernels never read or write these symbols; adapters pass their values.

BITS 64
DEFAULT REL

%include "engine_math_abi.inc"

section .bss align=16
global cam_eyeAX
global cam_eyeAY
global cam_eyeAZ
cam_eyeAX: resd 1
cam_eyeAY: resd 1
cam_eyeAZ: resd 1

global cam_cameraX
global cam_cameraY
global cam_cameraZ
cam_cameraX: resd 1
cam_cameraY: resd 1
cam_cameraZ: resd 1

global cam_matrix
cam_matrix: resd VK_ENGINE_CAMERA_MATRIX_DWORDS

global demo_vr_rotation
demo_vr_rotation: resd VK_ENGINE_ROTATION_MATRIX_DWORDS

; Legacy backend flags and painter-sort shift remain Demo-owned compatibility
; state. Engine receives them only as explicit call arguments.
global vk_simd_selected
global vk_simd_transform_enabled
global vk_simd_visibility_enabled
vk_simd_selected: resd 1
vk_simd_transform_enabled: resd 1
vk_simd_visibility_enabled: resd 1

global virsort_shift
virsort_shift: resd 1

section .note.GNU-stack noalloc noexec nowrite progbits
