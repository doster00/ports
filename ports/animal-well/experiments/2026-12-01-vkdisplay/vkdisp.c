/* Conta displays/planos de VK_KHR_display com a libvulkan do sistema (nativo, sem Wine/box64).
   uso: ./vkdisp   (VK_ICD_FILENAMES etc. valem como de costume) */
#include <stdio.h>
#include <stdlib.h>
#include <vulkan/vulkan.h>

int main(void)
{
    const char *ext[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_DISPLAY_EXTENSION_NAME };
    VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO, NULL, "vkdisp", 1, NULL, 0, VK_API_VERSION_1_1 };
    VkInstanceCreateInfo ci = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, NULL, 0, &app, 0, NULL, 2, ext };
    VkInstance inst;
    VkResult r = vkCreateInstance(&ci, NULL, &inst);
    printf("vkCreateInstance -> %d\n", r);
    if (r) return 1;
    uint32_t n = 0;
    vkEnumeratePhysicalDevices(inst, &n, NULL);
    VkPhysicalDevice gpu[4];
    if (n > 4) n = 4;
    vkEnumeratePhysicalDevices(inst, &n, gpu);
    printf("gpus: %u\n", n);
    for (uint32_t g = 0; g < n; g++) {
        uint32_t nd = 0, np = 0;
        r = vkGetPhysicalDeviceDisplayPropertiesKHR(gpu[g], &nd, NULL);
        printf("gpu %u: displays %u (r=%d)\n", g, nd, r);
        VkDisplayPropertiesKHR dp[4];
        if (nd > 4) nd = 4;
        vkGetPhysicalDeviceDisplayPropertiesKHR(gpu[g], &nd, dp);
        for (uint32_t i = 0; i < nd; i++)
            printf("  display %u: %s %ux%u\n", i, dp[i].displayName ? dp[i].displayName : "?",
                   dp[i].physicalResolution.width, dp[i].physicalResolution.height);
        r = vkGetPhysicalDeviceDisplayPlanePropertiesKHR(gpu[g], &np, NULL);
        printf("gpu %u: planos %u (r=%d)\n", g, np, r);
    }
    vkDestroyInstance(inst, NULL);
    return 0;
}
