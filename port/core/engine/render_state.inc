; render_state.inc - C ABI offsets shared with render_state.h.
; All pointers are qwords. Asset archive offsets remain 32-bit and are resolved
; by scene adapters before the renderer enters its hot path.

%define VK_RENDER_WIDTH                     320
%define VK_RENDER_HEIGHT                    200
%define VK_RENDER_PITCH                     320
%define VK_RENDER_DAC_RGB6_ENTRY_COUNT      256
%define VK_RENDER_DAC_RGB6_PALETTE_BYTES    768
%define VK_RENDER_WORKER_SCRATCH_BYTES      131072
%define VK_ENHANCED_P2_OUTCODE_CAPACITY     1024
; P2/P5 outcodes alias TXTR scratch only during enhanced command collection;
; exact replay may reuse TXTR after all masks have been copied into commands.
%define RWS_P2_OUTCODES                     123648

; VoodkaVrWorldProfileV1 (must match render_state.h)
%define VK_VR_WORLD_PROFILE_VERSION_1       1
%define VK_VR_WORLD_PROFILE_V1_SIZE         80
%define VK_VR_WORLD_SORT_NEAR_TO_FAR         -1
%define VK_VR_WORLD_SORT_FAR_TO_NEAR         1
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

; VoodkaRenderFrameContext
%define RF_ARENA_BASE                       0
%define RF_BACKBUFFER                       8
%define RF_FRAMEBUFFER                      16
%define RF_PALETTE                          24
%define RF_MATERIALS                        32
%define RF_EFFECTS                          40
%define RF_MATERIAL_COUNT                   48
%define RF_WIDTH                            52
%define RF_HEIGHT                           56
%define RF_PITCH                            60
%define RF_CAMERA_POSITION                  64
%define RF_FLAGS                            76
%define RF_CAMERA_MATRIX                    80
%define RF_TRACE_BUFFER                     144
%define RF_TRACE_CAPACITY                   152
%define RF_RESERVED                         156
%define RF_CURRENT_TARGET                   160
%define RF_SIZE                             168
%define VK_RENDER_FLAG_ENHANCED_ACTIVE      0x80000000

; VoodkaRenderWorkerContext
%define RW_FRAME                            0
%define RW_WORKER_INDEX                     8
%define RW_SCRATCH_BYTES                    12
%define RW_RESERVED                         16
%define RW_SCRATCH                          64
%define RW_SIZE                             131136

; VoodkaRenderTriangle
%define RT_XY                               0
%define RT_ATTR0                            24
%define RT_ATTR1                            36
%define RT_MATERIAL_INDEX                   48
%define RT_RASTER_KIND                     52
%define RT_DRAW_SEQUENCE                   56
%define RT_FLAGS                            60
%define RT_SIZE                             64

; VoodkaRenderMaterial
%define RM_TEXTURE0                         0
%define RM_TEXTURE1                         8
%define RM_LOOKUP                           16
%define RM_KIND                             24
%define RM_FLAGS                            28
%define RM_SHADE_OFFSET                     32
%define RM_COLOR_OFFSET                     36
%define RM_RESERVED                         40
%define RM_SIZE                             48

; VoodkaRenderEffect
%define RE_KIND                             0
%define RE_FLAGS                            4
%define RE_RESOURCE0                        8
%define RE_RESOURCE1                        16
%define RE_RESOURCE2                        24
%define RE_RESOURCE3                        32
%define RE_PARAM                             40
%define RE_SIZE                              88

; Scene-entry helper: after establishing RBP, save the incoming frame and
; worker pointers in the caller-provided Win64 home area.
%macro VK_RENDER_SAVE_CONTEXT 0
        mov     [rbp + 16], rcx
        mov     [rbp + 24], rdx
%endmacro

%macro VK_RENDER_LOAD_CONTEXT 0
        mov     rcx, [rbp + 16]
        mov     rdx, [rbp + 24]
%endmacro

; Scene adapters keep their incoming pointers beyond helpers that may use RBP.
; Call this after reserving at least 0x38 bytes; +0x20/+0x28 are outside the
; Win64 32-byte home area and remain stable for the scene's lifetime.
%macro VK_RENDER_SAVE_STACK_CONTEXT 0
        mov     [rsp + 0x20], rcx
        mov     [rsp + 0x28], rdx
%endmacro

