# Improvements moved to the render-core branch

This repository keeps the renderer as the parent repository
(DTSProAudio/iab-renderer) ships it, plus the build (CMake, the IABLib package,
the Catch2 tests, the tools), the portability changes and the bug fixes. The
improvements listed below are not in it. They live on the `render-core` branch
of this fork (at 180e7ad, the `main` they were removed from), which the
render-core project uses.

The multi-threaded renderer stays, behind the CMake option `IAB_RENDERER_MT`
(ON by default; OFF builds the single-threaded renderer only).

## Features

1. Float audio data element (`IABAudioDataFloat`, `kIABElementID_AudioDataFloat`),
   which the renderers read without decoding.
2. `IABRendererMTInterface::RenderFloatFrame()` and the `IABFloatFrame`,
   `IABFloatObject`, `IABFloatPan`, `IABFloatBed` and `IABFloatBedChannel`
   structures.
3. `IABObjectGainsSink` and `SetObjectGainsSink()`: the channel gains of each
   rendered object sub-block.
4. 2D VBAP speaker pairs for sources on the horizon, `addVBAPPatch()` with two
   speakers, and seven layouts: `IAB_c2.0.direct`, `IAB_c5.0`, `IAB_c5.1.2`,
   `IAB_c5.1.4.dolby`, `IAB_c7.0.2`, `IAB_c7.0` and `IAB_c7.1.2`
   (`.vbap.cfg`).

## Performance

1. `VirtualSources`: prefix sums of the leaf gains for the averaged ranges.
2. `IABInterior`: the extended sources are reused instead of rebuilt.
3. `VBAPRenderer`: a hash index of the previously rendered sources, a flat
   downmix table and reused extent buffers.
4. `IABRendererMT`:
   1. each thread clears its own VBAP cache;
   2. one `IABTransform` per sub-block renderer;
   3. a short spin before a mutex sleeps;
   4. worker threads at the user-interactive QoS class on macOS.

## Tests kept, compiled but not run

This tests the float frame above. It does not compile without it, so its whole
content sits inside `#ifdef IAB_RENDER_CORE_FEATURES`: it is compiled as an
object library (`upstream_kept_tests`, so the analyzers see it) and not run
until the feature returns:

1. `tests/Upstream_Unit_Tests/IAB/IABRendererMTFloatFrameTests.cpp`
