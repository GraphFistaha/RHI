#include "Framebuffer.hpp"

#include <Private/FastDynamicCast.hpp>
#include <format>

#include <Attachments/SurfacedAttachment.hpp>
#include <RenderPass/AttachmentDescriptionBuilder.hpp>
#include <RenderPass/RenderTarget.hpp>
#include <Utils/CastHelper.hpp>
#include <VulkanContext.hpp>


/// @brief Compare operator for VkAttachmentDescription
static bool operator==(const VkAttachmentDescription & lhs,
                       const VkAttachmentDescription & rhs) noexcept
{
  return std::memcmp(&lhs, &rhs, sizeof(VkAttachmentDescription)) == 0;
}

static bool operator==(const VkExtent3D & e1, const VkExtent3D & e2)
{
  return std::memcmp(&e1, &e2, sizeof(VkExtent3D)) == 0;
}

namespace
{
constexpr VkImageLayout MakeAttachmentFinalLayout(VkFormat format, bool isPresent)
{
  // If the attachment is going to be presented, it must end in PRESENT_SRC_KHR.
  if (isPresent)
    return VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

  // Depth/stencil attachments typically end in DEPTH_STENCIL_ATTACHMENT_OPTIMAL
  // so they can be reused as attachments in a subsequent pass.
  switch (format)
  {
    case VK_FORMAT_D16_UNORM:
    case VK_FORMAT_X8_D24_UNORM_PACK32:
    case VK_FORMAT_D32_SFLOAT:
    case VK_FORMAT_S8_UINT:
    case VK_FORMAT_D16_UNORM_S8_UINT:
    case VK_FORMAT_D24_UNORM_S8_UINT:
    case VK_FORMAT_D32_SFLOAT_S8_UINT:
      return VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    default:
      break;
  }

  // Color attachments end in COLOR_ATTACHMENT_OPTIMAL so they're ready
  // to be used as attachments again without an extra barrier.
  return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
}

} // namespace

namespace RHI::vulkan
{

Framebuffer::Framebuffer(Context & ctx)
  : OwnedBy<Context>(ctx)
{
}

Framebuffer::~Framebuffer()
{
}

size_t Framebuffer::GetBuffering() const noexcept
{
  return m_attachments.empty() ? 0 : m_attachments[0]->GetBuffering();
}

size_t Framebuffer::GetAttachmentsCount() const noexcept
{
  return m_attachments.size();
}

bool Framebuffer::Invalidate(std::span<const VkImageUsageFlags> attachmentsUsageFlags)
{
  bool targetsChanged = false;
  //rebuild attachments
  if (m_attachmentsChanged)
  {
    if (m_attachments.empty())
      throw std::runtime_error("Framebuffer has no attachments");

    // rebuilt attachment for each usage
    for (size_t i = 0; const auto & attachment : m_attachments)
    {
      if (attachment)
      {
        attachment->Invalidate(attachmentsUsageFlags[i]);
      }
      ++i;
    }

    const uint32_t buffersCount = m_attachments[0]->GetBuffering();
    const VkExtent3D extent = m_attachments[0]->GetInternalExtent();
    // all attachments must have equal count of buffers
    assert(std::all_of(m_attachments.begin(), m_attachments.end(),
                       [buffersCount, extent](const auto & att)
                       {
                         return buffersCount == att->GetBuffering() &&
                                att->GetInternalExtent() == extent;
                       }));

    m_attachmentsChanged = false;
    targetsChanged = true;
  }
  return targetsChanged;

  //rebuild render pass
  //m_renderPass.Invalidate();

  //rebuild RenderTarget(VkFramebuffer)
  //if (targetsChanged)
  //{
  //  uint32_t buffersCount = m_attachments[0]->GetBuffering();
  //  auto extent = m_attachments[0]->GetInternalExtent();
  //  if (m_targets.size() != buffersCount)
  //  {
  //    while (m_targets.size() > buffersCount)
  //      m_targets.pop_back();

  //    while (m_targets.size() < buffersCount)
  //      m_targets.emplace_back(GetContext());
  //  }

  //  // build RenderTargets
  //  for (auto && target : m_targets)
  //  {
  //    target.SetExtent(extent);
  //    //target.BindRenderPass(m_renderPass.GetHandle());
  //  }
  //  targetsChanged = false;
  //}
}

std::span<const InternalAttachmentPtr> Framebuffer::GetAttachments() noexcept
{
  return m_attachments;
}

InternalAttachmentPtr Framebuffer::GetAttachment(uint32_t idx) const
{
  return m_attachments[idx];
}

RHI::SamplesCount Framebuffer::CalcSamplesCount() const noexcept
{
  // find first not SurfacedAttachment and return it's value
  for (const auto & attachment : m_attachments)
  {
    if (dynamic_cast<GenericAttachment *>(attachment.get()) != nullptr)
      return attachment->GetSamplesCount();
  }
  return RHI::SamplesCount::One;
}

VkExtent3D Framebuffer::GetInternalExtent() const noexcept
{
  return !m_attachments.empty() ? m_attachments[0]->GetInternalExtent() : VkExtent3D{};
}

RenderTargetInfo Framebuffer::BeginFrame()
{
  if (m_attachments.empty())
    return RenderTargetInfo();

  RenderTargetInfo result;
  bool success = true;

  for (const auto & attachment : m_attachments)
  {
    if (attachment && success)
    {
      auto [imageView, imgAvailSemaphore] = attachment->AcquireForRendering();
      if (!imageView)
      {
        success = false;
        break;
      }
      if (imgAvailSemaphore)
        result.semaphores.push_back(imgAvailSemaphore);
      result.renderingImages.push_back(imageView);
      result.clearValues.push_back(attachment->GetClearValue());
    }
  }

  if (!success)
  {
    m_attachmentsChanged = true;
    return RenderTargetInfo();
  }
  return result;
}

void Framebuffer::CollectResources(std::vector<ResourcePtr> & resources) const
{
  for (const auto & attachment : m_attachments)
    resources.emplace_back(attachment);
}

void Framebuffer::EndFrame(VkSemaphore renderPassSemaphore)
{
  for (auto && attachment : m_attachments)
  {
    if (attachment)
      attachment->FinalRendering(renderPassSemaphore);
  }
}

void Framebuffer::AddAttachment(uint32_t binding, AttachmentPtr attachment)
{
  auto internalAttachment = FastDynamicCast<IInternalAttachment>(std::move(attachment));
  if (!internalAttachment)
    throw std::runtime_error("Failed to cast attachment to IInternalAttachment");

  if (m_attachments.size() <= binding)
    m_attachments.resize(static_cast<size_t>(binding) + 1);
  m_attachments[binding] = std::move(internalAttachment);
  m_attachmentsChanged = true;
}

void Framebuffer::Resize(uint32_t width, uint32_t height)
{
  for (const auto & attachment : m_attachments)
    if (attachment)
      attachment->Resize(VkExtent2D(width, height));
  //TODO: return
  //m_renderPass.ForEachSubpass([](SubpassLayout & sp) { sp.SetDirtyCommands(); });
  m_attachmentsChanged = true;
}

RHI::TexelIndex Framebuffer::GetExtent() const
{
  auto internalExtent = m_attachments[0]->GetInternalExtent();
  return {static_cast<texel_t>(internalExtent.width), static_cast<texel_t>(internalExtent.height),
          static_cast<texel_t>(internalExtent.depth)};
}


} // namespace RHI::vulkan
