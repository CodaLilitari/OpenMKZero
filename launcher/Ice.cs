// Letterforms, silvered edges and cut stones share the launcher and icon design.
// No installed display font, title bitmap or ROM asset is needed.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;

namespace OpenMKZero {
    static class Ice {
        public static Color C(int rgb) { return Color.FromArgb(rgb>>16,(rgb>>8)&255,rgb&255); }
        public static Color A(int a,int rgb) { return Color.FromArgb(a,C(rgb)); }
        public static void Box(Graphics g,Color c,float x,float y,float w,float h) {
            using(Brush b=new SolidBrush(c)) g.FillRectangle(b,x,y,w,h);
        }
        public static void Line(Graphics g,Color c,float w,float x,float y,float x1,float y1) {
            using(Pen p=new Pen(c,w)) g.DrawLine(p,x,y,x1,y1);
        }
        public static void Poly(Graphics g,Color c,params float[] xy) {
            PointF[] pts=new PointF[xy.Length/2];
            for(int i=0;i<pts.Length;i++) pts[i]=new PointF(xy[i*2],xy[i*2+1]);
            using(Brush b=new SolidBrush(c)) g.FillPolygon(b,pts);
        }
        public static void Disc(Graphics g,Color c,float x,float y,float r) {
            using(Brush b=new SolidBrush(c)) g.FillEllipse(b,x-r,y-r,r*2,r*2);
        }
        public static void Glow(Graphics g,Color c,float x,float y,float rx,float ry) {
            using(GraphicsPath p=new GraphicsPath()) {
                p.AddEllipse(x-rx,y-ry,rx*2,ry*2);
                using(PathGradientBrush b=new PathGradientBrush(p)) {
                    b.CenterColor=c;
                    b.SurroundColors=new[]{Color.FromArgb(0,c)};
                    g.FillPath(b,p);
                }
            }
        }
        public static LinearGradientBrush Metal(RectangleF r,params Color[] stops) {
            LinearGradientBrush brush=new LinearGradientBrush(r,stops[0],stops[stops.Length-1],90f);
            float[] pos=new float[stops.Length];
            for(int i=0;i<pos.Length;i++) pos[i]=i/(pos.Length-1f);
            brush.InterpolationColors=new ColorBlend { Positions=pos,Colors=stops };
            return brush;
        }
        public static void Stroke(Graphics g,GraphicsPath p,Color c,float width) {
            using(Pen pen=new Pen(c,width)) {
                pen.LineJoin=LineJoin.Round;
                g.DrawPath(pen,p);
            }
        }