; Scratch regions are caller-owned by the worker. Regions with disjoint scene
; lifetimes may share the common prefix; P4 has its own larger scene workspace.
%define RWS_WORLD_ORDER                     0
%define RWS_WORLD_ORDER_BYTES               16384
%define RWS_WORLD_STATE                     0
%define RWLS_XYZ                             0
%define RWLS_VIS                             3072
%define RWLS_STATE                          3328
%define PLS_BASE                             0
%define PLS_WORLD                            8
%define PLS_ZET                              16
%define PLS_KOL                              24
%define PLS_OBJECTS                          32
%define PLS_TEXTURY                          40
%define PLS_TRACE                            48
%define PLS_COUNT                            56
%define PLS_RECNO                            60
%define PLS_TYPE                             64
%define PLS_LOOP_INDEX                       68
%define PLS_FRAME                            72
%define PLS_WORKER                           80
%define PLS_RENDER_FLAGS                     88
%define PLS_ENHANCED_ACTIVE                  92
%define PLS_PROFILE                          96
%define PLS_WORLD_STRIDE                     104
%define PLS_VISIBLE_OFFSET                   108
%define PLS_X_OFFSET                          112
%define PLS_Y_OFFSET                          116
%define PLS_Z_OFFSET                          120
%define PLS_OBJECT_SLOT_OFFSET               124
%define PLS_TEXTURE_SLOT_OFFSET              128
%define PLS_MIN_VISIBLE_DEPTH                132
%define PLS_SORT_DEPTH_SHIFT                 136
%define PLS_SORT_DIRECTION                   140
%define PLS_OBJECT_TABLE_STRIDE               144
%define PLS_OBJECT_SLOT_BIAS                  148
%define PLS_OBJECT_SLOT_COUNT                 152
%define PLS_TEXTURE_TABLE_STRIDE              156
%define PLS_TEXTURE_SLOT_BIAS                 160
%define PLS_TEXTURE_SLOT_COUNT                164
%define PLS_OBJECT_SLOT                       168
%define PLS_TEXTURE_SLOT                      172
%define PLS_OBJECT_VALUE                      176
%define PLS_SCENE_ADAPTER                     184
%define PLS_TEXTURE_BASES_READY               188
%define PLS_TEXTURE_BASES                     192
%define RWS_SORT_ADDRS                      16384
%define RWS_SORT_BUCKETS                    16512
%define RWS_SORT_BUCKET_BYTES               4800
%define RWS_P4                              81920
%define RWS_P4_BYTES                        24576
%define RWS_P8                              106496
%define RWS_P8_BYTES                        16384
%define RWS_COMMON                          122880
%define RWS_COMMON_BYTES                    8192
%define RWS_P2DRAW                          122880
%define RWS_TXTR                            123648
%define RWS_P3                              124672
%define RWS_EFFECT                          122880
%define RWS_EFFECT_BYTES                    8192

; P4's bounded raster bridge keeps the original 64-byte draw-argument ABI,
; alongside standard triangle/material records in worker-owned storage.
%define P4_TRIANGLE                         0
%define P4_MATERIAL                         64
%define P4_DRAW_ARGS                        112
%define P4_FRAME                            176
%define P4_WORKER                           184
%define P4_CAMERA_PROFILE                   192
%define P4_CAMERA_INPUT                     272
%define P4_INPUT_MODE                       456
%define P4_FLOAT_TRANSFORM                  460
%define P4_NORMAL_UV_MODE                   464

; P8's original fixed-point scan converter mutates its submitted triangle.
; Keep that triangle, material, and edge-walk scratch private to the worker.
%define P8_TRIANGLE                         0
%define P8_MATERIAL                         64
%define P8_FRAME                            112
%define P8_WORKER                           120
%define P8_XS                               128
%define P8_DX1                              132
%define P8_DY1                              136
%define P8_DX2                              140
%define P8_DY2                              144
%define P8_DY3                              148
%define P8_PD1                              152
%define P8_PD2                              156
%define P8_POM                              160
%define P8_MEM                              164
%define P8_CAMERA_PROFILE                   176
%define P8_CAMERA_INPUT                     256
%define P8_INPUT_MODE                       440
%define P8_FLOAT_TRANSFORM                  444
%define P8_NORMAL_UV_MODE                   448

