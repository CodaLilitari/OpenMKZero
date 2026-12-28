// Native Windows setup and control panel. Only the two game windows require SDL3.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Web.Script.Serialization;
using System.Windows.Forms;

[assembly: AssemblyProduct("OpenMKZero")]
[assembly: AssemblyTitle("OpenMKZero Launcher")]
[assembly: AssemblyCopyright("Copyright 2026 Andrei Kiralv")]
[assembly: AssemblyVersion("0.1.0.2")]

namespace OpenMKZero {
    sealed class Library {
        public string work { get; set; }
        public string psx { get; set; }
        public string n64 { get; set; }
        public string version { get; set; }
        public bool paired { get; set; }
        public bool comparison { get; set; }
        public int cart_sounds { get; set; }
        public int textures { get; set; }
        public int movies { get; set; }
        public int sounds { get; set; }
        public int Count(string s) { return s=="textures"?textures:s=="movies"?movies:sounds; }
        public bool Has(string key) {
            string value = key=="psx" ? psx : n64;
            return value=="ready" || value=="installed";
        }
    }
    sealed class Settings {
        public string edition = "psx", driver = "auto", source = "auto";
        public int scale = 4;
        public bool wide, linear, dither, fullscreen, native, edges, textures, movies, sounds;
        public bool Enabled(string k) { return k=="textures"?textures:k=="movies"?movies:sounds; }
        public void SetEnabled(string k,bool active) {
            if(k=="textures") textures=active;
            if(k=="movies") movies=active;
            if(k=="sounds") sounds=active;
        }
    }
    sealed class Hit {
        public string key;
        public Rectangle box;
        public Hit(string k,Rectangle r) { key=k; box=r; }
    }
    sealed partial class Launcher : Form {
        const int W=1104,H=736;
        static readonly string[] Kinds = {"textures","movies","sounds"};
        static readonly int[] Sizes = {1,2,4,6,8,9};
        static readonly string[] Drivers = {"auto","direct3d12","vulkan"};
        static Color C(int rgb) { return Ice.C(rgb); }
        readonly Color bg=C(0x06111d), block=C(0x0a1b2b), edge=C(0x203a50), light=C(0xe9f5ff),
            text=C(0xaac4d6), dim=C(0x84a4b9), cyan=C(0x65eaff), good=C(0x65eaca),
            gold=C(0xffcf86), off=C(0x537186);
        readonly string root, python;
        readonly JavaScriptSerializer json = new JavaScriptSerializer();
        readonly Dictionary<string,Font> fonts=new Dictionary<string,Font>();
        readonly List<Hit> hits=new List<Hit>();
        readonly Timer timer = new Timer();
        readonly Stopwatch elapsed = new Stopwatch();
        Library lib = new Library();
        Settings cfg = new Settings();
        Bitmap banner;
        int page;
        bool busy, failed, keyboard;
        string hover="", focus="", progress="", message="", action="", pressed="";
        string FilePath { get { return Path.Combine(lib.work,"launcher","settings.json"); } }
        string LogPath { get { return Path.Combine(lib.work,"launcher","last-run.log"); } }
        bool Cart { get {return cfg.edition=="n64";} }
        string Selected {get {return Cart ? lib.n64 : lib.psx;} }
        bool Packed {get {return Kinds.All(k=>lib.Count(k)>0);} }

        public Launcher(string baseDir,string interpreter) {
            root=baseDir;
            python=interpreter;
            AutoScaleMode=AutoScaleMode.None;
            StartPosition=FormStartPosition.CenterScreen;
            Text="OpenMKZero";
            BackColor=bg;
            Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            DoubleBuffered=true;
            SetStyle(ControlStyles.ResizeRedraw | ControlStyles.AllPaintingInWmPaint |
                     ControlStyles.OptimizedDoubleBuffer,true);
            Rectangle area=Screen.PrimaryScreen.WorkingArea;
            float dpi;
            using(Graphics g=CreateGraphics()) dpi=g.DpiX/96;
            float fit=Math.Min(dpi,Math.Min((area.Width-50f)/W,(area.Height-66f)/H));
            MinimumSize=new Size(Math.Min(822,area.Width-30),Math.Min(570,area.Height-48));
            ClientSize=new Size((int)(W*fit),(int)(H*fit));
            AllowDrop=true;
            DragEnter+=delegate(object o,DragEventArgs e) {
                if(!busy && e.Data.GetDataPresent(DataFormats.FileDrop)) e.Effect=DragDropEffects.Copy;
            };
            DragDrop+=delegate(object o,DragEventArgs e) {
                string[] files=e.Data.GetData(DataFormats.FileDrop) as string[];
                if (files!=null && files.Length==1 && File.Exists(files[0])) Install(files[0]);
                else Notice("Drop one US image or archive for the selected edition.",true);
            };
            timer.Interval=150;
            timer.Tick+=delegate { if(busy) Invalidate(); };
            FormClosing+=delegate(object o,FormClosingEventArgs e) {
                if(busy && e.CloseReason==CloseReason.UserClosing) {
                    e.Cancel=true;
                    Notice("Let the current task finish or close the game first.",true);
                }
            };
            Shown+=delegate { RefreshGame(true); };
        }

