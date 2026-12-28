// Original launcher art. All coordinates are in a 1104 x 202 design space.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;

namespace OpenMKZero {
    static class Ice {
        public static Color C(int rgb) { return Color.FromArgb(255, (rgb>>16)&255, (rgb>>8)&255, rgb&255); }
        public static Color A(int a, int rgb) { return Color.FromArgb(a, C(rgb)); }

        public static void Box(Graphics g, Color c, float x, float y, float w, float h) {
            using (Brush b = new SolidBrush(c)) g.FillRectangle(b,x,y,w,h);
        }
        public static void Line(Graphics g, Color c, float w, float x, float y, float x1, float y1) {
            using (Pen p = new Pen(c,w)) g.DrawLine(p,x,y,x1,y1);
        }
        public static void Poly(Graphics g, Color c, params float[] a) {
            PointF[] pts = new PointF[a.Length/2];
            for (int i=0;i<pts.Length;i++) pts[i]=new PointF(a[2*i],a[2*i+1]);
            using (Brush b=new SolidBrush(c)) g.FillPolygon(b,pts);
        }
        static void Disc(Graphics g,Color c,float x,float y,float r) {
            using (Brush b=new SolidBrush(c)) g.FillEllipse(b,x-r,y-r,2*r,2*r);
        }
        static void Glow(Graphics g,Color c,float x,float y,float r) {
            using (GraphicsPath shape = new GraphicsPath()) {
                shape.AddEllipse(x-r,y-r,r*2,r*2);
                using(PathGradientBrush brush = new PathGradientBrush(shape)) {
                    brush.CenterColor=c;
                    brush.SurroundColors=new Color[] {Color.Transparent};
                    g.FillPath(brush,shape);
                }
            }
        }
        public static void Seal(Graphics g,float x,float y,float r,bool small) {
            GraphicsState st = g.Save();
            g.TranslateTransform(x,y);
            g.ScaleTransform(r/50,r/50);
            Poly(g,C(0x06223c),0,-50,48,0,0,50,-48,0);
            for (int i=0;i<4;i++) {
                Line(g,i<2?C(0x65fbff):C(0xbaf6ff),small?4:1.7f,0,-50,49,0);
                if (!small) Line(g,C(0x338bb3),1,1,-44,43,-1);
                g.RotateTransform(90);
            }
            for (int i=0;i<6;i++) {
                Poly(g,i%2==0 ? C(0xebffff):C(0x59dcfc),-3,0,-2,-27,0,-36,2,-27,3,0);
                if (!small) {
                    Poly(g,C(0x97f8ff),-1,-16,-9,-24,-10,-20,-1,-11);
                    Poly(g,C(0x6ce5ff),1,-16,9,-24,10,-20,1,-11);
                    Poly(g,C(0xbcffff),0,-9,6,-13,9,-11,0,-5);
                } else Line(g,Color.White,4,-9,-23,2,-12);
                g.RotateTransform(60);
            }
            Poly(g,C(0x103553),0,-6,6,0,0,6,-6,0);
            g.Restore(st);
        }
        static void Pine(Graphics g,Random rng,float x,float y,float h,Color ink) {
            Line(g,ink,Math.Max(0.6f,h/36),x,y,x,y-h);
            for(int i=0;i<9;i++) {
                float end=y-h+h*(0.18f+0.088f*i);
                for (int side=-1;side<=1;side+=2) {
                    float a=x+side*h*(0.04f+0.018f*i)*(float)(0.7+0.44*rng.NextDouble());
                    float b=end+(float)(rng.NextDouble()*0.05*h);
                    Poly(g,ink,x,end-h*0.25f,a,b,(a+3*x)/4,b-h*0.055f,x,end+h*0.05f);
                    if(h>35) Line(g,A(78,0x84dbfe),0.8f,x,end-h*0.16f,a,b-1);
                }
            }
        }
        static void Ridge(Graphics g,Random rand,int baseY,int amp,int step,Color c,Color snow,bool trees) {
            float past=baseY;
            for(int x=-step;x<1110;x+=step) {
                float y = (float)(baseY-amp*(Math.Sin(x*0.03+amp)*0.38+Math.Sin(x*0.057+step)*0.17+
                                            Math.Cos(x*0.013+step)*0.23+0.4*rand.NextDouble()));
                Poly(g,c,x-1,past,x+step+1,y,x+step+1,204,x-1,204);
                if(y<past) {
                    Poly(g,snow,x-1,past,x+step,y,x+step*0.43f,y+amp*0.46f,x+step*0.6f,y+amp*0.28f,x-1,past+amp*0.48f);
                }
                if(trees) for(int k=0;k<step;k+=3) Pine(g,rand,x+k,past+(y-past)*k/step+2,4+rand.Next(17),c);
                past=y;
            }
        }
        static void Tower(Graphics g,float x,float ground,float size,int floors,Color wall,Color roof,Color snow) {
            GraphicsState state=g.Save();
            g.TranslateTransform(x,ground);
            g.ScaleTransform(size,size);
            for(int i=0;i<floors;i++) {
                float w=39-4*i, h=-i*26;
                Box(g,wall,-w*0.66f,h-25,w*1.32f,25);
                Box(g,roof,-w*0.46f,h-20,w*0.92f,20);
                for(int k=-2;k<=2;k++) {
                    float bx=w*k*0.21f;
                    Box(g, A(140,0xff9c46),bx-1.65f,h-15,3.3f,7.5f);
                    Box(g, C(0xffdf91),bx-1,h-14,1.3f,5);
                    Line(g, wall,0.8f,bx-2,h-11,bx+2,h-11);
                }
                for(int side=-1;side<=1;side+=2) {
                    Box(g,wall,side*w*0.76f-1,h-23,2,21);
                    if(i==0) {
                        Glow(g,A(180,0xff8240),side*w*0.75f,h-10,16);
                        Disc(g,C(0xffdb84),side*w*0.75f,h-10,2.2f);
                    }
                }
                Box(g,roof,-w*0.86f,h-5,w*1.72f,4);
                Line(g, snow,0.8f,-w*0.9f,h-5.5f,w*0.9f,h-5.5f);
                float e=h-24, top=i==floors-1 ? e-20 : e-11;
                using(GraphicsPath p=new GraphicsPath()) {
                    p.AddBezier(-w-8,e-6,-w-3,e+2,-w*0.4f,e-4,0,top);
                    p.AddBezier(0,top,w*0.4f,e-4,w+3,e+2,w+8,e-6);
                    using(Pen pen=new Pen(snow,2)) g.DrawPath(pen,p);
                    p.AddLine(w+8,e-6,w*0.74f,e+3);
                    p.AddLine(w*0.74f,e+3,0,e+5);
                    p.AddLine(0,e+5,-w*0.74f,e+3);
                    p.CloseFigure();
                    using(Brush brush = new SolidBrush(roof)) g.FillPath(brush,p);
                }
                if(i==floors-1) {
                    Line(g,roof,1.2f,0,top,0,top-14);
                    for(int j=1;j<=3;j++) Disc(g,roof,0,top-3*j,2.8f-j*0.5f);
                }
            }
            g.Restore(state);
        }
        static void Title(Graphics g,string label,float left,float width,bool frost) {
            using(GraphicsPath path = new GraphicsPath())
            using(FontFamily font = new FontFamily("Arial")) {
                path.AddString(label,font,(int)FontStyle.Bold,80,new PointF(0,0),StringFormat.GenericTypographic);
                RectangleF r=path.GetBounds();
                using(Matrix m=new Matrix(width/r.Width,0,-0.235f,54/r.Height,
                    left-r.X*width/r.Width+0.235f*r.Bottom,61-r.Top*54/r.Height)) path.Transform(m);
                using (Pen outline = new Pen(A(172,0x021128),4)) g.DrawPath(outline,path);
                using (LinearGradientBrush fill = new LinearGradientBrush(new RectangleF(0,59,1,60),
                    C(frost?0xc5fbff:0xffffff), C(frost?0x2fa7e0:0xa1c1d4),90)) {
                    ColorBlend colors = new ColorBlend(4);
                    colors.Positions=new float[]{0,0.54f,0.55f,1};
                    colors.Colors=frost ? new Color[]{C(0xcdffff),C(0x62f9ff),C(0x52dcfc),C(0x1594dc)}
                        :new Color[]{C(0xffffff),C(0xe9fcff),C(0xc1deec),C(0xa2c6dc)};
                    fill.InterpolationColors=colors;
                    g.FillPath(fill,path);
                }
                using(Pen stroke=new Pen(A(172,0xbbf6ff),0.8f)) g.DrawPath(stroke,path);
            }
        }
        public static void Header(Graphics g) {
            Random rng=new Random(100605);
            using(Brush b=new LinearGradientBrush(new Rectangle(0,0,1104,204),C(0x041129),C(0x59b6d7),87f))
                g.FillRectangle(b,0,0,1104,204);
            Glow(g,A(202,0x3fc8f4),835,88,257);
            Glow(g,A(163,0xb0faff),834,72,98);
            Disc(g,C(0xd8fcff),834,71,47);
            Disc(g,C(0xedffff),834,71,45.8f);
            for(int i=0;i<42;i++) {
                float x=rng.Next(545,1138),y=rng.Next(30,142);
                Poly(g,A(rng.Next(8,37),0xc0f3ff),x-111,y+5,x-12,y,x+rng.Next(42,168),y-1,x+35,y+2);
            }
            Ridge(g,rng,115,54,29,C(0x34628b),A(132,0x95dbe9),false);
            Ridge(g,rng,136,44,21,C(0x244c75),A(72,0x98eafb),false);
            Tower(g,722,152,0.56f,2,C(0x1f4163),C(0x17324f),C(0x8ab8d7));
            Tower(g,982,146,0.65f,3,C(0x1f4163),C(0x13324e),C(0xa4dafa));
            Ridge(g,rng,158,21,21,C(0x143958),A(65,0x5ba3ca),true);
            Poly(g,C(0x0a1f34),624,203,680,179,730,171,789,164,845,166,898,146,982,148,1025,156,1104,115,1104,204);
            for(int i=0;i<80;i++) {
                int x=rng.Next(742,1020);
                float y=(x>881 ? 154 : 175-(x-742)*0.13f)+rng.Next(16);
                Pine(g,rng,x,y,rng.Next(5,37),C(0x0b2034));
            }
            Box(g,C(0x081525),850,145,118,25);
            for(int i=0;i<12;i++) {
                float y=152+3*i,x=905-i*2.3f;
                Line(g,A(120-i*6,0xa1e3ee),1.2f,x-11-i*1.5f,y,x+11+i*1.5f,y);
            }
            Tower(g,905,153,1.15f,3,C(0x10283c),C(0x061726),C(0xb7ecfe));
            for(int x=809;x<=990;x+=6) { if(x<888||x>920) Box(g,C(0x071725),x,148,1.5f,12); }
            for(int side=0;side<2;side++) {
                int lo=side==0?809:920, hi=side==0?888:990;
                Line(g,C(0x051529),2,lo,150,hi,150);
                Line(g,C(0x86c6dc),0.8f,lo,149,hi,149);
            }
            for(int x=885;x<=925;x+=40) {
                Line(g,C(0x031520),2,x,144,x,158);
                Glow(g,A(141,0xff9f36),x,144,13); Disc(g,C(0xffde85),x,144,2);
            }
            for(int i=0;i<50;i++) {
                int x=rng.Next(982,1123);
                Pine(g,rng,x,201,rng.Next(8,46)+(x-974)*0.65f,C(0x051424));
            }
            Pine(g,rng,1089,183,167,C(0x051123));
            Pine(g,rng,1035,185,105,C(0x08172b));
            using(LinearGradientBrush fade=new LinearGradientBrush(new Rectangle(0,0,735,208),
                C(0x040f20),A(0,0x041627),0f)) {
                fade.InterpolationColors = new ColorBlend(4) { Positions=new float[]{0,0.35f,0.72f,1},
                    Colors=new Color[]{C(0x071525),C(0x05152c),A(199,0x061c34),A(0,0x07172b)} };
                g.FillRectangle(fade,0,0,735,204);
            }
            for(int i=0;i<470;i++) {
                float x=rng.Next(1104),y=rng.Next(201),r=0.22f+(float)Math.Pow(rng.NextDouble(),6)*1.18f;
                Disc(g,A(rng.Next(28,183),0xccfaff),x,y,r);
            }
            using(Brush b=new LinearGradientBrush(new Rectangle(0,139,1104,65),A(0,0x041020),C(0x050f1b),90f))
                g.FillRectangle(b,0,140,1104,63);
            Glow(g,A(115,0x0777a8),91,100,90);
            Seal(g,91,100,49,false);
            Title(g,"OPENMK",164,276,false);
            Title(g,"ZERO",447,168,true);
            Line(g,C(0x4d97b8),1,168,141,216,141);
            Line(g,C(0x4d97b8),1,558,141,604,141);
            using(Font f=new Font("Segoe UI",14,FontStyle.Bold,GraphicsUnit.Pixel))
            using(Brush t=new SolidBrush(C(0xb3e5fc)))
            using(StringFormat center=new StringFormat{ Alignment=StringAlignment.Center,LineAlignment=StringAlignment.Center }) {
                g.DrawString("M Y T H O L O G I E S     /     S U B - Z E R O",f,t,new RectangleF(205,126,364,29),center);
            }
        }
    }
}
