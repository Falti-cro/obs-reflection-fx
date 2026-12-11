# Reflection FX

An OBS Studio filter that creates a mirrored reflection beneath the filtered source.

## Controls

- **Mirror Position** sets where the reflection begins relative to the source.
- **Reflection Opacity** controls its maximum opacity.
- **Reflection Length** controls the reflection's height.
- **Reflection Curve** controls how the reflection's opacity falls off.

The original source remains visible above the reflection. The filter outputs additional vertical space for the reflection; the output height therefore depends on the configured reflection length.

This filter adds a reflection below the source; it does not modify the source edges.

## Requirements

- OBS Studio 28.1.2
- Windows x64

## Installation

Download either package from [GitHub Releases](https://github.com/Falti-cro/obs-reflection-fx/releases):

- **OBS-Reflection-FX-vX.Y.Z.zip** — portable plugin files
- **Reflection-FX-Setup-vX.Y.Z.exe** — Windows installer

Close OBS Studio before installing, then restart OBS.

## Build

The project uses CMake and the OBS Studio plugin API. GitHub Actions builds both the Windows x64 ZIP package and installer. Tagged versions (vX.Y.Z) are published as GitHub Releases.
