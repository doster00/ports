// vkpipe: cria um pipeline gráfico a partir de um vertex e um fragment SPIR-V, fora do jogo, para reproduzir falhas do compilador do driver.
// Layouts de descritores, push constants e entradas de vértice saem de uma reflexão mínima dos módulos. Sem janela: não precisa parar o ES.
// Uso: vkpipe <vs.spv> <fs.spv>   (código de saída 0 = pipeline criado; o driver pode derrubar o processo, que é o que se quer observar)
#define VK_NO_PROTOTYPES 1
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static PFN_vkGetInstanceProcAddr gipa;
#define F(inst, f) PFN_##f f = (PFN_##f)gipa(inst, #f)

typedef struct { uint32_t *w; size_t n; } spv_t;
static spv_t load(const char *p) {
    FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(2); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    spv_t s = {malloc(n), (size_t)n / 4}; if (fread(s.w, 1, n, f) != (size_t)n) exit(2); fclose(f); return s;
}

enum { MAXID = 1 << 16 };
typedef struct { int set, binding, loc, block, bufblock; } deco_t;
typedef struct { VkDescriptorSetLayoutBinding b[64]; int n; } setl_t;
static setl_t g_sets[8]; static int g_nsets; static uint32_t g_push; static int g_vin[32], g_nvin;

