# Camera Input Capture Samples

These images are representative middle frames from the P1/P3/P4/P8 projected-versus-camera enhanced-renderer capture pairs made on 2026-11-22. For each pair, the projected-input capture recorded a ModPos timeline and the camera-input capture replayed it. The comparison joined captures by equal `vbl_frame` and `modpos`; the saved images use the middle matched pair for each scene. Each image is the captured 320x200 indexed output converted to PNG with the frame palette.

The numeric comparison and its limits are in [`ORIGINAL_VS_ENHANCED_RENDERER.md`](../ORIGINAL_VS_ENHANCED_RENDERER.md#paired-projected-versus-camera-captures). These samples compare two enhanced input paths. They are not DOS reference captures and do not establish pixel parity.

| Scene | Previous projected adapter | Camera-space input |
|---|---|---|
| P1 | ![P1 projected](p1-projected.png) | ![P1 camera](p1-camera.png) |
| P3 | ![P3 projected](p3-projected.png) | ![P3 camera](p3-camera.png) |
| P4 | ![P4 projected](p4-projected.png) | ![P4 camera](p4-camera.png) |
| P8 | ![P8 projected](p8-projected.png) | ![P8 camera](p8-camera.png) |

## P4 transform regression pair

These captures use the same camera-space input, timeline, ModPos (`0x1000`),
and VBL frame (918). The left image uses the default shared floating-point
transform. The right image uses `--enhanced-transform=legacy`. The floating
image was captured after correcting the shared floating matrix to the source
`ENGINE.ASM`/P4 `prep_rot1/2` coefficient sign. Both images are 320x200 indexed
output converted with the frame palette.

| Floating transform (default) | Legacy integer transform |
|---|---|
| ![P4 floating transform](p4-floating-transform.png) | ![P4 legacy transform](p4-legacy-transform.png) |

The scene geometry returns to the expected cave and central-object layout.
The pair demonstrates this checkpoint regression fix; it does not establish
whole-timeline or DOS-image parity. See the P4 transform analysis in
[`ORIGINAL_VS_ENHANCED_RENDERER.md`](../ORIGINAL_VS_ENHANCED_RENDERER.md#floating-transform-behavior-and-the-p1-matrix-sign-regression).
