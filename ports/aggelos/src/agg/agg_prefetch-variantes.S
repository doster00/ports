t1b:
  ldr   x23, [x9, x8]
  prfm  pldl1keep, [x23, #144]
  ldrsh x8, [x23, #30]
  tbnz  x8, #63, 1f
  lsl   x8, x8, #4
  ldr   x8, [x9, x8]
  cbz   x8, 1f
  prfm  pldl1keep, [x8, #24]
  prfm  pldl1keep, [x8, #144]
  prfm  pldl1keep, [x8, #272]
1: nop
t2d:
  ldr   x0, [x10, x9]
  cbz   x0, 2f
  ldrsh x9, [x0, #2]
  tbnz  x9, #63, 2f
  lsl   x9, x9, #4
  ldr   x9, [x10, x9]
  cbz   x9, 2f
  ldrsw x11, [x9, #152]
  cbz   w11, 3f
  add   x11, x9, x11
  prfm  pldl1keep, [x11]
3:
  ldrsh x11, [x9, #2]
  tbnz  x11, #63, 2f
  lsl   x11, x11, #4
  ldr   x11, [x10, x11]
  cbz   x11, 2f
  prfm  pldl1keep, [x11]
  prfm  pldl1keep, [x11, #152]
2: nop