        static string Quote(string s) {
            if(s.Contains("\"")) throw new ArgumentException("Unexpected double quote in path");
            int n=s.Length-s.TrimEnd('\\').Length;
            return "\""+s+new string('\\',n)+"\"";
        }
        ProcessStartInfo Tool(string args) {
            ProcessStartInfo pi=new ProcessStartInfo(python,"-X utf8 -B -u "+
                Quote(Path.Combine(root,"tools","openmkzero.py"))+" "+args);
            pi.WorkingDirectory=root;
            pi.CreateNoWindow=true;
            pi.UseShellExecute=false;
            pi.RedirectStandardOutput=pi.RedirectStandardError=true;
            pi.StandardOutputEncoding=pi.StandardErrorEncoding=Encoding.UTF8;
            return pi;
        }
        Library ReadLibrary() {
            using(Process p=Process.Start(Tool("status"))) {
                var stdout=p.StandardOutput.ReadToEndAsync();
                var stderr=p.StandardError.ReadToEndAsync();
                if(!p.WaitForExit(90000)) {
                    p.Kill();
                    throw new Exception("Timed out checking the local library.");
                }
                if(p.ExitCode!=0) throw new Exception(stderr.Result.Trim());
                return json.Deserialize<Library>(stdout.Result);
            }
        }
        void Adopt(Library next,bool initial) {
            lib=next;
            Directory.CreateDirectory(Path.GetDirectoryName(FilePath));
            if(initial && File.Exists(FilePath)) {
                try { cfg=json.Deserialize<Settings>(File.ReadAllText(FilePath)) ?? new Settings(); }
                catch(Exception) { Notice("Settings could not be read. Loaded the defaults.",true); }
            }
            if(cfg.edition!="n64") cfg.edition="psx";
            if(!Drivers.Contains(cfg.driver)) cfg.driver="auto";
            if(!Sizes.Contains(cfg.scale)) cfg.scale=4;
            if(cfg.source!="psx") cfg.source="auto";
            if(initial && !lib.Has("psx") && lib.Has("n64")) cfg.edition="n64";
            foreach(string k in Kinds) if(lib.Count(k)<=0) cfg.SetEnabled(k,false);
            Text="OpenMKZero   /   v"+lib.version;
        }
        void SaveSettings() {
            if(String.IsNullOrEmpty(lib.work)) return;
            string temp=FilePath+"."+Process.GetCurrentProcess().Id+".tmp";
            try {
                File.WriteAllText(temp,json.Serialize(cfg),new UTF8Encoding(false));
                if(File.Exists(FilePath)) File.Replace(temp,FilePath,null);
                else File.Move(temp,FilePath);
            } catch(IOException) { Notice("Could not save launcher settings.",true); }
              catch(UnauthorizedAccessException) { Notice("No write access to launcher settings.",true); }
        }
        void Notice(string msg,bool warn=false) {
            message=msg.Replace("\n"," ").Replace("\r"," ").Trim(); failed=warn; Invalidate();
        }
        void StartTask(string label) {
            busy=true; action=label; progress=message=hover=""; failed=false;
            Cursor=Cursors.Default; elapsed.Restart(); timer.Start(); Invalidate();
        }
        void FinishTask() {
            busy=false; elapsed.Stop(); timer.Stop(); Invalidate();
        }
        async void RefreshGame(bool first) {
            StartTask("Checking local files");
            try {
                Library next=await System.Threading.Tasks.Task.Run<Library>(()=>ReadLibrary());
                Adopt(next,first);
            } catch(Exception e) { Notice(e.Message,true); }
            finally { FinishTask(); }
        }
        void LineReceived(string line) {
            if(String.IsNullOrWhiteSpace(line) || line.Length>180 || line.Contains(":\\") ||
                line.Contains(":/") || line.Contains("Traceback")) return;
            if(line.StartsWith("Decoding") || line.StartsWith("Preparing") ||
               line.StartsWith("Reconstructing") || line.StartsWith("Analyzing") ||
               line.StartsWith("Building") || line.StartsWith("N64 ") || line.Contains(" OK "))
                BeginInvoke(new Action(()=>{progress=line;Invalidate();}));
        }
        int Execute(string command) {
            using(Process p=new Process())
            using(StreamWriter log=new StreamWriter(LogPath,false,new UTF8Encoding(false))) {
                p.StartInfo=Tool(command);
                DataReceivedEventHandler output=delegate(object sender,DataReceivedEventArgs e) {
                    if(e.Data==null) return;
                    lock(log) log.WriteLine(e.Data);
                    LineReceived(e.Data);
                };
                p.OutputDataReceived+=output; p.ErrorDataReceived+=output;
                p.Start(); p.BeginOutputReadLine(); p.BeginErrorReadLine();
                p.WaitForExit();
                return p.ExitCode;
            }
        }
        async void Run(string label,string command,string success) {
            if(busy || String.IsNullOrEmpty(lib.work)) return;
            SaveSettings(); StartTask(label);
            try {
                int result=await System.Threading.Tasks.Task.Run<int>(()=>Execute(command));
                Library next=await System.Threading.Tasks.Task.Run<Library>(()=>ReadLibrary());
                Adopt(next,false);
                if(result==0) Notice(success);
                else {
                    string reason=File.ReadLines(LogPath).LastOrDefault(s=>s.StartsWith("OpenMKZero: "));
                    if(reason==null || reason.Contains(":\\") || reason.Length>112) reason=label+" failed. Open the log for details.";
                    Notice(reason,true);
                }
            } catch(Exception e) { Notice(e.Message,true); }
            finally { FinishTask(); }
        }
        void Install(string path) {
            if(busy) return;
            string ext=Path.GetExtension(path).ToLowerInvariant();
            if(ext==".bin" || ext==".cue") cfg.edition="psx";
            if(ext==".z64" || ext==".v64" || ext==".n64") cfg.edition="n64";
            page=0;
            Run("Checking and building "+(Cart?"Nintendo 64":"PlayStation"),
                "setup --"+cfg.edition+" "+Quote(Path.GetFullPath(path))+" --build",
                "Verified the image and built both local players for this edition.");
        }
        void Choose() {
            using(OpenFileDialog box=new OpenFileDialog()) {
                box.Title=Cart?"Select a US Nintendo 64 cartridge":"Select a US PlayStation image";
                box.Filter=Cart?"US cartridge|*.z64;*.n64;*.v64;*.zip":"US disc|*.cue;*.bin;*.zip";
                box.Multiselect=false; box.RestoreDirectory=true;
                if(box.ShowDialog(this)==DialogResult.OK) Install(box.FileName);
            }
        }
        string PlayCommand() {
            if(Cart) return "play-n64";
            string list=String.Join(",",Kinds.Where(k=>lib.Count(k)>0 && cfg.Enabled(k)));
            string cmd="play"+(list.Length>0?" --packs "+list:"")+(cfg.fullscreen?" --fullscreen":"");
            if(cfg.edges) cmd+=" --edges";
            cmd+=" -- --renderer "+(cfg.driver=="auto"?"auto":"gpu --gpu-driver "+cfg.driver);
            cmd+=" --res-scale "+cfg.scale+(cfg.wide?" --widescreen":" --aspect 4:3");
            cmd+=" --texture-filter "+(cfg.linear?"linear":"nearest")+(cfg.dither?" --dither":" --true-color");
            if(cfg.native) cmd+=" --option pad=native --disable-device sio0";
            return cmd;
        }
        void Rebuild() {
            Run("Compiling "+(Cart?"Nintendo 64":"PlayStation"),Cart?"build-n64":"build","Local build complete.");
        }

