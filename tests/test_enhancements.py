"""Synthetic media and protocol tests. No game files, GPU or microphone."""
from __future__ import annotations

import io
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tools"))
import work
import gui
import library
import mkzero_mcp as mcp
import overrides
import package
import packs
import pixels
import psx


def fixture(order):
    # 4x2 stencilled symbol and a transparent block. Command words use the CPU byte order.
    buf = bytearray(196)
    struct.pack_into(order+"HHIH", buf, 4, 2, 1, 0, 1)
    buf[112] = 0b10100101
    struct.pack_into(order+"IIIHHhhIiI",buf,140,148,0,160,8,2,-3,4,5<<24,-156,2<<16|8)
    struct.pack_into(order+"I",buf,172,13<<18)
    return buf


class Reader(unittest.TestCase):
    def test_poses_and_skip(self):
        for order in ("<",">"):
            src = fixture(order)
            pose, = pixels.poses(src,order)
            self.assertEqual(pose.placement,(8,2,-3,4))
            self.assertEqual(pixels.decode(src,order,pose),bytes([1,0,1,0,0,0,0,0,0,1,0,1,0,0,0,0]))
            with self.assertRaises(ValueError):
                pixels.decode(src[:175],order,pose)
            struct.pack_into(order+"I",src,172,1<<26)
            with self.assertRaises(ValueError):
                pixels.decode(src,order,pose)

    def test_preference_guards_and_improvement(self):
        a = bytes([1]*4+[3]*4)*4
        pal = struct.pack("<4H",0,1057,2114,3171)
        rules = packs.SPEC["textures"]
        cases = [(a,"identical"),(b"\x00"+a[1:],"silhouette"),(b"\xff"+a[1:],"palette"),
                 (bytes([2])*len(a),"disc"), (bytes([1,1,1,2,2,3,3,3,1,1,1,2,2,3,3,3,
                                                      1,1,2,2,2,2,3,3,1,1,1,2,2,3,3,3]),"cartridge")]
        for b, expected in cases:
            choice,_ = pixels.prefer(a,b,8,pal,rules)
            self.assertEqual(choice,expected)

    def test_txd_nibbles_and_clut(self):
        tile = struct.pack("<III4H",1,1,1<<31,4,2,128,0)+bytes.fromhex("10325476")
        sheet = tile + struct.pack("<HH16H",16,132,*range(16))
        face = struct.pack("<5H",128,0,0,0,4)
        key, table, w, h, depth, values, rgb = next(pixels.level_tiles(sheet,face))
        self.assertEqual((key,table,w,h,depth),(128,132,4,2,0))
        self.assertEqual(values,bytes(range(8)))
        self.assertEqual(len(rgb),32)
        self.assertEqual(list(pixels.level_tiles(sheet,bytes(16))),[])
        with self.assertRaises(ValueError):
            list(pixels.level_tiles(sheet[:-1],face))

    def test_wmd_loop_and_padding(self):
        wmd = bytearray(80)
        wmd[:4] = b"SPSX"
        struct.pack_into("<6H",wmd,36,0,0,0,0,2,12)
        for n,size in enumerate((32,16)):
            struct.pack_into("<I",wmd,60+n*12,size)
        data = bytearray(2048+48)
        struct.pack_into("<HHH",data,0,2,0,1)
        data[2049] = 1
        data[2081] = 3
        self.assertEqual([(i,len(d),loop) for i,d,loop in packs.recordings(wmd,data)],
                         [(0,16,False),(1,16,True)])
        data[2081] = 0
        with self.assertRaises(ValueError):
            list(packs.recordings(wmd,data))

    def test_movie_interleave(self):
        src = bytearray(2352*3)
        for i,k in enumerate((0,2)):
            pos=k*2352
            src[pos+24:pos+30] = b"\x60\x01\x01\x80\0\0"
            struct.pack_into("<IIHH4xH",src,pos+32,1+i,1000,256,240,6)
        e = SimpleNamespace(size=2048*3,lba=0,path="/TEST.STR")
        r = packs.profile(io.BytesIO(src),e)
        self.assertEqual((r["frames"],r["gate"],r["stop"]),(2,18,3))
        src[2*2352+32]=4
        with self.assertRaises(ValueError):
            packs.profile(io.BytesIO(src),e)

    def test_overlays(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertEqual(work.sha(psx.bios_source(Path(d))),psx.BIOS_FIXED)
            result = overrides.presentation(Path(d))
            self.assertEqual(len(result),4)
            self.assertIn("mkz_upload_movie",result[work.PSY/"runtime/gpu_hw.c"].read_text())
            a = Path(d)/"a"
            a.write_text("changed\n")
            bad = Path(d)/"patch"
            bad.write_text("--- a/runtime/a\n+++ b/runtime/a\n@@ -1 +1 @@\n-expected\n+no\n")
            with self.assertRaises(ValueError):
                overrides.overlay(a,bad)

    def test_manifest_and_presentation(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d).resolve()
            token=packs.key("movies",False)
            base=root/"assets/packs"
            folder=base/("movies-"+token[:16])
            folder.mkdir(parents=True)
            path=folder/packs.PROFILE
            path.write_bytes(b"demo")
            stamp=folder/"pack.json"
            work.save(stamp,dict(key=token,files=packs.manifest(folder),summary={"count":1}))
            work.save(base/"movies.json",dict(key=token,paired=False,digest=work.sha(stamp)))
            with patch.dict(os.environ,OPENMKZERO_FULLSCREEN="1",OPENMKZERO_CINEMA="inherited"):
                args,env=library.presentation(root)
                self.assertNotIn("OPENMKZERO_CINEMA",env)
                self.assertNotIn("OPENMKZERO_FULLSCREEN",env)
                args,env=library.presentation(root,"movies",True)
                self.assertEqual(env["OPENMKZERO_CINEMA"],str(path))
            path.write_bytes(b"edited")
            self.assertIsNone(packs.cached(folder,token))
            with self.assertRaises(ValueError):
                library.presentation(root,"movies")
        for invalid in ("movies,movies","../sounds","all,textures",","):
            with self.assertRaises(ValueError):
                library.selected(invalid)

    def test_portable_allowlist(self):
        for name in ("app/../game","C:/users","/p","..\\bin"):
            with self.assertRaises(ValueError):
                package.safe(name)
        for path in ("inputs/a","play/OpenMKZero.exe","docs/screenshots/launcher.png","psyq-recomp/tools/linux/font.ttf"):
            self.assertFalse(package.runtime_source(path))
        self.assertTrue(package.runtime_source("psyq-recomp/tools/psxagent.py"))
        self.assertTrue(package.runtime_source("r4300-recomp/NOTICE"))

    def test_launcher_artwork(self):
        self.assertEqual({"launcher/"+f for f in gui.ART},set(package.ARTWORK))
        self.assertNotIn("launcher/unreviewed.png",package.APPROVED_PNG)
        for name,expected in package.ARTWORK.items():
            self.assertEqual(work.sha(work.ROOT/name),expected)
            self.assertTrue(package.runtime_source(name))
        for name in package.SCREENS:
            self.assertFalse(package.runtime_source("docs/screenshots/"+name))


class Protocol(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.session=mcp.Session(Path(self.tmp.name))
        self.addCleanup(self.session.close)

    def send(self, method, **params):
        return mcp.dispatch(self.session,dict(jsonrpc="2.0",id=1,method=method,params=params))

    def test_lifecycle(self):
        self.assertIn("error",self.send("tools/list"))
        info=self.send("initialize",protocolVersion="2025-06-18")["result"]
        self.assertEqual(info["protocolVersion"],"2025-06-18")
        self.assertIsNone(mcp.dispatch(self.session,{"jsonrpc":"2.0","method":"notifications/initialized"}))
        tools=self.send("tools/list")["result"]["tools"]
        self.assertEqual(len(tools),len(mcp.INPUTS))
        result=self.send("tools/call",name="status")["result"]
        self.assertNotIn("work",json.loads(result["content"][0]["text"]))
        self.assertIn("error",self.send("tools/call",name="shell"))

    def test_bounded_controls(self):
        invalid=[("psx_step",{"frames":0}),("psx_step",{"frames":True}),("psx_step",{"frames":3601}),
                 ("psx_step",{"frames":1,"buttons":["right","right"]}),("psx_start",{"path":"file"}),
                 ("psx_render",{"scale":8}),("psx_render",{"driver":"unknown"}),
                 ("n64_replay",{"scene":"../other"}),("n64_play",{"holds":[{"frames":10,"buttons":["poke"]}]}),
                 ("port_start",{"place":"6/1"}),("port_step",{"frames":3601}),("port_save",{"name":"../other"}),
                 ("port_window",{"route":"temple_2","scale":10}),("port_window",{"route":"temple_2","seconds":600})]
        for name, args in invalid:
            with self.assertRaises(ValueError):
                self.session.call(name,args)
        with self.assertRaises(ValueError):
            mcp.n64_route("boot",[dict(frames=1000)]*2)
        with self.assertRaises(ValueError):
            self.session.call("psx_state",{})
        with self.assertRaises(ValueError):
            self.session.call("port_look",{})

    def test_full_run_is_one_session_of_pad_input(self):
        text=(mcp.ROOT/"checks/routes/unassisted.txt").read_text(encoding="utf-8")
        calls=mcp.playthrough_calls(text)
        self.assertEqual(calls[:2],[("status",{}),("port_start",dict(place="new",safe=False,films=True))])
        self.assertEqual(calls[-1],("port_stop",{}))
        frame=2101
        looks=[]
        for name,args in calls[2:-1]:
            self.assertIn(name,("port_step","port_look"))
            mcp.validate(args,mcp.INPUTS[name])
            if name=="port_step":
                frame+=args["frames"]
            else:
                looks.append(frame)
        self.assertEqual(frame,216288)
        self.assertIn(37586,looks)
        self.assertIn(191358,looks)
        self.assertEqual(looks[-1],frame)
        for extra in ("# health: keep","# level: 9/9","5000 poke 0x80000000=0x00000000","2107 left+right 9"):
            with self.assertRaises(ValueError):
                mcp.playthrough_calls(text.replace("2107 right+r2 200",extra))

    def test_playthrough_receipt_requires_the_actual_ending(self):
        # Condensed responses at the required frames, with one sample during each fight.
        frames = {f: {"level": level} for f, level in mcp.LEVEL_STARTS.items()}
        frames[2101].update(experience=0, stage=1)
        frames[189736] = {"amulet_taken": True}
        for f, hp in zip((190112, 190208, 190374, 190542, 190742, 190940), (498, 398, 298, 198, 98, 0)):
            frames[f] = {"opponents": [{"who": "giant Shinnok", "health": hp}]}
        frames[191358] = {"escape": 2}
        frames[191608] = {"at": "ending", "bonus": True}
        frames[208908] = {"at": "ending", "bonus": True}
        frames[216288] = {"at": "menu"}
        calls, rows = [], []
        previous = 2101
        for at, state in frames.items():
            state.update(frame=at, buttons=[])
            if at < 191608:
                state.update(hero={"health":166}, difficulty=2, lives=2, credits=1)
            calls.extend([("port_step",dict(frames=at-previous, buttons=[])), ("port_look",{})])
            rows.extend([{"state":state}, {"state":state}])
            previous = at
        self.assertEqual(mcp.check_playthrough(calls,rows),frames)
        for at, field, bad in ((2101,"experience",900), (81066,"lives",1), (104196,"difficulty",1),
                               (128376,"credits",0), (151800,"level","Bridge"), (189736,"amulet_taken",False),
                               (190940,"opponents",[]), (191358,"escape",1), (208908,"bonus",False), (216288,"at","ending")):
            with self.subTest(at=at,field=field):
                original = frames[at][field]
                frames[at][field] = bad
                with self.assertRaises(ValueError):
                    mcp.check_playthrough(calls,rows)
                frames[at][field] = original

    def test_pad_sequence(self):
        end,route=mcp.n64_route("boot",[{"frames":10},{"frames":5,"buttons":["a","right"]}])
        self.assertEqual((end,route),(15,"0 10 0000\n10 15 8100\n"))


class Native(unittest.TestCase):
    def test_filters_and_movie_history(self):
        try:
            cc=work.compiler()
        except ValueError as exc:
            self.skipTest(str(exc))
        with tempfile.TemporaryDirectory() as tmp:
            binary=Path(tmp)/("test"+work.EXE)
            subprocess.run([cc,"-std=c11","-Wall","-Wextra","-Werror","-ffp-contract=off","-D_CRT_SECURE_NO_WARNINGS",
                            work.ROOT/"tests/filters.c", "-o", binary, *([] if work.WINDOWS else ["-lm"])],
                           cwd=tmp,timeout=45,check=True)
            subprocess.run([binary],cwd=tmp,timeout=15,check=True)


if __name__=="__main__":
    unittest.main()