        // The flared Z uses an undercut diagonal.
        static void Zed(GraphicsPath p,float x) {
            p.StartFigure();
            p.AddLine(x+6,0,x+56,0);
            p.AddLine(x+56,0,x+17,86);
            p.AddBezier(x+17,86,x+28,85,x+46,88,x+55,81);
            p.AddLine(x+55,81,x+55,98);
            p.AddLine(x+55,98,x,98);
            p.AddLine(x,98,x+38,12);
            p.AddBezier(x+38,12,x+24,12,x+14,10,x+6,16);
            p.CloseFigure();
        }
        static GraphicsPath Wordmark() {
            GraphicsPath p=new GraphicsPath(FillMode.Alternate);
            // S
            p.AddBezier(48,7,32,-9,7,1,12,25);
            p.AddBezier(12,25,14,41,42,57,38,75);
            p.AddBezier(38,75,35,90,16,87,9,76);
            p.AddLine(9,76,0,91);
            p.AddBezier(0,91,20,104,48,102,51,77);
            p.AddBezier(51,77,55,49,26,33,25,21);
            p.AddBezier(25,21,24,11,35,8,42,16);
            p.CloseFigure();
            // U, carved to a point at the heel
            p.StartFigure();
            p.AddLine(61,1,82,1);
            p.AddBezier(82,1,65,18,79,59,106,78);
            p.AddLine(106,78,106,10);
            p.AddBezier(106,10,106,6,105,3,103,1);
            p.AddLine(103,1,121,1);
            p.AddBezier(121,1,118,4,118,7,118,13);
            p.AddLine(118,13,118,100);
            p.AddBezier(118,100,84,88,60,53,62,17);
            p.AddBezier(62,17,63,9,65,6,61,1);
            p.CloseFigure();
            // B, two differently proportioned counters
            p.StartFigure();
            p.AddBezier(130,100,132,87,132,13,130,1);
            p.AddLine(130,1,170,1);
            p.AddBezier(170,1,190,1,193,20,181,29);
            p.AddBezier(181,29,206,39,194,78,130,100);
            p.CloseFigure();
            p.StartFigure();
            p.AddLine(144,13,168,13);
            p.AddBezier(168,13,176,13,175,22,168,22);
            p.AddLine(168,22,144,22);
            p.CloseFigure();
            p.StartFigure();
            p.AddLine(144,34,165,34);
            p.AddBezier(165,34,192,35,178,63,144,80);
            p.CloseFigure();
            p.AddRectangle(new RectangleF(203,43,12,12));
            Zed(p,227);
            // E
            p.StartFigure();
            p.AddLine(291,1,344,1);
            p.AddLine(344,1,344,16);
            p.AddBezier(344,16,338,11,322,13,306,13);
            p.AddLine(306,13,306,23);
            p.AddBezier(306,23,316,23,333,24,338,21);
            p.AddLine(338,21,338,37);
            p.AddBezier(338,37,332,34,319,35,306,35);
            p.AddLine(306,35,306,86);
            p.AddBezier(306,86,319,86,339,87,346,82);
            p.AddLine(346,82,346,98);
            p.AddLine(346,98,291,98);
            p.AddBezier(291,98,295,88,295,10,291,1);
            p.CloseFigure();
            // R with diagonal counter
            p.StartFigure();
            p.AddLine(353,1,392,1);
            p.AddBezier(392,1,409,1,412,13,401,27);
            p.AddLine(401,27,386,47);
            p.AddBezier(386,47,394,62,403,89,413,98);
            p.AddLine(413,98,390,98);
            p.AddBezier(390,98,392,92,381,69,377,58);
            p.AddLine(377,58,368,69);
            p.AddBezier(368,69,368,78,367,92,370,98);
            p.AddLine(370,98,353,98);
            p.AddBezier(353,98,357,89,357,11,353,1);
            p.CloseFigure();
            p.StartFigure();
            p.AddLine(368,13,389,13);
            p.AddBezier(389,13,396,13,391,19,388,23);
            p.AddLine(388,23,368,48);
            p.CloseFigure();
            // O
            p.AddEllipse(414,0,80,99);
            p.AddEllipse(427,12,54,75);
            return p;
        }
        static void Carve(Graphics g,GraphicsPath path) {
            // The lower edge is in shadow. An opposite pair of fine displaced
            // contours inside the face catches the moonlight like a cut bevel.
            RectangleF r=path.GetBounds();
            for(int i=13;i>=5;i-=2) Stroke(g,path,A(11,0x436ffc),i);
            Stroke(g,path,A(130,0x0b091c),5);
            Stroke(g,path,C(0x4c487f),2);
            using(Brush b=Metal(new RectangleF(r.X,r.Y-2,r.Width,r.Height+5),
                C(0xffffff),C(0xf5f8ff),C(0xcbebff),C(0x9ba9ee),C(0x8080cb),
                C(0x7277cd),C(0x97a7ff),C(0x6953ae))) g.FillPath(b,path);
            GraphicsState s=g.Save();
            g.SetClip(path,CombineMode.Intersect);
            Random rng=new Random(1997);
            for(int i=0;i<r.Width;i++) {
                float x=r.X+rng.Next(-70,(int)r.Width), y=r.Y+rng.Next(-5,(int)r.Height+20);
                Line(g,A(rng.Next(12,71),i%3==0?0x372369:0xffffff),i%5==0?1.22f:0.58f,
                     x,y,x+rng.Next(20,80),y-rng.Next(-4,32));
            }
            g.TranslateTransform(1f,1f);
            Stroke(g,path,A(160,0xf4ffff),1.9f);
            g.TranslateTransform(-2f,-2f);
            Stroke(g,path,A(145,0x43377d),1.7f);
            g.Restore(s);
            Stroke(g,path,A(185,0xcddeff),0.72f);
        }
        static void FullWidth(GraphicsPath p,float x,float y,float width,float height) {
            RectangleF r=p.GetBounds();
            float sx=width/r.Width,sy=height/r.Height;
            using(Matrix m=new Matrix(sx,0,0,sy,x-r.X*sx,y-r.Y*sy)) p.Transform(m);
        }
        public static void Title(Graphics g) {
            const int center=552;
            using(GraphicsPath name=new GraphicsPath())
            using(FontFamily font=new FontFamily("Times New Roman")) {
                name.AddString("O P E N M K Z E R O",font,(int)FontStyle.Regular,40,
                               PointF.Empty,StringFormat.GenericTypographic);
                FullWidth(name,center-150,29,300,24);
                for(int i=15;i>=2;i--) Stroke(g,name,A(140/(i+1),0x3b76f7),i);
                Stroke(g,name,A(86,0xbbe8ff),1.5f);
                g.FillPath(Brushes.White,name);
                Stroke(g,name,A(172,0xffffff),0.31f);
            }
            for(int side=-1;side<=1;side+=2) {
                int x=center+side*168,y=41;
                Glow(g,A(158,0x487bff),x,y,14,12);
                Poly(g,C(0xe1f6ff),x-5,y,x,y-4,x+5,y,x,y+4);
                Poly(g,C(0xa9c5ff),x+side*8,y-1,x+side*77,y,x+side*8,y+1);
            }
            for(int i=8;i>0;i--)
                Line(g,A(i==1?230:20,i==1?0xe7fcff:0x438aff),i,332,63,772,63);
            GraphicsState state=g.Save();
            g.TranslateTransform(center-228,75);
            g.ScaleTransform(456f/494,0.92f);
            using(GraphicsPath p=Wordmark()) Carve(g,p);
            g.Restore(state);
        }
        // A horned ice guardian coiled into the Z, on a black enamel coin.
        static GraphicsPath Guardian() {
            GraphicsPath p=new GraphicsPath(FillMode.Alternate);
            p.AddBezier(-22,-15,-17,-17,-27,-25,-19,-29);
            p.AddBezier(-19,-29,-15,-30,-14,-25,-7,-26);
            p.AddBezier(-7,-26,-12,-30,-13,-34,-13,-36);
            p.AddBezier(-13,-36,-5,-29,1,-33,8,-24);
            p.AddLine(8,-24,15,-25);
            p.AddLine(15,-25,13,-21);
            p.AddLine(13,-21,26,-15);
            p.AddBezier(26,-15,34,-16,29,-9,25,-5);
            p.AddLine(25,-5,21,-10);
            p.AddLine(21,-10,20,-6);
            p.AddBezier(20,-6,10,-20,1,-15,9,-10);
            p.AddLine(9,-10,20,-3);
            p.AddBezier(20,-3,13,1,4,-8,0,0);
            p.AddLine(0,0,-15,17);
            p.AddBezier(-15,17,0,13,23,29,31,5);
            p.AddBezier(31,5,29,29,15,34,0,31);
            p.AddBezier(0,31,-9,30,-16,24,-26,27);
            p.AddLine(-26,27,-8,1);
            p.AddLine(-8,1,-16,4);
            p.AddBezier(-16,4,-15,-3,-10,-6,-7,-13);
            p.AddBezier(-7,-13,-17,-9,-25,-9,-31,-6);
            p.AddLine(-31,-6,-22,-15);
            p.CloseFigure();
            p.StartFigure();
            p.AddLine(-3,-24,9,-20);
            p.AddBezier(9,-20,6,-15,2,-19,-3,-24);
            p.CloseFigure();
            return p;
        }
        public static void Seal(Graphics g,float x,float y,float radius,bool small) {
            GraphicsState saved=g.Save();
            g.TranslateTransform(x,y);
            g.ScaleTransform(radius/50,radius/50);
            Disc(g,C(0x05081c),0,0,50);
            using(Brush b=Metal(new RectangleF(-51,-51,102,102),C(0xf7ffff),C(0x84baec),
                      C(0x3b4b80),C(0x707bbe),C(0xc3deff)))
            using(Pen p=new Pen(b,small?6:3.6f)) g.DrawEllipse(p,-47,-47,94,94);
            using(Brush b=Metal(new RectangleF(-45,-45,90,90),C(0x1f3676),C(0x050720),C(0x242e70)))
                g.FillEllipse(b,-42,-42,84,84);
            if(!small) {
                using(Pen p=new Pen(C(0x899cd8),1.1f)) g.DrawEllipse(p,-41,-41,82,82);
                for(int i=0;i<2;i++) {
                    Poly(g,C(0xbbd5ff),39,0,36,4,33,0,36,-4);
                    g.RotateTransform(180);
                }
            }
            using(GraphicsPath p=Guardian()) {
                if(small) {
                    Stroke(g,p,A(168,0xa4dcff),3);
                    using(Brush b=Metal(new RectangleF(-40,-38,80,76),C(0xffffff),C(0x85cdff),C(0x747fea)))
                        g.FillPath(b,p);
                } else Carve(g,p);
            }
            g.Restore(saved);
        }
    }
}