; P6 bump-map and P7 water effects append worker-local loop state after the
; common effect record. Scene-owned animation values remain part-owned.
%define P6_STATE                            88
%define P6_BUMP_X                           0
%define P6_BUMP_Y                           4
%define P6_BUMP_X_BASE                      8
%define P6_BUMP_Y_BASE                      12
%define P7_STATE                            88
%define P7_WATER_X                          0
%define P7_WATER_Y                          2
%define P7_INNER_WATER                      4

; P2/P5 object draw state, relative to RWS_P2DRAW.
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
%define P2D_STATE_BYTES                     424

; VoodkaEnhancedTriangleInputV2 / VoodkaEnhancedVertexInput C ABI.
%define ERT_V2_SIZE                            80
%define ERT_V2_VERSION                         2
%define ERT_SIZE                               0
%define ERT_VERSION                            4
%define ERT_FLAGS                              8
%define ERT_INSTANCE_OUTCODE                  12
%define ERT_FLAG_CLIP_OUTCODES                 1
%define ERT_VERTEX0                            16
%define ERT_VERTEX1                            32
%define ERT_VERTEX2                            48
%define ERT_OUTCODE0                          64
%define ERT_OUTCODE1                          68
%define ERT_OUTCODE2                          72
%define ERT_RESERVED                          76
%define ERV_CAMERA_X                           0
%define ERV_CAMERA_Y                           4
%define ERV_CAMERA_Z                           8
%define ERV_UV_8_8                            12

; Versioned camera-space input for P1/P3/P4/P8.
%define ECP_V1_SIZE                            80
%define ECP_V1_VERSION                         1
%define ECP_SIZE                               0
%define ECP_VERSION                            4
%define ECP_SCENE_ID                           8
%define ECP_FLAGS                              12
%define ECP_FOCAL_X                            16
%define ECP_FOCAL_Y                            24
%define ECP_CENTER_X                           32
%define ECP_CENTER_Y                           40
%define ECP_DEPTH_SCALE                        48
%define ECP_DEPTH_OFFSET                       56
%define ECP_NEAR_DEPTH                         64
%define ECP_FAR_DEPTH                          72
%define ECT_V1_SIZE                            76
%define ECT_V1_VERSION                         1
%define ECT_SIZE                                0
%define ECT_VERSION                             4
%define ECT_FLAGS                               8
%define ECT_RESERVED                           12
%define ECT_VERTEX0                             16
%define ECT_VERTEX1                             36
%define ECT_VERTEX2                             56
%define ECV_CAMERA_X                            0
%define ECV_CAMERA_Y                            4
%define ECV_CAMERA_Z                            8
%define ECV_UV0_8_8                            12
%define ECV_UV1_8_8                            16

%define ECT_V2_SIZE                           184
%define ECT_V2_VERSION                          2
%define ECT2_SIZE                               0
%define ECT2_VERSION                            4
%define ECT2_FLAGS                              8
%define ECT2_RESERVED                          12
%define ECT2_VERTEX0                            16
%define ECT2_VERTEX1                            72
%define ECT2_VERTEX2                           128
%define ECV2_CAMERA_X                           0
%define ECV2_CAMERA_Y                           8
%define ECV2_CAMERA_Z                          16
%define ECV2_UV0_U                             24
%define ECV2_UV0_V                             32
%define ECV2_UV1_U                             40
%define ECV2_UV1_V                             48

; Versioned source-space scene transform request; outputs use double lanes.
%define EST_V1_SIZE                           120
%define EST_V1_VERSION                          1
%define EST_SIZE                                0
%define EST_VERSION                             4
%define EST_SCENE_ID                            8
%define EST_VERTEX_COUNT                       12
%define EST_SOURCE_STRIDE                      16
%define EST_FLAGS                              20
%define EST_FLAG_NORMAL_UV0                     1
%define EST_SOURCE_POSITIONS                   24
%define EST_CAMERA_POSITIONS                   32
%define EST_SOURCE_NORMALS                     40
%define EST_NORMAL_UV0                         48
%define EST_OBJECT_ANGLE_X                     56
%define EST_OBJECT_ANGLE_Y                     60
%define EST_OBJECT_ANGLE_Z                     64
%define EST_CAMERA_ANGLE_X                     68
%define EST_CAMERA_ANGLE_Y                     72
%define EST_CAMERA_ANGLE_Z                     76
%define EST_TRANSLATION_X                      80
%define EST_TRANSLATION_Y                      88
%define EST_TRANSLATION_Z                      96
%define EST_NORMAL_UV_BIAS_U                  104
%define EST_NORMAL_UV_BIAS_V                  112

