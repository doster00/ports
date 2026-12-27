#!/usr/bin/env python3
"""Patches do Minishoot sobre ~/sw/droidplay-core (idempotentes; sem as variáveis o host age igual).
Uso: python3 ms-patches.py ~/sw/droidplay-core

1) DM_VK_SG_STAGES=<máscara>: estágios em que a GPU roda operações de subgrupo. No Vulkan 1.0 (Mali-G31 do R36S) não há
   VkPhysicalDeviceSubgroupProperties e o host supunha "todos"; os pixel shaders do Unity 2022 com SHFL (quad) iam ao driver
   como vieram e a libmali caía (SIGSEGV em vkCreateGraphicsPipelines). Com 0, o spv_limits do próprio DroidPlay reescreve:
   pixel shader = lanes do quad 2x2 e shuffles por derivadas finas; outros estágios = uma lane."""
import sys, os
root = sys.argv[1]
P = [
 ("dm/android/gfx_vk.c",
  "        vkGetPhysicalDeviceProperties2(g_vk.pd, &p2); g_sg_stages = sg.supportedStages; g_sg_size = sg.subgroupSize; g_sg_ops = sg.supportedOperations;\n    }\n",
  "        vkGetPhysicalDeviceProperties2(g_vk.pd, &p2); g_sg_stages = sg.supportedStages; g_sg_size = sg.subgroupSize; g_sg_ops = sg.supportedOperations;\n    }\n"
  "    { const char *e = getenv(\"DM_VK_SG_STAGES\"); if (e && *e) { g_sg_stages = (uint32_t)strtoul(e, NULL, 0); if (!g_sg_stages) g_sg_ops = 0;"
  " LOG(\"[vk] DM_VK_SG_STAGES: subgroup operations taken as running in stages %#x\", g_sg_stages); } }\n"),
]
for f, old, new in P:
    p = os.path.join(root, f); s = open(p).read()
    if new in s: print("ja aplicado:", f); continue
    if s.count(old) != 1: sys.exit("ancora nao unica em %s (%d)" % (f, s.count(old)))
    open(p, "w").write(s.replace(old, new)); print("aplicado:", f)
