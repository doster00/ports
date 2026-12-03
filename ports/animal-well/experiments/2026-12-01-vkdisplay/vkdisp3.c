/* Teste 3 do teste de imagem: no Animal Well a única instância com VK_KHR_display nasce vendo 0 displays.
   Hipótese (a): uma instância SEM VK_KHR_display, criada antes e viva, já prende a tela na libmali do RK3562.
   Modo 0: controle — só uma instância com VK_KHR_display.
   Modo 1: instância N sem VK_KHR_display (só VK_KHR_surface) viva; depois D com VK_KHR_display consulta.
   Modo 2: N sem extensões viva; D consulta.
   Modo 3: N criada e destruída; D consulta.
   Modo 4: N viva com physical devices enumerados; D consulta.
   uso: ./vkdisp3 0..4 */
#include <stdio.h>
#include <stdlib.h>
#include <vulkan/vulkan.h>

static VkInstance mk(int nexts, const char **ext)
{
    VkApplicationInfo app = { VK_STRUCTURE_TYPE_APPLICATION_INFO, NULL, "vkdisp3", 1, NULL, 0, VK_API_VERSION_1_1 };
    VkInstanceCreateInfo ci = { VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, NULL, 0, &app, 0, NULL, (uint32_t)nexts, ext };
    VkInstance inst = VK_NULL_HANDLE;
    VkResult r = vkCreateInstance(&ci, NULL, &inst);
    if (r) printf("vkCreateInstance -> %d\n", r);
    return inst;
}

static uint32_t displays(VkInstance inst)
{
    uint32_t n = 1, nd = 0;
    VkPhysicalDevice gpu;
    vkEnumeratePhysicalDevices(inst, &n, &gpu);
    PFN_vkGetPhysicalDeviceDisplayPropertiesKHR f =
        (PFN_vkGetPhysicalDeviceDisplayPropertiesKHR)vkGetInstanceProcAddr(inst, "vkGetPhysicalDeviceDisplayPropertiesKHR");
    if (f) f(gpu, &nd, NULL);
    return nd;
}

int main(int argc, char **argv)
{
    int mode = argc > 1 ? atoi(argv[1]) : 0;
    const char *disp[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_DISPLAY_EXTENSION_NAME };
    const char *surf[] = { VK_KHR_SURFACE_EXTENSION_NAME };
    VkInstance n = VK_NULL_HANDLE;
    if (mode == 1) n = mk(1, surf);
    if (mode == 2 || mode == 3 || mode == 4) n = mk(0, NULL);
    if (mode == 4) {
        uint32_t c = 0;
        vkEnumeratePhysicalDevices(n, &c, NULL);
        printf("N: %u GPU(s)\n", c);
    }
    if (mode == 3) { vkDestroyInstance(n, NULL); n = VK_NULL_HANDLE; }
    VkInstance d = mk(2, disp);
    printf("modo %d: D vê %u display(s)\n", mode, displays(d));
    vkDestroyInstance(d, NULL);
    if (n) vkDestroyInstance(n, NULL);
    return 0;
}