; P1 textured head triangle/material submission state.
%define RWS_P1                              123392
%define P1_TRIANGLE                         0
%define P1_MATERIAL                         64
%define P1_CAMERA_PROFILE                   112
%define P1_CAMERA_INPUT                     192
%define P1_INPUT_MODE                       376
%define P1_FLOAT_TRANSFORM                  380

; P3 dual-texture triangle/material submission state.
%define RWS_P3_TRIANGLE                     RWS_P3
%define P3_TRIANGLE                         0
%define P3_MATERIAL                         64
%define P3_CAMERA_PROFILE                   192
%define P3_CAMERA_INPUT                     272
%define P3_INPUT_MODE                       456
%define P3_FLOAT_TRANSFORM                  460
%define P3_DX1                              112
%define P3_DY1                              116
%define P3_DX2                              120
%define P3_DY2                              124
%define P3_DY3                              128
%define P3_PSTEP                            132
%define P3_ESTEP                            136
%define P3_PD1                              140
%define P3_MD1                              144
%define P3_PD2                              148
%define P3_MD2                              152
%define P3_POM                              156
%define P3_MEM                              160
%define P3_XS                               176
%define P3_STATE_BYTES                      180

; Legacy tm_face working state, relative to RWS_TXTR in worker scratch.
%define TX_X1                               0
%define TX_XS                               4
%define TX_Y1                               8
%define TX_P1                               12
%define TX_X2                               16
%define TX_Y2                               20
%define TX_P2                               24
%define TX_X3                               28
%define TX_Y3                               32
%define TX_P3                               36
%define TX_DX1                              40
%define TX_DY1                              44
%define TX_DX2                              48
%define TX_DY2                              52
%define TX_DY3                              56
%define TX_PD1                              60
%define TX_PD2                              64
%define TX_POM                              68
%define TX_MEM                              70
%define TX_STATE_BYTES                     80

; Versioned renderer contract sidecars. Appended below the established ABI;
; do not renumber or insert into the legacy records above.
%define VK_RENDER_FRAME_DESC_VERSION_1             1
%define VK_RENDER_FRAME_DESC_V1_SIZE                96
%define VK_RENDER_SCENE_PROFILE_VERSION_1           1
%define VK_RENDER_SCENE_PROFILE_V1_SIZE             120
%define VK_RENDER_TARGET_VIEW_VERSION_1             1
%define VK_RENDER_TARGET_VIEW_V1_SIZE               48
%define VK_RENDER_PALETTE_VIEW_VERSION_1            1
%define VK_RENDER_PALETTE_VIEW_V1_SIZE              48
%define VK_RENDER_TEXTURE_VIEW_VERSION_1            1
%define VK_RENDER_TEXTURE_VIEW_V1_SIZE              64
%define VK_RENDER_MATERIAL_VIEW_VERSION_1           1
%define VK_RENDER_MATERIAL_VIEW_V1_SIZE             88
%define VK_RENDER_SCENE_TEXTURE_SLOT_CAPACITY        10

