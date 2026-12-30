// A fixed design canvas keeps the engraved type, ornaments and hit boxes aligned
// on fractional DPI scales. Only the title illustration is animated.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.Globalization;
using System.IO;
using System.Linq;

namespace OpenMKZero {
    sealed partial class Launcher {
        static Color A(int a,int rgb) { return Ice.A(a,rgb); }
        readonly Color bg=C(0x03040a), white=C(0xf8f8ff), pearl=C(0xd8deed), frost=C(0xa8dfff),
            muted=C(0xafbbd1), gold=C(0xf2d296), silver=C(0x9aacca), off=C(0x838ea3);
        const string Roman="Palatino Linotype", Body="Cambria";

        Font Face(float size,bool bold,string family) {
            string id=family+size.ToString(CultureInfo.InvariantCulture)+(bold?"+":"-");
            if(!fonts.ContainsKey(id))
                fonts[id]=new Font(family,size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);
            return fonts[id];
        }
        void TextAt(Graphics g,string s,float size,Color ink,int x,int y,int w,int h,
                    bool bold=false,int align=0,string family=Body) {
            using(Brush brush=new SolidBrush(ink))
            using(StringFormat sf=new StringFormat(StringFormatFlags.NoWrap)) {
                sf.Alignment=(StringAlignment)align;
                sf.LineAlignment=StringAlignment.Center;
                sf.Trimming=StringTrimming.EllipsisCharacter;
                Font font=Face(family==Body?size+1:size,bold,family);
                g.DrawString(s,font,Brushes.Black,new RectangleF(x-2,y+1.4f,w+4,h),sf);
                g.DrawString(s,font,brush,new RectangleF(x-2,y,w+4,h),sf);
            }
        }
        void Caps(Graphics g,string s,float size,Color ink,int x,int y,int w,int h,int align=0) {
            TextAt(g,s.ToUpperInvariant(),size,ink,x,y,w,h,true,align,Roman);
        }
        void Add(string key,Rectangle r,bool allowed=true) {
            if(allowed && !busy) hits.Add(new Hit(key,r));
        }
        bool Hot(string key) { return !busy && (hover==key || (keyboard && focus==key)); }

