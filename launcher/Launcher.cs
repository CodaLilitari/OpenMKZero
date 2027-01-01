// Native Windows setup and control panel. Only the game windows require SDL3.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Web.Script.Serialization;
using System.Windows.Forms;

[assembly: AssemblyProduct("OpenMKZero")]
[assembly: AssemblyTitle("OpenMKZero Launcher")]
[assembly: AssemblyCopyright("Copyright 2026 Andrei Kiralv")]
[assembly: AssemblyVersion("0.1.0.5")]

namespace OpenMKZero {
    sealed class Library {
        public string work { get; set; }
        public string native { get; set; }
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
        // The native port and the PS1 recompile are two players for the same disc.
        public string State(string edition) { return edition=="n64"?n64:edition=="psx"?psx:native; }
        public bool Has(string edition) {
            string value = State(edition);
            return value=="ready" || value=="installed";
        }
    }
    sealed class Settings {
        public string edition = "port", driver = "auto", source = "auto";
        public string pictures = "screen", turning = "button";
        public int[] disc_keys, cart_keys;
        public int scale = 4;
        public bool snowfall = true;
        public bool knows_port, skip_films;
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
        const int W=Temple.W,H=Temple.H;
        static readonly string[] Kinds = {"textures","movies","sounds"};
        static readonly int[] Sizes = {1,2,4,6,8,9};
        static readonly string[] Drivers = {"auto","direct3d12","vulkan"};
        static readonly string[] Editions = {"port","psx","n64"};
        static readonly string[] Pictures = {"screen","60","30","console"};
        static readonly string[] Turning = {"button","helped"};
        static Color C(int rgb) { return Ice.C(rgb); }
        readonly string root, python;
        readonly bool portable;
        string BuildLabel { get { return portable?"v"+lib.version:"Source build"; } }
        readonly JavaScriptSerializer json = new JavaScriptSerializer();
        readonly Dictionary<string,Font> fonts=new Dictionary<string,Font>();
        readonly List<Hit> hits=new List<Hit>();
        readonly Timer timer = new Timer();
        readonly Stopwatch elapsed = new Stopwatch();
        Library lib = new Library();
        Settings cfg = new Settings();
        readonly Temple temple=new Temple();
        readonly Timer animation=new Timer();
        readonly Stopwatch sky=new Stopwatch();
        int page;
        bool busy, failed, keyboard;
        string hover="", focus="", progress="", message="", action="", pressed="", saved="";
        string FilePath { get { return Path.Combine(lib.work,"launcher","settings.json"); } }
        string LogPath { get { return Path.Combine(lib.work,"launcher","last-run.log"); } }
        bool Cart { get {return cfg.edition=="n64";} }
        bool Port { get {return cfg.edition=="port";} }
        string Called { get {return Port?"the native port":Cart?"the N64 recompile":"the PS1 recompile";} }
        string Selected {get {return lib.State(cfg.edition);} }
        bool Packed {get {return Kinds.All(k=>lib.Count(k)>0);} }

        public Launcher(string baseDir,string interpreter) {
            root=baseDir;
            python=interpreter;
            portable=File.Exists(Path.Combine(root,"portable.json"));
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
            // Not CreateGraphics(): it would make the window now, and center the size it has before it has its own.
            using(Graphics g=Graphics.FromHwnd(IntPtr.Zero)) dpi=g.DpiX/96;
            float fit=Math.Min(dpi,Math.Min((area.Width-50*dpi)/W,(area.Height-66*dpi)/H));       // the frame grows with it, too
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
            timer.Tick+=delegate {
                if(!busy || WindowState==FormWindowState.Minimized) return;
                int row=String.IsNullOrEmpty(lib.work)?550:689;
                int top=(int)((ClientSize.Height-H*Zoom)/2+row*Zoom);
                Invalidate(new Rectangle(0,top,ClientSize.Width,ClientSize.Height-top));
            };
            animation.Interval=30;
            animation.Tick+=delegate {
                if(!CanAnimate) { UpdateMotion(); return; }
                float z=Zoom;
                int top=(int)((ClientSize.Height-H*z)/2);
                Invalidate(new Rectangle((int)((ClientSize.Width-W*z)/2),top,
                                         (int)Math.Ceiling(W*z)+1,(int)Math.Ceiling(Temple.Horizon*z)+1));
            };
            GotFocus+=delegate { UpdateMotion(); };
            LostFocus+=delegate { PauseMotion(); };
            Activated+=delegate { UpdateMotion(); };
            Deactivate+=delegate { PauseMotion(); };
            VisibleChanged+=delegate { UpdateMotion(); };
            ResizeBegin+=delegate { temple.Resizing=true; PauseMotion(); };
            ResizeEnd+=delegate { temple.Resizing=false; UpdateMotion(); Invalidate(); };
            Resize+=delegate { UpdateMotion(); };
            FormClosing+=delegate(object o,FormClosingEventArgs e) {
                if(busy && e.CloseReason==CloseReason.UserClosing) {
                    e.Cancel=true;
                    Notice("Let the current task finish or close the game first.",true);
                }
            };
            Shown+=delegate { RefreshGame(true); };
        }