        string ComparisonPath() {
            return Path.Combine(lib.work,"checks","enhanced","compare.html");
        }
        async void OpenComparison() {
            StartTask("Checking comparison");
            try {
                Library next=await System.Threading.Tasks.Task.Run<Library>(()=>ReadLibrary());
                Adopt(next,false);
                if(!next.comparison) {
                    Notice("Run All three packs again to update your comparison.",true);
                    return;
                }
                Process.Start(new ProcessStartInfo(ComparisonPath()){UseShellExecute=true});
            } catch(Exception e) { Notice(e.Message,true); }
            finally { FinishTask(); }
        }

        void Activate(string key) {
            if(busy || String.IsNullOrEmpty(key)) return;
            message="";failed=false;
            if(key.StartsWith("tab.")) {page=Int32.Parse(key.Substring(4)); focus=key;}
            else if(key=="psx" || key=="n64") cfg.edition=key;
            else if(key=="browse") Choose();
            else if(key=="rebuild") Rebuild();
            else if(key=="play") {
                if(Selected=="ready") Run(Cart?"Nintendo 64 preview":"Playing OpenMKZero",PlayCommand(),"Player closed.");
                else if(Selected=="installed") Rebuild();
                else Choose();
            }
            else if(key=="4K") {
                cfg.wide=true;cfg.scale=9;cfg.linear=false;cfg.dither=false;cfg.driver="direct3d12";cfg.fullscreen=true;cfg.edges=true;
                Notice("4K preset selected. Enable any built packs under Enhancements.");
            }
            else if(key=="wide") cfg.wide=true;
            else if(key=="classic") cfg.wide=false;
            else if(key=="smooth") cfg.linear=true;
            else if(key=="sharp") cfg.linear=false;
            else if(key=="dither") cfg.dither=true;
            else if(key=="true") cfg.dither=false;
            else if(key=="fullscreen") cfg.fullscreen=!cfg.fullscreen;
            else if(key=="edges") cfg.edges=!cfg.edges;
            else if(key=="native") cfg.native=!cfg.native;
            else if(key.StartsWith("scale.")) cfg.scale=Int32.Parse(key.Substring(6));
            else if(Drivers.Contains(key)) cfg.driver=key;
            else if(key.StartsWith("source.")) cfg.source=key.Substring(7);
            else if(Kinds.Contains(key)) cfg.SetEnabled(key,!cfg.Enabled(key));
            else if(key.StartsWith("pack.")) {
                string k=key.Substring(5);
                Run("Building "+(k=="all"?"all packs":k),"packs "+k+" --source "+cfg.source+
                    (k!="all" && lib.Count(k)>0?" --force":""),"Pack files verified. Use the switches to enable them.");
            }
            else if(key=="verify") Run("Replaying Temple","check","PlayStation replays passed, including native input and a fresh card.");
            else if(key=="verify64") Run("Replaying Nintendo 64","check-n64","Nintendo 64 startup, Temple and input checks passed.");
            else if(key=="gpu") Run("Comparing GPU output","check-gpu --driver "+(cfg.driver=="auto"?"direct3d12":cfg.driver),
                    "GPU readback matches the 4x Temple reference.");
            else if(key=="hd") Run("Verifying enhancements","check-packs --scale "+(cfg.scale>=9?9:cfg.scale>=6?6:4)+
                    " --driver "+(cfg.driver=="auto"?"direct3d12":cfg.driver),"Packs verified. Open Compare to see and hear the differences.");
            else if(key=="compare") OpenComparison();
            else if(key=="mcp") Run("Testing local MCP","mcp --smoke","MCP handshake and available player tools passed.");
            else if(key=="config") Run("Preparing MCP config","mcp --write-config","Saved openmkzero.mcp.json in the work folder. No global settings changed.");
            else if(key=="refresh") RefreshGame(false);
            else if(key=="open" || key=="log" || key=="checks") {
                string path=key=="log"?LogPath:key=="checks"?Path.Combine(lib.work,"checks"):lib.work;
                try {
                    if(key!="log") Directory.CreateDirectory(path);
                    Process.Start(new ProcessStartInfo(path){UseShellExecute=true});
                } catch(Exception e) { Notice(e.Message,true); }
            }
            if(!busy) SaveSettings();
            Invalidate();
        }