static void reflect(spv_t s, VkShaderStageFlagBits stage) {
    static deco_t d[MAXID]; static uint32_t op[MAXID], a1[MAXID], a2[MAXID], a3[MAXID], cval[MAXID];
    memset(d, 0xff, sizeof d); memset(op, 0, sizeof op);
    for (int i = 0; i < MAXID; i++) d[i].block = d[i].bufblock = 0;
    for (size_t i = 5; i < s.n;) {
        uint32_t wc = s.w[i] >> 16, o = s.w[i] & 0xffff, *x = &s.w[i];
        if (!wc) break;
        if (o == 71 && x[1] < MAXID) {   // OpDecorate
            uint32_t id = x[1], k = x[2];
            if (k == 34) d[id].set = x[3]; else if (k == 33) d[id].binding = x[3]; else if (k == 30) d[id].loc = x[3];
            else if (k == 2) d[id].block = 1; else if (k == 3) d[id].bufblock = 1;
        } else if ((o == 32 || o == 25 || o == 27 || o == 26 || o == 28 || o == 29 || o == 30) && x[1] < MAXID) {   // tipos: guardar o que interessa
            uint32_t id = x[1]; op[id] = o;
            if (o == 32) { a1[id] = x[2]; a2[id] = x[3]; }               // pointer: storage, pointee
            else if (o == 25) { a1[id] = x[3]; a2[id] = x[7]; }          // image: dim, sampled
            else if (o == 27) { a1[id] = x[2]; }                         // sampled image: image
            else if (o == 28) { a1[id] = x[2]; a2[id] = x[3]; }          // array: elem, length id
            else if (o == 29) { a1[id] = x[2]; }                         // runtime array
        } else if (o == 43 && x[2] < MAXID) { cval[x[2]] = x[3]; }      // OpConstant
        else if (o == 59 && x[2] < MAXID) {                              // OpVariable
            uint32_t id = x[2], ptr = x[1], sc = x[3], t = a2[ptr], cnt = 1;
            if (op[t] == 28) { cnt = cval[a2[t]]; t = a1[t]; } else if (op[t] == 29) { cnt = 1; t = a1[t]; }
            if (sc == 9) { g_push = 256; }
            else if (sc == 1 && stage == VK_SHADER_STAGE_VERTEX_BIT && d[id].loc != -1 && g_nvin < 32) g_vin[g_nvin++] = d[id].loc;
            else if ((sc == 0 || sc == 2 || sc == 12) && d[id].set != -1) {
                VkDescriptorType ty;
                if (sc == 12 || (sc == 2 && d[t].bufblock)) ty = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                else if (sc == 2) ty = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                else if (op[t] == 27) ty = a1[a1[t]] == 5 ? VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                else if (op[t] == 26) ty = VK_DESCRIPTOR_TYPE_SAMPLER;
                else if (op[t] == 25) ty = a1[t] == 5 ? (a2[t] == 2 ? VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER : VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER)
                                                    : (a2[t] == 2 ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
                else continue;
                int st = d[id].set; if (st >= 8) continue; if (st + 1 > g_nsets) g_nsets = st + 1;
                setl_t *L = &g_sets[st]; int found = 0;
                for (int k = 0; k < L->n; k++) if (L->b[k].binding == (uint32_t)d[id].binding) { L->b[k].stageFlags |= stage; found = 1; }
                if (!found && L->n < 64) L->b[L->n++] = (VkDescriptorSetLayoutBinding){(uint32_t)d[id].binding, ty, cnt ? cnt : 1, stage, NULL};
                printf("  %s set %d binding %d tipo %d x%u\n", stage == VK_SHADER_STAGE_VERTEX_BIT ? "vs" : "fs", st, d[id].binding, ty, cnt);
            }
        }
        i += wc;
    }
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: vkpipe <vs.spv> <fs.spv>\n"); return 2; }
    void *l = dlopen("libvulkan.so.1", RTLD_NOW); if (!l) { fprintf(stderr, "%s\n", dlerror()); return 2; }
    gipa = (PFN_vkGetInstanceProcAddr)dlsym(l, "vkGetInstanceProcAddr");
    F(NULL, vkCreateInstance);
    const char *api = getenv("VKPIPE_API");   // VKPIPE_API=10: instância Vulkan 1.0 (Mali-G31 r13 do R36S)
    VkApplicationInfo ai = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion = api && !strcmp(api, "10") ? VK_API_VERSION_1_0 : VK_API_VERSION_1_1};
    VkInstanceCreateInfo ic = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &ai};
    VkInstance inst; if (vkCreateInstance(&ic, NULL, &inst)) { puts("sem instância"); return 2; }
    F(inst, vkEnumeratePhysicalDevices); F(inst, vkCreateDevice); F(inst, vkGetDeviceProcAddr);
    uint32_t np = 1; VkPhysicalDevice pd; vkEnumeratePhysicalDevices(inst, &np, &pd);
    float pr = 1; VkDeviceQueueCreateInfo qc = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueCount = 1, .pQueuePriorities = &pr};
    F(inst, vkEnumerateDeviceExtensionProperties);   // no 1.0 estas duas vêm por extensão; liga as que existirem
    uint32_t ne = 0; vkEnumerateDeviceExtensionProperties(pd, NULL, &ne, NULL); VkExtensionProperties *ep = calloc(ne, sizeof *ep); vkEnumerateDeviceExtensionProperties(pd, NULL, &ne, ep);
    const char *want[] = {"VK_KHR_shader_draw_parameters", "VK_KHR_storage_buffer_storage_class"}, *dext[2]; uint32_t nd = 0;
    for (int k = 0; k < 2; k++) for (uint32_t j = 0; j < ne; j++) if (!strcmp(ep[j].extensionName, want[k])) dext[nd++] = want[k];
    VkDeviceCreateInfo dc = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1, .pQueueCreateInfos = &qc, .enabledExtensionCount = nd, .ppEnabledExtensionNames = dext};
    VkDevice dev; if (vkCreateDevice(pd, &dc, NULL, &dev)) { puts("sem dispositivo"); return 2; }
