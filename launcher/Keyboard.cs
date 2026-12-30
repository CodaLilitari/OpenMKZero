// Bind the same physical positions as SDL, even on a different text layout.
// The two disc players share pad buttons. The cartridge has a separate layout.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;

namespace OpenMKZero {
    sealed partial class Launcher {
        static readonly string[] DiscActions = {
            "Jump  /  Up","Crouch  /  Down","Left","Right","Pause  /  Start","Inventory  /  Select","L3","R3",
            "Turn  /  L2","Run  /  R2","Use  /  L1","Block  /  R1",
            "High punch  /  Square","High kick  /  Triangle","Low punch  /  Cross","Low kick  /  Circle"
        };
        static readonly int[] DiscKeys = {82,81,80,79,40,229,6,25,30,32,20,8,4,22,29,27};
        static readonly string[] CartActions = {
            "Up","Down","Left","Right","Start","L","R",
            "A","B","Z trigger","C up","C down","C left","C right"
        };
        static readonly int[] CartKeys = {82,81,80,79,40,20,8,29,27,225,12,14,13,15};

        // Set 1 scan code (including the extended bit) to USB usage / SDL scancode.
        static readonly Dictionary<int,int> Positions = new Dictionary<int,int> {
            {0x02,30},{0x03,31},{0x04,32},{0x05,33},{0x06,34},{0x07,35},{0x08,36},{0x09,37},{0x0a,38},{0x0b,39},
            {0x0c,45},{0x0d,46},{0x0e,42},{0x10,20},{0x11,26},{0x12,8},{0x13,21},{0x14,23},{0x15,28},
            {0x16,24},{0x17,12},{0x18,18},{0x19,19},{0x1a,47},{0x1b,48},{0x1c,40},{0x1d,224},
            {0x1e,4},{0x1f,22},{0x20,7},{0x21,9},{0x22,10},{0x23,11},{0x24,13},{0x25,14},{0x26,15},
            {0x27,51},{0x28,52},{0x29,53},{0x2a,225},{0x2b,49},{0x2c,29},{0x2d,27},{0x2e,6},{0x2f,25},
            {0x30,5},{0x31,17},{0x32,16},{0x33,54},{0x34,55},{0x35,56},{0x36,229},{0x37,85},{0x39,44},
            {0x47,95},{0x48,96},{0x49,97},{0x4a,86},{0x4b,92},{0x4c,93},{0x4d,94},{0x4e,87},
            {0x4f,89},{0x50,90},{0x51,91},{0x52,98},{0x53,99},{0x11c,88},{0x11d,228},{0x135,84},
            {0x147,74},{0x148,82},{0x149,75},{0x14b,80},{0x14d,79},{0x14f,77},{0x150,81},{0x151,78},
            {0x152,73},{0x153,76}
        };
        static readonly Dictionary<int,string> Legends = new Dictionary<int,string> {
            {40,"Enter"},{42,"Backspace"},{44,"Space"},{45,"-"},{46,"="},{47,"["},{48,"]"},{49,"\\"},
            {51,";"},{52,"'"},{53,"~"},{54,","},{55,"."},{56,"/"},{73,"Insert"},{74,"Home"},{75,"Page up"},
            {76,"Delete"},{77,"End"},{78,"Page down"},{79,"Right"},{80,"Left"},{81,"Down"},{82,"Up"},
            {84,"Num /"},{85,"Num *"},{86,"Num -"},{87,"Num +"},{88,"Num Enter"},{98,"Num 0"},{99,"Num ."},
            {224,"Left Ctrl"},{225,"Left Shift"},{228,"Right Ctrl"},{229,"Right Shift"}
        };
        static string Legend(int code) {
            if(code>=4 && code<=29) return ((char)('A'+code-4)).ToString();
            if(code>=30 && code<=39) return ((code-29)%10).ToString();
            if(code>=89 && code<=97) return "Num "+(code-88);
            return Legends[code];
        }
        static bool ValidKeys(int[] keys,int count) {
            return keys!=null && keys.Length==count && keys.Distinct().Count()==count && keys.All(Positions.ContainsValue);
        }
        int listening=-1;
        int[] Defaults { get { return Cart?CartKeys:DiscKeys; } }
        int[] LayoutKeys {
            get { return (Cart?cfg.cart_keys:cfg.disc_keys) ?? Defaults; }
            set { if(Cart) cfg.cart_keys=value; else cfg.disc_keys=value; }
        }
        string KeyChanges() {
            int[] current=LayoutKeys, original=Defaults;
            return String.Join(",",original.Select((code,i)=>code==current[i]?null:code+"="+current[i]).Where(s=>s!=null));
        }
        void SelectKey(string key) {
            if(key=="keyboard") page=3;
            else if(key=="keys.done") page=0;
            else if(key=="keys.reset") LayoutKeys=null;
            else listening=Int32.Parse(key.Substring(5));
        }
        bool ReadKey(ref Message m,Keys key) {
            if(page!=3) return false;
            long bits=m.LParam.ToInt64();
            // One physical press can only start, finish or cancel a binding once.
            if((bits & (1L<<30))!=0 && (listening>=0 || key==Keys.Space || key==Keys.Enter || key==Keys.Escape))
                return true;
            if((key & Keys.KeyCode)==Keys.Escape) {
                if(listening>=0) { listening=-1; message=""; failed=false; }
                else { page=0; focus="keyboard"; }
                Invalidate();
                return true;
            }
            if(listening<0) return false;
            if((key & Keys.Alt)!=0) return false;
            int code;
            if(!Positions.TryGetValue((int)(bits>>16)&0x1ff,out code)) {
                Notice("That key is reserved. Press another key, or Esc to cancel.",true);
                return true;
            }
            int[] current=(int[])LayoutKeys.Clone();
            int other=Array.IndexOf(current,code);
            if(other>=0) current[other]=current[listening];
            current[listening]=code;
            LayoutKeys=current;
            string[] actions=Cart?CartActions:DiscActions;
            Notice(actions[listening]+"  /  "+Legend(code)+(other>=0 && other!=listening?"     "+actions[other]+"  /  "+Legend(current[other]):""));
            listening=-1;
            SaveSettings();
            Invalidate();
            return true;
        }
        void KeyboardPage(Graphics g) {
            Shrine(g,38,277,1028,396);
            Caps(g,Cart?"Nintendo 64 keyboard":"PlayStation keyboard",20,gold,66,287,495,39);
            Button(g,"keys.reset","Restore defaults",698,290,183,35);
            Button(g,"keys.done","Done",896,290,143,35,true);
            Rule(g,66,335,973);
            string[] actions=Cart?CartActions:DiscActions;
            int[] keys=LayoutKeys;
            int rows=keys.Length/2;
            for(int i=0;i<keys.Length;i++) {
                int x=71+(i/rows)*504, y=346+(i%rows)*(Cart?41:36);
                TextAt(g,actions[i],17,pearl,x,y,205,31,true,0,Roman);
                Button(g,"bind."+i,listening==i?"Press a key":Legend(keys[i]),x+212,y,246,31,listening==i || keys[i]!=Defaults[i]);
            }
            TextAt(g,listening>=0?"Press the new key. Esc cancels. An occupied key swaps assignments.":
                "Select a button and press a key. Changes save automatically. Esc returns to Play.",15,frost,63,636,975,26,false,1);
        }
    }
}
