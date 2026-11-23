; Renderer scene IDs generated from the Demo-owned D01 catalog.
%ifndef VOODKA_DEMO_SCENE_IDS_INC
%define VOODKA_DEMO_SCENE_IDS_INC 1

%macro VK_SCENE 9
    %define VK_RENDER_SCENE_P%2 %2
%endmacro
%macro VK_CUE 4
%endmacro
%include "scene_catalog.def"
%unmacro VK_CUE 4
%unmacro VK_SCENE 9

%endif
