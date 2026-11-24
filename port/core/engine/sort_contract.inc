; sort_contract.inc - shared radix scratch geometry for Engine and Demo setup.
;
; Demo's legacy prep_sort adapter allocates Engine's bucket storage using
; these values. Keep the geometry in the Engine contract so the allocator and
; sorter cannot drift apart.

%ifndef VOODKA_ENGINE_SORT_CONTRACT_INC
%define VOODKA_ENGINE_SORT_CONTRACT_INC

%define ENGINE_SORT_DRAWER_COUNT        1200
%define ENGINE_SORT_BUCKET_COUNT        16
%define ENGINE_SORT_BUCKET_DRAWER_BYTES (ENGINE_SORT_DRAWER_COUNT * 4)
%define ENGINE_SORT_SCRATCH_BYTES       (ENGINE_SORT_BUCKET_COUNT * ENGINE_SORT_BUCKET_DRAWER_BYTES)

%endif
