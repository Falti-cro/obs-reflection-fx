# OBS Reflection Filter

A GPU-based OBS Studio filter that creates reflections of the source image while preserving its alpha channel.

## Requirements

- OBS Studio **28.1.2** or newer
- Windows x64 build (initial CI target)

## Reflection modes

- **Simple** — vertically mirrors the image across a configurable horizontal mirror position.
- **Surface** — mirrors the image with an adjustable perspective compression.

Transparent source pixels remain transparent. The reflection is composited behind the original source.

## Controls

- Reflection Type
- Mirror Position
- Reflection Opacity
- Reflection Length
- Fade Curve
- Surface Perspective

## Important canvas behavior

An OBS filter preserves the dimensions of its input source. It cannot extend the source bounds. Place the object in the upper part of a source canvas and leave transparent pixels below it for the reflection. The filter uses that transparent area; it does not create a new canvas or add an opaque background.

A fully opaque background that is part of the source image is part of the reflected image as well.

## Build

The GitHub Actions workflow checks out the OBS 28.1.2 source tree and caches the OBS SDK build and dependencies. Subsequent plugin builds reuse those cached components.

Local Windows build:

```powershell
git clone --recurse-submodules https://github.com/obsproject/obs-studio.git obs-sdk
git -C obs-sdk checkout 28.1.2
# Build the OBS SDK using obs-sdk/CI/build-windows.ps1 first.
cmake -S . -B build-plugin -A x64 -DOBS_SDK_ROOT="$PWD/obs-sdk"
cmake --build build-plugin --config Release
```

## Version

0.0.1 — initial implementation.
