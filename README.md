# GoldenSquad

GoldenSquad is a C11 and raylib launcher interface. Select a build, enter a nickname and use Play to preview launch preparation locally. Settings adjusts the memory allocation for this session. Escape cancels settings or leaves the nickname field.

## Linux build

The bundled raylib targets x86-64 Linux. Install a C compiler and the development libraries for X11, OpenGL and OpenAL. Debug builds also require the address and undefined-behavior sanitizer runtimes.

```sh
./build.sh release
./build/goldensquad
```

Use `./build.sh debug` for a sanitizer build. Both targets write the executable to `build/goldensquad`. Keep the accompanying `assets` directory with it when moving the launcher.

The layout and palette live in `src/theme.c`. Input and preparation state are updated in `src/update.c`, and rendering lives in `src/ui/`. The bundled Inter Regular and Bold fonts are from [Inter 3.19](https://github.com/rsms/inter/releases/tag/v3.19) and include their [license](assets/fonts/Inter-LICENSE.txt).

## Artwork

The [canyon background](assets/images/canyon.png) was generated with the built-in ImageGen tool using this prompt.

> Use case: stylized-concept. Asset type: wide cinematic background for the GoldenSquad desktop launcher for a block-building game community. Create an original dark basalt voxel canyon at dusk with stacked terraced cliffs and a monumental stepped arch on the right leading to a warm amber light. Use detailed realistic stone material on blocky geometry, deep graphite shadows, burnt amber and muted antique gold rim lighting, and subdued atmospheric haze. Show the landscape from low eye level in a wide landscape framing, with the focal arch around 75% from the left and vertical center. The left 45% should be mostly near-black open mist and subtle stone silhouettes for live UI type on top. Compose to survive moderate center cropping on narrower monitors. Restrict the colors to charcoal, dark umber, and luminous amber. Create original forms and textures, with no existing game characters, branded textures, logos, in-image lettering, watermark, or UI.
