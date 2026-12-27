# DreamHydro

Unreal Engine 5.8 water simulation library. Enable DreamHydroLab and add DreamHydro to a consuming module. The C++ runtime requires only Core. Positions and depth use metres, velocity uses m/s and time uses seconds. Convert Unreal centimetres at the host boundary.

| Header | Use |
| --- | --- |
| HydroRiverFlow.h | Bake downstream and cross-channel velocity from a depth grid, obstacles and prescribed discharge in m³/s. |
| HydroWhitewater.h | Advect surface foam with a source rate per cell. Reset when the bed changes. |
| HydroWaterfall.h | Sample the approach, lip, sheet, flight and time-dependent impact of a spillway. |
| HydroOcean.h | Update the seeded directional spectrum once per frame and share its elevation between rendering and buoyancy. |
| HydroIceEdge.h | Evaluate a scripted visual fracture response. Unsuitable for safety or load estimates. |
| HydroCoast.h | Evaluate a beach profile, incoming bore, backwash, and a folding wave cross-section in material coordinates. |
| HydroWake.h | Reconstruct bow waves and propeller foam from a sampled trajectory. The history function takes absolute seconds and returns position and velocity. |
| HydroPolar.h | Evaluate an impact wave, seasonal freeze and melt fractions, and swell attenuation under ice. |
| HydroEnvironment.h | Map horizontal wind and local rain to a bounded visual ripple multiplier. |
| HydroLens.h | Interpolate an ascending rectilinear mesh with the same diagonal as the renderer. The returned gradient describes the local plane. Lens progress supports reversible and manual crossings. |
| HydroAcoustics.h | Emit bounded source batches with energy in joules, speed in m/s, position in metres and observation time in seconds. The observer can convert them to particle events. |

## Tributary inflow on a surveyed reach

`FHydroRiverFlow::Bake` uses one discharge throughout a reach. Use `BakeProfile` for a river with junctions. Pass a nonnegative total discharge in m³/s for every downstream row. A constant profile uses the original path. A partly dry cross-section still conveys its assigned flow. A fully blocked section stops transport in the whole connected reach.

The solver distributes the supplied flow over each wet section and restores the section total after adding wakes. It follows changes in normalised streamline shares when calculating lateral velocity. This represents inflow distributed across the section, without a prescribed transverse jet. The travel coordinate integrates the inverse of section mean speed so that an accelerating current has continuous phase. The caller provides the graph and the transition around each confluence. This steady approximation does not exchange stored water between reaches.

## Optional GPU programs

DreamComputeShader can load the programs under DreamSource/Compute. They use independent per-instance storage. The host supplies input data and binds output textures.

* HydroWind retains a packed atlas of 256 RGBA8 frames, 128 × 128 each. HydroStream accepts six frames per update. The bands use 96, 96 and 64 frames with periods of 6.4, 5.6 and 2.4 seconds. The resident version takes frame coordinates, the streaming version takes interpolation weights. Both produce 128 × 384 RGBA16F.
* IcePack generates one transform per floe. Supply the centre (m), initial phase (rad), openness and footprint radius (m) once. Each step takes seconds, frozen fraction and melt fraction. Sample the two rows of the 1024 × 2 RGBA16F texture at texel centres at mip 0. Row 0 gives scaled cosine minus one, scaled sine and the XY translation in metres. Row 1 gives heave in metres, the two surface derivatives and relative thickness change. The host applies these to the undeformed mesh.
* Barrel takes a static table of 139 cross-section coefficients and three float4 records for each of 2,450 spray slots. It evaluates the folding sheet and ballistic spray in a 512 × 128 RGBA16F texture. Sample XYZ offsets in metres at mip zero using vertex index in row-major order. Sheet vertices occupy the first 37,530 texels. Spray uses four vertices per drop and the alpha channel marks live drops.
* Plunge advects a passive air fraction through a local 96 × 129 × 16 volume. Supply the static channel on reset, 129 impact samples and a 96 × 129 grid of spray contact doses per step. Rising bubbles replenish a separately transported surface film. Spacing in metres is (23/340, 9.2/129, 0.05) in downstream, across and depth order. The output packs shallow scattering, deep scattering surface density and foam coverage. The prescribed current and jet entrainment do not solve a coupled free surface or pressure field.

Run Unreal automation with the DreamHydro. prefix. The DreamHydroLab host adds GPU comparisons and an example of sampling the public DreamDynamicWorld interface.

## Credits

Algorithms and numerical fixtures adapted from [WateryJS](https://github.com/maxliebscher/WateryJS/tree/3218d93). [MIT notice](../ThirdParty/WateryJS/LICENSE). The initial C++ solvers originate in our [water contribution branch](https://github.com/kisspread/DreamDynamicWorld/tree/644f48f).
