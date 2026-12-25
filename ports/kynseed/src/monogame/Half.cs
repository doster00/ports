// The game draws 2x pixel art into 1280x720 targets and point-samples them down to a 640-wide panel: one pixel in four is
// ever seen. On such panels those targets are stored at 640x360; positions, sizes and scissors stay logical. KYN_HALF=0/1 forces it.
using System;
using System.Runtime.InteropServices;
using MonoGame.OpenGL;

namespace Microsoft.Xna.Framework.Graphics
{
    public partial class Texture2D { internal bool kynHalf; }

    internal static class KynHalf
    {
        static readonly bool On = LazyTextures.EnvInt("KYN_HALF", KynScreen.Width <= 640 ? 1 : 0) == 1;

        internal static bool Want(int w, int h, SurfaceFormat f) { return On && w == 1280 && h == 720 && f == SurfaceFormat.Color; }

        internal static void GetData<T>(Texture2D t, Rectangle r, T[] data, int start) where T : struct
        {
            int w = t.Width / 2, h = t.Height / 2; var px = new int[w * h];
            int fb, prev; GL.GetInteger(0x8CA6, out prev); GL.GenFramebuffers(1, out fb);
            GL.BindFramebuffer(FramebufferTarget.Framebuffer, fb);
            GL.FramebufferTexture2D(FramebufferTarget.Framebuffer, FramebufferAttachment.ColorAttachment0, TextureTarget.Texture2D, t.glTexture, 0);
            GL.PixelStore(PixelStoreParameter.PackAlignment, 4);
            var pin = GCHandle.Alloc(px, GCHandleType.Pinned);
            GL.ReadPixelsInternal(0, 0, w, h, PixelFormat.Rgba, PixelType.UnsignedByte, pin.AddrOfPinnedObject()); pin.Free();
            GL.BindFramebuffer(FramebufferTarget.Framebuffer, prev); GL.DeleteFramebuffers(1, ref fb);
            var row = new int[r.Width]; pin = GCHandle.Alloc(data, GCHandleType.Pinned);
            long at = pin.AddrOfPinnedObject().ToInt64() + (long)start * Marshal.SizeOf(typeof(T));
            for (int y = 0; y < r.Height; y++, at += r.Width * 4)
            {
                int s = (r.Y + y) / 2 * w;
                for (int x = 0; x < row.Length; x++) row[x] = px[s + (r.X + x) / 2];
                Marshal.Copy(row, 0, new IntPtr(at), row.Length);
            }
            pin.Free();
        }
    }
}
