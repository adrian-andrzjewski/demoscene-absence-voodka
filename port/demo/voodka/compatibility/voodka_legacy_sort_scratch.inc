; VOODKA's scene-owned scratch layout for legacy face ordering.
; prep_sort allocates this block for the P2/P5 scene sorter, which gathers
; through the shared bucket pointers. The Engine radix adapter borrows a
; bounded contiguous prefix of the same allocation.

%ifndef VOODKA_LEGACY_SORT_SCRATCH_INC
%define VOODKA_LEGACY_SORT_SCRATCH_INC

%define VOODKA_SORT_BUCKET_CAPACITY 1200
%define VOODKA_SORT_BUCKET_COUNT    16
%define VOODKA_SORT_BUCKET_MASK     (VOODKA_SORT_BUCKET_COUNT - 1)
%define VOODKA_SORT_BUCKET_BYTES    (VOODKA_SORT_BUCKET_CAPACITY * 4)
%define VOODKA_SORT_SCRATCH_BYTES   (VOODKA_SORT_BUCKET_COUNT * VOODKA_SORT_BUCKET_BYTES)

%endif
