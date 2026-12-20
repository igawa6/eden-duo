// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

// Draws a present frame into a swapchain image that is already in the orientation of the panel.
// vkCmdBlitImage cannot rotate by 90 degrees, so this takes the place of the blit.

#pragma once

#include <vector>

#include "common/common_types.h"
#include "video_core/vulkan_common/vulkan_wrapper.h"

namespace Vulkan {

class Device;
class Swapchain;
struct Frame;

class PreRotationPass {
public:
    explicit PreRotationPass(const Device& device, VkFormat format, size_t num_frames);
    ~PreRotationPass();

    /// Forgets the swapchain images. No submitted work may still use them.
    void ReleaseTargets();

    /// Records the draw of frame into the current swapchain image and leaves that image ready to
    /// be presented. The previous use of the frame must have finished.
    void Record(vk::CommandBuffer cmdbuf, const Swapchain& swapchain, const Frame& frame);

private:
    struct Target {
        vk::ImageView view;
        vk::Framebuffer framebuffer;
    };

    const Device& device;
    VkFormat format;
    vk::RenderPass render_pass;
    vk::DescriptorSetLayout set_layout;
    vk::PipelineLayout pipeline_layout;
    vk::ShaderModule vertex_shader;
    vk::ShaderModule fragment_shader;
    vk::Pipeline pipeline;
    vk::Sampler nearest_sampler;
    vk::Sampler linear_sampler;
    vk::DescriptorPool descriptor_pool;
    vk::DescriptorSets descriptor_sets;
    std::vector<Target> targets;
};

} // namespace Vulkan
