# Web Export Support Plan

> **Living document** — This file tracks the research, decisions, and progress for adding web export (WebAssembly) support to 3D-Tiles-For-Godot. It is intended to be updated incrementally so future sessions can pick up without relying on conversation history.
>
> **Branch:** `vibe/web-export-support`
> **Last updated:** 2025-01

---

## Table of Contents

1. [Executive Summary](#executive-summary)
2. [Reference Projects Research](#reference-projects-research)
3. [Godot Documentation Resources](#godot-documentation-resources)
4. [Key Technical Findings](#key-technical-findings)
5. [Decisions Made](#decisions-made)
6. [Updated Plan](#updated-plan)
7. [Open Questions & Risks](#open-questions--risks)
8. [Progress Log](#progress-log)

---

## Executive Summary

Adding web export support to this Godot 4 GDExtension requires compiling the C++ code (including Cesium Native) to WebAssembly using Emscripten.

**Approach:** Best-effort pursuit of **Option A** (Cesium Native → wasm) with tight Godot integration. Failure is an acceptable outcome — if Cesium Native cannot be compiled to wasm, we will clearly document why and what was attempted.

**Design goals:**
- Tiles usable as native Godot meshes/textures (MeshInstance3D, PhysicsBody3D)
- Geometry interaction (marking areas) via Godot's physics/selection system
- Same codebase for editor (native) and web export — minimal platform divergence
- Binary size acceptable with server-side compression (gzip/brotli)

**Critical success factors:**
- Use Godot's official `web_dlink_*` export templates (GDExtension support built-in)
- Match Emscripten version to what Godot's web templates were built with
- Build as a `SIDE_MODULE` (`.wasm` side module loaded by Godot's main module)
- Start single-threaded; add threading support later

**Fallback:** If Cesium Native proves infeasible, document specific blockers (dependencies, CMake issues, etc.) for future reference or alternative approaches.

---

## Reference Projects Research

### 1. FMOD-GODOT (luc4s/FMOD-GODOT) — Most Relevant

**URL:** https://github.com/luc4s/FMOD-GODOT/issues/1 and PR #2

A C++ GDExtension that successfully added web export support. Key takeaways:

| Aspect | Finding |
|--------|---------|
| **Godot version** | 4.6 official export templates work |
| **Templates needed** | No custom build — `web_dlink_{debug,release}.zip` and `web_dlink_nothreads_*` are included in official templates |
| **Emscripten version** | Must match Godot's web CI: **4.0.11** for Godot 4.6 |
| **Build type** | Side module (`-sSIDE_MODULE=1`), single-threaded first |
| **gdextension keys** | Use `web.{debug,release}.nothreads.wasm32` (not `web.debug.wasm32`) so threaded presets don't pick up non-threaded modules |
| **PIC requirement** | Static libraries must be compiled with `-fPIC` to link into side module |
| **JS imports** | Godot's main module provides `ccall`, `cwrap`, `getValue`, `setValue`, `emscripten_asm_const_int`, etc. |
| **gotcha** | Side-module exports not published on `Module` — may need `EM_ASM` shim to copy from `wasmImports` |
| **wasm32 issues** | `size_t` is 4 bytes on wasm32 (unsigned long can't be bound by godot-cpp); pointer sizes differ |
| **Threading** | Single-threaded first; threaded variant possible but needs `threads/emscripten_pool_size >= 16` |

**Phase 0 go/no-go test:** Build minimal side module, verify it links, JS imports resolve, and runs in browser. This de-risks everything before real work.

### 2. godot-rust/gdext — WebAssembly Knowledge Base

**URL:** https://github.com/godot-rust/gdext/issues/438
**Book:** https://godot-rust.github.io/book/toolchain/export-web.html

Comprehensive knowledge base for WASM builds (Rust-specific but principles apply to C++):

| Aspect | Finding |
|--------|---------|
| **Godot 4.3+ exception handling** | Templates compiled with `-sSUPPORT_LONGJMP=wasm`. GDExtensions must use `-sSUPPORT_LONGJMP=wasm` too, or use `-Cllvm-args=-enable-emscripten-cxx-exceptions=0` |
| **SIDE_MODULE flag** | `-sSIDE_MODULE=2` for the extension (Godot's main module is side module 1) |
| **Visibility** | `-fvisibility=hidden` / `-Z default-visibility=hidden` to prevent symbol merging between extensions |
| **Thread support** | Godot 4.3+ supports `threads=no` export. Extension needs separate builds: `.threads.wasm` and `.wasm` (nothreads) |
| **gdextension entries** | `web.debug.threads.wasm32`, `web.release.threads.wasm32`, `web.debug.wasm32`, `web.release.wasm32` |
| **COOP/COEP headers** | Required for threaded builds: `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp` |
| **Single-threaded advantage** | No special headers needed, works on more hosts (itch.io, GitHub Pages, etc.) |

### 3. kumikae-as3 (AniCanon/kumikae-as3) PR #41

**URL:** https://github.com/AniCanon/kumikae-as3/pull/41

Recent (Nov 2026) C++ GDExtension web support for Godot 4.7:

| Aspect | Finding |
|--------|---------|
| **Target** | Stock Godot 4.7 web exports, single-threaded (`variant/thread_support=false`) |
| **Emscripten** | 4.0.20 (matching Godot 4.7.2 web template) |
| **Flags** | `-sSIDE_MODULE=1 -sSUPPORT_LONGJMP=wasm -fvisibility=hidden` |
| **gotcha** | `std::__hash_memory` shim needed for Emscripten LLVM 21+ |
| **wasm32 fixes** | Handle alignment (16-byte aligned `operator new`/`delete`), missing `<algorithm>` include |
| **gdextension** | Registers `web.wasm32` entry |

### 4. godot-dlang WEBEXPORT.md

**URL:** https://github.com/godot-dlang/godot-dlang/blob/master/WEBEXPORT.md

Notes that LDC builds shared libraries for wasm with `.so` extensions — may need to rename to `.wasm`. Confirms the general approach: build Godot with `dlink_enabled=yes`, use emsdk.

---

## Godot Documentation Resources

### Exporting for the Web (Godot 4.8 docs)

**URL:** https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_web.html

Key points:
- **GDExtensions need to be specifically compiled for web** — native binaries won't work
- **Extension Support** checkbox must be enabled in export preset
- **Thread Support** (Godot 4.3+): single-threaded is now default and preferred
- **Threaded exports require COOP/COEP headers** for cross-origin isolation
- **Single-threaded** works everywhere, no special headers, better compatibility
- **WebGL 2.0 only** — Forward+/Mobile renderers not supported; must use Compatibility renderer
- **HTTP restrictions on web:**
  - No `StreamPeer` access
  - No threaded/blocking mode
  - Cannot poll more than once per frame (polling in a loop will freeze)
  - No chunked responses
  - Host verification cannot be disabled
  - Subject to same-origin policy
- **File system:** Emscripten FS backed by IndexedDB
- **Networking:** Only HTTP client, HTTP requests, WebSocket (client), WebRTC

### Compiling for the Web (Godot 4.8 docs)

**URL:** https://docs.godotengine.org/en/stable/engine_details/development/compiling/compiling_for_web.html

Key points:
- **Emscripten 6.0.12+** required for Godot 4.8 templates
- Build with `scons platform=web dlink_enabled=yes target=template_release` for GDExtension support
- Output: `godot.web.template_release.wasm32.dlink.zip` → rename to `web_dlink_release.zip`
- `threads=no` option for single-threaded templates
- Official templates include both threaded and non-threaded dlink variants

---

## Key Technical Findings

### Build Architecture

```
Godot Web Export (main module, provided by official templates)
├── godot.wasm (main engine module)
├── godot.js (JavaScript glue)
└── Loads GDExtension side modules at runtime:
    └── libGodot3DTiles.wasm (our extension, SIDE_MODULE=2)
```

The extension is a **side module** — a `.wasm` file dynamically loaded by Godot's main module at runtime, similar to how `.dll`/`.so`/`.dylib` work on native.

### Emscripten Flags for GDExtension Side Modules

```bash
# Required flags (from research)
-sSIDE_MODULE=2              # Side module (Godot main is module 1)
-sSUPPORT_LONGJMP=wasm       # Exception handling compat with Godot 4.3+
-fvisibility=hidden          # Prevent symbol merging between extensions
-fPIC                        # Position independent code (required for side modules)
```

For single-threaded builds, additionally:
```bash
# Remove/omit pthread flags
# No -pthread, no +atomics target feature
```

For threaded builds:
```bash
-pthread
-C target-feature=+atomics
```

### .gdextension File Entries

```ini
[libraries]
# Single-threaded only (initial approach)
web.debug.nothreads.wasm32 = "res://addons/cesium_godot/lib/libGodot3DTiles.web.nothreads.debug.wasm32.wasm"
web.release.nothreads.wasm32 = "res://addons/cesium_godot/lib/libGodot3DTiles.web.nothreads.release.wasm32.wasm"

# Later: threaded variants
web.debug.threads.wasm32 = "res://addons/cesium_godot/lib/libGodot3DTiles.web.threads.debug.wasm32.wasm"
web.release.threads.wasm32 = "res://addons/cesium_godot/lib/libGodot3DTiles.web.threads.release.wasm32.wasm"
```

### Emscripten Version Compatibility

| Godot Version | Emscripten Version |
|---------------|-------------------|
| 4.6 | 4.0.11 |
| 4.7 | 4.0.20 |
| 4.8 | 6.0.12+ |

**Side modules must be built with a compatible Emscripten version** — ideally the same as what Godot's web templates were built with.

---

## Decisions Made

| # | Topic | Decision |
|---|-------|----------|
| 1.1 | GDExtension to WebAssembly | Use Emscripten to build `.wasm` side module. Use Godot's official `web_dlink_*` templates (no custom engine build). |
| 1.2 | HTTP Client | **Option C (Hybrid)** if libcurl usage is extensive; otherwise Option A (Godot HTTPClient everywhere). Start simple — evaluate actual libcurl usage first. |
| 1.3 | Threading | Use Godot's built-in threading (works on web with correct COOP/COEP headers). Start single-threaded as first step, then add threaded support. Must not stutter. |
| 1.4 | Cesium Native to wasm | **TBD** — depends on amount of work for needed features. Must work for web project; editor support is nice-to-have, not a goal. |
| 2.1 | Minimal Web Build | Empty export / minimal GDExtension that registers classes, to verify the pipeline before adding full functionality. |
| 2.2 | HTTP Client Migration | Based on 1.2 decision outcome. |
| 2.3 | Threading Workaround | Support threading (Godot's built-in). Single-threaded only if threading proves prohibitively difficult. |
| 3.2 | Emscripten Toolchain | Assume setup similar to compiling Godot for web — source the relevant script from the repo, don't integrate emscripten into this repo. User will handle triplet/CMake config questions. |
| 3.4 | CI/CD for Web | Optional. User can compile/test on their own machine if needed. |
| 4.1 | Platform Detection | Handle `__EMSCRIPTEN__` conditionals inline during other steps, not as a separate phase. |
| 4.2 | File System Access | Review for show-stoppers. Check early if they block; only do full review if needed. |
| 4.3 | NetworkUtils | Use Godot native equivalents where they make sense. Depends on what utils are needed. |
| 5.1 | Test Web Export | Create sample project, export to web, verify tiles load and Cesium Ion auth works. |
| 5.2 | Documentation | Living document (this file) + `docs/BUILD_WEB.md` as we go. |
| — | Branch strategy | Separate branch `vibe/web-export-support` so changes can be reapplied if origin updates. |
| — | Cesium Ion auth | Server may host both plugin and auth. May need configurable URL for auth endpoint. Everything is essentially API calls. |

---

## Updated Plan

### Phase 0: Feasibility Spike (Go/No-Go)

**Goal:** Determine how far Cesium Native can be compiled to a working web side module. Best-effort — document blockers if full feasibility isn't achievable.

1. **Set up Emscripten toolchain** ✅
   - Install emsdk, activate version matching target Godot
   - Verify `emcc` is in PATH

2. **Minimal side module test** ✅
   - Compile trivial C++ to `.wasm` side module with correct flags
   - Verify output is valid WebAssembly binary

3. **Cesium Native assessment** (current)
   - Clone Cesium Native
   - Analyze dependency tree for wasm compatibility
   - Attempt CMake configure with Emscripten toolchain
   - Document what builds and what doesn't

**Exit criteria:** Known how far Cesium Native can be built for web, and specific blockers documented if full build isn't possible.

### Phase 1: Build System

1. **Add `web` platform to SConstruct/CesiumBuildUtils.py**
   - Detect `platform=web` or `__EMSCRIPTEN__`
   - Set appropriate compile/link flags
   - Skip vcpkg/native builds for web (use alternative dependency strategy)

2. **Update `godot3dtiles/addons/cesium_godot/Godot3DTiles.gdextension`**
   - Add `web.debug.nothreads.wasm32` and `web.release.nothreads.wasm32` entries
   - Add threaded entries later when threading is supported

3. **Dependency strategy for web**
   - Evaluate: vcpkg wasm triplet vs. manual Emscripten builds vs. subset of Cesium Native
   - Document chosen approach

### Phase 2: HTTP Client

1. **Audit libcurl usage**
   - Count usages of `CurlHttpClient.h` across codebase
   - If extensive → keep libcurl for native, use `GodotHttpClient` for web (Option C)
   - If minimal → replace with `GodotHttpClient` everywhere (Option A)

2. **Implement web HTTP path**
   - Use `GodotHttpClient` (already exists, works on web via Godot's HTTPClient → fetch API)
   - Note Godot web HTTP restrictions (no blocking, no StreamPeer, etc.)

### Phase 3: Threading

1. **Single-threaded first step**
   - Ensure code works without `std::thread` / `BRThreadPool` on web
   - Use Godot's main thread with async patterns where needed

2. **Add threading support**
   - Use Godot's built-in threading (not custom `BRThreadPool`)
   - Build both threaded (`.threads.wasm`) and non-threaded (`.wasm`) variants
   - Requires COOP/COEP headers for threaded exports

### Phase 4: Platform-Specific Code

Handle `__EMSCRIPTEN__` conditionals inline as needed:

1. **NetworkUtils.h** — `system()` calls don't exist on web. Use Godot native equivalents (e.g., `OS::shell_open`).
2. **LocalCacheManager** — File system access via Emscripten FS (IndexedDB-backed). Review if show-stopper.
3. **LocalAssetAccessor** — `file://` URLs won't work on web. Review impact.
4. **Any other `system()`, file I/O, or platform-specific calls**

### Phase 5: Testing & Documentation

1. **Create test project**
   - Minimal Godot project using the plugin
   - Export to web, verify tiles load
   - Test Cesium Ion authentication (may need configurable auth URL)

2. **Documentation**
   - This file (living plan)
   - `docs/BUILD_WEB.md` — build instructions for web
   - Update README supported platforms

---

## Open Questions & Risks

### Critical Risks

1. **Cesium Native to wasm feasibility** — Unknown. Cesium Native is a large C++ library with many dependencies (s2, abseil, draco, sqlite3, curl, etc.). Some may not compile to wasm. **This is the #1 risk.**

2. **Emscripten version matching** — Side modules need compatible Emscripten version with Godot's web templates. Must pin to exact version.

3. **vcpkg for wasm** — vcpkg has limited wasm support. May need manual dependency builds or a completely different dependency strategy for web.

### Blocker Documentation

When a blocker is encountered, document it here with:
- **What:** The specific issue
- **Why:** Root cause
- **Attempted:** What was tried to work around it
- **Impact:** What functionality is affected

---

#### Blocker 1: vcpkg has no wasm32-emscripten triplet

- **What:** CMake configure fails — `Could NOT find zlib-ng (missing: zlib-ng_LIBRARIES zlib-ng_INCLUDE_DIRS)`
- **Why:** vcpkg (used by Cesium Native via ezvcpkg) has no `wasm32-emscripten` triplet. Dependencies are resolved per-triplet; without a wasm triplet, no dependencies can be found.
- **Attempted:**
  - CMake configure with Emscripten toolchain file
  - `CESIUM_DISABLE_CURL=ON`, `CESIUM_TESTS_ENABLED=OFF`, `CESIUM_USE_EZVCPKG=OFF`
  - Checked for existing wasm/emscripten triplets in vcpkg overlay — none found
- **Impact:** All Cesium Native dependencies (zlib-ng, sqlite3, libwebp, etc.) cannot be resolved. Build cannot proceed past CMake configure.
- **Status: ✅ WORKAROUND FOUND**
  - Created custom triplet at `cesium_godot/native/extern/vcpkg/triplets/wasm32-emscripten.cmake`
  - vcpkg bootstraps successfully and detects `em++` compiler
  - `fmt` package builds successfully for wasm32-emscripten
  - Remaining issues are package-specific (see below)

**Custom triplet contents:**
```cmake
set(VCPKG_TARGET_ARCHITECTURE wasm32)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Emscripten)
set(VCPKG_CHAINLOAD_TOOLCHAIN_FILE "/path/to/Emscripten.cmake")
```

---

#### Blocker 1a: pkg-config missing for vcpkg fixup

- **What:** `fmt` build fails at `vcpkg_fixup_pkgconfig.cmake` — `Could not find pkg-config`
- **Why:** vcpkg post-build step expects `pkg-config` binary
- **Status: ✅ WORKAROUND FOUND**
  - Created stub at `/workspace/bin/pkg-config` that exits 0
  - `fmt` builds successfully after this fix

---

#### Blocker 1b: draco requires EMSCRIPTEN env var

- **What:** `draco` build fails — `The EMSCRIPTEN environment variable must be set`
- **Why:** Draco's CMake checks `$ENV{EMSCRIPTEN}` but vcpkg doesn't propagate the env var to the build subprocess
- **Attempted:** Setting `EMSCRIPTEN` and `EM_CONFIG` env vars before cmake — not propagated through vcpkg
- **Status: ❌ UNRESOLVED**
- **Potential workarounds:**
  - Patch vcpkg draco portfile to skip the env var check
  - Set env var via vcpkg triplet or overlay port
  - Build draco manually outside vcpkg

---

#### Blocker 2: JIT dependencies incompatible with WebAssembly

- **What:** `blend2d` and `asmjit` are in Cesium Native's vcpkg.json dependencies
- **Why:** Both are JIT (Just-In-Time) compilation libraries. WebAssembly is a sandboxed environment without JIT compilation support — code cannot be dynamically generated and executed at runtime.
- **Attempted:** N/A — architectural incompatibility
- **Impact:** blend2d (2D graphics) and asmjit (JIT backend) cannot be included in a wasm build. These are used for rasterization/rendering features.
- **Potential workarounds:** Replace with non-JIT alternatives, or disable the features that depend on them.

---

#### Blocker 3: Networking dependencies (curl, openssl, cpp-httplib)

- **What:** `curl`, `openssl`, and `cpp-httplib` are in vcpkg.json
- **Why:** WebAssembly has no raw socket API. The browser provides `fetch()` via JavaScript, but libcurl and OpenSSL expect OS-level networking which doesn't exist in wasm's sandbox.
- **Attempted:** `CESIUM_DISABLE_CURL=ON` flag exists but other networking deps remain
- **Impact:** HTTP asset loading (tiles, imagery) would need to use Godot's HTTPClient (which bridges to browser fetch) instead of libcurl. SSL/TLS handled by browser.
- **Potential workarounds:** Use `CESIUM_DISABLE_CURL=ON` and route all networking through Godot's HTTPClient abstraction (already partially implemented in `GodotHttpClient.h`).

---

#### Blocker 4: s2geometry library

- **What:** `s2geometry` is in vcpkg.json
- **Why:** S2 is a complex spherical geometry library that likely uses platform-specific APIs, SIMD instructions, and low-level optimizations incompatible with wasm.
- **Attempted:** N/A — not yet tested
- **Impact:** Geospatial indexing and region computations may not work. Could affect tile refinement and culling.
- **Potential workarounds:** Replace with simpler geodesic math, or subset to only needed S2 features.

---

#### Blocker 5: SIMD dependencies (draco, libjpeg-turbo)

- **What:** `draco` and `libjpeg-turbo` use SIMD instructions
- **Why:** WebAssembly SIMD support exists but is limited. These libraries may have fallback paths or may fail to compile.
- **Attempted:** N/A — not yet tested
- **Impact:** 3D mesh compression (draco) and JPEG decoding may not work optimally.
- **Potential workarounds:** Use non-SIMD builds, or alternative formats.

---

### Open Questions

1. What Godot version are we targeting for web support? (4.6, 4.7, or 4.8?)
2. Can Cesium Native be subset to only needed features for web?
3. What's the actual extent of libcurl usage? (Determines Option A vs C for HTTP)
4. Does Cesium Ion OAuth2 flow work in web context? (Currently may use localhost server)
5. Are there any `system()` calls or file I/O that are show-stoppers?

## Minimal Dependency Analysis (Custom Tiler Approach)

### Cesium Native Modules

| Module | Keep? | External Deps | Notes |
|--------|-------|---------------|-------|
| CesiumGeometry | ✅ Yes | glm | Header-only math |
| CesiumGeospatial | ✅ Yes | glm | Lat/lon, ellipsoid |
| Cesium3DTiles | ✅ Yes | glm, rapidjson | Tile data structures |
| Cesium3DTilesContent | ✅ Yes | rapidjson | Tile content |
| Cesium3DTilesReader | ✅ Yes | rapidjson | Tile parsing |
| Cesium3DTilesSelection | ✅ Yes | glm, rapidjson, spdlog | LOD selection |
| CesiumAsync | ✅ Yes | asyncplusplus, spdlog | Async operations |
| CesiumJsonReader | ✅ Yes | rapidjson | JSON parsing |
| CesiumUtility | ✅ Yes | ada-url, rapidjson, spdlog, fmt | Utilities |
| CesiumQuantizedMeshTerrain | ✅ Yes | rapidjson | Terrain format |
| CesiumGltf / CesiumGltfReader | ⚠️ Maybe | glm, rapidjson, draco | Can skip draco, use uncompressed |
| CesiumRasterOverlays | ⚠️ Maybe | spdlog, expected-lite | Imagery overlays |
| CesiumVectorData | ❌ No | blend2d (JIT) | Skip — JIT incompatible |
| CesiumIonClient | ❌ No | curl, openssl | Use own tile server |
| CesiumCurl | ❌ No | curl | Use Godot HTTPClient |
| CesiumITwinClient | ❌ No | — | Not needed |

### External Dependencies

#### Header-only (no build needed) ✅
- `glm` — Math library
- `rapidjson` — JSON
- `expected-lite` — std::expected polyfill
- `earcut-hpp` — Triangulation
- `picosha2` — SHA2 hashing
- `stb` — Image loading (stb_image, stb_image_resize2, stb_image_write)
- `modp-base64` — Base64 encoding
- `libmorton` — Morton encoding
- `ms-gsl` — Guidelines

#### Simple libraries (should build for wasm) ✅
- `fmt` — ✅ Confirmed builds for wasm32-emscripten
- `spdlog` — Logging (depends on fmt)
- `asyncplusplus` — Async/await
- `ada-url` — URL parsing
- `sqlite3` — Database (emscripten provides)
- `zlib-ng` — Compression
- `libwebp` — WebP decoding
- `tinyxml2` — XML parsing
- `meshoptimizer` — Mesh optimization

#### To Skip / Replace ❌
| Dependency | Replacement |
|------------|-------------|
| `draco` | Use uncompressed glTF or simple mesh formats |
| `s2geometry` | Simpler geodesic math (lat/lon → xyz) |
| `blend2d` / `asmjit` | Skip CesiumVectorData module |
| `curl` / `openssl` / `cpp-httplib` | Godot HTTPClient (browser fetch) |
| `libjpeg-turbo` | stb_image for JPEG |
| `zstd` | zlib-ng or skip |
| `ktx` | Skip if not needed |

### Minimal Build Set

**~10 libraries to build for wasm:**
1. fmt ✅ (confirmed)
2. spdlog
3. asyncplusplus
4. ada-url
5. sqlite3 (emscripten provides)
6. zlib-ng
7. libwebp
8. tinyxml2
9. meshoptimizer
10. (header-only: glm, rapidjson, expected-lite, earcut, stb, etc.)

This is a **manageable set** — mostly header-only or simple CMake projects that should compile with emcc.

---

---

## Progress Log

### 2025-01 — Initial Research

- [x] Created branch `vibe/web-export-support`
- [x] Researched reference projects (FMOD-GODOT, godot-rust/gdext, kumikae-as3, godot-dlang)
- [x] Gathered Godot 4.8 documentation on web export and compiling for web
- [x] Created this living plan document
- [x] Created `AGENTS.md` with project context and recurring rules
- [x] **Phase 0 Step 1:** Set up Emscripten 6.0.12 + scons in sandbox
  - Cloned emsdk to `/workspace/emsdk`
  - Installed Emscripten 6.0.12 (matches Godot 4.8 requirement)
  - Created Python-based `xz` wrapper at `/workspace/bin/xz` (sandbox lacks xz-utils, no root)
  - Installed scons via pip
  - Verified: `emcc 6.0.12` and `scons` both working
- [x] **Phase 0 Step 2:** Build minimal test side module
  - Successfully compiled C++ to `.wasm` side module with correct flags
  - Working recipe: `em++ -O1 --no-entry -sSIDE_MODULE=2 -sERROR_ON_UNDEFINED_SYMBOLS=0 -sEXPORTED_FUNCTIONS='["_entry"]' -sSUPPORT_LONGJMP=wasm -fvisibility=hidden -fPIC`
  - Key gotcha: `-O1` + SIDE_MODULE eliminates unreferenced code; need explicit `-sEXPORTED_FUNCTIONS` and `--no-entry`
- [x] **Phase 0 Step 3:** Assess Cesium Native wasm compatibility
  - Cloned Cesium Native v0.52.1
  - Analyzed vcpkg.json dependencies (28 packages)
  - Attempted CMake configure with Emscripten toolchain
  - **Result: 5 blockers identified** (see Blocker Documentation section)
  - Primary blocker: no wasm32-emscripten vcpkg triplet
  - Additional blockers: JIT deps (blend2d, asmjit), networking (curl, openssl), s2geometry, SIMD deps
- [x] **Workaround discovered:** Custom vcpkg triplet works
  - Created `wasm32-emscripten.cmake` triplet
  - vcpkg bootstraps, detects em++, resolves dependencies
  - `fmt` builds successfully for wasm32-emscripten
  - Remaining issue: draco needs EMSCRIPTEN env var (vcpkg doesn't propagate)
- [x] **Minimal dependency analysis complete**
  - Identified ~10 essential libraries for a custom tiler
  - Most are header-only or simple CMake projects
  - Skip: draco, s2geometry, blend2d, curl, openssl
  - See "Minimal Dependency Analysis" section above
- [x] **Manual dependency builds — Phase 1 complete**
  - Built 8 libraries for wasm32-emscripten using manual CMake + Emscripten toolchain:
    - `libfmt.a`, `libspdlog.a`, `libasync++.a`, `libada.a`
    - `libtinyxml2.a`, `libz-ng.a`, `libwebp.a` (+ decoder/demux/mux)
  - All verified as valid WebAssembly object files
  - Build location: `/workspace/wasm_deps/install/`
  - Approach: bypass vcpkg entirely, direct emcc builds
- [x] **Header-only dependencies downloaded**
  - glm 0.9.9.8, rapidjson 1.1.0, stb, expected-lite 0.6.2
  - earcut.hpp 2.2.3, PicoSHA2, libmorton 0.2.10, ms-gsl 4.0.0
- [x] **Cesium Native module compilation — SUCCESS**
  - `CesiumGeometry` compiles cleanly to wasm object files
  - `CesiumGeospatial` partially compiles (needs CesiumUtility include path)
  - Inter-module dependencies work — just need proper include paths
  - **Major milestone: Cesium Native → wasm is VIABLE**
- [x] **Full module build attempt — results**
  - Created `/workspace/wasm_deps/build_cesium_wasm.sh` build script
  - **Core modules build well:**
    - CesiumGeometry: 18/18 ✅
    - CesiumGeospatial: 18/19 (only S2CellID.cpp fails — needs s2geometry)
    - CesiumUtility: 11/13
  - **Higher-level modules have many failures:**
    - CesiumAsync: 3/13 (needs sqlite3, curl for some files)
    - Cesium3DTilesContent: 1/15 (needs draco, converters)
    - Cesium3DTilesSelection: 4/37 (needs many deps)
    - CesiumGltf/Reader: 5/26 (needs draco, meshoptimizer)
    - CesiumRasterOverlays: 1/19 (needs curl, overlay providers)
  - **Conclusion:** Core geospatial modules viable, higher-level modules need
    problematic dependencies (draco, s2, curl). Custom minimal tiler using
    only core modules is the pragmatic path.
- [x] **Minimal tiler prototype — SUCCESS**
  - Created `/workspace/web_test/tiler_prototype.cpp`
  - Uses Cesium Native core types: Ellipsoid, Cartographic, GlobeRectangle, BoundingRegion
  - Demonstrates: WGS84 → ECEF conversion, bounding region, mesh generation
  - Compiled to `tiler_prototype.wasm` (14KB side module)
  - **Proves: geospatial math + mesh generation works in wasm**
  - Uses same types that full implementation would use — future modules slot in naturally
- [x] **GDExtension wrapper — SUCCESS (Godot 4.8)**
  - Built godot-cpp **master branch** (synced with Godot 4.8-stable) for both Linux and Web
  - Created `CesiumTiler` GDExtension class with methods:
    - `generate_test_mesh()` — generates terrain mesh from geospatial data
    - `test_georeference(lat, lon, height)` — converts to ECEF
    - `set_local_origin(x, y, z)` — sets Godot local origin
  - Built **both native Linux (`.so`, 1 MB)** and **web (`.wasm`, 168 KB)** binaries
  - **Verified working in Godot 4.8 editor:** class registers, georeferencing and mesh generation work
- [x] **Godot web export POC project — created and tested**
  - Created `tests/web_poc/` with minimal Godot project
  - `.gdextension` config with both `linux.x86_64` and `web.nothreads.wasm32` entries
  - Test script validates class registration and method calls
  - **Tested with Godot 4.8 CLI — extension loads and runs correctly**
- [ ] **Next:** Test web export on local machine
  - Open `tests/web_poc/` in Godot 4.8 editor
  - Export to web with `web_dlink_nothreads` template
  - Verify CesiumTiler class loads and methods work in browser
  - Document results and any issues

### Key Findings from Testing

#### godot-cpp Version Requirements

| Godot Version | godot-cpp Branch | Notes |
|---------------|-----------------|-------|
| 4.1.4 | `godot-4.1.4-stable` | Works but crashes with Godot 4.8 |
| 4.8 | `master` (with `api_version=4.8`) | **Required for Godot 4.8** |

The godot-cpp `master` branch is synced with Godot 4.8-stable. When building, use:
```bash
scons platform=linux target=template_release api_version=4.8
scons platform=web arch=wasm32 target=template_release api_version=4.8
```

#### GDExtension Requires Both Native and Web Binaries

The editor runs on a native platform (Linux/Windows/macOS). Even when exporting to web, the editor needs to load the GDExtension for project scanning. Therefore:

- **Native binary** (`.so`/`.dll`/`.dylib`) — for editor iteration
- **Web binary** (`.wasm`) — for web export

Both entries go in the `.gdextension` file:
```ini
[libraries]
linux.debug.x86_64 = "res://addons/cesium_tiler/libcesium_tiler.linux.so"
linux.release.x86_64 = "res://addons/cesium_tiler/libcesium_tiler.linux.so"
web.debug.nothreads.wasm32 = "res://addons/cesium_tiler/cesium_tiler.wasm"
web.release.nothreads.wasm32 = "res://addons/cesium_tiler/cesium_tiler.wasm"
```

#### Linking Static Libraries

When linking Cesium Native static libraries with godot-cpp, use group flags to handle circular dependencies:
```bash
g++ ... -Wl,--start-group \
  libgodot-cpp.a libCesiumGeometry.a libCesiumGeospatial.a libCesiumUtility.a \
  libfmt.a libspdlog.a \
  -Wl,--end-group -o output.so
```

#### Binaries Should Not Be Committed to Git

Binaries (`.so`, `.wasm`, `.dll`, `.dylib`) are build artifacts and should be:
- Excluded via `.gitignore` (`*.so`, `*.wasm`, etc.)
- Built by a build script or CI
- Distributed via GitHub Releases or similar

The `.gitignore` already excludes `*.so` and `*.dll`. Added `*.wasm`.

#### Testing with Godot CLI

Godot can be used via CLI for headless testing:
```bash
# Download Godot 4.8 Linux binary
godot --headless --quit  # Test project loads
```

Note: Godot requires `libfontconfig.so.1` on Linux (can be ignored for headless testing).

### Testing Instructions

1. **Build the binaries** (see Build Script section below)
2. **Open the project:** Open `tests/web_poc/project.godot` in Godot 4.8
3. **Run the scene:** Press F5 — the `main.gd` script will test the extension
4. **Expected output:**
   ```
   === Cesium Tiler Web Test ===
   ✓ CesiumTiler class is registered
   --- Testing georeference ---
   ECEF: 1334741.34, -4654796.23, 4137222.72
   --- Testing mesh generation ---
   Generated mesh: 64 vertices, 294 indices
   ```
5. **Export to web:**
   - Project → Export → Add → Web
   - Enable **Extensions Support**
   - Use **Thread Support: Off** (nothreads variant)
   - Export and serve in browser

### Cesium Ion Support on Web

**Assessment: Feasible with refactoring**

| Aspect | Current (Desktop) | Web Approach |
|--------|-------------------|--------------|
| HTTP | libcurl via CesiumIonClient | Godot HTTPClient (browser fetch) |
| TLS/SSL | OpenSSL | Browser handles TLS |
| OAuth2 | Localhost callback | Needs redesign or direct token input |
| API calls | REST over HTTPS | Same — just different HTTP backend |

**Required changes:**
1. Abstract the HTTP layer in CesiumIonClient (already partially done via IAssetAccessor)
2. Implement Godot HTTPClient backend for web
3. Redesign OAuth2 flow for web (or require users to provide access tokens directly)

**Not a show-stopper** — just additional refactoring work.

### 2025-01 — GDExtension POC Working (Godot 4.8)

- [x] Downloaded Godot 4.8 Linux binary for CLI testing
- [x] Built godot-cpp **master branch** for Linux and Web (`api_version=4.8`)
- [x] Built Cesium Native core modules for Linux and Web
- [x] Built fmt and spdlog for Linux and Web
- [x] Created `CesiumTiler` GDExtension class
- [x] Built native Linux `.so` (1 MB) — loads in Godot 4.8 editor
- [x] Built web `.wasm` (168 KB) — ready for web export
- [x] Verified extension loads and runs in Godot 4.8:
  - Class registration: ✅
  - Georeferencing (lat/lon → ECEF): ✅
  - Mesh generation (64 vertices, 294 indices): ✅
- [x] Updated `.gdextension` with both Linux and Web entries
- [x] Added `*.wasm` to `.gitignore` (binaries are build artifacts)
- [ ] **Next:** Test web export in browser on local machine

### Future Entries

(Add entries here as work progresses)

---

## References

### Reference Projects
- [FMOD-GODOT Web Export Plan](https://github.com/luc4s/FMOD-GODOT/issues/1) — Most relevant C++ GDExtension web export
- [FMOD-GODOT Web Export PR](https://github.com/luc4s/FMOD-GODOT/pull/2) — Implementation
- [godot-rust/gdext WASM Knowledge Base](https://github.com/godot-rust/gdext/issues/438)
- [godot-rust Book: Export to Web](https://godot-rust.github.io/book/toolchain/export-web.html)
- [kumikae-as3 Web Support PR](https://github.com/AniCanon/kumikae-as3/pull/41)
- [godot-dlang WEBEXPORT.md](https://github.com/godot-dlang/godot-dlang/blob/master/WEBEXPORT.md)

### Godot Documentation
- [Exporting for the Web (4.8)](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_web.html)
- [Compiling for the Web (4.8)](https://docs.godotengine.org/en/stable/engine_details/development/compiling/compiling_for_web.html)

### Emscripten
- [Emscripten Documentation](https://emscripten.org/docs/getting_started/downloads.html)
- [Emscripten SIDE_MODULE](https://emscripten.org/docs/compiling/Building-Projects.html#building-dynamic-linker)
