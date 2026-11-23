; Demo-owned renderer policy and P2/P5 VR world-walk ABI.
; Offsets match demo_render_contract.h.

%define VK_VR_WORLD_PROFILE_VERSION_1       1
%define VK_VR_WORLD_PROFILE_V1_SIZE         80
%define VK_VR_WORLD_SORT_NEAR_TO_FAR         -1
%define VK_VR_WORLD_SORT_FAR_TO_NEAR         1
%define VK_DEMO_SCENE_TEXTURE_SLOT_CAPACITY  10

%define VRWP_SIZE                            0
%define VRWP_VERSION                         4
%define VRWP_WORLD_STRIDE                    8
%define VRWP_VISIBLE_OFFSET                  12
%define VRWP_POSITION_OFFSETS                16
%define VRWP_OBJECT_SLOT_OFFSET              28
%define VRWP_TEXTURE_SLOT_OFFSET             32
%define VRWP_MIN_VISIBLE_DEPTH               36
%define VRWP_SORT_DEPTH_SHIFT                40
%define VRWP_SORT_DIRECTION                  44
%define VRWP_OBJECT_TABLE_STRIDE             48
%define VRWP_OBJECT_SLOT_BIAS                52
%define VRWP_OBJECT_SLOT_COUNT               56
%define VRWP_TEXTURE_TABLE_STRIDE            60
%define VRWP_TEXTURE_SLOT_BIAS               64
%define VRWP_TEXTURE_SLOT_COUNT              68
%define VRWP_MAX_WORLD_RECORDS               72
%define VRWP_ANGLE_OFFSET                    76
