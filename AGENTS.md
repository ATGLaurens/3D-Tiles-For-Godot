# AGENTS.md

> Guidelines for AI agents working on 3D-Tiles-For-Godot. This file provides project context,
> recurring rules, and pointers to relevant documentation.

---

## Project Overview

**3D Tiles for Godot** is a Godot 4 GDExtension that integrates Cesium 3D Tiles capabilities
into the Godot Engine. It streams real-world 3D geospatial content (photogrammetry, terrain,
imagery, 3D buildings) from Cesium Ion and other sources.

- **Language:** C++ 20 (GDExtension), GDScript (editor plugin)
- **Build system:** SCons + CMake (for Cesium Native dependency)
- **Package manager:** vcpkg (for C++ dependencies via Cesium Native)
- **Current platforms:** Windows, Linux, macOS (Apple Silicon)
- **Target platforms (in progress):** Web (WebAssembly), Android (not part of current push)

---

## Key Directories

| Directory | Purpose |
|-----------|---------|
| `cesium_godot/` | C++ GDExtension source code |
| `cesium_godot/Models/` | Godot node classes (Cesium3DTileset, CesiumGeoreference, etc.) |
| `cesium_godot/Implementations/` | Core implementations (NetworkAssetAccessor, etc.) |
| `cesium_godot/Utils/` | Utility classes (HTTP clients, thread pool, etc.) |
| `cesium_godot/native/` | Cesium Native dependency (cloned during build) |
| `godot3dtiles/addons/` | GDScript editor plugin and resources |
| `docs/` | Documentation (build guides, plans) |
| `.github/workflows/` | CI/CD pipelines |

---

## Key Files

| File | Purpose |
|------|---------|
| `SConstruct.py` | Main SCons build script |
| `CesiumBuildUtils.py` | Build utility functions (platform detection, dependency cloning) |
| `cesium_godot/SCsub` | Source list and library linking for the extension |
| `godot3dtiles/addons/cesium_godot/Godot3DTiles.gdextension` | GDExtension configuration |
| `cesium_godot/register_types.cpp` | Class registration entry point |
| `cesium_godot/Implementations/NetworkAssetAccessor.h` | HTTP client selection (curl vs Godot) |
| `docs/WEB_EXPORT_PLAN.md` | **Living document** for web export support plan |
| `docs/BUILD_MACOS.md` | macOS build instructions |

---

## Build Commands

### Standard Build (Extension)

```bash
# Windows
scons arch=x64 compileTarget=extension target=template_release production=yes

# Linux
scons platform=linux arch=x64 compileTarget=extension target=template_release production=yes

# macOS (Apple Silicon)
yes | scons platform=macos arch=arm64 compileTarget=extension target=template_release production=yes
```

### Build with IDE Support

```bash
scons compiledb=yes arch=x64 compileTarget=extension debug_symbols=yes
```

### Build Flags

| Flag | Description |
|------|-------------|
| `compileTarget=extension` | Build as GDExtension (default) |
| `compileTarget=module` | Build as engine module |
| `target=template_release` | Release build |
| `target=template_debug` | Debug build |
| `precision=double` | Use double precision (requires double-precision Godot build) |
| `buildCesium=yes` | Build Cesium Native from source |
| `production=yes` | Production build (optimizations) |

### Output Location

Built libraries are placed in:
```
godot3dtiles/addons/cesium_godot/lib/
```

Naming pattern: `libGodot3DTiles.{platform}.{target}.{arch}.{ext}`

---

## Coding Conventions

### C++ (GDExtension)

- **Standard:** C++20
- **Naming:** PascalCase for classes, camelCase for methods/variables
- **Headers:** Include guards with `#ifndef`/`#define`/`#endif`
- **Platform detection:** Use `#if defined(_WIN32)`, `#ifdef __APPLE__`, `#elif defined(__linux__)`
- **Godot types:** Use Godot types (`String`, `PackedByteArray`, `Ref<T>`) when interfacing with engine

### Platform-Specific Code

When adding platform-specific code, use conditional compilation:

```cpp
#if defined(_WIN32)
    // Windows-specific
#elif defined(__APPLE__)
    // macOS-specific
#elif defined(__linux__)
    // Linux-specific
#elif defined(__EMSCRIPTEN__)
    // Web/Wasm-specific (future)
#endif
```

### HTTP Client Selection

The codebase supports two HTTP clients:
- `CurlHttpClient.h` — libcurl-based (Windows, Linux)
- `GodotHttpClient.h` — Godot's native HTTPClient (macOS, planned for web)

Selection happens in `NetworkAssetAccessor.h` via platform macros.

### Threading

