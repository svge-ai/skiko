// Image.makeFromMetalTexture: an SkImage whose pixels are an existing Metal texture
// (id<MTLTexture>), wrapped only when the image is DRAWN, on whatever GPU context draws it.
//
// Why a generator: Compose Multiplatform on iOS records each frame into an SkPicture and replays it later onto its own
// private Metal DirectContext, so the code that draws the image never sees that context. A texture generator is asked
// for its texture at replay, with the replaying context, and hands back a borrowed GrBackendTexture: no copy, no
// ownership taken. Public Skia API only (GrExternalTextureGenerator, SkImages::DeferredFromTextureGenerator).
#include <memory>
#include "common.h"
#include "include/core/SkImage.h"
#include "include/core/SkImageInfo.h"
#include "include/gpu/ganesh/GrBackendSurface.h"
#include "include/gpu/ganesh/GrExternalTextureGenerator.h"
#ifdef SK_METAL
#include "include/gpu/ganesh/mtl/GrMtlBackendSurface.h"
#include "include/gpu/ganesh/mtl/GrMtlTypes.h"

namespace {

class MetalExternalTexture : public GrExternalTexture {
public:
    explicit MetalExternalTexture(const GrBackendTexture& texture) : fTexture(texture) {}
    GrBackendTexture getBackendTexture() override { return fTexture; }
    void dispose() override {} // borrowed: the texture belongs to the app

private:
    GrBackendTexture fTexture;
};

class MetalTextureGenerator : public GrExternalTextureGenerator {
public:
    MetalTextureGenerator(const SkImageInfo& info, GrMTLHandle texture) : GrExternalTextureGenerator(info) {
        fInfo.fTexture.retain(texture); // held until the image (and any picture that recorded it) is gone
    }

    std::unique_ptr<GrExternalTexture> generateExternalTexture(GrRecordingContext*, skgpu::Mipmapped) override {
        const SkImageInfo& ii = getInfo();
        return std::make_unique<MetalExternalTexture>(
            GrBackendTextures::MakeMtl(ii.width(), ii.height(), skgpu::Mipmapped::kNo, fInfo));
    }

private:
    GrMtlTextureInfo fInfo;
};

} // namespace
#endif // SK_METAL

SKIKO_EXPORT KNativePointer org_jetbrains_skia_Image__1nMakeFromMetalTexture
  (KNativePointer texturePtr, KInt width, KInt height, KInt colorType, KInt alphaType) {
#ifdef SK_METAL
    SkImageInfo info = SkImageInfo::Make(width, height, static_cast<SkColorType>(colorType), static_cast<SkAlphaType>(alphaType));
    auto generator = std::make_unique<MetalTextureGenerator>(info, reinterpret_cast<GrMTLHandle>(texturePtr));
    sk_sp<SkImage> image = SkImages::DeferredFromTextureGenerator(std::move(generator));
    return reinterpret_cast<KNativePointer>(image.release());
#else
    return nullptr;
#endif
}
