// High-level IOS: the Wii's I/O system (a separate ARM processor on the console) answers the
// game's requests to devices such as /dev/di (disc), /dev/fs (save memory), /dev/stm (power/reset).
// Here the SDK's IOS_* client functions are replaced and each device is a small native handler, so
// no request ever crosses the IPC hardware. Synchronous calls answer at once. Asynchronous calls
// queue their completion callback, which runs when the game next enables interrupts - the moment
// the IPC interrupt would have fired on the console.
#include "hle.h"
#include <stdio.h>

enum { IOS_ENOENT = -6, IOS_EINVAL = -4, IOS_EMAX = -5 };
enum { DEV_NONE, DEV_STM_IMMEDIATE, DEV_STM_EVENTHOOK, DEV_DI };
s32 di_ioctl(u32 cmd, u32 in, u32 inlen, u32 out, u32 outlen);
s32 di_ioctlv(u32 cmd, u32 nin, u32 nout, u32 vec);
static u32 g_di_log;   // how many DI commands were logged (the first ones show the boot sequence)

typedef struct { int dev; char path[48]; } ios_file;
static ios_file g_fd[32];

typedef struct { u32 cb, arg; s32 result; } ios_done;
static ios_done g_done[64];
static int g_done_n, g_delivering;

static s32 dev_open(const char *path, u32 mode)
{
    int dev = DEV_NONE;
    if (!strcmp(path, "/dev/stm/immediate")) dev = DEV_STM_IMMEDIATE;
    else if (!strcmp(path, "/dev/stm/eventhook")) dev = DEV_STM_EVENTHOOK;
    else if (!strcmp(path, "/dev/di")) dev = DEV_DI;
    if (dev == DEV_NONE) { hle_log("IOS_Open(\"%s\", %u): no such device here yet -> ENOENT", path, mode); return IOS_ENOENT; }
    for (int i = 0; i < 32; i++)
        if (!g_fd[i].dev) {
            g_fd[i].dev = dev;
            snprintf(g_fd[i].path, sizeof g_fd[i].path, "%s", path);
            hle_log("IOS_Open(\"%s\", %u) -> fd %d", path, mode, i);
            return i;
        }
    return IOS_EMAX;
}

static ios_file *file_of(s32 fd) { return fd >= 0 && fd < 32 && g_fd[fd].dev ? &g_fd[fd] : NULL; }

static s32 dev_close(s32 fd)
{
    ios_file *f = file_of(fd);
    if (!f) return IOS_EINVAL;
    hle_log("IOS_Close(fd %d %s)", fd, f->path);
    f->dev = DEV_NONE;
    return 0;
}

// result, or 1 << 30 when the request stays pending forever (its callback is never called)
#define IOS_PENDING (1 << 30)
static s32 dev_ioctl(s32 fd, u32 cmd, u32 in, u32 inlen, u32 out, u32 outlen)
{
    ios_file *f = file_of(fd);
    if (!f) return IOS_EINVAL;
    switch (f->dev) {
    case DEV_STM_IMMEDIATE:
        // power/reset/LED commands: accepted, nothing to do
        hle_log("STM immediate ioctl 0x%x (in %u, out %u) -> 0", cmd, inlen, outlen);
        if (out && outlen) memset(MA(out), 0, outlen);
        return 0;
    case DEV_DI: {
        u32 dcmd = in && inlen >= 4 ? rd32(in) >> 24 : cmd;
        s32 r = di_ioctl(dcmd, in, inlen, out, outlen);
        if (g_di_log++ < 40)
            hle_log("DI 0x%02x (0x%08x 0x%08x) -> %d", dcmd, inlen >= 8 ? rd32(in + 4) : 0, inlen >= 12 ? rd32(in + 8) : 0, r);
        return r;
    }
    case DEV_STM_EVENTHOOK:
        // the game parks one request here; IOS answers it only when Power/Reset is pressed
        hle_log("STM eventhook ioctl 0x%x: parked (answered only on a power/reset event)", cmd);
        return IOS_PENDING;
    }
    hle_log("IOS_Ioctl(fd %d %s, 0x%x, in 0x%08x+%u, out 0x%08x+%u): not handled -> EINVAL", fd, f->path, cmd, in, inlen, out, outlen);
    return IOS_EINVAL;
}

static s32 dev_ioctlv(s32 fd, u32 cmd, u32 nin, u32 nout, u32 vec)
{
    ios_file *f = file_of(fd);
    if (f && f->dev == DEV_DI) {
        u32 dcmd = nin && rd32(vec + 4) >= 4 ? rd32(rd32(vec)) >> 24 : cmd;
        return di_ioctlv(dcmd, nin, nout, vec);
    }
    hle_log("IOS_Ioctlv(fd %d %s, 0x%x, %u in, %u out, vec 0x%08x): not handled -> EINVAL", fd, f ? f->path : "?", cmd, nin, nout, vec);
    return IOS_EINVAL;
}

static s32 dev_rw(const char *what, s32 fd, u32 buf, u32 len)
{
    ios_file *f = file_of(fd);
    hle_log("IOS_%s(fd %d %s, 0x%08x, %u): not handled -> EINVAL", what, fd, f ? f->path : "?", buf, len);
    return IOS_EINVAL;
}

