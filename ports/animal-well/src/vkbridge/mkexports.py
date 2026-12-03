# Gera os repasses da vkbridge para o winex11 (que faz dlsym direto de várias funções da libvulkan).
#   vkexports.inc : tabela de nomes/ponteiros + construtor (incluído no fim de vkbridge.c)
#   vkexports.S   : um salto indireto exportado por função
# uso: python3 mkexports.py nomes.txt saida_dir   (nomes.txt = nm -D --defined-only da libvulkan real do aparelho)
import os, sys

skip = {'vkGetInstanceProcAddr', 'vkEnumerateInstanceExtensionProperties', 'vkCreateInstance',
        'vkEnumerateInstanceVersion', 'vkEnumerateInstanceLayerProperties'}   # já exportadas em C
bridge = {'vkCreateXlibSurfaceKHR', 'vkGetPhysicalDeviceXlibPresentationSupportKHR',
          'vkGetPhysicalDeviceSurfaceCapabilitiesKHR',
          'vkEnumerateDeviceExtensionProperties', 'vkCreateDevice', 'vkDestroyInstance',
          'vkGetDeviceProcAddr', 'vkCreateSwapchainKHR', 'vkAcquireNextImageKHR', 'vkQueuePresentKHR'}  # passam pela ponte

names = set()
for line in open(sys.argv[1]):
    f = line.split()
    if len(f) >= 3 and f[1] == 'T' and f[2].startswith('vk'):
        names.add(f[2].split('@')[0])
names = sorted((names - skip) | bridge)
out = sys.argv[2]

with open(os.path.join(out, 'vkexports.inc'), 'w', newline='\n') as c:
    c.write('/* gerado por mkexports.py: %d funções */\n' % len(names))
    c.write('static const char *const g_exp_names[] = {\n')
    for n in names:
        c.write('    "%s",\n' % n)
    c.write('};\n')
    c.write('__attribute__((used, visibility("hidden"))) void *g_exp_ptrs[%d];\n' % len(names))
    c.write('__attribute__((constructor)) static void exp_init(void) {\n')
    c.write('    if (!load_real()) return;\n')
    c.write('    for (unsigned i = 0; i < %d; i++) {\n' % len(names))
    c.write('        const char *n = g_exp_names[i];\n')
    c.write('        if (%s)\n' % ' ||\n            '.join('!strcmp(n, "%s")' % b for b in sorted(bridge)))
    c.write('            g_exp_ptrs[i] = (void *)vkGetInstanceProcAddr(NULL, n);\n')
    c.write('        else\n')
    c.write('            g_exp_ptrs[i] = dlsym(g_real, n);\n')
    c.write('    }\n')
    c.write('}\n')

with open(os.path.join(out, 'vkexports.S'), 'w', newline='\n') as s:
    s.write('// gerado por mkexports.py\n.text\n')
    for i, n in enumerate(names):
        s.write('.globl %s\n.type %s,%%function\n.p2align 2\n%s:\n' % (n, n, n))
        s.write('    adrp x16, g_exp_ptrs\n    add x16, x16, :lo12:g_exp_ptrs\n')
        s.write('    ldr x16, [x16, #%d]\n    br x16\n.size %s, .-%s\n' % (8 * i, n, n))
    s.write('.section .note.GNU-stack,"",%progbits\n')
print(len(names), 'funções')