        bool CanAnimate {
            get { return cfg.snowfall && !busy && !temple.Resizing && Visible && ContainsFocus &&
                         WindowState!=FormWindowState.Minimized && !Disposing && !IsDisposed; }
        }
        void PauseMotion() {
            animation.Stop();
            sky.Stop();
        }
        void UpdateMotion() {
            if(CanAnimate) { sky.Start(); animation.Start(); }
            else PauseMotion();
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
            if(args=="play-n64" || args.StartsWith("play ")) {
                string changes=KeyChanges();
                if(changes.Length!=0) pi.EnvironmentVariables["OPENMKZERO_KEYS"]=changes;
                else pi.EnvironmentVariables.Remove("OPENMKZERO_KEYS");
            }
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
            // Settings from before the port meant the only disc player there was.
            if(!cfg.knows_port && cfg.edition=="psx") cfg.edition="port";
            cfg.knows_port=true;
            if(!Editions.Contains(cfg.edition)) cfg.edition="port";
            if(!Pictures.Contains(cfg.pictures)) cfg.pictures=Pictures[0];
            if(!Turning.Contains(cfg.turning)) cfg.turning=Turning[0];
            if(!ValidKeys(cfg.disc_keys,DiscKeys.Length)) cfg.disc_keys=null;
            if(!ValidKeys(cfg.cart_keys,CartKeys.Length)) cfg.cart_keys=null;
            if(!Drivers.Contains(cfg.driver)) cfg.driver="auto";
            if(!Sizes.Contains(cfg.scale)) cfg.scale=4;
            if(cfg.source!="psx") cfg.source="auto";
            if(initial && !lib.Has("psx") && lib.Has("n64")) cfg.edition="n64";
            foreach(string k in Kinds) if(lib.Count(k)<=0) cfg.SetEnabled(k,false);
            Text="OpenMKZero   /   "+BuildLabel;
        }
        void SaveSettings() {
            if(String.IsNullOrEmpty(lib.work)) return;
            string text=json.Serialize(cfg), temp=FilePath+"."+Process.GetCurrentProcess().Id+".tmp";
            if(text==saved && File.Exists(FilePath)) return;      // replacing it can take seconds while a virus scanner has it
            try {
                File.WriteAllText(temp,text,new UTF8Encoding(false));
                if(File.Exists(FilePath)) File.Replace(temp,FilePath,null);
                else File.Move(temp,FilePath);
                saved=text;
            } catch(IOException) { Notice("Could not save launcher settings.",true); }
              catch(UnauthorizedAccessException) { Notice("No write access to launcher settings.",true); }
        }
        void Notice(string msg,bool warn=false) {
            message=msg.Replace("\n"," ").Replace("\r"," ").Trim(); failed=warn; Invalidate();
        }
        void StartTask(string label) {
            busy=true; action=label; progress=message=hover=""; failed=false;
            PauseMotion();
            Cursor=Cursors.Default; elapsed.Restart(); timer.Start(); Invalidate();
        }
        void FinishTask() {
            busy=false; elapsed.Stop(); timer.Stop(); UpdateMotion(); Invalidate();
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
        async void Run(string label,string command,string success,bool changes=true) {
            if(busy || String.IsNullOrEmpty(lib.work)) return;
            SaveSettings(); StartTask(label);
            try {
                int result=await System.Threading.Tasks.Task.Run<int>(()=>Execute(command));
                if(changes) Adopt(await System.Threading.Tasks.Task.Run<Library>(()=>ReadLibrary()),false);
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
            if(Cart && (ext==".bin" || ext==".cue")) cfg.edition="port";
            if(ext==".z64" || ext==".v64" || ext==".n64") cfg.edition="n64";
            page=0;
            Run("Checking the image and building "+Called,
                "setup --"+(Cart?"n64 ":"psx ")+Quote(Path.GetFullPath(path))+" --build"+(cfg.edition=="psx"?" --recomp":""),
                "Verified the image and built "+Called+".");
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
            string cmd=Port?"play --pictures "+cfg.pictures+" --turning "+cfg.turning+(cfg.skip_films?" --no-films":""):"play --recomp";
            cmd+=(list.Length>0?" --packs "+list:"")+(cfg.fullscreen?" --fullscreen":"");
            if(cfg.edges) cmd+=" --edges";
            cmd+=" -- --renderer "+(cfg.driver=="auto"?"auto":"gpu --gpu-driver "+cfg.driver);
            cmd+=" --res-scale "+cfg.scale+(cfg.wide?" --widescreen":" --aspect 4:3");
            cmd+=" --texture-filter "+(cfg.linear?"linear":"nearest")+(cfg.dither && !Port?" --dither":" --true-color");
            if(cfg.native && !Port) cmd+=" --option pad=native --disable-device sio0";
            return cmd;
        }
        void Rebuild() {
            Run("Building "+Called,Cart?"build-n64":Port?"build":"build --recomp","Built "+Called+".");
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
            listening=-1;
            if(key=="keyboard" || key.StartsWith("keys.") || key.StartsWith("bind.")) SelectKey(key);
            else if(key.StartsWith("tab.")) {page=Int32.Parse(key.Substring(4)); focus=key;}
            else if(key=="snow") { cfg.snowfall=!cfg.snowfall; UpdateMotion(); }
            else if(Editions.Contains(key)) cfg.edition=key;
            else if(key=="browse") Choose();
            else if(key=="rebuild") Rebuild();
            else if(key=="play") {
                if(Selected=="ready") Run(Cart?"Nintendo 64 preview":"Playing OpenMKZero",PlayCommand(),"Player closed.",false);
                else if(Selected=="installed") Rebuild();
                else Choose();
            }
            else if(key=="4K") {
                cfg.wide=true;cfg.scale=9;cfg.linear=false;cfg.dither=false;cfg.driver="direct3d12";cfg.fullscreen=true;cfg.edges=true;
                cfg.pictures=Pictures[0];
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
            else if(key=="films") cfg.skip_films=!cfg.skip_films;
            else if(key.StartsWith("pictures.")) cfg.pictures=key.Substring(9);
            else if(key.StartsWith("turning.")) cfg.turning=key.Substring(8);
            else if(key.StartsWith("scale.")) cfg.scale=Int32.Parse(key.Substring(6));
            else if(Drivers.Contains(key)) cfg.driver=key;
            else if(key.StartsWith("source.")) cfg.source=key.Substring(7);
            else if(Kinds.Contains(key)) cfg.SetEnabled(key,!cfg.Enabled(key));
            else if(key.StartsWith("pack.")) {
                string k=key.Substring(5);
                Run("Building "+(k=="all"?"all packs":k),"packs "+k+" --source "+cfg.source+
                    (k!="all" && lib.Count(k)>0?" --force":""),"Pack files verified. Use the switches to enable them.");
            }
            else if(key=="port.check") Run("Playing every level","check-native","The native port stayed in step with the original in every level.");
            else if(key=="port.beside") Run("Comparing with the recompile","check-native --beside temple_2",
                    "The port and the recompile held the same memory after every turn.");
            else if(key=="verify") Run("Replaying Temple","check","PS1 recompile replays passed, including native input and a fresh card.");
            else if(key=="verify64") Run("Replaying Nintendo 64","check-n64","Nintendo 64 startup, Temple, input and stereo audio checks passed.");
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

        string Description() {
            if(page==3) return Cart?"Cartridge keyboard   /   Tab speeds up playback":"Shared by the native port and the PS1 player";
            if(Selected=="invalid") return "Image verification failed. Move the invalid copy out of the inputs folder before importing again.";
            if(Selected=="missing") return "Choose the edition that matches your US image. Setup builds the player locally.";
            if(Selected=="installed") return "Image verified. Build the player to continue.";
            if(page==1) return "Packs are optional and stay in your work folder.";
            if(page==2) return "Reports, diagnostic images and the test configuration stay on this computer.";
            if(Cart) return "Nintendo 64 preview   /   Cartridge audio";
            return (Port?"Native port":"PS1 recompile")+" ready     /     "+Kinds.Count(s=>cfg.Enabled(s))+" of 3 packs enabled";
        }
        float Zoom {get {return Math.Max(0.05f,Math.Min(ClientSize.Width/(float)W,ClientSize.Height/(float)H));}}
        protected override void OnPaint(PaintEventArgs e) {
            float z=Zoom;
            bool skyOnly=e.ClipRectangle.Bottom<=(ClientSize.Height-H*z)/2+Temple.Horizon*z+2
                         && e.ClipRectangle.Top>=(int)((ClientSize.Height-H*z)/2) && (busy || hits.Count>0);
            if(!skyOnly) {
                e.Graphics.Clear(bg);
                temple.Margins(e.Graphics,ClientSize,z);
            }
            e.Graphics.TranslateTransform((ClientSize.Width-W*z)/2,(ClientSize.Height-H*z)/2);
            e.Graphics.ScaleTransform(z,z);
            // A snowfall tick must never rebuild the controls or clear their hit targets.
            if(skyOnly) PaintSky(e.Graphics,z);
            else PaintAll(e.Graphics,z);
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
            Invalidate();
        }
        protected override void OnMouseUp(MouseEventArgs e) {
            string k=pressed; pressed="";
            if(!busy && k!="" && k==KeyAt(e.Location)) {focus=k; Activate(k);}
            Invalidate();
        }
        protected override bool ProcessCmdKey(ref Message m,Keys keys) {
            if(busy) return base.ProcessCmdKey(ref m,keys);
            if(ReadKey(ref m,keys)) return true;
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
            if(!new[]{"play","psx","n64","packs","lab"}.Contains(which)) throw new Exception("Unknown view");
            page=which=="packs"?1:which=="lab"?2:0;
            if(which=="psx" || which=="n64") cfg.edition=which;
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
                PauseMotion();
                animation.Dispose();
                temple.Dispose();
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
