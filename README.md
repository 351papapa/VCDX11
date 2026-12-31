# VCDX11 — Pure Direct3D 8 to Direct3D 11 Wrapper (`d3d8to11`) for GTA: Vice City

Lightweight, native `x86` Direct3D 8 (`IDirect3D8` / `IDirect3DDevice8`) to Direct3D 11 (`ID3D11Device` / `ID3D11DeviceContext`) fixed-function translation layer built for **Grand Theft Auto: Vice City (1.0 EN)**.

## Features

- Complete `IDirect3D8` / `IDirect3DDevice8` / `IDirect3DTexture8` / `IDirect3DSurface8` / `IDirect3DVertexBuffer8` / `IDirect3DIndexBuffer8` / `IDirect3DSwapChain8` implementation directly on Direct3D 11.
- Full Direct3D 8 Fixed-Function Pipeline (FFP) emulation in HLSL Shader Model 5.0 (`src/shaders/ffp_sm5.hlsl`):
  - World / View / Projection transforms and 64-bone indexed vertex blending (`D3DRS_VERTEXBLEND`).
  - Up to 8 dynamic FFP lights (Directional, Point, Spot), material diffuse/ambient/specular/emissive, and vertex color routing.
  - Multi-stage Texture Stage State (`TSS`) color/alpha blending, texture transforms, `TEXTUREFACTOR`, alpha test, alpha blending, and linear/exp/exp2 fog.
  - 2D pre-transformed `D3DFVF_XYZRHW` HUD, radar, font, and menu rendering.
- Zero-shadow GPU resource management (CPU copies released immediately after `UpdateSubresource` upload; transparent readback on re-lock).
- Full texture format coverage: `DXT1`, `DXT3`, `DXT5`, `A8R8G8B8`, `X8R8G8B8`, `R5G6B5`, `A1R5G5B5`, `A4R4G4B4`, `R8G8B8`, `A8L8`, `L8`, and `P8` (256-entry palette atlas).
- Native `D3DFMT_INDEX32` (`DXGI_FORMAT_R32_UINT`) support for >65,535-vertex meshes, plus triangle fan expansion (`DynamicRing`).
- Dynamic FVF vertex-shader cache (`StateCache`) with optional on-disk bytecode cache (`vcdx11_cache\`).
- Borderless fullscreen support (`VCDX11.ini`) with zero device-loss on `Alt+Tab` / `Reset`.

## Building

Requires Visual Studio with the C++ Win32 (`x86`) toolset and Windows 10/11 SDK:

```powershell
.\build.ps1
```

Outputs `bin\d3d8.dll`. Place `d3d8.dll` and `VCDX11.ini` in the GTA: Vice City root directory.

## Directory Layout

- `src/DllMain.cpp` — DLL entry point and `Direct3DCreate8` export.
- `src/d3d8to11/` — Core D3D8→D3D11 wrapper (`Direct3D8`, `D3D11Device8`, `D3D11Resources`, `FormatMap`, `StateCache`, `DynamicRing`, `D3D8Interfaces`).
- `src/shaders/ffp_sm5.hlsl` — Fixed-function pipeline SM 5.0 vertex & pixel shader emulation.
- `src/core/` — Minimal INI config (`Config`) and logging (`Logger`).
- `VCDX11.vcxproj`, `VCDX11.def`, `VCDX11.ini`, `build.ps1` — Build files and default configuration.
