#include <type_traits>
#include <cstdio>

#include <catch2/catch_test_macros.hpp>

#include <Descriptors.hpp>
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


// Resource-taking operations must retain the public shared-pointer parameter types.
static_assert(std::is_same_v<decltype(&RHI::IFramebuffer::AddAttachment),
                             void (RHI::IFramebuffer::*)(uint32_t, RHI::AttachmentPtr)>);
static_assert(std::is_same_v<decltype(&RHI::IRenderPass::BindVertexBuffer),
                             void (RHI::IRenderPass::*)(uint32_t, RHI::BufferPtr, uint32_t)>);
static_assert(std::is_same_v<decltype(&RHI::IRenderPass::BindIndexBuffer),
                             void (RHI::IRenderPass::*)(RHI::BufferPtr, RHI::IndexType, uint32_t)>);
static_assert(std::is_same_v<decltype(&RHI::ITexture::BlitTo),
                             void (RHI::ITexture::*)(RHI::TexturePtr)>);
static_assert(std::is_same_v<decltype(&RHI::IAttachment::BlitTo),
                             void (RHI::IAttachment::*)(RHI::TexturePtr)>);
static_assert(std::is_same_v<decltype(&RHI::ISamplerUniformDescriptor::AssignImage),
                             void (RHI::ISamplerUniformDescriptor::*)(RHI::TexturePtr)>);
static_assert(std::is_same_v<decltype(&RHI::ISamplerArrayUniformDescriptor::AssignImage),
                             void (RHI::ISamplerArrayUniformDescriptor::*)(uint32_t, RHI::TexturePtr)>);
static_assert(std::is_same_v<decltype(&RHI::IBufferUniformDescriptor::AssignBuffer),
                             void (RHI::IBufferUniformDescriptor::*)(RHI::BufferPtr, size_t)>);


TEST_CASE("RHI Tests", "[general]")
{
  REQUIRE(true);
}


TEST_CASE("Bindings retain resources after caller ownership is released", "[.][gpu][ownership]")
{
  auto context = RHI::CreateContext({}, [](RHI::LogMessageStatus, const std::string & message)
  {
    std::fprintf(stderr, "%s\n", message.c_str());
  });
  REQUIRE(context);
  auto pipeline = context->CreatePipeline();
  auto framebuffer = context->CreateFramebuffer();
  // A single texel is sufficient: these checks do not submit rendering commands.
  constexpr RHI::TextureExtent extent{1, 1, 1};

  SECTION("Framebuffer replacement releases the previous attachment")
  {
    auto attachment = context->CreateAttachment(RHI::ImageFormat::RGBA8, extent,
                                                 RHI::RenderBuffering::Single,
                                                 RHI::SamplesCount::One);
    const std::weak_ptr<RHI::IAttachment> previous = attachment;
    framebuffer->AddAttachment(0, attachment);
    attachment.reset();
    REQUIRE_FALSE(previous.expired());
    auto replacement = context->CreateAttachment(RHI::ImageFormat::RGBA8, extent,
                                                  RHI::RenderBuffering::Single,
                                                  RHI::SamplesCount::One);
    const std::weak_ptr<RHI::IAttachment> current = replacement;
    framebuffer->AddAttachment(0, replacement);
    REQUIRE(previous.expired());
    replacement.reset();
    REQUIRE_FALSE(current.expired());
    framebuffer.reset();
    REQUIRE(current.expired());
  }

  SECTION("Uniform reassignment releases the previous buffer")
  {
    constexpr size_t uniformSize = 16; // One shader vector occupies sixteen bytes.
    auto * descriptor = pipeline->DeclareUniform({}, RHI::ShaderType::Vertex);
    auto buffer = context->CreateBuffer(uniformSize, RHI::BufferGPUUsage::UniformBuffer, true);
    const std::weak_ptr<RHI::IBufferGPU> previous = buffer;
    descriptor->AssignBuffer(buffer);
    buffer.reset();
    REQUIRE_FALSE(previous.expired());
    REQUIRE(descriptor->IsBufferAssigned());
    descriptor->AssignBuffer(nullptr);
    REQUIRE(previous.expired());
    REQUIRE_FALSE(descriptor->IsBufferAssigned());
  }

  SECTION("Sampler fallback releases the assigned texture")
  {
    auto * descriptor = pipeline->DeclareSampler({}, RHI::ShaderType::Fragment);
    auto texture = context->CreateTexture(
      {extent, RHI::ImageType::Image2D, RHI::ImageFormat::RGBA8, 1});
    const std::weak_ptr<RHI::ITexture> previous = texture;
    descriptor->AssignImage(texture);
    texture.reset();
    REQUIRE_FALSE(previous.expired());
    descriptor->AssignImage(nullptr);
    REQUIRE(previous.expired());
  }

  SECTION("Recorded vertex and index commands retain their buffers")
  {
    auto renderPass = context->CreateRenderPass(framebuffer, pipeline);
    constexpr size_t bufferSize = sizeof(uint32_t);
    auto vertices = context->CreateBuffer(bufferSize, RHI::BufferGPUUsage::VertexBuffer, true);
    auto indices = context->CreateBuffer(bufferSize, RHI::BufferGPUUsage::IndexBuffer, true);
    const std::weak_ptr<RHI::IBufferGPU> vertexOwner = vertices;
    const std::weak_ptr<RHI::IBufferGPU> indexOwner = indices;
    renderPass->BindVertexBuffer(0, vertices);
    renderPass->BindIndexBuffer(indices, RHI::IndexType::UINT32);
    vertices.reset();
    indices.reset();
    REQUIRE_FALSE(vertexOwner.expired());
    REQUIRE_FALSE(indexOwner.expired());
    renderPass.reset();
    REQUIRE(vertexOwner.expired());
    REQUIRE(indexOwner.expired());
  }
}
