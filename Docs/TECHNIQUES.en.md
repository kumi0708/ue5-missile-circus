# Techniques

[日本語](TECHNIQUES.md)

Every shape, pattern, light and sound comes from code. There are no external models, textures, HDRIs or recordings.
Every picture here was drawn by this app. The trails are designed as shapes on screen; nothing here computes guidance or aiming.

## 1. Everything is a function of time

**Problem** Reverse, 0.03x speed and jumping to any moment must always give the same picture. If particles advance a little every frame, each jump means recomputing the past.

**Design** Every position and brightness is a function of film time. No result from an earlier frame is used.

**Implementation**
- [`FDemoClock`](../Source/MissileCircus/Core/DemoClock.cpp) is the only clock. The slow motion near 66 s and 95 s is a monotonic map `World(T)` from film time to world time.
- [`FMCShow`](../Source/MissileCircus/Choreography/MCShow.cpp) builds craft, trails and bursts from a fixed seed. One trail is a struct: start position, curve, how it joins, and its flourish.
- The director camera uses the same time. The viewer's camera is separate, so it moves freely while the film is paused.

**Check** [Automated tests](../Source/MissileCircus/Tests/MCTests.cpp) confirm that two builds from the same seed match byte for byte, and that jumping away and back restores the same state.

**Limit** Clouds and TSR reuse earlier frames to reduce noise. History is dropped after a cut or a jump, so the first few frames are coarser.

![Trail curves and final picture](Images/curves.jpg)
Left: the trail paths from the overview camera. Right: the final picture from the director camera at the same time.

## 2. Smoke

**Problem** Thousands of trails must each linger for seconds as connected smoke, and still look like smoke when you pause and move close.

**Design** At High quality the whole film is about 1.63 million puffs in one array, built at startup. The GPU evaluates only the range alive at that time.

```cpp
struct FMCPuff { FVector3f P; float Birth; FFloat16 Vx, Vy, Vz, Life, Size, Grow; uint32 Misc; };  // 32 bytes
```

**Implementation** ([`MCSmoke.usf`](../Plugins/MissileCircusRender/Shaders/Private/MCSmoke.usf), [`MCRender.cpp`](../Plugins/MissileCircusRender/Source/MissileCircusRender/Private/MCRender.cpp))
1. **Cull** `CullCS` computes motion, growth, turbulence and age. Distant puffs are thinned out and the survivors get longer and wider, so nothing pops.
2. **Sort** A counting sort on logarithmic depth orders puffs from back to front.
3. **Shadow** Opacity seen from the sun is accumulated in eight layers. Smoke casts shadows on smoke.
4. **Shade** A puff is a capsule along the trail, not a ball. World-anchored 3D noise breaks its outline and thickness; then come direct sun, back-lit rims, sky light and light from nearby bursts.
5. **Composite** A cloud volume sliced by depth (froxels) gives the part of the cloud in front of the smoke.

**An improvement** The first version used balls, which looked like strings of beads up close. Capsules along the flight direction, with noise fixed to the world instead of to each puff, made one continuous plume.

![Before and after](Images/review_smoke.jpg)
Left: the first build. Right: now. Same moments.

![Smoke breakdown](Images/smoke_debug.jpg)
Final picture, smoke age, smoke category, craft depth. Studio mode switches between them.

**Limit** Puffs in the same depth bin have no defined order. Smoke writes no depth, so depth of field is used only for close shots of craft.

## 3. Cloud sea

**Problem** Clouds that hold up as a space from above, inside and below.

**Implementation** ([`MCClouds.usf`](../Plugins/MissileCircusRender/Shaders/Private/MCClouds.usf), [`MCCommon.ush`](../Plugins/MissileCircusRender/Shaders/Private/MCCommon.ush))
- A layer between 1.1 and 4.2 km is ray-marched. Perlin–Worley 3D noise gives the shape, high-frequency Worley the detail, and a 2D weather map the layout. The GPU generates the noise at startup.
- Noise with different periods and angles is layered so that no repeat shows from high above.
- Multiple scattering is approximated by three octaves of attenuation.
- Clouds are computed at low resolution, and detail is recovered by reprojecting the previous frame.

**A defect we fixed** From below the clouds, the heavy craft showed through thick cloud as white shapes. Only the pixels of the craft used the brightness of the coarse froxels. Where cloud is dense, they now use the ray march, which stops at the same depth (`CloudBefore`).

![Clouds](Images/clouds.jpg)
A slice of the density noise, above the clouds, below them, and with smoke.

**Limit** Cloud resolution is lower than the screen, and thin edges lag by a few frames.

## 4. Light trails, bursts and ∞

[`MCGlow.usf`](../Plugins/MissileCircusRender/Shaders/Private/MCGlow.usf)