%define VK_RENDER_BACKEND_EXACT                      0
%define VK_RENDER_BACKEND_ENHANCED_GEOMETRY          1
%define VK_RENDER_BACKEND_COMPATIBILITY_PRESENTATION 2
%define VK_RENDER_BACKEND_CAP_EXACT                  1
%define VK_RENDER_BACKEND_CAP_ENHANCED_GEOMETRY      2
%define VK_RENDER_BACKEND_CAP_COMPATIBILITY_PRESENTATION 4
%define VK_RENDER_OUTPUT_INDEXED                     0
%define VK_RENDER_OUTPUT_ORDERED_DITHER              1
%define VK_RENDER_OUTPUT_RGBA8_SRGB                  2
%define VK_RENDER_OUTPUT_CAP_INDEXED                 1
%define VK_RENDER_OUTPUT_CAP_ORDERED_DITHER          2
%define VK_RENDER_OUTPUT_CAP_RGBA8_SRGB              4
%define VK_RENDER_PIXEL_FORMAT_INDEX8                1
%define VK_RENDER_PIXEL_FORMAT_RGB8                  2
%define VK_RENDER_PIXEL_FORMAT_RGBA8_SRGB            3
%define VK_RENDER_PALETTE_FORMAT_DAC_RGB6            1
%define VK_RENDER_PALETTE_FORMAT_RGB8                2
%define VK_RENDER_PROFILE_POLICY_SCENE_SPECIFIC      0
%define VK_RENDER_SORT_DIRECTION_NEAR_TO_FAR         -1
%define VK_RENDER_SORT_DIRECTION_FAR_TO_NEAR         1
%define VK_RENDER_SORT_TIE_STABLE_INPUT              0
%define VK_RENDER_MATERIAL_OP_SCENE_LEGACY           0
%define VK_RENDER_MATERIAL_OP_INDEX_LOOKUP           1
%define VK_RENDER_MATERIAL_OP_INDEX_OFFSET           2
%define VK_RENDER_MATERIAL_OP_RGB_SAMPLE             3
%define VK_RENDER_SAMPLER_FILTER_INHERIT             0
%define VK_RENDER_SAMPLER_FILTER_NEAREST             1
%define VK_RENDER_SAMPLER_FILTER_BILINEAR            2
%define VK_RENDER_SAMPLER_FILTER_TRILINEAR           3
%define VK_RENDER_SAMPLER_FILTER_ANISOTROPIC         4
%define VK_RENDER_SAMPLER_FILTER_EWA                 5
%define VK_RENDER_WRAP_REPEAT                        0
%define VK_RENDER_WRAP_CLAMP                         1
%define VK_RENDER_VIEW_FLAG_PALETTE_DEPENDENT        1
%define VK_RENDER_TARGET_FLAG_WRITABLE               1
%define VK_RENDER_SCENE_P1                           1
%define VK_RENDER_SCENE_P2                           2
%define VK_RENDER_SCENE_P3                           3
%define VK_RENDER_SCENE_P4                           4
%define VK_RENDER_SCENE_P5                           5
%define VK_RENDER_SCENE_P6                           6
%define VK_RENDER_SCENE_P7                           7
%define VK_RENDER_SCENE_P8                           8

; VoodkaRenderTargetViewV1
%define RTV1_STRUCT_SIZE                             0
%define RTV1_VERSION                                 4
%define RTV1_PIXELS                                  8
%define RTV1_BYTE_LENGTH                             16
%define RTV1_WIDTH                                   24
%define RTV1_HEIGHT                                  28
%define RTV1_ROW_STRIDE_BYTES                        32
%define RTV1_FORMAT                                  36
%define RTV1_FLAGS                                   40
%define RTV1_RESERVED                                44

; VoodkaRenderPaletteViewV1
%define RPV1_STRUCT_SIZE                             0
%define RPV1_VERSION                                 4
%define RPV1_ENTRIES                                 8
%define RPV1_BYTE_LENGTH                             16
%define RPV1_CONTENT_IDENTITY                        24
%define RPV1_ENTRY_COUNT                             32
%define RPV1_FORMAT                                  36
%define RPV1_FLAGS                                   40
%define RPV1_RESERVED                                44

; VoodkaRenderTextureViewV1
%define RTVIEW1_STRUCT_SIZE                          0
%define RTVIEW1_VERSION                              4
%define RTVIEW1_PIXELS                               8
%define RTVIEW1_BYTE_LENGTH                          16
%define RTVIEW1_WIDTH                                24
%define RTVIEW1_HEIGHT                               28
%define RTVIEW1_ROW_STRIDE_BYTES                     32
%define RTVIEW1_FORMAT                               36
%define RTVIEW1_FLAGS                                40
%define RTVIEW1_RESERVED                             44
%define RTVIEW1_CONTENT_IDENTITY                     48
%define RTVIEW1_PALETTE_EPOCH                        56

; VoodkaRenderSceneProfileV1
%define RSP1_STRUCT_SIZE                             0
%define RSP1_VERSION                                 4
%define RSP1_SCENE_ID                                8
%define RSP1_PROFILE_ID                              12
%define RSP1_BACKEND_CAPABILITIES                    16
%define RSP1_OUTPUT_CAPABILITIES                     20
%define RSP1_TRANSFORM_KIND                          24
%define RSP1_PROJECTION_KIND                         28
%define RSP1_CULL_KIND                               32
%define RSP1_WORLD_SORT_KIND                         36
%define RSP1_FACE_SORT_KIND                          40
%define RSP1_RASTER_COVERAGE_KIND                    44
%define RSP1_UV_KIND                                 48
%define RSP1_MATERIAL_OPERATION                      52
%define RSP1_SORT_DEPTH_SHIFT                        56
%define RSP1_SORT_DIRECTION                          60
%define RSP1_SORT_TIE_POLICY                         64
%define RSP1_CLIP_LEFT                               68
%define RSP1_CLIP_TOP                                72
%define RSP1_CLIP_RIGHT                              76
%define RSP1_CLIP_BOTTOM                             80
%define RSP1_RESERVED0                               84
%define RSP1_TRANSFORM_CONSTANTS                     88
%define RSP1_TRANSFORM_CONSTANT_COUNT                96
%define RSP1_RESERVED1                               100
%define RSP1_PROJECTION_CONSTANTS                    104
%define RSP1_PROJECTION_CONSTANT_COUNT               112
%define RSP1_RESERVED2                               116

