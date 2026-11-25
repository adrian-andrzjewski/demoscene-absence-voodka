; Runtime CPU feature detection and backend choice for reusable math kernels.
; Selection is returned to the caller; Engine stores no process-global mode.

BITS 64
DEFAULT REL

%include "engine_math_abi.inc"

section .text
global vk_simd_supports_avx2
global vk_simd_choose_backend
global vk_engine_cpu_initialize_v1

; int vk_simd_supports_avx2(const uint32_t features[4])
; Feature words: max CPUID leaf, CPUID.1:ECX, CPUID.7.0:EBX, XCR0 low dword.
vk_simd_supports_avx2:
        test    rcx, rcx
        jz      .no
        cmp     dword [rcx], 7
        jb      .no
        mov     eax, [rcx + 4]
        and     eax, (1 << 27) | (1 << 28) ; OSXSAVE + AVX
        cmp     eax, (1 << 27) | (1 << 28)
        jne     .no
        test    dword [rcx + 8], (1 << 5)  ; AVX2
        jz      .no
        mov     eax, [rcx + 12]
        and     eax, 6                     ; XMM + YMM enabled by OS
        cmp     eax, 6
        jne     .no
        mov     eax, 1
        ret
.no:
        xor     eax, eax
        ret

; int vk_simd_choose_backend(int request, const uint32_t* features, int* selected)
; request: 0 auto, 1 scalar, 2 AVX2. Returns status 0/1/2.
vk_simd_choose_backend:
        test    r8, r8
        jz      .invalid
        cmp     ecx, VK_ENGINE_CPU_REQUEST_SCALAR
        je      .scalar
        cmp     ecx, VK_ENGINE_CPU_REQUEST_AVX2
        je      .require_avx2
        cmp     ecx, VK_ENGINE_CPU_REQUEST_AUTO
        jne     .invalid
        sub     rsp, 0x28                    ; aligned internal call + shadow space
        mov     [rsp + 0x20], r8
        mov     rcx, rdx
        call    vk_simd_supports_avx2
        mov     r8, [rsp + 0x20]
        mov     [r8], eax
        add     rsp, 0x28
        xor     eax, eax
        ret
.scalar:
        mov     dword [r8], VK_ENGINE_CPU_BACKEND_SCALAR
        xor     eax, eax
        ret
.require_avx2:
        sub     rsp, 0x28                    ; aligned internal call + shadow space
        mov     [rsp + 0x20], r8
        mov     rcx, rdx
        call    vk_simd_supports_avx2
        mov     r8, [rsp + 0x20]
        add     rsp, 0x28
        test    eax, eax
        jz      .unavailable
        mov     dword [r8], VK_ENGINE_CPU_BACKEND_AVX2
        xor     eax, eax
        ret
.invalid:
        mov     eax, VK_ENGINE_CPU_STATUS_INVALID_REQUEST
        ret
.unavailable:
        mov     eax, VK_ENGINE_CPU_STATUS_UNAVAILABLE
        ret

; int vk_engine_cpu_initialize_v1(int request)
; Detects CPU/OS features, then returns selected backend or -1/-2 on failure.
; Feature and output scratch are on this call's stack, so concurrent calls do
; not race and the caller chooses where to retain the returned backend.
vk_engine_cpu_initialize_v1:
        push    rbp
        mov     rbp, rsp
        push    rbx
        push    r12
        sub     rsp, 0x40                    ; aligned internal call + shadow space
        mov     r12d, ecx

        xor     eax, eax
        cpuid
        mov     [rbp - 32], eax              ; max leaf
        mov     dword [rbp - 36], 0           ; leaf 1 ECX
        mov     dword [rbp - 40], 0           ; leaf 7 EBX
        mov     dword [rbp - 44], 0           ; XCR0 low dword
        mov     dword [rbp - 48], 0           ; selected backend, beyond call shadow
        cmp     eax, 1
        jb      .select

        mov     eax, 1
        xor     ecx, ecx
        cpuid
        mov     [rbp - 36], ecx
        mov     eax, ecx
        and     eax, (1 << 27) | (1 << 28)
        cmp     eax, (1 << 27) | (1 << 28)
        jne     .leaf7

        xor     ecx, ecx
        xgetbv
        mov     [rbp - 44], eax

.leaf7:
        cmp     dword [rbp - 32], 7
        jb      .select
        mov     eax, 7
        xor     ecx, ecx
        cpuid
        mov     [rbp - 40], ebx

.select:
        mov     ecx, r12d
        lea     rdx, [rbp - 32]
        lea     r8, [rbp - 48]
        call    vk_simd_choose_backend
        test    eax, eax
        jz      .success
        cmp     eax, VK_ENGINE_CPU_STATUS_INVALID_REQUEST
        je      .invalid
        mov     eax, -2
        jmp     .done
.invalid:
        mov     eax, -1
        jmp     .done
.success:
        mov     eax, [rbp - 48]
.done:
        add     rsp, 0x40
        pop     r12
        pop     rbx
        pop     rbp
        ret

section .note.GNU-stack noalloc noexec nowrite progbits
