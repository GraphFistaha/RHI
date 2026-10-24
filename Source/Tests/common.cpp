#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <RHI.hpp>

// Factory return types must expose shared ownership through the public aliases.
static_assert(std::is_same_v<RHI::BufferPtr, std::shared_ptr<RHI::IBufferGPU>>);
static_assert(std::is_same_v<RHI::TexturePtr, std::shared_ptr<RHI::ITexture>>);
static_assert(std::is_same_v<RHI::AttachmentPtr, std::shared_ptr<RHI::IAttachment>>);
static_assert(std::is_same_v<decltype(&RHI::IContext::CreateBuffer),
                             RHI::BufferPtr (RHI::IContext::*)(size_t, RHI::BufferGPUUsage, bool)>);
static_assert(std::is_same_v<decltype(&RHI::IContext::CreateTexture),
                             RHI::TexturePtr (RHI::IContext::*)(const RHI::TextureDescription &)>);
static_assert(
  std::is_same_v<decltype(&RHI::IContext::CreateAttachment),
                 RHI::AttachmentPtr (RHI::IContext::*)(RHI::ImageFormat, const RHI::TextureExtent &,
                                                       RHI::RenderBuffering, RHI::SamplesCount)>);
static_assert(std::is_same_v<decltype(&RHI::IContext::CreateSurfacedAttachment),
                             RHI::AttachmentPtr (RHI::IContext::*)(const RHI::SurfaceConfig &,
                                                                   RHI::RenderBuffering)>);


TEST_CASE("RHI Tests", "[general]")
{
  REQUIRE(true);
}