; VoodkaRenderMaterialViewV1
%define RMV1_STRUCT_SIZE                             0
%define RMV1_VERSION                                 4
%define RMV1_TEXTURE0                                8
%define RMV1_TEXTURE1                                16
%define RMV1_PALETTE                                 24
%define RMV1_LOOKUP                                  32
%define RMV1_LOOKUP_BYTE_LENGTH                      40
%define RMV1_SHADING_OPERATION                       48
%define RMV1_SAMPLER_FILTER                          52
%define RMV1_WRAP_U                                  56
%define RMV1_WRAP_V                                  60
%define RMV1_FLAGS                                   64
%define RMV1_SHADE_OFFSET                            68
%define RMV1_COLOR_OFFSET                            72
%define RMV1_INDEX_OFFSET                            76
%define RMV1_RESERVED                                80

; VoodkaRenderFrameDescV1
%define RFD1_STRUCT_SIZE                             0
%define RFD1_VERSION                                 4
%define RFD1_FRAME_ID                                8
%define RFD1_PALETTE_EPOCH                           16
%define RFD1_MOD_POS                                 24
%define RFD1_RETRACE_DELTA                           28
%define RFD1_LOGICAL_WIDTH                           32
%define RFD1_LOGICAL_HEIGHT                          36
%define RFD1_LOGICAL_PITCH_BYTES                     40
%define RFD1_BACKEND                                 44
%define RFD1_OUTPUT_MODE                             48
%define RFD1_FLAGS                                   52
%define RFD1_TARGET                                  56
%define RFD1_PALETTE                                 64
%define RFD1_PROFILE                                 72
%define RFD1_MATERIALS                               80
%define RFD1_MATERIAL_COUNT                          88
%define RFD1_RESERVED                                92

; Static, source-ordered scene pass plan sidecars.
%define VK_RENDER_PASS_PLAN_VERSION_1                 1
%define VK_RENDER_PASS_PLAN_V1_SIZE                   24
%define VK_RENDER_PASS_STEP_VERSION_1                 1
%define VK_RENDER_PASS_STEP_V1_SIZE                   32
%define VK_RENDER_PASS_PHASE_SETUP                    0
%define VK_RENDER_PASS_PHASE_INTRO                    1
%define VK_RENDER_PASS_PHASE_FRAME                    2
%define VK_RENDER_PASS_PHASE_TRANSITION               3
%define VK_RENDER_PASS_PHASE_SECONDARY                4
%define VK_RENDER_PASS_PHASE_OUTRO                    5
%define VK_RENDER_PASS_KIND_SCENE_SETUP               1
%define VK_RENDER_PASS_KIND_STATE_UPDATE              2
%define VK_RENDER_PASS_KIND_GEOMETRY                  3
%define VK_RENDER_PASS_KIND_EFFECT                    4
%define VK_RENDER_PASS_KIND_PALETTE_COMMIT            5
%define VK_RENDER_PASS_KIND_WAIT_RETRACE              6
%define VK_RENDER_PASS_KIND_PRESENT                   7
%define VK_RENDER_PASS_CADENCE_ONCE                   0
%define VK_RENDER_PASS_CADENCE_PER_FRAME              1
%define VK_RENDER_PASS_CADENCE_CONDITIONAL            2
%define VK_RENDER_PASS_OP_SCENE_SETUP                 1
%define VK_RENDER_PASS_OP_STATE_UPDATE                2
%define VK_RENDER_PASS_OP_CAMERA_MORPH_UPDATE         3
%define VK_RENDER_PASS_OP_WORLD_DRAW                  4
%define VK_RENDER_PASS_OP_OBJECT_DRAW                 5
%define VK_RENDER_PASS_OP_INDEXED_DRAW                6
%define VK_RENDER_PASS_OP_TUNNEL_DRAW                 7
%define VK_RENDER_PASS_OP_BUMP_DRAW                   8
%define VK_RENDER_PASS_OP_WATER_DRAW                  9
%define VK_RENDER_PASS_OP_MIRROR_BAKE                 10
%define VK_RENDER_PASS_OP_RIPPLE_UPDATE               11
%define VK_RENDER_PASS_OP_SUN_DRAW                    12
%define VK_RENDER_PASS_OP_LOGO_DRAW                   13
%define VK_RENDER_PASS_OP_SPRITE_DRAW                 14
%define VK_RENDER_PASS_OP_IMAGE_DRAW                  15
%define VK_RENDER_PASS_OP_SCREEN_ROLL                 16
%define VK_RENDER_PASS_OP_PHASE_MIX                   17
%define VK_RENDER_PASS_OP_PALETTE_LOAD                18
%define VK_RENDER_PASS_OP_PALETTE_FADE                19
%define VK_RENDER_PASS_OP_PALETTE_FLASH               20
%define VK_RENDER_PASS_OP_PALETTE_RESTORE             21
%define VK_RENDER_PASS_OP_WAIT_RETRACE                22
%define VK_RENDER_PASS_OP_FRAME_PRESENT               23
%define VK_RENDER_PASS_OP_SCENE_OUTRO                 24
%define VK_RENDER_PASS_OP_PAGE_ADVANCE                25

