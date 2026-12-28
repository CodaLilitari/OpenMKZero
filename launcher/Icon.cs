using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Collections.Generic;
using System.IO;

namespace OpenMKZero {
    static class MakeIcon {
        public static void Main(string[] args) {
            int[] sizes = { 16, 24, 32, 48, 64, 128, 256 };
            List<byte[]> parts = new List<byte[]>();
            using (BinaryWriter w = new BinaryWriter(File.Create(args[0]))) {
                w.Write((short)0); w.Write((short)1); w.Write((short)sizes.Length);
                int offset = 6+sizes.Length*16;
                foreach (int size in sizes) {
                    using (Bitmap bmp = new Bitmap(size, size))
                    using (Graphics g = Graphics.FromImage(bmp))
                    using (MemoryStream data = new MemoryStream()) {
                        g.SmoothingMode = SmoothingMode.AntiAlias;
                        g.ScaleTransform(size/100f, size/100f);
                        Ice.Seal(g, 50, 50, 48, size < 32);
                        bmp.Save(data, ImageFormat.Png);
                        w.Write((byte)size); w.Write((byte)size); w.Write((short)0);
                        w.Write((short)1); w.Write((short)32); w.Write((int)data.Length); w.Write(offset);
                        parts.Add(data.ToArray());
                        offset += (int)data.Length;
                    }
                }
                foreach (byte[] b in parts) w.Write(b);
            }
        }
    }
}