        // Four facets catch different amounts of light. Empty sockets remain dark.
        static void Crystal(Graphics g,float x,float y,float r,bool lit,bool warm=false) {
            Color baseInk=warm?C(0xc58a3a):C(0x4c80db);
            if(lit) Ice.Glow(g,Color.FromArgb(108,baseInk),x,y,r*2.2f,r*2.2f);
            float outer=r+1.6f;
            Ice.Poly(g,C(0x00020e),x-outer,y,x,y-outer,x+outer,y,x,y+outer);
            Ice.Poly(g,lit?C(0xf6fbff):C(0x969cb0),x-r,y,x,y-r,x+r,y,x,y+r);
            r-=1;
            Ice.Poly(g,lit?baseInk:C(0x0a0e1d),x-r,y,x,y-r,x+r,y,x,y+r);
            Ice.Poly(g,lit?whiteIce:C(0x384251),x-r,y,x,y-r,x,y);
            Ice.Poly(g,lit?(warm?C(0xffdb76):C(0x97d6ff)):C(0x242e44),x+r,y,x,y-r,x,y);
            Ice.Poly(g,lit?(warm?C(0x71512c):C(0x2356a2)):C(0x151b29),x-r,y,x,y+r,x,y);
            if(lit) Ice.Disc(g,Color.White,x,y,r*0.28f);
        }
        static readonly Color whiteIce=C(0xe2fbff);
        static void Rule(Graphics g,int x,int y,int w) {
            Ice.Line(g,A(215,0x010208),1,x,y,w+x,y);
            Ice.Line(g,A(100,0x8291a6),1,x,y+1,x+w,y+1);
        }
        static void Corner(Graphics g,int x,int y,int sx,int sy) {
            GraphicsState state=g.Save();
            g.TranslateTransform(x,y);
            g.ScaleTransform(sx,sy);
            // Return motif cut into the temple lintel.
            Point[] fret={new Point(46,1),new Point(14,1),new Point(14,14),
                          new Point(1,14),new Point(1,1),new Point(10,1),
                          new Point(10,10),new Point(5,10),new Point(5,5)};
            using(Pen outline=new Pen(A(204,0x04040b),3))
            using(Pen light=new Pen(C(0xc2b290),1.35f)) {
                g.DrawLines(outline,fret);
                g.DrawLines(light,fret);
            }
            Ice.Line(g,C(0xaa9673),1.4f,1,14,1,35);
            Ice.Line(g,A(165,0xa29581),1,18,5,36,5);
            Ice.Line(g,A(165,0xa29581),1,5,18,5,28);
            g.Restore(state);
        }
        static void Shrine(Graphics g,int x,int y,int w,int h) {
            // Light passes through the inner field so the stone grain continues.
            Rectangle frame=new Rectangle(x,y,w,h);
            using(Brush b=Ice.Metal(frame,A(138,0x202538),A(110,0x080d1b),A(98,0x060916),A(134,0x070815)))
                g.FillRectangle(b,frame);
            using(Pen p=new Pen(A(200,0x030305),3)) g.DrawRectangle(p,frame);
            using(Pen p=new Pen(A(164,0x8a836e))) g.DrawRectangle(p,frame);
            using(Pen p=new Pen(A(70,0x898a96))) g.DrawRectangle(p,x+4,y+4,w-8,h-8);
            Corner(g,x-1,y-1,1,1);
            Corner(g,x+w+1,y-1,-1,1);
            Corner(g,x-1,y+h+1,1,-1);
            Corner(g,x+w+1,y+h+1,-1,-1);
        }
        static Point[] Cut(int x,int y,int w,int h,int n) {
            return new Point[] {
                new Point(x+n,y),new Point(x+w-n,y),new Point(x+w,y+n),new Point(x+w,y+h-n),
                new Point(x+w-n,y+h),new Point(x+n,y+h),new Point(x,y+h-n),new Point(x,y+n)
            };
        }
        static void Rime(Graphics g,Rectangle r) {
            // Split veins and frost grow inward from the two ends of a frozen slab.
            Random rng=new Random(r.Width);
            for(int side=-1;side<=1;side+=2) {
                GraphicsState s=g.Save();
                g.TranslateTransform(side>0?r.Left:r.Right,r.Top);
                g.ScaleTransform(side,1);
                int span=Math.Min(r.Width/3,83);
                float fall=r.Height*(r.Width<200?0.44f:0.76f);
                for(int i=0;i<25;i++) {
                    float x=rng.Next(12,span), y=rng.Next(3,8);
                    float reach=(1-x/span)*fall;
                    float dx=rng.Next(-5,16),dy=(float)(reach*rng.NextDouble());
                    Ice.Poly(g,A(rng.Next(12,59),0xa5efff),x,y,x+rng.Next(2,10),y,x+dx,y+dy);
                    Ice.Line(g,A(rng.Next(33,108),0xbfeeff),0.75f,x,y,x+dx,y+dy);
                    if(i%2==0) Ice.Line(g,A(71,0xc3f7ff),0.75f,x+dx,y+dy,x+dx+9,y+dy+4);
                }
                float rim=1;
                for(int x=11;x<span;x++) {
                    float taper=(float)(1-(x-11)/(double)(span-11));
                    rim=Math.Max(0,Math.Min(5,rim+(float)rng.NextDouble()*3-1.5f));
                    float y=1.6f-rim*taper;
                    Ice.Line(g,A(142,0xabcffa),1.3f,x,y,x,3+rim*taper);
                    Ice.Line(g,A(216,0xf5ffff),1.2f,x,y,x,y+1.1f);
                    if(rng.Next(19)==0) {
                        float h=4+taper*rng.Next(4,16);
                        Ice.Poly(g,A(159,0xa2d3ff),x-2,1,x+2,1,x+1,h);
                        Ice.Line(g,A(200,0xddefff),0.75f,x-1,1,x+1,h);
                    }
                }
                g.Restore(s);
            }
        }
        static void Slab(Graphics g,Rectangle r,bool lit,bool over,bool major,bool sunken) {
            int x=r.X+1,y=r.Y+1,w=r.Width-2,h=r.Height-2,n=major?9:5;
            Point[] edge=Cut(x,y,w,h,n);
            Color cold=lit?C(0x9dc4ff):C(0x717c92);
            Color gleam=over?C(0xfcefc2):cold;
            using(Brush b=Ice.Metal(r,
                lit?A(244,major?0x7eb5e9:0x445f93):A(153,0x363a4b),
                lit?A(228,major?0x345499:0x203758):A(159,0x191e2b),
                lit?A(226,major?0x192b6a:0x111e3c):A(167,0x10121d),
                lit?A(222,major?0x5273c6:0x263971):A(134,0x272b3a)))
                g.FillPolygon(b,edge);
            if(over || sunken) {
                using(Brush b=new SolidBrush(sunken?A(90,0x03060f):A(34,0xaecafa))) g.FillPolygon(b,edge);
            }
            using(Pen p=new Pen(C(0x03040a),3)) g.DrawPolygon(p,edge);
            using(Pen p=new Pen(gleam,major?1.6f:1f)) g.DrawPolygon(p,edge);
            Ice.Line(g,lit?A(207,0xe4feff):A(119,0xb5b6c0),1,x+n,y+1,x+w-n,y+1);
            Ice.Line(g,A(148,0x02041a),1,x+n,y+h-1,x+w-n,y+h-1);
            if(major || lit && h>38) {
                using(Pen p=new Pen(A(141,0x7ca1d1))) g.DrawPolygon(p,Cut(x+3,y+3,w-6,h-6,n-2));
            }
        }
        void Button(Graphics g,string key,string label,int x,int y,int w,int h,
                    bool active=false,bool allowed=true,bool major=false) {
            Rectangle r=new Rectangle(x,y,w,h);
            Add(key,r,allowed);
            bool over=allowed && Hot(key),down=pressed==key && over;
            Slab(g,r,(major || active) && allowed,over,major && allowed,down);
            int dy=down?1:0;
            Color ink=!allowed?off:over?gold:major || active?white:pearl;
            if(major) {
                if(allowed) Rime(g,r);
                if(key=="play" && allowed) {
                    Crystal(g,x+26,y+h/2+1,6,true);
                    Crystal(g,x+w-26,y+h/2+1,6,true);
                }
                float size=key=="play"?(label.Length>13?17:22):17;
                Caps(g,label,size,ink,x,y+dy,w,h,1);
            } else {
                TextAt(g,label,15,ink,x,y+dy,w,h,true,1,Roman);
            }
        }
        void Options(Graphics g,int x,int y,int w,string[] keys,string[] names,string active) {
            const int height=36;
            Ice.Box(g,A(95,0x020309),x,y,w,height);
            Rule(g,x,y,w);
            Rule(g,x,y+height-1,w);
            for(int i=0;i<keys.Length;i++) {
                int left=x+i*w/keys.Length,right=x+(i+1)*w/keys.Length;
                if(i>0) Ice.Line(g,A(106,0x76839b),1,left,y+8,left,y+height-8);
                Rectangle r=new Rectangle(left,y,right-left,height);
                string key=keys[i];
                bool selected=key==active;
                Add(key,r);
                if(selected) Slab(g,r,true,Hot(key),false,pressed==key);
                else if(Hot(key)) Ice.Box(g,A(35,0xbbccff),r.X,y+1,r.Width,height-2);
                Color ink=Hot(key)?gold:selected?white:muted;
                TextAt(g,names[i],16,ink,left,y+(pressed==key?1:0),right-left,height,true,1,Roman);
            }
        }
        void Toggle(Graphics g,string key,string label,int x,int y,bool on,bool allowed=true,int w=151) {
            Add(key,new Rectangle(x-3,y-5,w+6,34),allowed);
            bool over=allowed && Hot(key);
            Crystal(g,x+11,y+12,11,on && allowed,over);
            TextAt(g,label,16,!allowed?off:over?gold:on?white:muted,x+32,y-3,w-30,30,true,0,Roman);
        }
        void Tab(Graphics g,int index,string text,int center,int width,int radius) {
            string k="tab."+index;
            Rectangle r=new Rectangle(center-width/2,207,width,45);
            Add(k,r);
            bool active=page==index || (page==3 && index==0);
            if(active) {
                Ice.Glow(g,A(136,0x2a54a7),center,229,radius+24,26);
                for(int side=-1;side<=1;side+=2) {
                    int x=center+side*radius;
                    Ice.Glow(g,A(160,0x578aff),x,229,26,25);
                    Ice.Seal(g,x,229,12,true);
                }
            }
            Caps(g,text,21,Hot(k)?gold:active?white:muted,r.X,208,width,44,1);
        }
        // Relief icons tell the editions apart even when none is installed: ice for the port, a disc and
        // a cartridge for the two recompiles. The cutouts stay clear at the minimum window size.
        void Medium(Graphics g,int cx,int cy,string edition,bool selected) {
            GraphicsState state=g.Save();
            g.TranslateTransform(cx,cy);
            Color bright=selected?C(0xf5fbff):C(0xbcc2d2),shadow=C(0x10172c);
            if(edition=="port") {
                for(int coat=0;coat<2;coat++) {
                    Color ink=coat==0?shadow:bright;
                    float more=coat==0?2.6f:0;
                    for(int i=0;i<6;i++) {
                        Ice.Line(g,ink,2.2f+more,0,0,0,-19);
                        for(int side=-1;side<=1;side+=2) {
                            Ice.Line(g,ink,1.7f+more,0,-13,side*5.2f,-18);
                            Ice.Line(g,ink,1.5f+more,0,-7.5f,side*4,-11.5f);
                        }
                        g.RotateTransform(60);
                    }
                }
                Ice.Disc(g,shadow,0,0,3.4f);
                Ice.Disc(g,selected?frost:bright,0,0,2.1f);
            } else if(edition=="psx") {
                Ice.Disc(g,shadow,0,1,21);
                for(int i=0;i<24;i++) {
                    double t=Math.Pow(Math.Cos((i+4)*Math.PI/12),4);
                    int opacity=(int)(65+185*t);
                    using(Brush brush=new SolidBrush(Color.FromArgb(opacity,bright)))
                        g.FillPie(brush,-19,-19,38,38,i*15,15.75f);
                }
                using(Pen p=new Pen(bright)) {
                    g.DrawEllipse(p,-19,-19,38,38);
                    g.DrawArc(p,-16,-16,32,32,198,48);
                    g.DrawArc(p,-16,-16,32,32,18,48);
                    g.DrawEllipse(p,-7,-7,14,14);
                }
                Ice.Disc(g,shadow,0,0,6);
                Ice.Disc(g,bright,0,0,4.5f);
                Ice.Disc(g,shadow,0,0,2.9f);
            } else {
                Point[] shape={new Point(-21,14),new Point(-21,-9),new Point(-16,-15),
                              new Point(16,-15),new Point(21,-9),new Point(21,14)};
                using(Brush b=Ice.Metal(new RectangleF(-21,-16,42,32),bright,silver,C(0x414e76),silver))
                    g.FillPolygon(b,shape);
                using(Pen p=new Pen(bright)) g.DrawPolygon(p,shape);
                Ice.Box(g,shadow,-13,-12,26,19);
                Ice.Seal(g,0,-2.5f,8,true);
                for(int i=-1;i<=1;i+=2) {
                    Ice.Line(g,shadow,1.6f,16*i,-8,16*i,12);
                    Ice.Disc(g,shadow,18.5f*i,7,1.3f);
                }
                Ice.Box(g,shadow,-12,10,24,4);
            }
            g.Restore(state);
        }
        void Platform(Graphics g,string key,string caption,string model,int y) {
            bool selected=cfg.edition==key;
            Rectangle r=new Rectangle(58,y,297,59);
            Add(key,r);
            Slab(g,r,selected,Hot(key),false,pressed==key);
            Medium(g,92,y+29,key,selected);
            TextAt(g,caption,19,Hot(key)?gold:selected?white:pearl,127,y+3,207,28,true,0,Roman);
            string state=lib.State(key);
            string label=state=="ready"?"Ready":state=="installed"?"Build":state=="invalid"?"Check image":"Add image";
            TextAt(g,model,13,selected?pearl:muted,127,y+28,130,25);
            Color ink=state=="ready"?frost:state=="installed"||state=="invalid"?gold:pearl;
            TextAt(g,label,14,ink,240,y+28,98,25,true,2,Roman);
            if(state=="ready") Crystal(g,284,y+40,4.5f,true);
        }
        void PlayPage(Graphics g) {
            Shrine(g,38,277,337,396);
            Caps(g,"Game edition",20,gold,54,291,305,37,1);
            Platform(g,"port","Native port","PlayStation disc",332);
            Platform(g,"psx","PS1 recompile","Same disc",396);
            Platform(g,"n64","N64 recompile","US cartridge",460);
            Button(g,"browse","Select image",58,529,144,35);
            Button(g,"rebuild",Selected=="installed"?"Build":"Rebuild",211,529,144,35,false,lib.Has(cfg.edition));
            TextAt(g,Cart?"Drop a Z64, V64, N64 or ZIP here.":"Drop a BIN, CUE or ZIP here.",14,pearl,58,566,297,27,false,1);
            string call=Selected=="ready"?(Cart?"Play preview":"Play game"):Selected=="installed"?"Build player":"Choose game image";
            Button(g,"play",call,58,598,297,55,false,!String.IsNullOrEmpty(lib.work),true);

            Shrine(g,393,277,673,396);
            Button(g,"keyboard","Keyboard",764,293,141,34);
            if(Cart) {
                Caps(g,"Nintendo 64",20,gold,419,291,305,37);
                Caps(g,"Stereo audio",14,frost,911,291,129,37,2);
                Rule(g,419,338,620);
                TextAt(g,"Cartridge playback",21,white,419,351,620,36,true,0,Roman);
                TextAt(g,"The player mixes sound directly from your cartridge. No packs needed.",15,pearl,419,393,622,28);
                int[] keys=LayoutKeys;
                TextAt(g,"The opening starts quietly. Press "+Legend(keys[4])+" at the title to begin.",15,pearl,419,424,622,28);
                TextAt(g,"Hold Tab to speed up and mute. Release it to hear the game again.",15,pearl,419,455,622,28);
                Rule(g,419,506,620);
                Caps(g,"Keyboard controls",17,gold,419,516,320,32);
                TextAt(g,"Start   "+Legend(keys[4])+"       A / B   "+Legend(keys[7])+" / "+Legend(keys[8])+"       Z trigger   "+Legend(keys[9]),15,pearl,419,552,622,27);
                TextAt(g,"Choose Keyboard above to set the D-pad, C buttons and other keys.",15,pearl,419,585,622,27);
                TextAt(g,"Connect a controller before launch to use both sticks.",14,muted,419,624,622,26);
                return;
            }
            Caps(g,"Picture & controls",20,gold,419,291,388,37);
            Button(g,"4K","4K preset",918,293,122,34,cfg.scale==9 && cfg.wide && cfg.fullscreen && cfg.edges &&
                   cfg.driver=="direct3d12" && !cfg.linear && !cfg.dither);
            // The port has two rows of its own, so its rows stand closer.
            int y=Port?337:341,step=Port?44:52;
            Row(g,"Graphics API",y,Drivers,new[]{"Auto","Direct3D 12","Vulkan"},cfg.driver);
            y+=step;
            Row(g,"Aspect ratio",y,new[]{"classic","wide"},new[]{"Original   4:3","Widescreen   16:9"},cfg.wide?"wide":"classic");
            y+=step;
            int h=240*cfg.scale,w=cfg.wide?(h*16+4)/9:320*cfg.scale;
            Row(g,"Internal scale",y,Sizes.Select(s=>"scale."+s).ToArray(),Sizes.Select(s=>s+"×").ToArray(),"scale."+cfg.scale,w+" × "+h);
            y+=step;
            Row(g,"Texture filter",y,new[]{"sharp","smooth"},new[]{"Nearest","Linear"},cfg.linear?"smooth":"sharp");
            y+=step;
            if(Port) {
                Row(g,"Motion",y,Pictures.Select(s=>"pictures."+s).ToArray(),new[]{"Screen rate","60 fps","30 fps","As on PS1"},"pictures."+cfg.pictures);
                y+=step;
                Row(g,"Turning",y,Turning.Select(s=>"turning."+s).ToArray(),new[]{"Turn button only","Auto turn"},"turning."+cfg.turning);
            } else Row(g,"Color",y,new[]{"true","dither"},new[]{"24-bit true color","Original dithering"},cfg.dither?"dither":"true");
            Rule(g,419,606,621);
            Toggle(g,"fullscreen","Fullscreen",419,626,cfg.fullscreen);
            Toggle(g,"edges","Edge refinement",593,626,cfg.edges,true,185);
            if(Port) Toggle(g,"films","Skip films",812,626,cfg.skip_films);
            else Toggle(g,"native",cfg.native?"Native pad   /   No card":"Native pad",812,626,cfg.native,true,228);
        }
        void Row(Graphics g,string name,int y,string[] keys,string[] names,string active,string note="") {
            bool alone=note.Length==0;
            TextAt(g,name,17,pearl,419,alone?y:y-7,153,alone?36:26,true,0,Roman);
            if(!alone) TextAt(g,note,14,frost,419,y+15,153,23);
            Options(g,581,y,459,keys,names,active);
        }
        void PackMark(Graphics g,int index,int x,int y) {
            GraphicsState state=g.Save();
            g.TranslateTransform(x,y);
            Ice.Disc(g,C(0x050917),0,0,30);
            using(Pen p=new Pen(C(0x988973),1.3f)) g.DrawEllipse(p,-30,-30,60,60);
            using(Pen p=new Pen(C(0x575d7b))) g.DrawEllipse(p,-26,-26,52,52);
            Ice.Glow(g,A(138,0x4366ae),0,0,26,26);
            if(index==0) {
                for(int j=2;j>=0;j--) {
                    int v=j*7-7;
                    Ice.Poly(g,shadowInk,-18,v,0,v-9,18,v,0,v+9);
                    Ice.Poly(g,j==0?frost:silver,-17,v,0,v-8,17,v,0,v+8);
                    Ice.Poly(g,C(0x1f3765),-14,v,0,v-6,14,v,0,v+6);
                }
            } else if(index==1) {
                Ice.Disc(g,silver,0,0,18);
                for(int j=0;j<5;j++) {
                    Ice.Disc(g,shadowInk,0,10.5f,4.6f);
                    g.RotateTransform(72);
                }
                Ice.Disc(g,white,0,0,4);
                Ice.Disc(g,shadowInk,0,0,2.2f);
            } else {
                int[] bars={4,8,13,5,18,11,7,12,3};
                for(int j=0;j<bars.Length;j++) {
                    int u=(j-4)*4;
                    Ice.Poly(g,silver,u-1.6f,0,u,-bars[j],u+1.6f,0,u,bars[j]);
                    Ice.Poly(g,whiteIce,u-1.6f,0,u,-bars[j],u,bars[j]);
                }
            }
            g.Restore(state);
        }
        static readonly Color shadowInk=C(0x060b1d);
        void PacksPage(Graphics g) {
            Caps(g,"Local enhancements",20,gold,52,275,410,36);
            string source=!lib.Has("psx")?"Add a PlayStation disc to build packs.":!lib.Has("n64")?
                "Add a cartridge to compare poses and effects.":"PlayStation player   /   Texture and sound source";
            TextAt(g,source,14,pearl,52,309,438,26);
            Options(g,506,286,343,new[]{"source.auto","source.psx"},new[]{"Best match","Disc only"},"source."+cfg.source);
            Button(g,"pack.all","Build all",869,282,188,44,false,lib.Has("psx"),true);
            string[] labels={"Fighters & scenery","Cinematics","Voices & effects"};
            string[] detail={"Up to 4× with protected silhouettes and palette matching.",
                "3× reconstruction during playback, with scene-cut detection.",
                "4× oversampling for one-shots. Loops and music stay original."};
            string[] units={lib.paired?"keys   ·   Disc + cart":"keys   ·   Disc only","movie profiles",
                lib.cart_sounds>0?"cues   ·   "+lib.cart_sounds+" from cart":"cues   ·   Disc only"};
            Shrine(g,38,347,1028,301);
            for(int i=0;i<3;i++) {
                string k=Kinds[i]; int y=348+i*99,count=lib.Count(k);
                if(i>0) Rule(g,65,y,972);
                PackMark(g,i,100,y+50);
                Caps(g,labels[i],18,white,153,y+16,411,34);
                TextAt(g,detail[i],14,pearl,153,y+49,444,30);
                if(count>0) {
                    TextAt(g,count.ToString("N0",CultureInfo.InvariantCulture),20,frost,615,y+15,164,36,true,0,Roman);
                    TextAt(g,units[i],14,muted,615,y+49,175,28);
                } else TextAt(g,count<0?"Needs repair":"Not built",16,count<0?gold:muted,615,y+33,156,34,true,0,Roman);
                Button(g,"pack."+k,count>0?"Rebuild":"Build",798,y+30,120,40,false,lib.Has("psx"));
                Toggle(g,k,cfg.Enabled(k)?"On":"Off",954,y+38,cfg.Enabled(k),count>0 && lib.Has("psx"),84);
            }
            TextAt(g,"Build all reuses verified packs. Rebuild one pack to replace it. Changes apply on the next launch.",14,muted,50,653,1004,30,false,1);
        }
        void LabPage(Graphics g) {
            Caps(g,"Replay checks",20,gold,52,275,380,36);
            bool ps1=lib.psx=="ready";
            string guide=lib.comparison?"Compare opens your local picture and sound samples. Checks leave your memory card untouched.":
                !ps1?"To compare the packs, build the PS1 recompile from your disc on the Play page.":
                !Packed?"Choose Build all under Enhancements, then run All three packs here.":
                "Run All three packs to build a private comparison. Checks leave your memory card untouched.";
            TextAt(g,guide,14,pearl,52,309,682,26);
            Button(g,"compare","Compare",745,284,141,40,false,lib.comparison,true);
            Button(g,"checks","Open reports",897,284,158,40);
            string[] items={"Native port","GPU readback","PS1 recompile","All three packs",
                "N64 recompile","Test MCP","Port beside recompile","MCP configuration"};
            string[] hints={"Every level in step with the original","Compare the 4× Temple frame",
                "Compare standard and native input","Test widescreen, film and audio",
                "Check title, Temple and movement","Check stdio and available players",
                "Compare a walk after every turn","Save a local client configuration"};
            string[] keys={"port.check","gpu","verify","hd","verify64","mcp","port.beside","config"};
            bool[] enabled={lib.native=="ready",ps1,ps1,ps1 && Packed,lib.n64=="ready",true,lib.native=="ready" && ps1,true};
            Shrine(g,38,347,505,301);
            Shrine(g,561,347,505,301);
            for(int i=0;i<items.Length;i++) {
                int x=38+(i%2)*523,y=349+(i/2)*74;
                if(i>1) Rule(g,x+25,y,455);
                Caps(g,items[i],17,enabled[i]?white:muted,x+27,y+7,318,32);
                TextAt(g,hints[i],14,enabled[i]?pearl:muted,x+27,y+37,318,28);
                Button(g,keys[i],keys[i]=="config"?"Save config":"Run",x+351,y+18,129,39,false,enabled[i]);
            }
            TextAt(g,"GPU checks use the selected API. Auto uses Direct3D 12. The MCP runs locally without a network listener.",14,muted,50,653,1004,30,false,1);
        }