; VoodkaRenderPassStepV1
%define RPS1_STRUCT_SIZE                              0
%define RPS1_VERSION                                  4
%define RPS1_PHASE                                    8
%define RPS1_ORDINAL                                  12
%define RPS1_KIND                                     16
%define RPS1_OPERATION                                20
%define RPS1_CADENCE                                  24
%define RPS1_FLAGS                                    28

; VoodkaRenderPassPlanV1
%define RPP1_STRUCT_SIZE                              0
%define RPP1_VERSION                                  4
%define RPP1_SCENE_ID                                 8
%define RPP1_STEP_COUNT                               12
%define RPP1_STEPS                                    16

; Static P4/P8 composite-mesh adapter sidecars. Group face ranges are in
; source connectivity order; they do not replace the per-scene painter walk.
%define VK_RENDER_SCENE_MESH_PLAN_VERSION_1           1
%define VK_RENDER_SCENE_MESH_PLAN_V1_SIZE             48
%define VK_RENDER_MESH_GROUP_VERSION_1                1
%define VK_RENDER_MESH_GROUP_V1_SIZE                  48
%define VK_RENDER_MESH_MATERIAL_VERSION_1             1
%define VK_RENDER_MESH_MATERIAL_V1_SIZE               44
%define VK_RENDER_MESH_UV_KIND_CON2_POSITION          0
%define VK_RENDER_MESH_UV_KIND_PROJECTED_PLANE        1
%define VK_RENDER_MESH_UV_KIND_NORMAL_DERIVED         2
%define VK_RENDER_MESH_TRANSFORM_GROUP_STATIC         0
%define VK_RENDER_MESH_TRANSFORM_GROUP_P4_ANIMATED    1
%define VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_1      1
%define VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_2      2
%define VK_RENDER_MESH_TRANSFORM_GROUP_P8_HERO_3      3
%define VK_RENDER_MESH_GROUP_FLAG_BACKFACE_CULL       1
%define VK_RENDER_MESH_GROUP_P4_BASE_SHAPE            1
%define VK_RENDER_MESH_GROUP_P4_AUXILIARY_PLATE       2
%define VK_RENDER_MESH_GROUP_P4_PLANE                 3
%define VK_RENDER_MESH_GROUP_P4_CPU_DETAIL            4
%define VK_RENDER_MESH_GROUP_P4_CHROME                5
%define VK_RENDER_MESH_GROUP_P8_UPPER_RING            1
%define VK_RENDER_MESH_GROUP_P8_CAP_PLANE             2
%define VK_RENDER_MESH_GROUP_P8_CAP_TRANSITION        3
%define VK_RENDER_MESH_GROUP_P8_HERO_1                4
%define VK_RENDER_MESH_GROUP_P8_HERO_2                5
%define VK_RENDER_MESH_GROUP_P8_HERO_3                6
%define VK_RENDER_MESH_GROUP_P8_LOWER_CLOSURE         7
%define VK_RENDER_MESH_MATERIAL_P4_SW_BASE            1
%define VK_RENDER_MESH_MATERIAL_P4_V_TXR1             2
%define VK_RENDER_MESH_MATERIAL_P4_SW_PLANE           3
%define VK_RENDER_MESH_MATERIAL_P4_PROC               4
%define VK_RENDER_MESH_MATERIAL_P4_METAL              5
%define VK_RENDER_MESH_MATERIAL_P8_SW_BASE            1
%define VK_RENDER_MESH_MATERIAL_P8_SW_PLANE           2
%define VK_RENDER_MESH_MATERIAL_P8_SW_CAP             3
%define VK_RENDER_MESH_MATERIAL_P8_METAL              4

