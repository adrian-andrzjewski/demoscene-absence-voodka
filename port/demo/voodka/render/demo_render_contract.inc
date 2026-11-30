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

; Demo scene pass, visibility, composite-mesh and indexed-effect contracts.
; P6/P7 worker scratch tails follow Engine's generic VoodkaRenderEffect record.
; Keep their field layout here because only Demo scene kernels consume them.
%define P6_STATE                            RE_SIZE
%define P6_BUMP_X                           0
%define P6_BUMP_Y                           4
%define P6_BUMP_X_BASE                      8
%define P6_BUMP_Y_BASE                      12
%define P7_STATE                            RE_SIZE
%define P7_WATER_X                          0
%define P7_WATER_Y                          2
%define P7_INNER_WATER                      4

%define VK_RENDER_PASS_PLAN_VERSION_1        1
%define VK_RENDER_PASS_PLAN_V1_SIZE          24
%define VK_RENDER_PASS_STEP_VERSION_1        1
%define VK_RENDER_PASS_STEP_V1_SIZE          32
%define VK_RENDER_PASS_DEPTH_POLICY_VERSION_1 1
%define VK_RENDER_PASS_DEPTH_POLICY_V1_SIZE  48
%define VK_RENDER_PASS_PHASE_SETUP           0
%define VK_RENDER_PASS_PHASE_INTRO           1
%define VK_RENDER_PASS_PHASE_FRAME           2
%define VK_RENDER_PASS_PHASE_TRANSITION      3
%define VK_RENDER_PASS_PHASE_SECONDARY       4
%define VK_RENDER_PASS_PHASE_OUTRO           5
%define VK_RENDER_PASS_KIND_SCENE_SETUP      1
%define VK_RENDER_PASS_KIND_STATE_UPDATE     2
%define VK_RENDER_PASS_KIND_GEOMETRY         3
%define VK_RENDER_PASS_KIND_EFFECT           4
%define VK_RENDER_PASS_KIND_PALETTE_COMMIT   5
%define VK_RENDER_PASS_KIND_WAIT_RETRACE     6
%define VK_RENDER_PASS_KIND_PRESENT          7
%define VK_RENDER_PASS_CADENCE_ONCE          0
%define VK_RENDER_PASS_CADENCE_PER_FRAME     1
%define VK_RENDER_PASS_CADENCE_CONDITIONAL   2
%define VK_RENDER_PASS_OP_SCENE_SETUP        1
%define VK_RENDER_PASS_OP_STATE_UPDATE       2
%define VK_RENDER_PASS_OP_CAMERA_MORPH_UPDATE 3
%define VK_RENDER_PASS_OP_WORLD_DRAW         4
%define VK_RENDER_PASS_OP_OBJECT_DRAW        5
%define VK_RENDER_PASS_OP_INDEXED_DRAW       6
%define VK_RENDER_PASS_OP_TUNNEL_DRAW        7
%define VK_RENDER_PASS_OP_BUMP_DRAW          8
%define VK_RENDER_PASS_OP_WATER_DRAW         9
%define VK_RENDER_PASS_OP_MIRROR_BAKE        10
%define VK_RENDER_PASS_OP_RIPPLE_UPDATE      11
%define VK_RENDER_PASS_OP_SUN_DRAW           12
%define VK_RENDER_PASS_OP_LOGO_DRAW          13
%define VK_RENDER_PASS_OP_SPRITE_DRAW        14
%define VK_RENDER_PASS_OP_IMAGE_DRAW         15
%define VK_RENDER_PASS_OP_SCREEN_ROLL        16
%define VK_RENDER_PASS_OP_PHASE_MIX           17
%define VK_RENDER_PASS_OP_PALETTE_LOAD       18
%define VK_RENDER_PASS_OP_PALETTE_FADE       19
%define VK_RENDER_PASS_OP_PALETTE_FLASH      20
%define VK_RENDER_PASS_OP_PALETTE_RESTORE    21
%define VK_RENDER_PASS_OP_WAIT_RETRACE       22
%define VK_RENDER_PASS_OP_FRAME_PRESENT      23
%define VK_RENDER_PASS_OP_SCENE_OUTRO        24
%define VK_RENDER_PASS_OP_PAGE_ADVANCE       25
%define VK_RENDER_PASS_CONTENT_OPAQUE        1
%define VK_RENDER_PASS_CONTENT_CUTOUT        2
%define VK_RENDER_PASS_CONTENT_BLENDED       3
%define VK_RENDER_PASS_CONTENT_OVERLAY       4
%define VK_RENDER_PASS_CONTENT_CONTROL       5
%define VK_RENDER_PASS_TARGET_NONE           0
%define VK_RENDER_PASS_TARGET_MAIN_COLOR     1
%define VK_RENDER_PASS_TARGET_AUXILIARY_COLOR 2
%define VK_RENDER_PASS_TARGET_PALETTE        3
%define VK_RENDER_PASS_TARGET_PRESENTATION   4
%define VK_RENDER_PASS_COVERAGE_FULL         0
%define VK_RENDER_PASS_COVERAGE_ZERO_INDEX_KEY 1
%define VK_RENDER_PASS_COVERAGE_SOURCE_DEFINED 2
%define VK_RENDER_PASS_ORDER_NONE            0
%define VK_RENDER_PASS_ORDER_SOURCE          1
%define VK_RENDER_PASS_ORDER_LEGACY_PAINTER  2
%define VK_RENDER_PASS_ORDER_PER_PIXEL_NEAREST 3
%define VK_RENDER_PASS_ORDER_BACK_TO_FRONT   4
%define VK_RENDER_PASS_ORDER_PALETTE_STATE   5
%define VK_RENDER_PASS_ORDER_PRESENTATION    6
%define VK_RENDER_PASS_DEPTH_POLICY_FLAG_NOT_ENABLED 1

