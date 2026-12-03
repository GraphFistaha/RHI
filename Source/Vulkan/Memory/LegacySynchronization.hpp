#pragma once

#include <vulkan/vulkan.h>

namespace RHI::vulkan::details
{
/// @brief Converts explicit stage masks, preserving empty masks and rejecting unsupported stages.
VkPipelineStageFlags ConvertPipelineStageFromVk2ToVk1(VkPipelineStageFlags2 stages);

/// @brief Converts each access separately and combines the results; an empty mask stays empty.
VkAccessFlags ConvertAccessMaskFromVk2ToVk1(VkAccessFlags2 accessMask);
} // namespace RHI::vulkan::details