        Font Face(float size,bool bold) {
            string key=size+(bold?"+":"-");
            if(!fonts.ContainsKey(key))
                fonts[key]=new Font(bold?"Segoe UI Semibold":"Segoe UI",size,FontStyle.Regular,GraphicsUnit.Pixel);
            return fonts[key];
        }
        void TextAt(Graphics g,string s,float size,Color color,int x,int y,int w,int h,
                    bool bold=false,int align=0) {
            using(Brush brush=new SolidBrush(color))
            using(StringFormat sf=new StringFormat(StringFormatFlags.NoWrap)) {
                sf.Alignment=(StringAlignment)align; sf.LineAlignment=StringAlignment.Center;
                sf.Trimming=StringTrimming.EllipsisCharacter;
                g.DrawString(s,Face(size,bold),brush,new RectangleF(x-2,y,w+4,h),sf);
            }
        }
        void Box(Graphics g,Color c,Rectangle r) { Ice.Box(g,c,r.X,r.Y,r.Width,r.Height); }
        void Outline(Graphics g,Color c,Rectangle r) {
            using(Pen pen=new Pen(c)) g.DrawRectangle(pen,r.X,r.Y,r.Width-1,r.Height-1);
        }
        void Bar(Graphics g,int x,int y,int w) { Ice.Box(g,edge,x,y,w,1); }
        void Dot(Graphics g,int x,int y,Color c,int r=4) {
            using(Brush b=new SolidBrush(c)) g.FillEllipse(b,x-r,y-r,2*r,2*r);
        }
        void Add(string key,Rectangle r,bool allowed=true) {
            if(allowed && !busy) hits.Add(new Hit(key,r));
        }
        bool Hot(string key) { return !busy && hover==key; }
        void Button(Graphics g,string key,string label,int x,int y,int w,int h,
                    bool active=false,bool allowed=true,bool major=false) {
            Rectangle r=new Rectangle(x,y,w,h);
            bool over=allowed && Hot(key);
            Add(key,r,allowed);
            if(major && allowed) {
                using(Brush brush=new LinearGradientBrush(r,over?C(0xc2ffff):C(0x7ef5ff),over?C(0x6ee6ff):C(0x2fc7f0),18))
                    g.FillRectangle(brush,r);
                Ice.Poly(g,block,x+w-10,y,x+w+1,y-1,x+w+1,y+11);
                Ice.Poly(g,block,x,y+h-11,x,y+h,x+11,y+h);
                bool arrow=key=="play" && Selected=="ready";
                if(arrow) Ice.Poly(g,C(0x032039),x+59,y+h/2-8,x+59,y+h/2+8,x+71,y+h/2);
                TextAt(g,label,key=="play"?18:15,C(0x041b2c),x+(arrow?12:0),y-1,w,h,true,1);
                return;
            }
            Box(g,over?C(0x193f56):active?C(0x10374b):C(0x0a1a29),r);
            Outline(g,!allowed?edge:active?C(0x4fcfe4):over?C(0x5eb4ce):C(0x29485e),r);
            TextAt(g,label,14,!allowed?off:active?cyan:over?light:text,x,y-1,w,h,true,1);
        }
        void Options(Graphics g,int x,int y,int w,string[] keys,string[] names,string active) {
            for(int i=0;i<keys.Length;i++) {
                int left=x+i*w/keys.Length, right=x+(i+1)*w/keys.Length;
                Button(g,keys[i],names[i],left,y,right-left-(i==keys.Length-1?0:5),35,keys[i]==active);
            }
        }
        void Toggle(Graphics g,string key,string label,int x,int y,bool on,bool allowed=true,int w=151) {
            Rectangle hit=new Rectangle(x-3,y-5,w+6,34);
            Add(key,hit,allowed);
            int cx=x+11,cy=y+12;
            Color fill=allowed && on?C(0x2ba9c0):C(0x263f52);
            if(allowed && Hot(key)) fill=on?C(0x3ecde1):C(0x3b6079);
            Dot(g,cx,cy,fill,10); Dot(g,cx+18,cy,fill,10); Ice.Box(g,fill,cx,cy-10,18,20);
            Dot(g,on?cx+18:cx,cy,!allowed?off:on?light:text,7);
            TextAt(g,label,15,!allowed?off:on?light:text,x+49,y-3,w-46,28,true);
        }
        void Glyph(Graphics g,string key,int x,int y,Color c) {
            GraphicsState saved=g.Save();
            g.TranslateTransform(x,y);
            using(Pen p=new Pen(c,1.65f)) {
                p.LineJoin=LineJoin.Round; p.StartCap=p.EndCap=LineCap.Round;
                if(key=="psx") {
                    g.DrawEllipse(p,-13,-13,26,26);
                    g.DrawEllipse(p,-4,-4,8,8);
                    g.DrawArc(p,-9,-9,18,18,186,57);g.DrawArc(p,-9,-9,18,18,6,57);
                } else if(key=="n64") {
                    g.DrawPolygon(p,new Point[]{new Point(-14,-7),new Point(-10,-11),new Point(10,-11),
                        new Point(14,-7),new Point(14,10),new Point(-14,10)});
                    g.DrawRectangle(p,-8,-10,16,11);g.DrawLine(p,-8,6,8,6);
                } else if(key=="textures") {
                    g.DrawPolygon(p,new Point[]{new Point(0,-15),new Point(15,-7),new Point(0,1),new Point(-15,-7)});
                    g.DrawLines(p,new Point[]{new Point(-15,0),new Point(0,8),new Point(15,0)});
                    g.DrawLines(p,new Point[]{new Point(-15,7),new Point(0,15),new Point(15,7)});
                } else if(key=="movies") {
                    g.DrawRectangle(p,-16,-12,32,24);
                    g.DrawPolygon(p,new Point[]{new Point(-3,-5),new Point(5,0),new Point(-3,5)});
                    for(int i=-7;i<=7;i+=7){g.DrawLine(p,-16,i,-12,i);g.DrawLine(p,12,i,16,i);}
                } else if(key=="sounds") {
                    int[] bars={3,7,12,5,15,10,4};
                    for(int k=0;k<7;k++) g.DrawLine(p,(k-3)*5,-bars[k],(k-3)*5,bars[k]);
                } else if(key=="tab.0") {
                    g.DrawPolygon(p,new Point[]{new Point(-5,-8),new Point(7,0),new Point(-5,8)});
                } else if(key=="tab.1") {
                    for(int i=-1;i<=1;i++) {
                        g.DrawLine(p,-9,6*i,9,6*i);
                        g.DrawRectangle(p,i==0?1:-5,6*i-1.5f,3,3);
                    }
                } else if(key=="tab.2") {
                    g.DrawRectangle(p,-10,-8,20,16);
                    g.DrawLines(p,new Point[]{new Point(-6,-3),new Point(-3,0),new Point(-6,3)});
                    g.DrawLine(p,1,3,5,3);
                }
            }
            g.Restore(saved);
        }

