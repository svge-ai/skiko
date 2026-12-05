# svge-ai/skiko: what this fork carries

JetBrains' [skiko](https://github.com/JetBrains/skiko) at `v0.150.1` (`3956e98`, the version Compose Multiplatform 1.12.1 uses) plus one small patch, on the branch `svge-main`. Apache-2.0, as upstream (`LICENSE`, `NOTICE`).

The branch `master` mirrors upstream untouched; it is only ever fast-forwarded from JetBrains/skiko. `svge-main` is the default branch: upstream's tag plus the patch below, rebased onto each new upstream point we move to. Published builds come from `svge-main`.

## The patch (2 files, about 85 lines)

- `skiko/src/nativeJsMain/cpp/MetalTextureImage.cc` (new): `org_jetbrains_skia_Image__1nMakeFromMetalTexture`.
- `skiko/src/commonMain/kotlin/org/jetbrains/skia/Image.kt`: `Image.makeFromMetalTexture(texturePtr, imageInfo)` and its external binding.

**What it adds:** an `SkImage` whose pixels are an existing Metal texture (`id<MTLTexture>`), wrapped only when the image is drawn, on whatever GPU context draws it. It lets a Compose element show pixels that another renderer (a game engine, for example) draws straight into on the GPU, with no CPU copy.

**Why a generator instead of `Image.adoptTextureFrom`:** Compose Multiplatform on iOS records each frame into an `SkPicture` and replays it on a rendering queue onto its own private Metal `DirectContext` (`SurfaceMetalRedrawer`, `LegacyMetalRedrawer`: `private val context = DirectContext.makeMetal(...)`, inside `internal` classes). Code that draws an image never sees that context, and skiko only makes `BackendTexture`s from GL. A texture generator is asked for its texture at replay, with the replaying context, and returns a borrowed `GrBackendTexture`.

**Public Skia API only:** `GrExternalTextureGenerator` (its header: "External clients should override GrExternalTextureGenerator instead"), `SkImages::DeferredFromTextureGenerator`, `GrBackendTextures::MakeMtl`. All are already compiled into the prebuilt Skia (m150) that skiko's iOS build links, so the patch is bridge code only.

**The caller's contract:** the image retains the texture; its contents must not change while a frame that draws it is in flight (for example, rotate several IOSurface-backed textures, with a GPU fence before each hand-over). Metal targets only (iOS, macOS native); elsewhere it throws.

## Building

```
JAVA_HOME=$(/usr/libexec/java_home -v 17) ./gradlew --no-daemon -Pdeploy.version=0.150.1.1 -Pdeploy.release=true \
  -Pskiko.native.enabled=true -Pskiko.awt.enabled=true -Pskiko.native.ios.enabled=true \
  -Pskiko.native.ios.arm64.enabled=true -Pskiko.native.ios.simulatorArm64.enabled=true \
  :skiko:publishIosArm64PublicationToMavenLocal :skiko:publishIosSimulatorArm64PublicationToMavenLocal
```

- **Keep `skiko.awt.enabled=true`.** With only iOS targets on, skiko's `commonMain` stops being common and fails (`@OptionalExpectation can only be used in common module sources`). The desktop target is not built by these tasks.
- It builds the bridge only: JetBrains' prebuilt Skia m150 is downloaded.
- An app that uses the patched skiko depends on one version of it for every target it has (Android, iOS, desktop, web), so a release publishes the full set of skiko artifacts at one version (Zenkai's web build is the exception: see "The web build does not take this skiko" below). An explicit dependency on the iOS artifacts alone raises skiko's version for every platform of the app.

## Publishing

`.github/workflows/svge-publish.yml` (manual; on `svge-main` only for a real run) publishes one version for every target an app needs, to this repository's GitHub Packages registry (`https://maven.pkg.github.com/svge-ai/skiko`): the root module, iOS (device and Apple-silicon simulator), Android with its two runtimes, the JVM API with the Linux x64 and macOS arm64 runtimes, and the web (wasm, JS and the wasm runtime). Run it with `dry_run` first; a version cannot be written twice.

The version is upstream's with a fourth number (`0.150.1.1`), so a build that resolves to the highest version takes it over the one Compose Multiplatform asks for. Not published: iOS x64, tvOS, the macOS and Linux native targets, and the Windows, macOS x64 and Linux arm64 JVM runtimes. The root module's metadata names them all the same, so a project with one of those targets will not resolve; add its publication to the workflow first. In practice: a desktop (JVM) build that takes this skiko runs on an Apple-silicon Mac and on Linux x64, and not on an Intel Mac, on Linux arm64 or on Windows.

Reading a package from GitHub Packages needs a token with `read:packages`, also for a public repository.

## The web build does not take this skiko (Zenkai, 5 Dec 2026)

Zenkai names this skiko for Android, iOS and the desktop only; its web build keeps Compose Multiplatform's own skiko (`0.150.1`), the bindings and the runtime together. Why:

- The page loads the runtime (`skiko.mjs`, `skiko.wasm`, the artifact `skiko-js-wasm-runtime`) that Compose's `ui-wasm-js` asks for by itself, at Compose's version. Naming this skiko raises only the wasm bindings (`skiko-wasm-js`), and their import of `org_jetbrains_skia_Image__1nMakeFromMetalTexture` then has nothing to call: the page stops at its first line ("function import requires a callable").
- The runtime this repository publishes at `0.150.1.1` is a plain jar with no Gradle module metadata, so a wasm module cannot name it, and nothing in `skiko-wasm-js`'s metadata pulls it in.
- The patch is Metal only. On the web it answers null, and Zenkai's web build is a development target that is never released.

**A later patch that changes what the web build draws revisits this.** Before it ships, either publish `skiko-wasm-js` with metadata that depends on `skiko-js-wasm-runtime` at the same version (so the runtime rises with the bindings), or name the runtime some other way the app's build tool accepts; then take this skiko on the web too, and check the page starts (Zenkai's `zenkai-app/tools/web-starts.mjs`).

## Using the image

`Image.makeFromMetalTexture` gives a GPU-only image. Do not turn it into a Compose `ImageBitmap` (`toComposeImageBitmap()` reads its pixels into a raster copy, which comes out empty): draw it on Compose's Skia canvas, `drawContext.canvas.nativeCanvas.drawImageRect(image, src, dst, sampling, paint, strict)`.

## Moving to a later skiko

Rebase `svge-main` onto the new upstream tag (`master` has it once the sync has run). If Skia renames `GrExternalTextureGenerator` or `GrBackendTextures::MakeMtl`, the C++ file is the only place to follow it.
