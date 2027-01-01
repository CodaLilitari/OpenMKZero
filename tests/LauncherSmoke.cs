// Compiled only by tests/gui_smoke.py. No desktop captures or simulated OS input.
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Threading;
using System.Windows.Forms;

namespace OpenMKZero {
    sealed partial class Launcher {
        int actionMinutes=10;
        void WaitForResult() {
            DateTime deadline=DateTime.UtcNow.AddMinutes(actionMinutes);
            while(busy && DateTime.UtcNow<deadline) {
                Application.DoEvents();
                Thread.Sleep(50);
            }
            if(busy) throw new TimeoutException(action+" still running after "+actionMinutes+" minutes. "+progress);
            if(failed) throw new Exception(action+" failed. "+message);
            Console.WriteLine(action+"   "+message);
        }
        void TestPress(string key) {
            using(Bitmap bmp=new Bitmap(W,H))
            using(Graphics g=Graphics.FromImage(bmp)) PaintAll(g,1);
            Hit h=hits.Single(item=>item.key==key);
            Rectangle r=h.box;
            int x=(int)((ClientSize.Width-W*Zoom)/2+(r.X+r.Width*0.5f)*Zoom);
            int y=(int)((ClientSize.Height-H*Zoom)/2+(r.Y+r.Height*0.5f)*Zoom);
            MouseEventArgs click=new MouseEventArgs(MouseButtons.Left,1,x,y,0);
            OnMouseDown(click); OnMouseUp(click);
            if(pressed!="" || focus!=key) throw new Exception("Missed control "+key);
            if(busy) WaitForResult();
        }
        void View(string dir,string name) {
            message=hover=focus="";
            using(Bitmap bmp=new Bitmap(W,H))
            using(Graphics g=Graphics.FromImage(bmp)) {
                PaintAll(g,1);
                bmp.Save(Path.Combine(dir,name+".png"),ImageFormat.Png);
            }
        }
        void CheckSnowfall(Library state) {
            // The disposable preferences predate the snowfall key and the native port.
            File.WriteAllText(FilePath,"{\"edition\":\"psx\",\"wide\":true,\"scale\":6,\"driver\":\"vulkan\"}");
            Adopt(state,true);
            if(!cfg.snowfall || !cfg.wide || cfg.scale!=6 || cfg.driver!="vulkan" || cfg.edition!="port")
                throw new Exception("Old launcher settings failed to migrate");
            TestPress("psx");
            cfg=new Settings(); Adopt(state,true);
            if(cfg.edition!="psx") throw new Exception("The choice of the recompile did not persist");
            TestPress("port");
            string command=PlayCommand();
            using(Bitmap first=new Bitmap(W,Temple.Horizon))
            using(Bitmap next=new Bitmap(W,Temple.Horizon)) {
                using(Graphics g=Graphics.FromImage(first)) PaintSky(g,1);
                using(Graphics g=Graphics.FromImage(next)) {
                    g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
                    temple.Paint(g,1,0.5);
                }
                int different=0;
                for(int y=0;y<Temple.Horizon;y+=2) for(int x=0;x<W;x+=2)
                    if(first.GetPixel(x,y)!=next.GetPixel(x,y)) different++;
                if(different<128) throw new Exception("Snow has stopped");
            }
            TestPress("snow");
            cfg=new Settings(); Adopt(state,true);
            if(cfg.snowfall || PlayCommand()!=command || animation.Enabled)
                throw new Exception("Snowfall preference changed player flags or did not persist");
            TestPress("snow");
            if(!cfg.snowfall || PlayCommand()!=command) throw new Exception("Snowfall toggle");
            Console.WriteLine("Title animation, legacy preferences and isolated snowfall setting OK");
        }
        void ScaledControls() {
            Size original=ClientSize;
            foreach(Size size in new[]{new Size(828,552),new Size(1370,805),new Size(1656,1104)}) {
                ClientSize=size;
                using(Bitmap b=new Bitmap(ClientSize.Width,ClientSize.Height))
                using(Graphics g=Graphics.FromImage(b)) {
                    foreach(string edition in Editions) for(page=0;page<3;page++) {
                        cfg.edition=edition;
                        OnPaint(new PaintEventArgs(g,new Rectangle(Point.Empty,ClientSize)));
                        foreach(Hit item in hits) {
                            Rectangle r=item.box;
                            int x=(int)((ClientSize.Width-W*Zoom)/2+(r.X+r.Width*0.5f)*Zoom);
                            int y=(int)((ClientSize.Height-H*Zoom)/2+(r.Y+r.Height*0.5f)*Zoom);
                            if(KeyAt(new Point(x,y))!=item.key || !new Rectangle(0,0,W,H).Contains(r)
                               || hits.Any(a=>a!=item && (a.box.IntersectsWith(r) || a.key==item.key)))
                                throw new Exception("Invalid control at "+Zoom+"x: "+item.key);
                        }
                    }
                }
            }
            page=0;
            cfg.edition="port";
            ClientSize=original;
        }
        void SendKey(Keys key,int scan,bool repeat=false) {
            Message m=Message.Create(Handle,0x100,(IntPtr)(int)key,(IntPtr)((scan<<16)|(repeat?1<<30:0)));
            if(!ProcessCmdKey(ref m,key)) throw new Exception("Key escaped the editor");
        }
        void CheckKeyboard(Library state,string output) {
            const string env="OPENMKZERO_KEYS";
            if(!ValidKeys(DiscKeys,DiscActions.Length) || !ValidKeys(CartKeys,CartActions.Length) ||
               Positions.Values.Any(code=>String.IsNullOrEmpty(Legend(code))))
                throw new Exception("A default binding or physical key label is missing");
            TestPress("keyboard");
            TestPress("bind.8"); SendKey(Keys.Space,0x39);
            if(Tool(PlayCommand()).EnvironmentVariables[env]!="30=44") throw new Exception("Rebind turn");
            SendKey(Keys.Space,0x39,true);
            if(listening>=0) throw new Exception("Holding the new binding reopened key capture");
            cfg=new Settings(); Adopt(state,true);
            if(Tool(PlayCommand()).EnvironmentVariables[env]!="30=44") throw new Exception("Restore turn binding");
            TestPress("keys.done"); TestPress("psx");
            if(Tool(PlayCommand()).EnvironmentVariables[env]!="30=44") throw new Exception("The PS1 players must share bindings");
            TestPress("port"); TestPress("keyboard");
            TestPress("bind.8"); SendKey(Keys.Z,0x2c);
            string swapped=Tool(PlayCommand()).EnvironmentVariables[env];
            if(!swapped.Contains("29=44") || !swapped.Contains("30=29")) throw new Exception("Swap assigned keys");
            TestPress("bind.8"); SendKey(Keys.F11,0x57); SendKey(Keys.Escape,1);
            SendKey(Keys.Escape,1,true);
            if(page!=3) throw new Exception("Holding Escape left the editor after cancelling");
            if(Tool(PlayCommand()).EnvironmentVariables[env]!=swapped) throw new Exception("Cancel changed keys");
            TestPress("keys.reset");
            if(Tool(PlayCommand()).EnvironmentVariables[env]!=null) throw new Exception("Restore original keyboard");
            View(output,"keyboard");
            TestPress("keys.done");
            TestPress("n64"); TestPress("keyboard");
            TestPress("bind.0"); SendKey(Keys.W,0x11);
            if(Tool(PlayCommand()).EnvironmentVariables[env]!="82=26") throw new Exception("N64 D-pad up");
            TestPress("keys.done"); TestPress("port");
            if(Tool(PlayCommand()).EnvironmentVariables[env]!=null) throw new Exception("N64 bindings leaked to PS1");
            TestPress("n64"); TestPress("keyboard"); TestPress("keys.reset"); TestPress("keys.done"); TestPress("port");
            Console.WriteLine("Keyboard assignment, conflict swap, cancel, persistence and defaults OK");
        }
        void ComparePacks(string output,string name) {
            TestPress("tab.2");
            TestPress("hd");
            if(!lib.comparison || !File.Exists(ComparisonPath())) throw new Exception("Missing comparison");
            using(Bitmap bmp=new Bitmap(W,H))
            using(Graphics g=Graphics.FromImage(bmp)) PaintAll(g,1);
            if(!hits.Any(hit=>hit.key=="compare")) throw new Exception("Inactive comparison");
            File.Copy(ComparisonPath(),Path.Combine(output,name+".html"),true);
        }
        public void TestUI(string output,string temp,string[] media) {
            if(IsHandleCreated) throw new Exception("The launcher's window is there before it has its size");
            CreateHandle();
            Rectangle area=Screen.FromHandle(Handle).WorkingArea;
            if(Math.Abs(Left+Right-area.Left-area.Right)>4 || Math.Abs(Top+Bottom-area.Top-area.Bottom)>4)
                throw new Exception("The launcher is not in the middle of the screen: "+Bounds+" of "+area);
            Library state=ReadLibrary();
            bool compare=media.Length==3 && media[2]=="--compare";
            if(media.Length==2 || compare) {
                // A fresh install runs the default native routes and builds the asset packs.
                actionMinutes=30;
                if(state.psx!="missing" || state.native!="missing" || state.n64!="missing") throw new Exception("Expected a clean test library");
                Adopt(state,true);
                View(output,"empty");
                Install(media[0]); WaitForResult();
                if(lib.native!="ready" || lib.psx!="installed") throw new Exception("Expected the native port alone");
                TestPress("psx"); TestPress("play");
                if(lib.psx!="ready") throw new Exception("Expected the PS1 recompile beside it");
                TestPress("tab.2"); TestPress("port.check"); TestPress("tab.0");
                if(compare) {
                    TestPress("tab.1"); TestPress("pack.all");
                    if(lib.paired || lib.cart_sounds!=0 || lib.sounds!=428 || lib.n64!="missing")
                        throw new Exception("Expected disc-only library");
                    ComparePacks(output,"disc");
                    TestPress("tab.0");
                }
                TestPress("n64"); Install(media[1]); WaitForResult();
                TestPress("port"); TestPress("tab.1"); TestPress("pack.all");
                if(!lib.paired || lib.cart_sounds!=24 || lib.comparison) throw new Exception("Expected mixed sources");
                TestPress("source.psx"); TestPress("pack.sounds");
                if(lib.cart_sounds!=0 || lib.sounds!=428 || !lib.paired) throw new Exception("Disc-only sound pack");
                TestPress("source.auto"); TestPress("pack.sounds");
                if(lib.cart_sounds!=24 || lib.sounds!=428) throw new Exception("Rebuild paired sound pack");
                if(compare) ComparePacks(output,"paired");
                TestPress("tab.2"); TestPress("config"); TestPress("mcp"); TestPress("tab.0");
                if(page!=0) throw new Exception("The install check must return to Play");
                if(!File.Exists(Path.Combine(lib.work,"openmkzero.mcp.json"))) throw new Exception("Missing client file");
                state=ReadLibrary();
            }
            if(Editions.Any(e=>state.State(e)!="ready") || state.movies<=0 ||
               state.textures<=0 || state.sounds<=0) throw new Exception("Build all three players and all packs first");
            // Point preference writes at an empty test directory, never the installed user's settings.
            state.work=temp;
            Adopt(state,true);
            string build=File.Exists(Path.Combine(root,"portable.json"))?"v"+state.version:"Source build";
            if(!Text.EndsWith(build)) throw new Exception("Mislabelled launcher build: "+Text);
            CheckSnowfall(state);
            ScaledControls();
            page=0;cfg=new Settings();
            TestPress("4K");
            TestPress("tab.1");
            foreach(string key in Kinds) TestPress(key);
            View(output,"enhancements");
            TestPress("tab.2");
            View(output,"test-lab");
            TestPress("tab.0");
            View(output,"launcher");
            string cmd=PlayCommand();
            const string preset=" --packs textures,movies,sounds --fullscreen --edges -- --renderer gpu --gpu-driver direct3d12 --res-scale 9 --widescreen --texture-filter nearest --true-color";
            if(cmd!="play --pictures screen --turning button"+preset) throw new Exception("Bad preset flags "+cmd);
            cfg=new Settings(); Adopt(state,true);
            if(PlayCommand()!=cmd) throw new Exception("Launcher settings did not persist");
            CheckKeyboard(state,output);
            File.WriteAllText(Path.Combine(output,"gui-play.txt"),cmd);
            TestPress("turning.helped");
            cfg=new Settings(); Adopt(state,true);
            if(PlayCommand()!="play --pictures screen --turning helped"+preset) throw new Exception("Turning preference did not persist");
            TestPress("films"); TestPress("pictures.30"); TestPress("turning.button");
            if(!PlayCommand().StartsWith("play --pictures 30 --turning button --no-films --packs ")) throw new Exception("Bad port flags "+PlayCommand());
            TestPress("psx");
            View(output,"recompile");
            if(PlayCommand()!="play --recomp"+preset) throw new Exception("Options of the port reached the recompile "+PlayCommand());
            TestPress("classic");TestPress("vulkan");TestPress("scale.6"); TestPress("native");
            TestPress("edges"); TestPress("dither"); TestPress("smooth");
            cmd=PlayCommand();
            if(!cmd.Contains("--aspect 4:3") || !cmd.Contains("--res-scale 6") || cmd.Contains("--edges") ||
               !cmd.Contains("--gpu-driver vulkan") || !cmd.Contains("--dither") || !cmd.Contains("--texture-filter linear") ||
               !cmd.EndsWith("--option pad=native --disable-device sio0")) throw new Exception("Bad custom flags "+cmd);
            TestPress("port");
            if(PlayCommand().Contains("pad=") || PlayCommand().Contains("dither")) throw new Exception("Options of the recompile reached the port");
            TestPress("n64");
            if(PlayCommand()!="play-n64") throw new Exception("PlayStation options reached the N64 player");
            Console.WriteLine("Controls, presets, work isolation and preferences OK");
        }
    }
    static class GuiTest {
        [STAThread]
        public static int Main(string[] argv) {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            try {
                using(Launcher w=new Launcher(argv[0],argv[1])) w.TestUI(argv[2],argv[3],argv.Skip(4).ToArray());
                return 0;
            } catch(Exception exc) {Console.Error.WriteLine(exc);return 1;}
        }
    }
}