#define D(f) PFN_##f f = (PFN_##f)vkGetDeviceProcAddr(dev, #f)
    D(vkCreateShaderModule); D(vkCreateDescriptorSetLayout); D(vkCreatePipelineLayout); D(vkCreateRenderPass); D(vkCreateGraphicsPipelines);
    spv_t vs = load(argv[1]), fs = load(argv[2]);
    reflect(vs, VK_SHADER_STAGE_VERTEX_BIT); reflect(fs, VK_SHADER_STAGE_FRAGMENT_BIT);
    VkShaderModule mv, mf; VkShaderModuleCreateInfo mc = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    mc.codeSize = vs.n * 4; mc.pCode = vs.w; if (vkCreateShaderModule(dev, &mc, NULL, &mv)) { puts("vs recusado"); return 1; }
    mc.codeSize = fs.n * 4; mc.pCode = fs.w; if (vkCreateShaderModule(dev, &mc, NULL, &mf)) { puts("fs recusado"); return 1; }
    VkDescriptorSetLayout sl[8];
    for (int i = 0; i < g_nsets; i++) {
        VkDescriptorSetLayoutCreateInfo lc = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, .bindingCount = (uint32_t)g_sets[i].n, .pBindings = g_sets[i].b};
        if (vkCreateDescriptorSetLayout(dev, &lc, NULL, &sl[i])) { printf("set %d recusado\n", i); return 1; }
    }
    VkPushConstantRange pc = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128};
    VkPipelineLayoutCreateInfo plc = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = (uint32_t)g_nsets, .pSetLayouts = sl,
                                      .pushConstantRangeCount = g_push ? 1 : 0, .pPushConstantRanges = &pc};
    VkPipelineLayout pl; if (vkCreatePipelineLayout(dev, &plc, NULL, &pl)) { puts("layout recusado"); return 1; }
    VkAttachmentDescription at = {0, VK_FORMAT_R8G8B8A8_UNORM, VK_SAMPLE_COUNT_1_BIT, VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_STORE_OP_STORE,
                                  VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL};
    VkAttachmentReference ar = {0, VK_IMAGE_LAYOUT_GENERAL}; VkSubpassDescription sp = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &ar};
    VkRenderPassCreateInfo rc = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 1, .pAttachments = &at, .subpassCount = 1, .pSubpasses = &sp};
    VkRenderPass rp; if (vkCreateRenderPass(dev, &rc, NULL, &rp)) { puts("render pass recusado"); return 1; }
    VkVertexInputAttributeDescription va[32]; for (int i = 0; i < g_nvin; i++) va[i] = (VkVertexInputAttributeDescription){(uint32_t)g_vin[i], 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0};
    VkVertexInputBindingDescription vb = {0, 16, VK_VERTEX_INPUT_RATE_VERTEX};
    VkPipelineVertexInputStateCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, .vertexBindingDescriptionCount = g_nvin ? 1 : 0,
                                               .pVertexBindingDescriptions = &vb, .vertexAttributeDescriptionCount = (uint32_t)g_nvin, .pVertexAttributeDescriptions = va};
    VkPipelineInputAssemblyStateCreateInfo ia = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP};
    VkPipelineViewportStateCreateInfo vp = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};
    VkPipelineRasterizationStateCreateInfo rs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo ms = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState cb = {.blendEnable = 1, .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA, .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD, .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE, .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO, .alphaBlendOp = VK_BLEND_OP_ADD, .colorWriteMask = 0xf};
    VkPipelineColorBlendStateCreateInfo cbs = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1, .pAttachments = &cb};
    VkDynamicState dy[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = dy};
    VkPipelineShaderStageCreateInfo stg[2] = {{.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = mv, .pName = "main"},
                                              {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = mf, .pName = "main"}};
    VkGraphicsPipelineCreateInfo gc = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, .stageCount = 2, .pStages = stg, .pVertexInputState = &vi, .pInputAssemblyState = &ia,
        .pViewportState = &vp, .pRasterizationState = &rs, .pMultisampleState = &ms, .pColorBlendState = &cbs, .pDynamicState = &ds, .layout = pl, .renderPass = rp};
    printf("criando pipeline (%d sets, %d entradas de vértice)...\n", g_nsets, g_nvin); fflush(stdout);
    VkPipeline p; VkResult r = vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gc, NULL, &p);
    printf("vkCreateGraphicsPipelines = %d\n", r);
    return r ? 1 : 0;
}