        void Tab(Graphics g,int index,string text,int left,int w) {
            string k="tab."+index;
            Rectangle r=new Rectangle(left,202,w,55);
            Add(k,r);
            bool active=page==index;
            if(active || Hot(k)) Box(g,active?C(0x10293d):C(0x0c2234),r);
            Color ink=active?cyan:light;
            Glyph(g,k,left+27,229,ink);
            TextAt(g,text,16,ink,left+50,200,w-52,56,true);
            if(active) Ice.Box(g,cyan,left,255,w,2);
        }
        void Platform(Graphics g,string key,string caption,string model,int y) {
            bool selected=cfg.edition==key;
            Rectangle r=new Rectangle(53,y,299,66); Add(key,r);
            Box(g,Hot(key)?C(0x194257):selected?C(0x103147):C(0x0b1e30),r);
            Outline(g,selected?C(0x429fbb):edge,r);
            if(selected) Ice.Box(g,cyan,53,y,3,66);
            Glyph(g,key,81,y+33,selected?cyan:text);
            TextAt(g,caption,17,selected?light:text,106,y+6,212,27,true);
            string status=key=="psx"?lib.psx:lib.n64;
            string shortState=status=="ready"?"Ready":status=="installed"?"Rebuild":status=="invalid"?"Check image":"Add image";
            TextAt(g,model,13,dim,106,y+31,136,24);
            Color ink=status=="ready"?good:status=="installed"||status=="invalid"?gold:text;
            TextAt(g,shortState,13,ink,249,y+31,84,24,true,2);
            if(status=="ready") Dot(g,287,y+44,ink,3);
        }
        void PlayPage(Graphics g) {
            Box(g,block,new Rectangle(30,279,345,395));
            TextAt(g,"Game edition",21,light,53,291,260,38,true);
            Platform(g,"psx","PlayStation","SLUS-00476    /    US",343);
            Platform(g,"n64","Nintendo 64","NMYE    /    US",421);
            Button(g,"browse","Select image",53,506,147,36);
            Button(g,"rebuild","Rebuild",208,506,144,36,false,lib.Has(cfg.edition));
            TextAt(g,Cart?"Drop one Z64, V64, N64 or ZIP here.":"Drop one BIN, CUE or ZIP here.",14,text,53,549,298,28);
            string call=Selected=="ready"?(Cart?"Play preview":"Play game"):Selected=="installed"?"Build player":"Choose game image";
            Button(g,"play",call,53,596,299,55,false,!String.IsNullOrEmpty(lib.work),true);
            Box(g,block,new Rectangle(395,279,679,395));
            if(Cart) {
                TextAt(g,"Nintendo 64",21,light,421,291,300,38,true);
                TextAt(g,"SILENT PREVIEW",13,gold,858,291,190,38,true,2);
                Bar(g,421,341,627);
                TextAt(g,"Runs directly from your cartridge build.",19,light,421,356,627,36,true);
                TextAt(g,"Native display-list renderer with SDL3 output. Audio tasks are skipped.",15,text,421,397,627,28);
                TextAt(g,"This edition keeps its original framing and does not load PlayStation packs.",15,text,421,428,627,28);
                TextAt(g,"The cartridge can supply poses and effects for the PlayStation player.",15,text,421,459,627,28);
                Bar(g,421,507,627);
                TextAt(g,"Keyboard controls",17,light,421,517,240,30,true);
                TextAt(g,"Enter   Start          Z / X   A / B          I J K L   C buttons          Shift   Z trigger",15,text,421,557,627,26);
                TextAt(g,"Arrows   D-pad        Q / E   L / R        Tab   Fast forward        F11   Fullscreen",15,text,421,590,627,26);
                TextAt(g,"Launch with a controller connected to use the left and right sticks.",14,dim,421,627,627,26);
                return;
            }
            TextAt(g,"Picture & controls",21,light,421,290,286,39,true);
            Button(g,"4K","4K preset",936,294,112,33,cfg.scale==9 && cfg.wide && cfg.fullscreen && cfg.edges &&
                   cfg.driver=="direct3d12" && !cfg.linear && !cfg.dither);
            TextAt(g,"Graphics API",15,text,421,343,154,35,true);
            Options(g,590,343,458,Drivers,new[]{"Auto","Direct3D 12","Vulkan"},cfg.driver);
            TextAt(g,"Aspect ratio",15,text,421,395,154,35,true);
            Options(g,590,395,458,new[]{"classic","wide"},new[]{"Original   4:3","Widescreen   16:9"},cfg.wide?"wide":"classic");
            int h=240*cfg.scale, w=cfg.wide?(h*16+4)/9:320*cfg.scale;
            TextAt(g,"Internal scale",15,text,421,437,154,28,true);
            TextAt(g,w+" × "+h,13,cyan,421,460,154,22);
            Options(g,590,447,458,Sizes.Select(s=>"scale."+s).ToArray(),Sizes.Select(s=>s+"×").ToArray(),"scale."+cfg.scale);
            TextAt(g,"Texture filter",15,text,421,499,154,35,true);
            Options(g,590,499,458,new[]{"sharp","smooth"},new[]{"Nearest","Linear"},cfg.linear?"smooth":"sharp");
            TextAt(g,"Color",15,text,421,551,154,35,true);
            Options(g,590,551,458,new[]{"true","dither"},new[]{"24-bit true color","Original dithering"},cfg.dither?"dither":"true");
            Bar(g,421,605,627);
            Toggle(g,"fullscreen","Fullscreen",421,625,cfg.fullscreen);
            Toggle(g,"edges","Edge refinement",601,625,cfg.edges,true,182);
            Toggle(g,"native",cfg.native?"Native pad   /   No card":"Native pad",820,625,cfg.native,true,228);
        }
        void PacksPage(Graphics g) {
            TextAt(g,"Local enhancements",21,light,32,272,288,40,true);
            string source=!lib.Has("psx")?"Add a PlayStation disc to build packs.":!lib.Has("n64")?
                "Add a cartridge to compare poses and effects.":"PlayStation player   /   Texture and sound source";
            TextAt(g,source,14,text,32,309,483,26);
            Options(g,512,288,348,new[]{"source.auto","source.psx"},new[]{"Best match","Disc only"},"source."+cfg.source);
            Button(g,"pack.all","Build all",880,285,194,41,false,lib.Has("psx"),true);
            string[] labels={"Fighters & scenery","Cinematics","Voices & effects"};
            string[] detail={"Up to 4× with protected silhouettes and palette matching.",
                "3× reconstruction during playback, with scene-cut detection.",
                "4× oversampling for one-shots. Loops and music stay original."};
            string[] units={lib.paired?"keys   ·   Disc + cart":"keys   ·   Disc only","movie profiles",
                lib.cart_sounds>0?"cues   ·   "+lib.cart_sounds+" from cart":"cues   ·   Disc only"};
            for(int i=0;i<3;i++) {
                string k=Kinds[i]; int y=351+i*106, count=lib.Count(k);
                Box(g,block,new Rectangle(30,y,1044,94));
                Glyph(g,k,77,y+46,cyan);
                TextAt(g,labels[i],19,light,121,y+11,396,34,true);
                TextAt(g,detail[i],14,text,121,y+45,474,30);
                if(count>0) {
                    TextAt(g,count.ToString("N0",System.Globalization.CultureInfo.InvariantCulture),18,good,619,y+12,157,34,true);
                    TextAt(g,units[i],14,text,619,y+45,157,29);
                } else TextAt(g,count<0?"Needs repair":"Not built",15,count<0?gold:dim,619,y+28,158,36,true);
                Button(g,"pack."+k,count>0?"Rebuild":"Build",804,y+27,119,39,false,lib.Has("psx"));
                Toggle(g,k,cfg.Enabled(k)?"On":"Off",958,y+34,cfg.Enabled(k),count>0 && lib.Has("psx"),90);
            }
            TextAt(g,"Build all reuses verified packs. Rebuild a single pack to replace it. Switches apply on the next launch.",14,dim,32,659,1040,24);
        }
        void LabPage(Graphics g) {
            TextAt(g,"Replay checks",21,light,32,278,340,35,true);
            TextAt(g,"Run All three packs to build a private comparison. Checks leave your memory card untouched.",14,text,32,313,710,24);
            Button(g,"compare","Compare",756,287,146,36,false,lib.comparison,true);
            Button(g,"checks","Open reports",914,287,160,36);
            string[] items={"PlayStation","Nintendo 64","GPU readback","All three packs","Test MCP","MCP configuration"};
            string[] hints={"Compare standard and native input","Check title, Temple and movement",
                "Compare the 4× Temple frame","Test widescreen, film and audio","Check stdio and available players","Save a local client configuration"};
            string[] keys={"verify","verify64","gpu","hd","mcp","config"};
            bool[] enabled={lib.psx=="ready",lib.n64=="ready",lib.psx=="ready",lib.psx=="ready" && Packed,true,true};
            for(int i=0;i<6;i++) {
                int x=30+(i%2)*531, y=357+(i/2)*103;
                Box(g,block,new Rectangle(x,y,513,91));
                TextAt(g,items[i],18,light,x+22,y+13,335,31,true);
                TextAt(g,hints[i],14,text,x+22,y+44,340,30);
                Button(g,keys[i],i==5?"Save config":"Run",x+371,y+27,121,37,false,enabled[i]);
            }
            TextAt(g,"GPU checks use the selected API. Auto uses Direct3D 12. The MCP runs locally without a network listener.",14,dim,32,661,1040,23);
        }
        string Description() {
            if(Selected=="invalid") return "Image verification failed. Move the invalid copy out of the inputs folder before importing again.";
            if(Selected=="missing") return "Choose the edition that matches your US image. Setup builds the player locally.";
            if(Selected=="installed") return "Image verified. Build the player to continue.";
            if(page==1) return "Packs are optional and stay in your work folder.";
            if(page==2) return "Reports, diagnostic images and the test configuration stay on this computer.";
            if(Cart) return "Nintendo 64 preview   /   Silent playback";
            return "PlayStation ready     /     "+Kinds.Count(s=>cfg.Enabled(s))+" of 3 enhancements enabled";
        }
        void PaintAll(Graphics g,float zoom) {
            hits.Clear();
            g.SmoothingMode=SmoothingMode.AntiAlias;
            g.InterpolationMode=InterpolationMode.HighQualityBicubic;
            g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
            Box(g,bg,new Rectangle(0,0,W,H));
            int pixels=(int)Math.Ceiling(W*zoom);
            if(banner==null || banner.Width!=pixels) {
                if(banner!=null) banner.Dispose();
                banner=new Bitmap(pixels,(int)Math.Ceiling(203*zoom));
                using(Graphics top=Graphics.FromImage(banner)) {
                    top.ScaleTransform(zoom,zoom);
                    top.SmoothingMode=SmoothingMode.AntiAlias;
                    top.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
                    Ice.Header(top);
                }
            }
            g.DrawImage(banner,0,0,W,203);
            Box(g,C(0x081624),new Rectangle(0,202,W,55));
            Bar(g,0,201,W); Bar(g,0,256,W);
            Tab(g,0,"Play",30,118); Tab(g,1,"Enhancements",148,192); Tab(g,2,"Test lab",340,143);
            TextAt(g,String.IsNullOrEmpty(lib.version)?"OpenMKZero":"v"+lib.version,14,dim,778,201,295,56,true,2);
            if(page==0) PlayPage(g);
            else if(page==1) PacksPage(g);
            else LabPage(g);
            Bar(g,0,690,W);
            Dot(g,37,713,busy?cyan:failed?gold:good);
            string line=busy?action+"   /   "+elapsed.Elapsed.ToString(@"mm\:ss")+"     "+progress:
                            message.Length==0?Description():message;
            TextAt(g,line,14,failed?gold:busy?cyan:text,53,695,685,34);
            if(!busy) {
                if(!String.IsNullOrEmpty(lib.work)) {
                    if(File.Exists(LogPath)) Button(g,"log","Last log",762,698,88,30);
                    Button(g,"open","Work folder",859,698,120,30);
                }
                Button(g,"refresh","Refresh",988,698,85,30);
            } else Ice.Box(g,cyan,((int)elapsed.ElapsedMilliseconds/4)%(W-140),690,140,2);
            if(keyboard) {
                Hit f=hits.Find(h=>h.key==focus);
                if(f!=null) Outline(g,gold,Rectangle.Inflate(f.box,2,2));
            }
        }

