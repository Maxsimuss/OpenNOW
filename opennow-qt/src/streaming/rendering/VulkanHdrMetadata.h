#pragma once

#include <QtGui/qtguiglobal.h>
#include <rhi/qrhi.h>

#if (defined(Q_OS_LINUX) || defined(Q_OS_FREEBSD)) && QT_CONFIG(vulkan) && __has_include(<vulkan/vulkan.h>)
#define OPENNOW_VULKAN_HDR_METADATA
#include <QVulkanInstance>
#include <rhi/qrhi_platform.h>
#include <private/qrhivulkan_p.h>
#endif

// Describes the content peak of the HDR10 swapchain. Render thread only.
class VulkanHdrMetadata
{
public:
    // Qt 6.11 and later pick this on Wayland, and then nobody tells the compositor about PQ.
    static bool isPassThrough([[maybe_unused]] QRhi *rhi, [[maybe_unused]] QRhiSwapChain *swapChain)
    {
#ifdef OPENNOW_VULKAN_HDR_METADATA
        return rhi->backend() == QRhi::Vulkan
            && static_cast<QVkSwapChain *>(swapChain)->colorSpace == VK_COLOR_SPACE_PASS_THROUGH_EXT;
#else
        return false;
#endif
    }

    void apply(QRhi *rhi, QRhiSwapChain *swapChain, float peakNits)
    {
#ifdef OPENNOW_VULKAN_HDR_METADATA
        if (!rhi || rhi->backend() != QRhi::Vulkan || !swapChain
                || swapChain->format() != QRhiSwapChain::HDR10 || peakNits <= 0.0f) return;
        const VkSwapchainKHR handle = static_cast<QVkSwapChain *>(swapChain)->sc;
        if (handle == VK_NULL_HANDLE) return;
        const auto *native = static_cast<const QRhiVulkanNativeHandles *>(rhi->nativeHandles());
        if (!native || !native->inst || !native->dev) return;
        if (m_device != native->dev) {
            const auto deviceProc = reinterpret_cast<PFN_vkGetDeviceProcAddr>(
                native->inst->getInstanceProcAddr("vkGetDeviceProcAddr"));
            m_setMetadata = deviceProc ? reinterpret_cast<PFN_vkSetHdrMetadataEXT>(
                deviceProc(native->dev, "vkSetHdrMetadataEXT")) : nullptr;
            m_device = native->dev;
        }
        // Null when the driver does not offer VK_EXT_hdr_metadata.
        if (!m_setMetadata) return;
        VkHdrMetadataEXT metadata{};
        metadata.sType = VK_STRUCTURE_TYPE_HDR_METADATA_EXT;
        metadata.displayPrimaryRed = {0.708f, 0.292f};
        metadata.displayPrimaryGreen = {0.170f, 0.797f};
        metadata.displayPrimaryBlue = {0.131f, 0.046f};
        metadata.whitePoint = {0.3127f, 0.3290f};
        metadata.maxLuminance = peakNits;
        metadata.maxContentLightLevel = peakNits;
        metadata.maxFrameAverageLightLevel = peakNits;
        m_setMetadata(native->dev, 1, &handle, &metadata);
#else
        Q_UNUSED(rhi);
        Q_UNUSED(swapChain);
        Q_UNUSED(peakNits);
#endif
    }

private:
#ifdef OPENNOW_VULKAN_HDR_METADATA
    VkDevice m_device = VK_NULL_HANDLE;
    PFN_vkSetHdrMetadataEXT m_setMetadata = nullptr;
#endif
};
