// SPDX-FileCopyrightText: Copyright 2026 Eden DSMod fork
// SPDX-License-Identifier: GPL-3.0-or-later

#include <array>
#include <cstdint>

#include "video_core/host_shaders/vulkan_dsmod_quad_frag_spv.h"
#include "video_core/host_shaders/vulkan_dsmod_quad_vert_spv.h"
#include "video_core/renderer_vulkan/present/pre_rotation_pass.h"
#include "video_core/renderer_vulkan/present/present_push_constants.h"
#include "video_core/renderer_vulkan/present/util.h"
#include "video_core/renderer_vulkan/vk_present_manager.h"
#include "video_core/renderer_vulkan/vk_shader_util.h"
#include "video_core/renderer_vulkan/vk_swapchain.h"
#include "video_core/vulkan_common/vulkan_device.h"

namespace Vulkan {
namespace {

// Push block of vulkan_dsmod_quad.vert
struct PushConstants {
    std::array<f32, 4> scale_offset;
    std::array<ScreenRectVertex, 4> vertices;
    f32 alpha;
    std::array<f32, 3> tint;
};
static_assert(sizeof(PushConstants) == 96);

/// Where a corner of the upright picture goes in the swapchain image, in clip space (y down).
std::array<f32, 2> Rotate(VkSurfaceTransformFlagBitsKHR transform, f32 x, f32 y) {
    switch (transform) {
    case VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR:
        return {-y, x};
    case VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR:
        return {-x, -y};
    case VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR:
        return {y, -x};
    default:
        return {x, y};
    }
}

} // Anonymous namespace

PreRotationPass::PreRotationPass(const Device& device_, VkFormat format_, size_t num_frames)
    : device{device_}, format{format_} {
    render_pass = CreateWrappedRenderPass(device, format, VK_IMAGE_LAYOUT_UNDEFINED);
    set_layout =
        CreateWrappedDescriptorSetLayout(device, {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER});
    const VkPushConstantRange range{
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .offset = 0,
        .size = sizeof(PushConstants),
    };
    pipeline_layout = device.GetLogical().CreatePipelineLayout(VkPipelineLayoutCreateInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .setLayoutCount = 1,
        .pSetLayouts = set_layout.address(),
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    });
    vertex_shader = BuildShader(device, VULKAN_DSMOD_QUAD_VERT_SPV);
    fragment_shader = BuildShader(device, VULKAN_DSMOD_QUAD_FRAG_SPV);
    pipeline = CreateWrappedPipeline(device, render_pass, pipeline_layout,
                                     std::tie(vertex_shader, fragment_shader));
    nearest_sampler = CreateWrappedSampler(device, VK_FILTER_NEAREST);
    linear_sampler = CreateWrappedSampler(device, VK_FILTER_LINEAR);
    descriptor_pool = CreateWrappedDescriptorPool(device, num_frames, num_frames);
    const std::vector<VkDescriptorSetLayout> layouts(num_frames, *set_layout);
    descriptor_sets = CreateWrappedDescriptorSets(descriptor_pool, layouts);
}

PreRotationPass::~PreRotationPass() = default;

void PreRotationPass::ReleaseTargets() {
    targets.clear();
}

void PreRotationPass::Record(vk::CommandBuffer cmdbuf, const Swapchain& swapchain,
                             const Frame& frame) {
    const VkExtent2D extent = swapchain.GetExtent();
    const VkImage image = swapchain.CurrentImage();
    const VkSurfaceTransformFlagBitsKHR transform = swapchain.GetPreTransform();

    if (targets.size() < swapchain.GetImageCount()) {
        targets.resize(swapchain.GetImageCount());
    }
    Target& target = targets[swapchain.GetImageIndex()];
    if (!target.framebuffer) {
        target.view = device.GetLogical().CreateImageView({
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .image = image,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = format,
            .components{},
            .subresourceRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
        });
        target.framebuffer = CreateWrappedFramebuffer(device, render_pass, target.view, extent);
    }

    const bool sideways = transform == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR ||
                          transform == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR;
    const bool same_size = frame.width == (sideways ? extent.height : extent.width) &&
                           frame.height == (sideways ? extent.width : extent.height);
    const VkDescriptorSet set = descriptor_sets[frame.index];
    std::vector<VkDescriptorImageInfo> infos;
    infos.reserve(1);
    const VkWriteDescriptorSet write = CreateWriteDescriptorSet(
        infos, same_size ? *nearest_sampler : *linear_sampler, *frame.image_view, set, 0);
    device.GetLogical().UpdateDescriptorSets(std::array{write}, {});

    PushConstants push{};
    push.scale_offset = {1.0f, 1.0f, 0.0f, 0.0f};
    for (u32 i = 0; i < 4; ++i) {
        const f32 u = (i & 1) != 0 ? 1.0f : 0.0f;
        const f32 v = (i & 2) != 0 ? 1.0f : 0.0f;
        const auto position = Rotate(transform, u * 2.0f - 1.0f, v * 2.0f - 1.0f);
        push.vertices[i] = ScreenRectVertex(position[0], position[1], u, v);
    }
    push.alpha = 1.0f;
    push.tint = {1.0f, 1.0f, 1.0f};

    const VkImageMemoryBarrier frame_barrier{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .pNext = nullptr,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT,
        .dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_GENERAL,
        .newLayout = VK_IMAGE_LAYOUT_GENERAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = *frame.image,
        .subresourceRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    const VkImageMemoryBarrier present_barrier{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .pNext = nullptr,
        .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        .dstAccessMask = 0,
        .oldLayout = VK_IMAGE_LAYOUT_GENERAL,
        .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };

    cmdbuf.PipelineBarrier(
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, frame_barrier);
    BeginRenderPass(cmdbuf, *render_pass, *target.framebuffer, extent);
    cmdbuf.BindPipeline(VK_PIPELINE_BIND_POINT_GRAPHICS, *pipeline);
    cmdbuf.PushConstants(*pipeline_layout, VK_SHADER_STAGE_VERTEX_BIT, push);
    cmdbuf.BindDescriptorSets(VK_PIPELINE_BIND_POINT_GRAPHICS, *pipeline_layout, 0, set, {});
    cmdbuf.Draw(4, 1, 0, 0);
    cmdbuf.EndRenderPass();
    cmdbuf.PipelineBarrier(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                           VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, present_barrier);
}

} // namespace Vulkan