void ios_deliver(CPU *c);
// The reply interrupt of IPC arrives as soon as IOS has answered. With interrupts enabled (MSR.EE)
// that is right now, before the asynchronous call returns; with them disabled it waits until the
// game enables them again (OSEnableInterrupts / OSRestoreInterrupts call ios_deliver).
static void done(CPU *c, u32 cb, u32 arg, s32 result)
{
    if (result == IOS_PENDING || !cb) return;
    if (g_done_n == 64) { hle_log("IOS: completion queue full, a callback was dropped"); return; }
    g_done[g_done_n++] = (ios_done){cb, arg, result};
    if (c->msr & 0x8000u) ios_deliver(c);
}

int ios_pending(void) { return g_done_n != 0 && !g_delivering; }

// Runs the queued completion callbacks: s32 cb(s32 result, void *arg). Called when interrupts are enabled.
void ios_deliver(CPU *c)
{
    if (g_delivering || !g_done_n) return;
    g_delivering = 1;
    while (g_done_n) {
        ios_done d = g_done[0];
        memmove(g_done, g_done + 1, (size_t)(--g_done_n) * sizeof d);
        u32 lr = c->lr, r3 = c->r[3];
        c->r[3] = (u32)d.result; c->r[4] = d.arg;
        ppc_call_indirect(c, d.cb);
        c->lr = lr; c->r[3] = r3;
    }
    g_delivering = 0;
}

// ---- the SDK's IOS client API (ipcclt), addresses for SF8E01 rev 0 ----
HLE(804e0910) /* s32 IOS_Open(const char *path, u32 mode) */ { RET(dev_open((const char *)MA(ARG(0)), ARG(1))); }
HLE(804e07f0) /* IOS_OpenAsync(path, mode, cb, arg) */       { done(c, ARG(2), ARG(3), dev_open((const char *)MA(ARG(0)), ARG(1))); RET(0); }
HLE(804e0b00) /* s32 IOS_Close(s32 fd) */                    { RET(dev_close((s32)ARG(0))); }
HLE(804e0a40) /* IOS_CloseAsync(fd, cb, arg) */              { done(c, ARG(1), ARG(2), dev_close((s32)ARG(0))); RET(0); }
HLE(804e0cb0) /* s32 IOS_Read(fd, buf, len) */               { RET(dev_rw("Read", (s32)ARG(0), ARG(1), ARG(2))); }
HLE(804e0bb0) /* IOS_ReadAsync(fd, buf, len, cb, arg) */     { done(c, ARG(3), ARG(4), dev_rw("Read", (s32)ARG(0), ARG(1), ARG(2))); RET(0); }
HLE(804e0ec0) /* s32 IOS_Write(fd, buf, len) */              { RET(dev_rw("Write", (s32)ARG(0), ARG(1), ARG(2))); }
HLE(804e0dc0) /* IOS_WriteAsync(fd, buf, len, cb, arg) */    { done(c, ARG(3), ARG(4), dev_rw("Write", (s32)ARG(0), ARG(1), ARG(2))); RET(0); }
HLE(804e10b0) /* s32 IOS_Seek(fd, offset, whence) */         { RET(dev_rw("Seek", (s32)ARG(0), ARG(1), ARG(2))); }
HLE(804e0fd0) /* IOS_SeekAsync(fd, offset, whence, cb, arg) */ { done(c, ARG(3), ARG(4), dev_rw("Seek", (s32)ARG(0), ARG(1), ARG(2))); RET(0); }
HLE(804e12e0) /* s32 IOS_Ioctl(fd, cmd, in, inlen, out, outlen) */
{
    s32 r = dev_ioctl((s32)ARG(0), ARG(1), ARG(2), ARG(3), ARG(4), ARG(5));
    if (r == IOS_PENDING) { hle_log("a synchronous IOS_Ioctl would block forever: answered 0"); r = 0; }
    RET(r);
}
HLE(804e11a0) /* IOS_IoctlAsync(fd, cmd, in, inlen, out, outlen, cb, arg) */
{
    done(c, ARG(6), ARG(7), dev_ioctl((s32)ARG(0), ARG(1), ARG(2), ARG(3), ARG(4), ARG(5)));
    RET(0);
}
HLE(804e1640) /* s32 IOS_Ioctlv(fd, cmd, inCount, outCount, vec) */ { RET(dev_ioctlv((s32)ARG(0), ARG(1), ARG(2), ARG(3), ARG(4))); }
HLE(804e1550) /* IOS_IoctlvAsync(fd, cmd, inCount, outCount, vec, cb, arg) */
{
    done(c, ARG(5), ARG(6), dev_ioctlv((s32)ARG(0), ARG(1), ARG(2), ARG(3), ARG(4)));
    RET(0);
}
HLE(804e1720) /* IOS_IoctlvReboot(fd, cmd, inCount, outCount, vec): launches another title */
{
    hle_log("IOS_IoctlvReboot(fd %d, 0x%x): the game asked IOS to launch another title; ignored", (s32)ARG(0), ARG(1));
    RET(0);
}