- Custom thread pool: `BRThreadPool.h` (used by HTTP clients)
- Godot threads: Available via Godot's Thread class
- **Web note:** `std::thread` has limited support in WebAssembly. Use Godot's threading
  or single-threaded async patterns for web builds.

---

## Testing

There is no automated test suite at this time. Testing is done manually:

1. Build the extension
2. Copy `godot3dtiles/addons/cesium_godot/` to a Godot project
3. Enable the plugin in Project Settings
4. Test with Cesium Ion panel and sample tilesets

### Manual Verification

```gdscript
# probe.gd — verify classes are registered
extends SceneTree
func _init():
    for name in ("CesiumGeoreference", "Cesium3DTileset", "CesiumIonRasterOverlay"):
        print(name, " registered: ", ClassDB.class_exists(name))
    quit()
```

Run with: `godot --headless -s probe.gd`

---

## CI/CD

### GitHub Actions

- `.github/workflows/windows-build.yml` — Windows builds (double & single precision)

### Adding New Platform Builds

When adding CI for a new platform:
1. Create a new workflow file in `.github/workflows/`
2. Follow the pattern in `windows-build.yml`
3. Upload artifacts with `actions/upload-artifact@v4`

---

## Web Export Support (In Progress)

**Status:** Planning phase. See [`docs/WEB_EXPORT_PLAN.md`](WEB_EXPORT_PLAN.md) for the living plan.

**Branch:** `vibe/web-export-support`
**PR:** #1

### Key References for Web Export

- Godot 4.8 docs: [Exporting for the Web](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_web.html)
- Godot 4.8 docs: [Compiling for the Web](https://docs.godotengine.org/en/stable/engine_details/development/compiling/compiling_for_web.html)
- Reference: [FMOD-GODOT web export](https://github.com/luc4s/FMOD-GODOT/issues/1)
- Reference: [godot-rust WASM knowledge base](https://github.com/godot-rust/gdext/issues/438)

### Web-Specific Considerations

| Aspect | Web Constraint |
|--------|----------------|
| HTTP | Godot HTTPClient only (no libcurl); no blocking mode; no StreamPeer |
| Threads | Single-threaded by default; threaded needs COOP/COEP headers |
| File system | Emscripten FS (IndexedDB-backed); no `file://` URLs |
| `system()` calls | Not available — use Godot equivalents |
| Rendering | WebGL 2.0 only (Compatibility renderer, not Forward+) |

---

## Recurring Rules for Agents

1. **Always read `docs/WEB_EXPORT_PLAN.md` first** when working on web export tasks
2. **Check platform macros** before adding platform-specific code
3. **Use Godot types** when interfacing with the engine API
4. **Follow existing patterns** — check similar files before creating new ones
5. **Update documentation** when adding features or changing build processes
6. **Keep `AGENTS.md` updated** with new recurring rules and file pointers
7. **Test builds on all target platforms** when changing shared code
8. **Don't break native builds** when adding web support — use conditional compilation

---

## Dependencies

### Cesium Native

Cloned automatically during build from: https://github.com/CesiumGS/cesium-native.git
Version: `v0.52.1` (commit `9f6ae299e2709f866db52c4be29b6c31e10718c8`)

### godot-cpp

Cloned automatically during build from: https://github.com/godotengine/godot-cpp
Version: `godot-4.1.4-stable` (commit `4b0ee133274d67687b6003b8d5fdaf7b79cf4921`)

### vcpkg Packages

Installed via Cesium Native's ezvcpkg:
- `uriparser`
- `ada-url`
- `curl` (Windows only)

### Third Party

- **litehtml** — HTML rendering for credit displays (in `cesium_godot/third_party/`)

---

## Prerequisites

| Tool | Version | Notes |
|------|---------|-------|
| C++ Compiler | C++20 | MSVC 2022, GCC, or Clang |
| CMake | 3.1+ < 4.0 | For Cesium Native build |
| Python | 3.8+ | For build scripts |
| SCons | Latest | `pip install scons` |
| Git | Latest | For cloning dependencies |
| Godot | 4.1+ | With GDExtension support |

### Platform-Specific

- **Linux:** `libcurl4-openssl-dev`, x86 architecture
- **Windows:** Visual Studio 2022 with C++ workload
- **macOS:** See [`docs/BUILD_MACOS.md`](BUILD_MACOS.md) for Homebrew dependencies
- **Web (planned):** Emscripten SDK (version matching Godot web templates)

---

## Getting Help

- **Issues:** https://github.com/ATGLaurens/3D-Tiles-For-Godot/issues
- **Discussions:** Check repository discussions
- **Cesium Native:** https://github.com/CesiumGS/cesium-native
- **Godot GDExtension docs:** https://docs.godotengine.org/en/stable/tutorials/plugins/gdextension/