- Light is made of additive line segments. When a line would be thinner than a pixel, it keeps its width and loses brightness, so distant lines do not flicker.
- A burst computes its flash, fireball, black smoke, sparks, refracting shock wave and the light it casts on smoke and craft from the same time. Light reaching the hero craft is capped at about the strength of the sun, so a close burst does not erase it.
- The sculpture in chapter 6 is 900 closed curves at High quality. Four formulas (vortex, braided ring, flower, ∞) blend with a different delay for each curve.

![The sculpture changing](Images/infinity_morph.jpg)

## 5. Craft

[`MCMesh.cpp`](../Source/MissileCircus/Geometry/MCMesh.cpp), [`MCCraft.cpp`](../Source/MissileCircus/Geometry/MCCraft.cpp), [`MCHull.ush`](../Plugins/MissileCircusRender/Shaders/Private/MCHull.ush)

Meshes combine lofts, wings, solids of revolution and tubes. Normals come from crease angles, occlusion from rays against a BVH. There are three LODs; the hero body has 88,464 / 29,632 / 5,464 triangles.
Panel lines, rivets, dirt, paint and the craft number are computed from coordinates in the shader. There are no image textures.

![Stages](Images/craft_build.jpg)
![Six directions](Images/craft_views.jpg)
![Escort and heavy craft](Images/crafts.jpg)

**Limit** The cockpit interior is modelled for medium shots. Within a few tens of centimetres its simplicity shows.

## 6. Cinematic and Cel

Trails, cameras and sound are shared. Cel is not a filter that reduces colours afterwards; it has its own drawing path. Smoke is drawn as capsules with depth and split into bands of colour. Outlines come from breaks in depth and normals. Sky and sea use a palette for each chapter.

![Styles compared](Images/cel.jpg)

## 7. Frame

| Order | Who | What |
|---|---|---|
| 1 | UE | Deferred rendering of craft. Virtual Shadow Maps, SkyAtmosphere, real-time SkyLight |
| 2 | Custom RDG passes | Clouds, smoke cull and sort, smoke shadow, smoke, sea and sky composite, light trails |
| 3 | UE | Depth of field, TSR, bloom, tone mapping |
| 4 | Slate | Interface |

The custom passes run just before depth of field through `ISceneViewExtension`. That is before TSR, so TSR also reconstructs the low-resolution smoke.

- **Why no Lumen** Sky and smoke are the subject, and the sky is almost all that lights the craft. A SkyLight captured from the atmosphere covers indirect light, and the time went to smoke and clouds.
- **Why no Niagara** Its simulation depends on the previous frame, which rules out exact reverse and jumps.
- **Why no `VolumetricCloud`** Mixing smoke and cloud by depth needs the light and transmittance part-way through the cloud.

## 8. Sound

[`MCSynth.cpp`](../Source/MissileCircus/Audio/MCSynth.cpp) synthesises 180 seconds of music (96 BPM, 72 bars) and the effects at startup, from waveforms, filters, noise, envelopes and reverb only.
[`MCMusic.cpp`](../Source/MissileCircus/Audio/MCMusic.cpp) derives the playback position from DemoClock every time. Small drift is absorbed by changing the speed slightly; beyond 50 ms it realigns with a short fade.

## 9. Interface and measurement

- The interface is drawn with Slate only. Icons are shapes drawn in code.
- The FPS at the top left comes from real frame intervals over the last 0.5 s. It does not depend on film time or playback speed, and reads `-- FPS` before the first measurement.
- [`build.ps1`](../Scripts/build.ps1) and [`package.ps1`](../Scripts/package.ps1) write the build information into the app. The GPU name and other runtime facts are read at startup.

![Studio](Images/ui_studio.jpg)
![Settings, About and photo mode](Images/ui_panels.jpg)
![Resolutions](Images/ui_sizes.jpg)
The interface keeps the same proportions at 1280×720 and 3840×2160.

## 10. Automation

No step needs manual work in the editor. Commandlets in [`MissileCircusEditor`](../Source/MissileCircusEditor) create the materials, meshes and map the same way every time.
[`capture-plan.json`](../Scripts/capture-plan.json) lists times and viewpoints, so the same pictures can be taken on the real GPU again and again. Quality work compared these fixed pictures.
See [BUILD.md](BUILD.md) for the steps and [QUALITY_REVIEW.md](QUALITY_REVIEW.md) for the history (both in Japanese).

## References

- Schneider, *Real-Time Volumetric Cloudscapes*, GPU Pro 7 (noise combination)
- Wrenninge et al., *Oz: The Great and Volumetric*, SIGGRAPH 2013 (multiple scattering approximation)
