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
        void WaitForResult() {
            DateTime deadline=DateTime.UtcNow.AddMinutes(10);
            while(busy && DateTime.UtcNow<deadline) {
                Application.DoEvents();
                Thread.Sleep(50);
            }
            if(busy || failed) throw new Exception(action+" failed. "+message);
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
            if(!IsHandleCreated) CreateHandle();
            Library state=ReadLibrary();
            bool compare=media.Length==3 && media[2]=="--compare";
            if(media.Length==2 || compare) {
                if(state.psx!="missing" || state.n64!="missing") throw new Exception("Expected a clean test library");
                Adopt(state,true);
                View(output,"empty");
                Install(media[0]); WaitForResult();
                if(compare) {
                    TestPress("tab.1"); TestPress("pack.all");
                    if(lib.paired || lib.cart_sounds!=0 || lib.sounds!=428 || lib.n64!="missing")
                        throw new Exception("Expected disc-only library");
                    ComparePacks(output,"disc");
                    TestPress("tab.0");
                }
                TestPress("n64"); Install(media[1]); WaitForResult();
                TestPress("psx"); TestPress("tab.1"); TestPress("pack.all");
                if(!lib.paired || lib.cart_sounds!=24 || lib.comparison) throw new Exception("Expected mixed sources");
                TestPress("source.psx"); TestPress("pack.sounds");
                if(lib.cart_sounds!=0 || lib.sounds!=428 || !lib.paired) throw new Exception("Disc-only sound pack");
                TestPress("source.auto"); TestPress("pack.sounds");
                if(lib.cart_sounds!=24 || lib.sounds!=428) throw new Exception("Rebuild paired sound pack");
                if(compare) ComparePacks(output,"paired");
                TestPress("tab.2"); TestPress("config"); TestPress("mcp");
                if(!File.Exists(Path.Combine(lib.work,"openmkzero.mcp.json"))) throw new Exception("Missing client file");
                state=ReadLibrary();
            }
            if(state.psx!="ready" || state.n64!="ready" || state.movies<=0 ||
               state.textures<=0 || state.sounds<=0) throw new Exception("Build both players and all packs first");
            // Point preference writes at an empty test directory, never the installed user's settings.
            state.work=temp;
            Adopt(state,true);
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
            if(cmd!="play --packs textures,movies,sounds --fullscreen --edges -- --renderer gpu --gpu-driver direct3d12 --res-scale 9 --widescreen --texture-filter nearest --true-color")
                throw new Exception("Bad preset flags "+cmd);
            cfg=new Settings(); Adopt(state,true);
            if(PlayCommand()!=cmd) throw new Exception("Launcher settings did not persist");
            File.WriteAllText(Path.Combine(output,"gui-play.txt"),cmd);
            TestPress("classic");TestPress("vulkan");TestPress("scale.6"); TestPress("native");
            TestPress("edges"); TestPress("dither"); TestPress("smooth");
            cmd=PlayCommand();
            if(!cmd.Contains("--aspect 4:3") || !cmd.Contains("--res-scale 6") || cmd.Contains("--edges") ||
               !cmd.Contains("--gpu-driver vulkan") || !cmd.Contains("--dither") || !cmd.Contains("--texture-filter linear") ||
               !cmd.EndsWith("--option pad=native --disable-device sio0")) throw new Exception("Bad custom flags "+cmd);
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