; VoodkaRenderPassStepV1
%define RPS1_STRUCT_SIZE                    0
%define RPS1_VERSION                        4
%define RPS1_PHASE                          8
%define RPS1_ORDINAL                        12
%define RPS1_KIND                           16
%define RPS1_OPERATION                      20
%define RPS1_CADENCE                        24
%define RPS1_FLAGS                          28

; VoodkaRenderPassPlanV1
%define RPP1_STRUCT_SIZE                    0
%define RPP1_VERSION                        4
%define RPP1_SCENE_ID                       8
%define RPP1_STEP_COUNT                     12
%define RPP1_STEPS                          16

; VoodkaRenderPassDepthPolicyV1
%define RDP1_STRUCT_SIZE                    0
%define RDP1_VERSION                        4
%define RDP1_CONTENT_CLASS                  8
%define RDP1_TARGET                         12
%define RDP1_COVERAGE                       16
%define RDP1_EXACT_ORDERING                 20
%define RDP1_ENHANCED_ORDERING              24
%define RDP1_EXACT_DEPTH_TEST               28
%define RDP1_EXACT_DEPTH_WRITE              32
%define RDP1_ENHANCED_DEPTH_TEST            36
%define RDP1_ENHANCED_DEPTH_WRITE           40
%define RDP1_FLAGS                          44

