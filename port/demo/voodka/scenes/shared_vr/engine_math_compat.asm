; Demo-only adapters for legacy P2/P5/PrepareObjectVirtual call sites.
; All reusable math is delegated to the explicit Engine C/NASM v1 contract.

BITS 64
DEFAULT REL

%include "engine_math_abi.inc"

section .text
extern cam_matrix
extern demo_vr_rotation
extern vk_simd_selected
extern vk_simd_transform_enabled
extern vk_simd_visibility_enabled

extern vk_engine_cpu_initialize_v1
extern vk_engine_camera_matrix_build_q15_v1
extern vk_engine_rotation_matrix_build_q15_v1
extern vk_engine_rotate_vertices_q15_v1
extern vk_engine_rotate_normals_xy_q15_v1
extern vk_engine_rotate_object_q15_v1
extern vk_engine_transform_xyz_q15_v1

; void vk_make_camera_matrix(int eyeAX, int eyeAY, int eyeAZ)
; Preserve the old P2/P5 register ABI while owning camera storage in Demo.
global vk_make_camera_matrix
vk_make_camera_matrix:
        sub     rsp, 0x38                    ; shadow + angle triple, aligned
        mov     [rsp + 0x20], ecx
        mov     [rsp + 0x24], edx
        mov     [rsp + 0x28], r8d
        lea     rcx, [rsp + 0x20]
        lea     rdx, [rel cam_matrix]
        call    vk_engine_camera_matrix_build_q15_v1
        add     rsp, 0x38
        ret

; Demo runtime policy preserves the selected mode and legacy visibility flags.
; Engine returns a backend and stores no process-global selection.
global vk_simd_init
vk_simd_init:
        push    rbx
        sub     rsp, 0x20                    ; aligned call + shadow space
        mov     ebx, ecx
        call    vk_engine_cpu_initialize_v1
        mov     dword [rel vk_simd_selected], VK_ENGINE_CPU_BACKEND_SCALAR
        mov     dword [rel vk_simd_transform_enabled], 0
        mov     dword [rel vk_simd_visibility_enabled], 0
        test    eax, eax
        js      .simd_done
        mov     [rel vk_simd_selected], eax
        cmp     ebx, VK_ENGINE_CPU_REQUEST_AVX2
        jne     .simd_done
        test    eax, eax
        jz      .simd_done
        mov     dword [rel vk_simd_transform_enabled], 1
        mov     dword [rel vk_simd_visibility_enabled], 1
.simd_done:
        add     rsp, 0x20
        pop     rbx
        ret

; Test-only Demo adapter, kept outside the reusable Engine dispatch module.
global vk_simd_set_backend_for_test
vk_simd_set_backend_for_test:
        cmp     ecx, VK_ENGINE_CPU_BACKEND_AVX2
        ja      .backend_done
        mov     [rel vk_simd_selected], ecx
        mov     [rel vk_simd_transform_enabled], ecx
        mov     [rel vk_simd_visibility_enabled], ecx
.backend_done:
        ret

; Legacy two-argument transforms pass the Demo-owned camera and backend.
global vk_transform
vk_transform:
        lea     r8, [rel cam_matrix]
        mov     r9d, [rel vk_simd_selected]
        jmp     vk_engine_transform_xyz_q15_v1

global vk_transform_scalar
vk_transform_scalar:
        lea     r8, [rel cam_matrix]
        xor     r9d, r9d
        jmp     vk_engine_transform_xyz_q15_v1

global vk_transform_avx2
vk_transform_avx2:
        lea     r8, [rel cam_matrix]
        mov     r9d, VK_ENGINE_CPU_BACKEND_AVX2
        jmp     vk_engine_transform_xyz_q15_v1

; Legacy rotation wrappers write/read Demo-owned per-demo scratch storage.
global vk_prep_rot_matrix
vk_prep_rot_matrix:
        sub     rsp, 0x38
        mov     [rsp + 0x20], ecx
        mov     [rsp + 0x24], edx
        mov     [rsp + 0x28], r8d
        lea     rcx, [rsp + 0x20]
        lea     rdx, [rel demo_vr_rotation]
        call    vk_engine_rotation_matrix_build_q15_v1
        add     rsp, 0x38
        ret

global vk_mrotate
vk_mrotate:
        lea     r8, [rel demo_vr_rotation]
        jmp     vk_engine_rotate_vertices_q15_v1

global vk_mrotate_normals
vk_mrotate_normals:
        lea     r8, [rel demo_vr_rotation]
        jmp     vk_engine_rotate_normals_xy_q15_v1

; Legacy six-argument call. Convert inline angles to the explicit angle view.
global vk_rotate_object
vk_rotate_object:
        push    rbp
        mov     rbp, rsp
        sub     rsp, 0x30                    ; aligned shadow + local angle view
        mov     [rsp + 0x20], r9d
        mov     eax, [rbp + 0x30]            ; fifth argument: ay
        mov     [rsp + 0x24], eax
        mov     eax, [rbp + 0x38]            ; sixth argument: az
        mov     [rsp + 0x28], eax
        lea     r9, [rsp + 0x20]
        call    vk_engine_rotate_object_q15_v1
        add     rsp, 0x30
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