; VoodkaRenderMeshGroupV1
%define RMG1_STRUCT_SIZE                               0
%define RMG1_VERSION                                   4
%define RMG1_GROUP_ID                                  8
%define RMG1_TRANSFORM_GROUP_ID                        12
%define RMG1_FIRST_FACE                                16
%define RMG1_FACE_COUNT                                20
%define RMG1_FIRST_VERTEX                              24
%define RMG1_VERTEX_COUNT                              28
%define RMG1_MATERIAL_ID                               32
%define RMG1_UV_KIND                                   36
%define RMG1_FLAGS                                     40
%define RMG1_RESERVED                                 44

; VoodkaRenderMeshMaterialV1
%define RMM1_STRUCT_SIZE                               0
%define RMM1_VERSION                                   4
%define RMM1_MATERIAL_ID                               8
%define RMM1_TEXTURE_SLOT                              12
%define RMM1_SHADING_OPERATION                        16
%define RMM1_SAMPLER_FILTER                            20
%define RMM1_WRAP_U                                    24
%define RMM1_WRAP_V                                    28
%define RMM1_FLAGS                                     32
%define RMM1_INDEX_OFFSET                              36
%define RMM1_RESERVED                                 40

; Scene compatibility profiles used by the indexed frame/output adapter.
%define VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_VERSION_1 1
%define VK_RENDER_INDEXED_COMPATIBILITY_PROFILE_V1_SIZE 36
%define VK_RENDER_INDEXED_EFFECT_MASK_FADE             1
%define VK_RENDER_INDEXED_EFFECT_LOGO_OVERLAY          2
%define VK_RENDER_INDEXED_EFFECT_TUNNEL_LOOKUP         4
%define VK_RENDER_INDEXED_EFFECT_CUSTOM_DUAL_TEXTURE_RASTER 8
%define VK_RENDER_INDEXED_EFFECT_SUN_SPRITE            16
%define VK_RENDER_INDEXED_EFFECT_SCREEN_ROLL           32
%define VK_RENDER_INDEXED_EFFECT_BUMP_MAP              64
%define VK_RENDER_INDEXED_EFFECT_PHASE_IMAGE_MIX       128
%define VK_RENDER_INDEXED_EFFECT_WATER_SIMULATION      256
%define VK_RENDER_INDEXED_EFFECT_PALETTE_EVENTS        512
%define VK_RENDER_INDEXED_EFFECT_KNOWN_MASK            1023

; VoodkaRenderIndexedCompatibilityProfileV1
%define RICP1_STRUCT_SIZE                              0
%define RICP1_VERSION                                  4
%define RICP1_SCENE_ID                                 8
%define RICP1_BACKEND_CAPABILITIES                     12
%define RICP1_OUTPUT_CAPABILITIES                      16
%define RICP1_TARGET_FORMAT                            20
%define RICP1_PALETTE_FORMAT                           24
%define RICP1_INDEXED_EFFECT_MASK                      28
%define RICP1_RESERVED                                 32

; VoodkaRenderSceneMeshPlanV1
%define RSMP1_STRUCT_SIZE                              0
%define RSMP1_VERSION                                  4
%define RSMP1_SCENE_ID                                 8
%define RSMP1_GROUP_COUNT                              12
%define RSMP1_MATERIAL_COUNT                           16
%define RSMP1_FACE_COUNT                               20
%define RSMP1_VERTEX_COUNT                             24
%define RSMP1_RESERVED                                28
%define RSMP1_GROUPS                                   32
%define RSMP1_MATERIALS                                40