; Static P4/P8 composite-mesh adapter sidecars. Group face ranges are in
; source connectivity order; they do not replace the per-scene painter walk.
%define VK_RENDER_SCENE_MESH_PLAN_VERSION_1  1
%define VK_RENDER_SCENE_MESH_PLAN_V1_SIZE    48
%define VK_RENDER_MESH_GROUP_VERSION_1       1
%define VK_RENDER_MESH_GROUP_V1_SIZE         48
%define VK_RENDER_MESH_MATERIAL_VERSION_1    1
%define VK_RENDER_MESH_MATERIAL_V1_SIZE      44
%define VK_RENDER_MESH_UV_KIND_CON2_POSITION 0
%define VK_RENDER_MESH_UV_KIND_PROJECTED_PLANE 1
%define VK_RENDER_MESH_UV_KIND_NORMAL_DERIVED 2
%define VK_RENDER_MESH_TRANSFORM_GROUP_STATIC 0
%define VK_RENDER_MESH_TRANSFORM_GROUP_P4_ANIMATED 1
%define VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_1 1
%define VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_2 2
%define VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_3 3
%define VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL 1
%define VK_RENDER_MESH_GROUP_P4_BASE_SHAPE   1
%define VK_RENDER_MESH_GROUP_P4_AUXILIARY_PLATE 2
%define VK_RENDER_MESH_GROUP_P4_PLANE        3
%define VK_RENDER_MESH_GROUP_P4_CPU_DETAIL   4
%define VK_RENDER_MESH_GROUP_P4_CHROME       5
%define VK_RENDER_MESH_GROUP_P8_UPPER_RING   1
%define VK_RENDER_MESH_GROUP_P8_CAP_PLANE    2
%define VK_RENDER_MESH_GROUP_P8_CAP_TRANSITION 3
%define VK_RENDER_MESH_GROUP_P8_HERO_1       4
%define VK_RENDER_MESH_GROUP_P8_HERO_2       5
%define VK_RENDER_MESH_GROUP_P8_HERO_3       6
%define VK_RENDER_MESH_GROUP_P8_LOWER_CLOSURE 7
%define VK_RENDER_MESH_MATERIAL_P4_SW_BASE   1
%define VK_RENDER_MESH_MATERIAL_P4_V_TXR1    2
%define VK_RENDER_MESH_MATERIAL_P4_SW_PLANE  3
%define VK_RENDER_MESH_MATERIAL_P4_PROC      4
%define VK_RENDER_MESH_MATERIAL_P4_METAL     5
%define VK_RENDER_MESH_MATERIAL_P8_SW_BASE   1
%define VK_RENDER_MESH_MATERIAL_P8_SW_PLANE  2
%define VK_RENDER_MESH_MATERIAL_P8_SW_CAP    3
%define VK_RENDER_MESH_MATERIAL_P8_METAL     4

; VoodkaRenderMeshGroupV1
%define RMG1_STRUCT_SIZE                    0
%define RMG1_VERSION                        4
%define RMG1_GROUP_ID                       8
%define RMG1_TRANSFORM_GROUP_ID             12
%define RMG1_FIRST_FACE                     16
%define RMG1_FACE_COUNT                     20
%define RMG1_FIRST_VERTEX                   24
%define RMG1_VERTEX_COUNT                   28
%define RMG1_MATERIAL_ID                    32
%define RMG1_UV_KIND                        36
%define RMG1_FLAGS                          40
%define RMG1_RESERVED                      44

; VoodkaRenderMeshMaterialV1
%define RMM1_STRUCT_SIZE                    0
%define RMM1_VERSION                        4
%define RMM1_MATERIAL_ID                    8
%define RMM1_TEXTURE_SLOT                   12
%define RMM1_SHADING_OPERATION              16
%define RMM1_SAMPLER_FILTER                 20
%define RMM1_WRAP_U                         24
%define RMM1_WRAP_V                         28
%define RMM1_FLAGS                          32
%define RMM1_INDEX_OFFSET                   36
%define RMM1_RESERVED                      40

; VoodkaRenderSceneMeshPlanV1
%define RSMP1_STRUCT_SIZE                   0
%define RSMP1_VERSION                       4
%define RSMP1_SCENE_ID                      8
%define RSMP1_GROUP_COUNT                   12
%define RSMP1_MATERIAL_COUNT                16
%define RSMP1_FACE_COUNT                    20
%define RSMP1_VERTEX_COUNT                  24
%define RSMP1_RESERVED                     28
%define RSMP1_GROUPS                        32
%define RSMP1_MATERIALS                     40

; Scene compatibility profiles used by the indexed frame/output adapter.
%define VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1 1
%define VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE 36
%define VK_RENDER_INDEXED_EFFECT_MASK_FADE   1
%define VK_RENDER_INDEXED_EFFECT_LOGO_OVERLAY 2
%define VK_RENDER_INDEXED_EFFECT_TUNNEL_LOOKUP 4
%define VK_RENDER_INDEXED_EFFECT_CUSTOM_DUAL_TEXTURE_RASTER 8
%define VK_RENDER_INDEXED_EFFECT_SUN_SPRITE  16
%define VK_RENDER_INDEXED_EFFECT_SCREEN_ROLL 32
%define VK_RENDER_INDEXED_EFFECT_BUMP_MAP    64
%define VK_RENDER_INDEXED_EFFECT_PHASE_IMAGE_MIX 128
%define VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION 256
%define VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS 512
%define VK_RENDER_INDEXED_EFFECT_KNOWN_MASK  1023

