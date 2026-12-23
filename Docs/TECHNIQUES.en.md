# Techniques

[日本語](TECHNIQUES.md)

Every shape, pattern and sound is made by code. No external models, textures, HDRIs or recordings are used.

## 1. Trails

A trail is a struct with a launch point, a path, a way of joining that path and a decorative motion. Its position is a function of time and does not depend on the previous frame.
There are four curve types: direct, arc, spiral and ribbon. `FMCShow::BuildTracks` arranges them into waves on the beat, braids and flower-like bursts.
This designs patterns on screen. It contains no guidance or targeting calculation.

## 2. Smoke

1. **Generate**: at start-up, every puff of the film is written to one array sorted by birth time (32 bytes per puff).
2. **Cull**: a compute shader evaluates only the range that can be alive now: motion, growth, turbulence, life and distance thinning. Remaining puffs grow to make up for the ones removed, so nothing pops in the distance.
3. **Sort**: a counting sort over 8192 logarithmic depth bins, back to front. Order inside one bin is arbitrary.
4. **Shadow**: opacity seen from the sun is accumulated in eight slices, which darkens the shaded side and leaves bright rims.
5. **Shade**: puffs are treated as spheres whose normals are broken up by 3D noise, lit by the sun, sky and nearby bursts.
6. **Composite**: smoke and clouds are merged by depth.

## 3. Sea of clouds

A layer between 1.1 and 4.2 km is ray-marched. Perlin–Worley noise gives the shape, high-frequency Worley noise the detail and a 2D weather map the placement.
Three octaves of attenuation approximate multiple scattering. It runs at reduced resolution and recovers detail by reprojecting earlier frames; history is dropped on cuts and seeks.
The same density function fills a 160×90×48 frustum volume, used where smoke enters a cloud.

## 4. Light trails, flames and bursts

Light is additive line segments widened in screen space. Where a line would be thinner than a pixel, its width is kept and its brightness reduced.
A burst derives its flash, fireball, dark smoke, sparks, refraction from the shock wave and light on nearby smoke and craft from the same time value.

## 5. Craft

Lofts, wings, lathes and tubes are combined in C++. Normals come from crease angles and occlusion from rays against a BVH. Each craft has three LODs.
Panel lines, rivets, dirt and livery are computed from position in `MCHull.ush`.

## 6. Cel style

Smoke is drawn as spheres with real depth in three tones. Outlines come from discontinuities in depth and normal. Sky and sea use a palette per chapter.
It is a separate rendering path rather than a posterise filter.

## 7. Sound

A 180 second score at 96 BPM is synthesised at start-up from saw waves, filters, noise, envelopes and reverb.
Its position is computed from DemoClock every time, so slow motion and reverse work. If drift exceeds 90 ms, it realigns behind a short fade.
