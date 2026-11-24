; win64_eos_abi.inc - call-frame accounting for the legacy EOS dispatcher.
;
; The register-based Demo dispatcher has its own save set in addition to the
; general Microsoft x64 ABI. Keep this accounting beside the compatibility
; adapter rather than in the Engine ABI include.

%ifndef VOODKA_WIN64_EOS_ABI_INC
%define VOODKA_WIN64_EOS_ABI_INC

%define WIN64_EOS_DISPATCH_CALL_FRAME_BYTES  0x28

%endif
