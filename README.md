# Reflection FX

A GPU-based OBS Studio filter that creates a smooth, fading reflection beneath a video source while preserving its alpha channel.

## Requirements

- OBS Studio 28.1.2 or newer
- Windows x64

## Controls

- **Mirror Position** — places the reflection's horizontal mirror line. Range: 0.000–1.200, step: 0.001.
- **Reflection Opacity** — controls the maximum opacity of the reflection.
- **Reflection Length** — controls the available reflection length.
- **Fade Curve** — controls how quickly the reflection fades out.

The filter uses one reflection mode. There is no mode selector or perspective adjustment. Transparent source pixels remain transparent. The reflection is composited behind the original source.

## Important canvas behavior

An OBS filter preserves the dimensions of its input source. It cannot extend the source bounds. Place the object in the upper part of a source canvas and leave transparent pixels below it for the reflection. The filter uses that transparent area; it does not create a new canvas or add an opaque background. A fully opaque background that is part of the source image is part of the reflected image as well.

## Installation

Open the [GitHub Releases](https://github.com/Falti-cro/OBS-Reflection-Filter/releases) page and download the latest **Reflection-FX-Setup-vX.Y.Z.exe** installer. Close OBS Studio, run the installer, and restart OBS Studio.

## Build and versioning

GitHub Actions builds against OBS Studio 28.1.2 and uploads a versioned installer artifact. Tagged versions (vX.Y.Z) are published as GitHub Releases with the installer attached. Development builds use 0.2.0-dev; official releases use an explicit semantic version independent of the Actions run number.