        void PaintSky(Graphics g,float zoom) {
            g.SmoothingMode=SmoothingMode.AntiAlias;
            temple.Paint(g,zoom,cfg.snowfall?sky.Elapsed.TotalSeconds:-1);
        }
        void PaintAll(Graphics g,float zoom) {
            hits.Clear();
            PaintSky(g,zoom);
            g.TextRenderingHint=TextRenderingHint.AntiAlias;
            // Don't show "Add image" before the first library check has returned.
            if(String.IsNullOrEmpty(lib.work) && !failed) {
                Ice.Glow(g,A(116,0x345cb4),W/2,392,175,164);
                Ice.Seal(g,W/2,392,78,false);
                Caps(g,"Checking local files",22,white,0,500,W,46,1);
                Rule(g,381,571,342);
                int active=Math.Abs((int)((elapsed.ElapsedMilliseconds/150)%12)-6);
                for(int i=0;i<7;i++) Crystal(g,W/2+32*(i-3),572,i==active?8:5,i==active);
                return;
            }
            TextAt(g,String.IsNullOrEmpty(lib.version)?"OpenMKZero":BuildLabel,14,muted,68,207,166,45);
            Tab(g,0,"Play",290,160,55);
            Tab(g,1,"Enhancements",535,294,127);
            Tab(g,2,"Test lab",792,184,77);
            Crystal(g,379,229,4.5f,true,true);
            Crystal(g,691,229,4.5f,true,true);
            Toggle(g,"snow","Snowfall",939,217,cfg.snowfall,true,114);
            if(page==0) PlayPage(g);
            else if(page==1) PacksPage(g);
            else if(page==3) KeyboardPage(g);
            else LabPage(g);
            Crystal(g,38,713,5.5f,true,failed);
            string line=busy?action+"   /   "+elapsed.Elapsed.ToString(@"mm\:ss")+"     "+progress:
                            message.Length==0?Description():message;
            TextAt(g,line,14,failed?gold:busy?frost:pearl,55,695,busy?1003:690,34);
            if(!busy) {
                if(!String.IsNullOrEmpty(lib.work)) {
                    if(File.Exists(LogPath)) Button(g,"log","Last log",762,698,88,30);
                    Button(g,"open","Work folder",859,698,120,30);
                }
                Button(g,"refresh","Refresh",988,698,85,30);
            } else Ice.Box(g,frost,((int)elapsed.ElapsedMilliseconds/4)%(W-140),690,140,2);
            if(keyboard) {
                Hit f=hits.Find(h=>h.key==focus);
                if(f!=null) {
                    using(Pen p=new Pen(gold,1.5f)) g.DrawRectangle(p,Rectangle.Inflate(f.box,1,1));
                }
            }
        }
    }
}
