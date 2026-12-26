# Improvements removed from main

This repository keeps the renderer as the parent repository
(DTSProAudio/iab-renderer) ships it, plus the build (CMake, the IABLib package,
the Catch2 tests, the tools), the portability changes and the bug fixes. The
improvements listed below under "Not on main" were removed from it. They live
mainly in the author's private render-core project, where they are developed
and used. The `render-core` branch of this repository that once held them no
longer exists: they are also in the history of `main`, at commit 180e7ad (the
tag `v-180e7ad-macos-arm64`), the last `main` that had them.

The multi-threaded renderer stays, behind the CMake option `IAB_RENDERER_MT`
(ON by default; OFF builds the single-threaded renderer only). The Apple
Accelerate code is behind `IAB_RENDERER_ACCELERATE` (ON by default on macOS).

## Back on main

Restored after the removal, so they are no longer only in the history:

1. `IABFloatPan`, `SubBlockPan` and `IABObjectSubBlockRenderer::PanOf`.
2. 2D VBAP speaker pairs for sources on the horizon (`addVBAPPatch()` with two
   speakers, the two-name `p` line of the configuration file).
3. The seven layouts: `IAB_c2.0.direct`, `IAB_c5.0`, `IAB_c5.1.2`,
   `IAB_c5.1.4.dolby`, `IAB_c7.0.2`, `IAB_c7.0` and `IAB_c7.1.2`
   (`.vbap.cfg`).
4. `VBAPRenderer` performance, checked in the code of `main`:
   1. the hash index of previously rendered sources (`CacheKey`);
   2. the flat downmix table (`DownmixEntry`, `downmixEntries_`);
   3. the reused working buffers of `RenderExtent` and `RenderHemisphere`
      (`extentGains_`, `hemisphereGains_`).
5. `VirtualSources`: prefix sums of the gains for the averaged ranges.

## Not on main

Features, in the history at 180e7ad:

1. Float audio data element (`IABAudioDataFloat`, `kIABElementID_AudioDataFloat`),
   which the renderers read without decoding.
2. `IABRendererMTInterface::RenderFloatFrame()` and the `IABFloatFrame`,
   `IABFloatObject`, `IABFloatBed` and `IABFloatBedChannel` structures.
3. `IABObjectGainsSink` and `SetObjectGainsSink()`: the channel gains of each
   rendered object sub-block.

Performance, in the history at 180e7ad, checked one by one against the code of
`main`:

1. `IABInterior`: the extended sources are reused instead of rebuilt (`main`
   clears the vector and pushes back on every sub-block).
2. `IABRendererMT`:
   1. each thread clears its own VBAP cache (`main` clears them from the
      calling thread, only above `MAX_VBAP_CACHE_SIZE`);
   2. one `IABTransform` per sub-block renderer (`main` builds a local one on
      each call);
   3. a short spin before a mutex sleeps;
   4. worker threads at the user-interactive QoS class on macOS.