; VoodkaRenderIndexedCompatibilityProfileV1
%define RICP1_STRUCT_SIZE                   0
%define RICP1_VERSION                       4
%define RICP1_SCENE_ID                      8
%define RICP1_BACKEND_CAPABILITIES          12
%define RICP1_OUTPUT_CAPABILITIES           16
%define RICP1_TARGET_FORMAT                 20
%define RICP1_PALETTE_FORMAT                24
%define RICP1_INDEXED_EFFECT_MASK           28
%define RICP1_RESERVED                     32

; Shared P2/P5 worker-local object adapter. P2D offsets are relative to
; worker->scratch + RWS_P2DRAW. Outcodes alias RWS_TXTR only while enhanced
; command collection copies each vertex mask into the queued commands.
%define VK_ENHANCED_P2_OUTCODE_CAPACITY      1024
%define VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER 16
%define VK_ENHANCED_P2_SOURCE_UNITS_PER_METER VK_ENHANCED_VR_WORLD_SOURCE_UNITS_PER_METER
%define RWS_P2DRAW                          122880
%define RWS_P2_OUTCODES                     123648
%define VRW_COUNT                            0
%define VRW_STATUS                           4
%define VRW_POSITIONS                        8
%define P2W_COUNT                            VRW_COUNT
%define P2W_STATUS                           VRW_STATUS
%define P2W_POSITIONS                        VRW_POSITIONS
%define VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_VERSION_1 1
%define VK_ENHANCED_P2_LIGHTING_TRIANGLE_VERSION_1 VK_ENHANCED_VR_WORLD_LIGHTING_TRIANGLE_VERSION_1
%define P2D_BASE                            0
%define P2D_REC                             8
%define P2D_TEX                             16
%define P2D_COPY                            24
%define P2D_WSP                             32
%define P2D_MODE                            40
%define P2D_SKIP                            44
%define P2D_VIS                             45
%define P2D_COUNT                           48
%define P2D_AFACE                           56
%define P2D_ORDER                           64
%define P2D_WORKER                          72
%define P2D_MATERIAL                        80
%define P2D_FRAME                           88
%define P2D_SORT_ADDRS                      96
%define P2D_TRIANGLE                        128
%define P2D_BUCKET_COUNTS                   192
%define P2D_MATERIAL_RECORD                 256
%define P2D_RENDER_MODE                     304
%define P2D_EXACT_FALLBACK                  308
%define P2D_ENHANCED_INPUT                  320
%define P2D_TEXTURE_SLOT                    400
%define P2D_OUTCODES                        408
%define P2D_OUTCODES_READY                  416
%define P2D_INSTANCE_OUTCODE                420
%define P2D_INSTANCE_ID                     424
%define P2D_VR_WORLD_LIGHTING_ENABLED        432
%define P2D_LIGHTING_ENABLED                P2D_VR_WORLD_LIGHTING_ENABLED
%define P2D_CURRENT_FACE                    440
%define P2D_FACE_VERTEX_INDICES              448
%define P2D_VR_WORLD_LIGHTING_TRIANGLE        464
%define P2D_LIGHTING_TRIANGLE                P2D_VR_WORLD_LIGHTING_TRIANGLE
%define P2D_STATE_BYTES                     512
%define VRLT_SIZE                             0
%define VRLT_VERSION                          4
%define VRLT_VERTEX_INDEX                     8
%define VRLT_RESERVED                        20
%define VRLT_INSTANCE_ID                     24
%define VRLT_PRIMITIVE_ID                    32
%define VRLT_GEOMETRY_REVISION               40
%define VRLT_BYTES                           48
%define P2LT_SIZE                            VRLT_SIZE
%define P2LT_VERSION                         VRLT_VERSION
%define P2LT_VERTEX_INDEX                    VRLT_VERTEX_INDEX
%define P2LT_RESERVED                       VRLT_RESERVED
%define P2LT_INSTANCE_ID                    VRLT_INSTANCE_ID
%define P2LT_PRIMITIVE_ID                   VRLT_PRIMITIVE_ID
%define P2LT_GEOMETRY_REVISION              VRLT_GEOMETRY_REVISION
%define P2LT_BYTES                          VRLT_BYTES
