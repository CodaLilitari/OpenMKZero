using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.IO;

namespace OpenMKZero {
    // The stonework and title are rasterized once per window size. Only the
    // band above the menu moves. Time comes from the active window, never the game.
    sealed class Temple : IDisposable {
        public const int Horizon=202,W=1104,H=736;
        public bool Resizing { get; set; }
        static Color A(int a,int v) { return Ice.A(a,v); }
        static Color C(int v) { return Ice.C(v); }

        struct Flake {
            public float x,y,z,phase,velocity;
        }
        readonly Flake[] snow=new Flake[425];
        Bitmap plate, outer;

        public Temple() {
            Random rng=new Random(19712);
            for(int i=0;i<snow.Length;i++) {
                float z=(float)Math.Pow(rng.NextDouble(),2);
                snow[i]=new Flake {
                    x=rng.Next(-10,W+10),y=rng.Next(-8,Horizon+8),z=z,
                    phase=(float)(rng.NextDouble()*Math.PI*2),
                    velocity=(float)(10+rng.NextDouble()*10+z*49)
                };
            }
        }
        static void Artwork(Graphics g,string name,Rectangle dest,Rectangle src) {
            using(Stream s=typeof(Temple).Assembly.GetManifestResourceStream("OpenMKZero."+name+".png"))
            using(Image bitmap=Image.FromStream(s)) {
                g.DrawImage(bitmap,dest,src,GraphicsUnit.Pixel);
            }
        }
        static void PaintStone(Graphics g) {
            Artwork(g,"Frost",new Rectangle(0,Horizon,W,H-Horizon),new Rectangle(0,0,1902,827));
            Ice.Box(g,A(60,0x030414),0,Horizon,W,H-Horizon);
            // Soot-dark lintel below the snow. Keep the icicles at its ends visible.
            using(Brush b=new LinearGradientBrush(new Rectangle(0,202,W,56),A(100,0x050815),A(202,0x000108),90))
                g.FillRectangle(b,0,202,W,56);
            Ice.Line(g,A(185,0x92a2c2),1,0,202,W,202);
            Ice.Line(g,C(0x03050c),2,0,257,W,257);
            Ice.Line(g,A(158,0x6e769c),1,0,258,W,258);
            Ice.Box(g,A(206,0x02030a),0,690,W,46);
            Ice.Line(g,A(160,0x747f9b),1,0,690,W,690);
        }
        public void Margins(Graphics g,Size client,float zoom) {
            int x=(int)Math.Round((client.Width-W*zoom)/2);
            int y=(int)Math.Round((client.Height-H*zoom)/2);
            if(x<2 && y<2) return;
            if(outer==null) {
                outer=new Bitmap(W,H,PixelFormat.Format32bppPArgb);
                using(Graphics bg=Graphics.FromImage(outer)) {
                    bg.InterpolationMode=InterpolationMode.HighQualityBicubic;
                    Artwork(bg,"Frost",new Rectangle(0,0,W,H),new Rectangle(0,0,1902,827));
                    Ice.Box(bg,A(194,0x01020a),0,0,W,H);
                }
            }
            GraphicsState state=g.Save();
            Rectangle frame=new Rectangle(x,y,client.Width-2*x,client.Height-2*y);
            g.ExcludeClip(frame);
            g.DrawImage(outer,new Rectangle(Point.Empty,client));
            using(Pen p=new Pen(A(146,0x030411),10)) g.DrawRectangle(p,frame);
            using(Pen p=new Pen(A(152,0x808eaf),2)) g.DrawRectangle(p,frame);
            g.Restore(state);
        }
        Bitmap Landscape(float zoom) {
            int w=(int)Math.Ceiling(W*zoom),h=(int)Math.Ceiling(H*zoom);
            if(plate!=null && plate.Width==w && plate.Height==h) return plate;
            if(plate!=null) plate.Dispose();
            plate=new Bitmap(w,h,PixelFormat.Format32bppPArgb);
            using(Graphics g=Graphics.FromImage(plate)) {
                g.Clear(C(0x03040a));
                g.ScaleTransform(zoom,zoom);
                g.SmoothingMode=SmoothingMode.AntiAlias;
                g.InterpolationMode=InterpolationMode.HighQualityBicubic;
                g.PixelOffsetMode=PixelOffsetMode.Half;
                g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
                Artwork(g,"MoonGate",new Rectangle(0,0,W,203),new Rectangle(0,95,2172,400));
                using(Brush b=new LinearGradientBrush(new Rectangle(0,164,W,39),A(0,0x01020a),A(211,0x01020a),90f))
                    g.FillRectangle(b,0,164,W,38);
                Ice.Title(g);
                PaintStone(g);
            }
            return plate;
        }