        float Zoom {get {return Math.Max(0.05f,Math.Min(ClientSize.Width/(float)W,ClientSize.Height/(float)H));}}
        protected override void OnPaint(PaintEventArgs e) {
            float z=Zoom;
            e.Graphics.Clear(bg);
            e.Graphics.TranslateTransform((ClientSize.Width-W*z)/2,(ClientSize.Height-H*z)/2);
            e.Graphics.ScaleTransform(z,z);
            PaintAll(e.Graphics,z);
        }
        string KeyAt(Point p) {
            float z=Zoom;
            int x=(int)((p.X-(ClientSize.Width-W*z)/2)/z),y=(int)((p.Y-(ClientSize.Height-H*z)/2)/z);
            Hit h=hits.Find(item=>item.box.Contains(x,y));
            return h==null?"":h.key;
        }
        protected override void OnMouseMove(MouseEventArgs e) {
            string key=busy?"":KeyAt(e.Location);
            if(key!=hover) {hover=key;Cursor=key==""?Cursors.Default:Cursors.Hand;Invalidate();}
        }
        protected override void OnMouseLeave(EventArgs e) {hover="";Invalidate();}
        protected override void OnMouseDown(MouseEventArgs e) {
            pressed=e.Button==MouseButtons.Left && !busy?KeyAt(e.Location):"";
            keyboard=false;
        }
        protected override void OnMouseUp(MouseEventArgs e) {
            string k=pressed; pressed="";
            if(!busy && k!="" && k==KeyAt(e.Location)) {focus=k; Activate(k);}
        }
        protected override bool ProcessCmdKey(ref Message m,Keys keys) {
            if(busy) return base.ProcessCmdKey(ref m,keys);
            if(keys==Keys.F5) {Activate("refresh");return true;}
            if(keys==(Keys.Control|Keys.D1) || keys==(Keys.Control|Keys.D2) || keys==(Keys.Control|Keys.D3)) {
                Activate("tab."+((int)(keys & Keys.KeyCode)-(int)Keys.D1)); return true;
            }
            if(hits.Count!=0 && (keys==Keys.Tab || keys==(Keys.Tab|Keys.Shift) ||
               keys==Keys.Right || keys==Keys.Down || keys==Keys.Left || keys==Keys.Up)) {
                int index=hits.FindIndex(h=>h.key==focus);
                bool back=keys==(Keys.Tab|Keys.Shift) || keys==Keys.Left || keys==Keys.Up;
                if(index<0 && back) index=0;
                focus=hits[(index+(back?-1:1)+hits.Count)%hits.Count].key;
                keyboard=true; Invalidate(); return true;
            }
            if((keys==Keys.Enter || keys==Keys.Space) && hits.Exists(h=>h.key==focus)) {
                Activate(focus); return true;
            }
            return base.ProcessCmdKey(ref m,keys);
        }
        void CaptureView(string which) {
            Adopt(ReadLibrary(),true);
            if(!new[]{"play","packs","lab","n64"}.Contains(which)) throw new Exception("Unknown view");
            page=which=="packs"?1:which=="lab"?2:0;
            if(which=="n64") cfg.edition="n64";
            string folder=Path.Combine(lib.work,"checks","launcher");
            Directory.CreateDirectory(folder);
            using(Bitmap bmp=new Bitmap(W,H))
            using(Graphics g=Graphics.FromImage(bmp)) {
                PaintAll(g,1);
                bmp.Save(Path.Combine(folder,which+".png"),ImageFormat.Png);
                string[] actions=hits.Select(h=>h.key).ToArray();
                if(actions.Distinct().Count()!=actions.Length) throw new Exception("Duplicate control");
                foreach(Hit h in hits) foreach(Hit b in hits)
                    if(b!=h && b.box.IntersectsWith(h.box)) throw new Exception("Overlapping controls");
                File.WriteAllText(Path.Combine(folder,which+".json"),
                    json.Serialize(new { actions=actions, game=PlayCommand() }));
            }
        }
        protected override void Dispose(bool disposing) {
            if(disposing) {
                if(banner!=null) banner.Dispose();
                timer.Dispose();
                foreach(Font f in fonts.Values) f.Dispose();
            }
            base.Dispose(disposing);
        }
        [STAThread]
        public static int Main(string[] args) {
            string root=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"app"), py=null, capture=null;
            for(int i=0;i<args.Length;i+=2) {
                if(i+1>=args.Length) return 2;
                if(args[i]=="--root") root=args[i+1];
                else if(args[i]=="--python") py=args[i+1];
                else if(args[i]=="--capture") capture=args[i+1];
                else return 2;
            }
            if(py==null) py=Path.Combine(root,"runtime","python","python.exe");
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            try {
                if(!File.Exists(py) || !File.Exists(Path.Combine(root,"tools","openmkzero.py")))
                    throw new Exception("Extract the entire OpenMKZero distribution before running the launcher.");
                using(Launcher window=new Launcher(root,py)) {
                    if(capture!=null) window.CaptureView(capture);
                    else Application.Run(window);
                }
                return 0;
            } catch(Exception e) {
                if(capture==null) MessageBox.Show(e.Message,"OpenMKZero",MessageBoxButtons.OK,MessageBoxIcon.Error);
                else Console.Error.WriteLine(e.ToString());
                return 1;
            }
        }
    }
}
