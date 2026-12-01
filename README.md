# GoldenSquad

A launcher for the GoldenSquad Minecraft server and its modpacks. The Linux preview offers a Vanilla 1.21.1 build selection and shows launch progress at 0% with Play disabled.

## Linux build

The bundled raylib build targets x86-64 Linux. You need a C compiler and the X11, OpenGL, and OpenAL development libraries.

```sh
./build.sh
./build/goldensquad
```

The build copies the canyon artwork and bundled Iosevka Regular font beside the executable. [Iosevka 34.9.1](https://github.com/be5invis/Iosevka/releases/tag/v34.9.1) · [SIL Open Font License](assets/fonts/Iosevka-LICENSE.md)

`src/main.c` contains the shared UI and launcher loop. `src/platforms/Linux/linuxos.c` reads the Linux X11 work area so the initial window can fit inside desktop panels.

## Artwork

The [canyon background](assets/images/canyon.png) was generated with the built-in ImageGen tool using this prompt.

> Use case: stylized-concept. Asset type: wide cinematic background for the GoldenSquad desktop launcher for a block-building game community. Create an original dark basalt voxel canyon at dusk with stacked terraced cliffs and a monumental stepped arch on the right leading to a warm amber light. Use detailed realistic stone material on blocky geometry, deep graphite shadows, burnt amber and muted antique gold rim lighting, and subdued atmospheric haze. Show the landscape from low eye level in a wide landscape framing, with the focal arch around 75% from the left and vertical center. The left 45% should be mostly near-black open mist and subtle stone silhouettes for live UI type on top. Compose to survive moderate center cropping on narrower monitors. Restrict the colors to charcoal, dark umber, and luminous amber. Create original forms and textures, with no existing game characters, branded textures, logos, in-image lettering, watermark, or UI.