        // Toroidal snowfall with depth-dependent fall, size and drift. Flakes
        // dim before crossing the wordmark instead of sparkling on top of type.
        static double Wrap(double p,double size) { return p-Math.Floor(p/size)*size; }
        void Weather(Graphics g,double t) {
            GraphicsState saved=g.Save();
            g.SetClip(new Rectangle(0,0,W,Horizon),CombineMode.Intersect);
            double wind=16*Math.Sin(t*0.55)+4*Math.Sin(t*1.85);
            using(SolidBrush b=new SolidBrush(Color.White)) {
                foreach(Flake f in snow) {
                    double arc=Math.Sin(f.phase+t*1.6);
                    float x=(float)Wrap(f.x+(wind-19*t)*(0.43+1.33*f.z)+6*arc,W+20)-10;
                    float y=(float)Wrap(f.y+f.velocity*t+2.2*Math.Sin(t*1.2+f.phase),Horizon+16)-8;
                    float radius=0.54f+1.28f*f.z;
                    double alpha=(109+121*f.z)*(0.84+0.16*arc);
                    float scale=Math.Max(0.075f,Math.Min(1,(Math.Abs(x-W/2)-220)/82f));
                    float fade=Math.Min(1,Math.Max(0,Math.Min(y,Horizon-y)/20));
                    alpha*=1-fade*(1-scale);
                    if(f.z>0.73) {
                        b.Color=A((int)(alpha*0.21),0x93c5ff);
                        g.FillEllipse(b,x-radius*2,y-radius*2,4*radius,4*radius);
                    }
                    b.Color=A((int)alpha,0xe1f4ff);
                    g.FillEllipse(b,x-radius,y-radius,2*radius,2.2f*radius);
                }
            }
            // Light in the guardian's eye, and the two hanging lanterns.
            int pulse=(int)(18*Math.Sin(t*1.35));
            Ice.Glow(g,A(106+pulse,0x759aff),205,82,24,19);
            Ice.Glow(g,A(190+pulse,0xf0f6ff),205,82,7,6);
            Ice.Glow(g,A(61+pulse,0xff8238),1008,144,28,30);
            Ice.Glow(g,A(61-pulse,0xff8732),1062,134,26,26);
            g.Restore(saved);
        }
        public void Paint(Graphics g,float zoom,double time) {
            // Decoding the full illustrations on every intermediate resize stalls
            // the message loop. Reuse the last plate until the drag finishes.
            bool stretch=Resizing && plate!=null;
            Bitmap scene=stretch?plate:Landscape(zoom);
            GraphicsState state=g.Save();
            if(stretch) g.DrawImage(scene,0,0,W,H);
            else using(Matrix m=g.Transform) {
                g.ResetTransform();
                g.DrawImageUnscaled(scene,(int)Math.Round(m.OffsetX),(int)Math.Round(m.OffsetY));
            }
            g.Restore(state);
            if(time>=0) Weather(g,time);
        }
        public void Dispose() {
            if(plate!=null) plate.Dispose();
            if(outer!=null) outer.Dispose();
        }
    }
}
