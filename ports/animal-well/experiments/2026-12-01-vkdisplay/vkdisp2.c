/* Hipótese: na libmali do RK3562 cada instância com VK_KHR_display abre o card0; a primeira vira DRM master e as
   seguintes veem 0 displays. Modo 1: a 1ª instância consulta displays e fica viva; a 2ª consulta.
   Modo 2: a 1ª só é criada com VK_KHR_display (sem consultar) e fica viva; a 2ª consulta.
   uso: ./vkdisp2 1|2 */
#include <stdio.h>
#include <stdlib.h>
#include <vulkan/vulkan.h>

static VkInstance mk(void)
{
    const char *ext[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_DISPLAY_EXTENSION_NAME };
    VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO, NULL, "vkdisp2", 1, NULL, 0, VK_API_VERSION_1_1 };
    VkInstanceCreateInfo ci = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, NULL, 0, &app, 0, NULL, 2, ext };
    VkInstance inst = VK_NULL_HANDLE;
    vkCreateInstance(&ci, NULL, &inst);
    return inst;
}

static uint32_t displays(VkInstance inst)
{
    uint32_t n = 1, nd = 0;
    VkPhysicalDevice gpu;
    vkEnumeratePhysicalDevices(inst, &n, &gpu);
    vkGetPhysicalDeviceDisplayPropertiesKHR(gpu, &nd, NULL);
    return nd;
}

int main(int argc, char **argv)
{
    int mode = argc > 1 ? atoi(argv[1]) : 1;
    VkInstance a = mk();
    if (mode == 1) printf("modo 1: instância A, displays %u\n", displays(a));
    else printf("modo 2: instância A criada com VK_KHR_display, sem consultar\n");
    VkInstance b = mk();
    printf("instância B (A viva), displays %u\n", displays(b));
    vkDestroyInstance(a, NULL);
    printf("instância B (A destruída), displays %u\n", displays(b));
    VkInstance c = mk();
    printf("instância C nova (A destruída, B viva), displays %u\n", displays(c));
    vkDestroyInstance(b, NULL);
    vkDestroyInstance(c, NULL);
    return 0;
}
