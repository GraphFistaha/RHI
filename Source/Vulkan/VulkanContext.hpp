#pragma once
#include <CommandsExecution/DoubleBufferedSubmitter.hpp>
#include <Device.hpp>
#include <GarbageCollector.hpp>
#include <Memory/MemoryAllocator.hpp>
#include <RHI.hpp>
#include <TransferPass/Transferer.hpp>

namespace RHI::vulkan
{

/// @brief context is object contains vulkan logical device. Also it provides access to vulkan functions
///			If rendering system uses several GPUs, you should create one context for each physical device
struct Context final : public IContext
{
  /// @brief constructor
  explicit Context(const GpuTraits & gpuTraits, LoggingFunc log);
  /// @brief Completes pending GPU work before releasing retained resources.
  ~Context() override;
  RESTRICTED_COPY(Context);

public: // IContext interface
  virtual AttachmentPtr CreateSurfacedAttachment(const SurfaceConfig & surfaceTraits,
                                                 RenderBuffering buffering) override;
  virtual PipelinePtr CreatePipeline() override;
  virtual RenderPassPtr CreateRenderPass(FramebufferPtr framebuffer,
                                         PipelinePtr initialPipeline) override;
  virtual FramebufferPtr CreateFramebuffer() override;
  virtual BufferPtr CreateBuffer(size_t size, BufferGPUUsage usage, bool allowHostAccess) override;
  virtual TexturePtr CreateTexture(const TextureDescription & args) override;
  virtual AttachmentPtr CreateAttachment(RHI::ImageFormat format, const RHI::TextureExtent & extent,
                                         RenderBuffering buffering,
                                         RHI::SamplesCount samplesCount) override;

  // --------------- Passes -------------------
  virtual void ClearResources() override; ///< GarbageCollector call
  virtual IAwaitable * TransferPass(std::span<const IAwaitable *> commandsToWait = {}) override;
  virtual IAwaitable * RenderPass(RenderPassPtr renderPass,
                                  std::span<const IAwaitable *> commandsToWait = {}) override;

public: // RHI-only API
  void WaitForIdle() const noexcept;
  bool IsValid() const noexcept { return m_validatationMark == kValidationMark; }

  const Device & GetGpuConnection() const & noexcept;
  Transferer & GetTransferer(QueueType queue) &;
  memory::MemoryAllocator & GetBuffersAllocator() & noexcept;
  const details::VkObjectsGarbageCollector & GetGarbageCollector() const & noexcept;

  TexturePtr GetNullTexture() const noexcept;

  template<typename... Args>
  void Log(LogMessageStatus status, const std::format_string<Args...> fmt, Args &&... args)
  {
#ifdef RHI_USE_LOG_OUTPUT
    LogImpl(status, std::format(fmt, std::forward<Args>(args)...));
#endif
  }

private:
  void LogImpl(LogMessageStatus status, const std::string & message) const noexcept;

private:
  static constexpr size_t kValidationMark = 0xABCDEF00ABCDEF00;
  size_t m_validatationMark = kValidationMark;
  LoggingFunc m_logFunc;
  Device m_device;
  memory::MemoryAllocator m_allocator;
  details::VkObjectsGarbageCollector m_gc;
  BufferedSubmitter m_graphicSubmitter;
  BufferedSubmitter m_transferSubmitter;
  BufferedSubmitter m_computeSubmitter;
  Transferer m_graphicTransferer;
  Transferer m_transferTransferer;
  Transferer m_computeTransferer;

  TexturePtr m_nullTexture;
};

} // namespace RHI::vulkan
