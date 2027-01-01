"""OpenMKZero input-only tests. One private game session per stdio process. No listeners."""
from __future__ import annotations

import base64
import contextlib
import io
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import cartridge
import cartcheck
import enhanced
import library
import media
import native
import portplay
import psx
from portplay import TimedAgent
from psxagent import AgentError, BUTTONS, schedule
from psxmcp import frame_png
from work import ROOT, MEDIA, atomic, digest, save

VERSIONS = ("2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05")
PIN = json.loads((ROOT / "checks/temple.json").read_bytes())
CART = json.loads((ROOT / "checks/n64.json").read_bytes())
SCENES = {label:int(k) for k, (label, _) in PIN["agent_checkpoints"].items()}
PAD = {"a":0x8000, "b":0x4000, "z":0x2000, "start":0x1000,
       "up":0x800, "down":0x400, "left":0x200, "right":0x100,
       "l":0x20, "r":0x10, "c_up":8, "c_down":4, "c_left":2, "c_right":1}


def choice(values):
    return {"type":"string", "enum":list(values)}


def integer(low, high):
    return {"type":"integer", "minimum":low, "maximum":high}


def buttons(keys):
    return {"type":"array", "items":choice(keys), "uniqueItems":True, "maxItems":len(keys)}


def yes_or_no():
    return {"type":"boolean"}


def schema(props=None, required=()):
    return {"type":"object", "properties":props or {}, "required":list(required), "additionalProperties":False}


def tool(name, description, inputs=None):
    return dict(name=name, description=description, inputSchema=inputs or schema())


TOOLS = [
    tool("status", "Inspect the installed US players, pack counts and paused session. Does not build or import media."),
    tool("port_start", "Start the native port fresh, replacing any paused run, and go through its menus until Sub-Zero can act. "
         "place is level/stage: 0 Temple, 1 Wind, 2 Water, 3 Earth, 4 Prison, 5 Fire, 8 Bridge, 9 Fortress. safe keeps him alive. films enables disc movies. Both default to false. Returns where everybody is and a PNG. No memory card.",
         schema({"place":choice(["new",*portplay.PLACES]), "safe":yes_or_no(), "films":yes_or_no()})),
    tool("port_step", "Hold a button chord in the native port for 1 to 3600 frames, 60 to a second. Omit buttons to release everything. "
         "r2 runs, l2 turns, l1 uses things, r1 blocks, square and cross punch, triangle and circle kick. Returns where everybody is then, and a PNG if picture is true.",
         schema({"frames":integer(1,3600), "buttons":buttons(BUTTONS), "picture":yes_or_no()}, ["frames"])),
    tool("port_look", "Where everybody is in the native port, and a PNG. No frame advance. around adds nearby floors, ropes, levers, hazards and pickups, inventory IDs and lock bits.",
         schema({"around":yes_or_no()})),
    tool("port_save", "Keep the buttons pressed so far as a route in the work folder. tools/port.py compare NAME plays it beside the original, and port_window shows it.",
         schema({"name":{"type":"string", "pattern":"^"+portplay.NAME+"$"}}, ["name"])),
    tool("port_window", "Play a route of checks/routes or of port_save in a real window for up to a minute, at normal speed and with sound. Returns the renderer, how evenly the pictures came and the last one.",
         schema({"route":{"type":"string", "pattern":"^"+portplay.NAME+"$"}, "seconds":integer(5,60), "driver":choice(enhanced.DRIVERS),
                 "scale":integer(1,9), "wide":yes_or_no(), "pictures":choice(native.PICTURES)}, ["route"])),
    tool("port_stop", "Stop and discard the paused run of the native port."),
    tool("psx_start", "Start fresh, replacing the previous paused PS1 run. Optionally replay to a verified scene using only buttons. No memory card.",
         schema({"scene":choice(["boot",*SCENES]), "pad":choice(["reference","native"])})),
    tool("psx_step", "Hold a PS1 button chord for 1 to 3600 frames. Omit buttons to release everything.",
         schema({"frames":integer(1,3600), "buttons":buttons(BUTTONS)}, ["frames"])),
    tool("psx_state", "Read the current frame number, virtual cycles and held buttons."),
    tool("psx_capture", "Return the current unscaled PS1 frame as a PNG plus its PPM digest. No frame advance."),
    tool("psx_stop", "Stop and discard the paused run. Start again to replay a checkpoint."),
    tool("psx_audio", "Run the original and enhanced Temple mixes, validate timing, and return peak, frame counts and digests. Requires a sound pack. Discards audio."),
    tool("psx_render", "Run an independent widescreen GPU replay. Optional packs require all three to be installed. Returns a PNG and timing receipt.",
         schema({"scene":choice(enhanced.SCENES), "driver":choice(enhanced.DRIVERS),
                 "scale":{"type":"integer", "enum":list(enhanced.SCALES)}, "packs":{"type":"boolean"},
                 "edges":{"type":"boolean"}})),
    tool("n64_replay", "Verify a Nintendo 64 replay from boot. Return its PNG, timing and stereo mix metrics. The silent scene skips sound tasks.",
         schema({"scene":choice(CART), "sdl":{"type":"boolean"}})),
    tool("n64_play", "Replay from boot or Temple with consecutive digital button holds, up to 1800 additional frames. Returns the last frame and audio metrics.",
         schema({"start":choice(["boot","temple"]),
                 "holds":{"type":"array", "items":schema({"frames":integer(1,1800),"buttons":buttons(PAD)},["frames"]),
                          "minItems":1,"maxItems":96}}, ["holds"])),
]
INPUTS = {t["name"]:t["inputSchema"] for t in TOOLS}


def validate(value, rule, key="arguments"):
    kind = rule["type"]
    if type(value) is not {"object":dict,"array":list,"integer":int,"string":str,"boolean":bool}[kind]:
        raise ValueError(f"Expected {kind} for {key}")
    if "enum" in rule and value not in rule["enum"] or "pattern" in rule and not re.search(rule["pattern"], value):
        raise ValueError(f"Unknown {key}")
    if kind=="object":
        if set(value)-rule["properties"].keys() or set(rule["required"])-value.keys():
            raise ValueError(f"Unexpected or missing field in {key}")
        for name, part in value.items():
            validate(part, rule["properties"][name], name)
    elif kind=="array":
        if not rule.get("minItems",0)<=len(value)<=rule["maxItems"]:
            raise ValueError(f"Invalid number of {key}")
        for item in value:
            validate(item, rule["items"], key)
        if rule.get("uniqueItems") and len(set(value))!=len(value):
            raise ValueError(f"Repeated {key}")
    elif kind=="integer" and "minimum" in rule and not rule["minimum"]<=value<=rule["maximum"]:
        raise ValueError(f"Out of range {key}")


def checkpoint(game, scene, native):
    target = SCENES[scene]
    script = (ROOT/"checks"/PIN["route"]).read_text()
    for command, count, bits in schedule(script, 0):
        if command!="step":
            raise ValueError("Button-only route required")
        until = min(game.frame+count, target)
        while game.frame<until:
            next_frame = min([until]+[n for n in PIN["agent_stops"] if game.frame<n<until])
            game.step(next_frame-game.frame, bits=bits)
            if next_frame!=game.frame:
                raise AgentError("Replay missed a checkpoint")
        if game.frame==target:
            expected = PIN["agent_checkpoints"][str(target)][1]
            if native and scene=="damage":
                expected = PIN["native_pad"]["damage"]
            ppm = game.shot()
            if digest(ppm)!=expected:
                raise AgentError(f"{scene} visual reference changed")
            return expected, frame_png(ppm)[0]
    raise AgentError("Scene was not reached")


def n64_route(start, holds):
    count = 0
    lines = []
    if start=="temple":
        count = CART["temple"]["frames"]
        lines.append((ROOT/"checks"/CART["temple"]["route"]).read_text().rstrip())
    if sum(h["frames"] for h in holds)>1800:
        raise ValueError("Combined holds exceed 1800 frames")
    for hold in holds:
        end = count + hold["frames"]
        keys = sum(PAD[k] for k in hold.get("buttons",[]))
        lines.append(f"{count} {end} {keys:04x}")
        count = end
    return count, "\n".join(lines)+"\n"


def n64_run(work, args, fixed):
    window = args.get("sdl", False)
    if not fixed:
        end, script = n64_route(args.get("start","temple"), args["holds"])
    player, cart = cartridge.ready(work, window)
    with tempfile.TemporaryDirectory(prefix="mkz-cart-") as d:
        folder = Path(d)
        if fixed:
            name = args.get("scene","temple")
            with contextlib.redirect_stdout(io.StringIO()):
                obj = cartcheck.run_case(folder, player, cart, name, CART[name], window)
            png = (folder/(name+("-window" if window else "")+".png")).read_bytes()
        else:
            path, frame = folder/"route.txt", folder/"frame.ppm"
            atomic(path,script)
            p = subprocess.run([player, cart, str(100000000 + end*6600000), folder/"events.tsv", "-",
                                frame, str(end), "--audio", path], cwd=folder, capture_output=True, timeout=240)
            if p.returncode or not frame.is_file():
                raise RuntimeError(f"Cartridge stopped before frame {end}")
            obj = json.loads(p.stdout)
            if (obj["stop"]!="frame" or obj["frames"]!=end or not obj["bootstrap"] or
                    obj["audio_skipped"] or obj["rsp"] != end + obj["audio"]["tasks"]):
                raise ValueError("Cartridge stopped early")
            ppm = frame.read_bytes()
            obj["sha256_ppm"] = digest(ppm)
            png = frame_png(ppm)[0]
        return {k:obj[k] for k in ("frames","steps","slot","audio_skipped","audio","audio_submitted",
                                   "sha256_ppm","readback")}, png


class Session:
    def __init__(self, work):
        self.work, self.game, self.pad, self.port = work, None, None, None
        self.initialized = False

    def close(self):
        runs, self.game, self.port = (self.game, self.port), None, None
        for run in runs:
            if run is not None:
                run.close()

    def state(self):
        if self.game is None:
            raise ValueError("Start a PlayStation session with psx_start")
        state = self.game.state
        return dict(frame=state["frame"], cycles=state["cycles"], pad=self.pad,
                    buttons=[button for n, button in enumerate(BUTTONS) if state["buttons"] & (1<<n)])

    def call(self, name, args):
        if name not in INPUTS:
            raise ValueError("Unknown tool")
        validate(args, INPUTS[name])
        if name=="status":
            info = library.status(self.work)
            del info["work"]
            info["session"] = self.state() if self.game else self.port.look() if self.port else None
            return info,None
        if name.startswith("port_"):
            return self.play_port(name, args)
        if name=="psx_stop":
            self.close()
            return {"stopped":True},None
        if name=="psx_start":
            self.close()
            check = psx.names(self.work)[0]
            psx.validate_build(self.work, [check], False)
            boot, disc = media.prepare_psx(self.work)
            self.pad = args.get("pad","reference")
            native = self.pad=="native"
            kw = dict(disable=["sio0"], options={"pad":"native"}) if native else {}
            self.game = TimedAgent(check, boot, disc, stack=MEDIA["psx"]["stack"], **kw)
            scene = args.get("scene","boot")
            if scene!="boot":
                try:
                    sha, png = checkpoint(self.game, scene, native)
                except Exception:
                    self.close()
                    raise
                return dict(self.state(),scene=scene,sha256_ppm=sha),png
            return self.state(),None
        if name=="psx_audio":
            return enhanced.audio_check(self.work),None
        if name=="psx_render":
            driver = args.get("driver","direct3d12" if os.name=="nt" else "vulkan")
            return enhanced.render(self.work, args.get("scene","temple"), driver,
                                   args.get("scale",4), args.get("packs",False), args.get("edges",False))
        if name.startswith("n64_"):
            return n64_run(self.work,args,name=="n64_replay")
        state = self.state()
        if name=="psx_step":
            self.game.step(args["frames"], *args.get("buttons",[]))
            return self.state(),None
        if name=="psx_capture":
            ppm = self.game.shot()
            return dict(state,sha256_ppm=digest(ppm)),frame_png(ppm)[0]
        return state,None


    def play_port(self, name, args):
        if name=="port_stop":
            self.close()
            return {"stopped":True},None
        if name=="port_window":
            return portplay.window(self.work, **args)
        if name=="port_start":
            self.close()
            place = args.get("place","new")
            self.port = portplay.Game(self.work, None if place=="new" else place, args.get("safe",False), args.get("films",False))
            try:
                return self.port.begin(),frame_png(self.port.shot())[0]
            except Exception:
                self.close()
                raise
        if self.port is None:
            raise ValueError("Start the native port with port_start")
        if name=="port_save":
            self.port.save(args["name"])
            return {"route":args["name"],"compare":"python -B tools/port.py compare "+args["name"]},None
        if name=="port_step":
            self.port.step(args["frames"], *args.get("buttons",[]))
        look = name=="port_look" or args.get("picture")
        return self.port.look(args.get("around",False)),frame_png(self.port.shot())[0] if look else None


def failure(rid, code, text):
    return {"jsonrpc":"2.0", "id":rid, "error":{"code":code, "message":text}}


def dispatch(session, item):
    if not isinstance(item,dict) or item.get("jsonrpc")!="2.0" or not isinstance(item.get("method"),str):
        return failure(None,-32600,"Invalid request")
    if "id" not in item:
        return None
    method, rid, params = item["method"], item["id"], item.get("params",{})
    if type(rid) not in (int,str):
        return failure(None,-32600,"Invalid request ID")
    if not isinstance(params,dict):
        return failure(rid,-32602,"Expected an object for params")
    if method=="initialize":
        offered = params.get("protocolVersion")
        session.initialized = True
        result = {"protocolVersion":offered if offered in VERSIONS else VERSIONS[0],
                  "capabilities":{"tools":{"listChanged":False}},
                  "serverInfo":{"name":"openmkzero","version":library.VERSION},
                  "instructions":"Use status first. All game actions are local, input-only and start without an existing save."}
    elif method=="ping":
        result = {}
    elif not session.initialized:
        return failure(rid,-32002,"Initialize first")
    elif method=="tools/list":
        result = {"tools":TOOLS}
    elif method=="tools/call":
        name = params.get("name")
        if not isinstance(name,str) or name not in INPUTS:
            return failure(rid,-32602,"Unknown tool")
        try:
            obj, png = session.call(name,params.get("arguments",{}))
            content = [{"type":"text","text":json.dumps(obj,separators=(",",":"))}]
            if png:
                content.append({"type":"image","mimeType":"image/png","data":base64.b64encode(png).decode("ascii")})
            result = {"content":content,"isError":False}
        except (OSError, ValueError, KeyError, TypeError, RuntimeError, subprocess.SubprocessError) as exc:
            if isinstance(exc,AgentError):
                session.close()
            message = str(exc).replace(str(session.work),"<work>").replace(str(ROOT),"<source>")
            result = {"isError":True,"content":[{"type":"text","text":message[:480]}]}
    else:
        return failure(rid,-32601,"Method not found")
    return {"jsonrpc":"2.0","id":rid,"result":result}


def serve(work):
    session = Session(work)
    try:
        while True:
            raw = sys.stdin.buffer.readline(65537)
            if not raw:
                break
            if len(raw)>65536:
                while raw and not raw.endswith(b"\n"):
                    raw = sys.stdin.buffer.readline(65537)
                result = failure(None,-32600,"Request exceeds 64 KiB")
            else:
                try:
                    request = json.loads(raw)
                except (ValueError,RecursionError):
                    result = failure(None,-32700,"Parse error")
                else:
                    try:
                        result = dispatch(session,request)
                    except Exception as exc:
                        print("Tool error:",type(exc).__name__,file=sys.stderr)
                        result = failure(request.get("id") if isinstance(request,dict) else None,-32603,"Internal error")
            if result is not None:
                print(json.dumps(result,separators=(",",":")),flush=True)
    finally:
        session.close()


def client(work):
    return dict(command=sys.executable,
                args=["-B",str(ROOT/"tools/openmkzero.py"),"--work",str(work),"mcp"])


def smoke(work):
    """Use a real pipe, including one rejected control. No application settings are modified."""
    local = library.status(work)
    calls = [("status",{}), ("psx_step",{"frames":0})]
    if local["native"]=="ready":
        calls += [("port_start",{"place":"3/1","safe":True}), ("port_step",{"frames":30,"buttons":["right"]}),
                  ("port_look",{"around":True}), ("port_stop",{})]
    if local["psx"]=="ready":
        calls += [("psx_start",{"scene":"temple"}), ("psx_state",{}),
                  ("psx_step",{"frames":8,"buttons":["right","triangle"]}), ("psx_capture",{}),
                  ("psx_stop",{})]
    if local["n64"]=="ready":
        calls += [("n64_replay",{"scene":"boot"}), ("n64_play",{"start":"boot","holds":[{"frames":1}]})]
    receipts = run_client(work, calls, "smoke", 300, rejected=1)
    for row in receipts:
        name, state = row["tool"], row["state"]
        if name=="port_start":
            began = state
        if name in ("port_step","port_look") and (state["frame"]!=began["frame"]+30 or state["buttons"]!=["right"] or
                                                  state["hero"]["x"]<=began["hero"]["x"]):
            raise ValueError("Sub-Zero did not walk to the right")
        if name in ("psx_step","psx_capture") and (state["frame"]!=3658 or state["buttons"]!=["right","triangle"]):
            raise ValueError("Expected an eight-frame button chord")
        if name=="n64_play" and state["sha256_ppm"]!=CART["boot"]["sha256_ppm"]:
            raise ValueError("Unexpected cartridge input frame")
        print(name,"OK",state.get("frame",state.get("frames","")),flush=True)
    save(work/"checks/mcp.json",dict(protocol="2025-06-18",tools=list(INPUTS),rejected_invalid=True,results=receipts))


def run_client(work, calls, client_name, timeout, rejected=None):
    """Send a sequence over a single stdio connection. Only smoke expects one rejected request."""
    items = [{"id":1, "method":"initialize", "params":{"protocolVersion":"2025-06-18","capabilities":{},
              "clientInfo":{"name":client_name,"version":library.VERSION}}},
             {"method":"notifications/initialized"}, {"id":2,"method":"tools/list"}]
    items.extend({"id":idx, "method":"tools/call", "params":{"name":tool_name,"arguments":args}}
                 for idx,(tool_name,args) in enumerate(calls,3))
    data = "".join(json.dumps(dict(row,jsonrpc="2.0"))+"\n" for row in items)
    cmd = client(work)
    test = subprocess.run([cmd["command"],*cmd["args"]], input=data.encode(), timeout=timeout,
                          cwd=work if work.is_dir() else ROOT, capture_output=True)
    if test.returncode:
        raise ValueError("MCP process failed: "+test.stderr[-400:].decode(errors="replace"))
    messages = [json.loads(line) for line in test.stdout.splitlines()]
    if ([m.get("id") for m in messages]!=list(range(1,len(items))) or
            any("result" not in m for m in messages) or messages[0]["result"]["protocolVersion"]!="2025-06-18" or
            messages[1]["result"]["tools"]!=TOOLS):
        raise ValueError("Unexpected MCP handshake or stdout")
    receipts = []
    for idx,((name,_),reply) in enumerate(zip(calls,messages[2:])):
        response = reply["result"]
        text = response["content"][0]["text"]
        if response.get("isError")!=(idx==rejected):
            raise ValueError("Unexpected "+name+" result: "+text[:256])
        if idx==rejected:
            if "Out of range" not in text:
                raise ValueError("Invalid hold was not rejected before input")
            continue
        state = json.loads(text)
        if name in ("psx_start","psx_capture","n64_replay","n64_play","port_start","port_look"):
            picture = response["content"][1]
            image = base64.b64decode(picture["data"],validate=True)
            if picture["mimeType"]!="image/png" or not image.startswith(b"\x89PNG\r\n\x1a\n"):
                raise ValueError("Invalid MCP frame")
            state["sha256_png"] = digest(image)
        receipts.append(dict(tool=name,state=state))
    return receipts


# A recorded controller run. The first part is Game.begin pressing Start at the title.
LEVEL_STARTS = {2101:"Temple", 20961:"Wind", 37586:"Earth", 55056:"Water", 81066:"Fire",
                104196:"Prison", 128376:"Bridge", 151800:"Fortress"}
FINAL_PICTURES = (189736, 190112, 190208, 190374, 190542, 190742, 190940, 191358, 191608, 208908, 216288)


def playthrough_calls(text):
    """The pad is the only control. Split holds for inspection without advancing an extra frame."""
    lines = text.splitlines()
    finish = FINAL_PICTURES[-1]
    if (lines[:2] != ["# US PlayStation: played step by step.", f"# frames: {finish}"] or
            lines[2:30] != [f"{f} start 6" for f in range(1, 1622, 60)]):
        raise ValueError("Expected the recorded New Game route")
    calls = [("status",{}), ("port_start",dict(place="new",safe=False,films=True))]
    frame = min(LEVEL_STARTS)
    pictures = iter(sorted([*LEVEL_STARTS, 86259, 148904, 174816, *FINAL_PICTURES]))
    picture = next(pictures)

    def hold(end, keys):
        nonlocal frame, picture
        while frame < end:
            if frame == picture:
                calls.append(("port_look",{"around":True}))
                picture = next(pictures)
            stop = min(end, picture, frame + 600)
            calls.append(("port_step",dict(frames=stop-frame, buttons=keys)))
            frame = stop

    for row in lines[30:]:
        start, chord, duration = row.split()
        keys = chord.split("+")
        if (not set(keys) <= set(BUTTONS) or len(set(keys)) != len(keys) or {"left","right"} <= set(keys) or
                {"up","down"} <= set(keys) or int(duration) <= 0 or not frame <= int(start) <= finish-int(duration)):
            raise ValueError("Invalid controller input: " + row)
        hold(int(start), [])
        hold(int(start)+int(duration), keys)
    hold(finish, [])
    return [*calls, ("port_look",{"around":True}), ("port_stop",{})]


def playthrough(work):
    player = native.names(work)[0]
    build = native.validate(work, [player])
    route = (ROOT / "checks/routes/unassisted.txt").read_bytes()
    calls = playthrough_calls(route.decode("utf-8"))
    print("Playing through all eight levels over MCP. This takes several minutes.", flush=True)
    rows = run_client(work, calls, "playthrough", 7200)
    pictures = check_playthrough(calls, rows)
    path = work / "checks/mcp-playthrough.json"
    save(path, dict(route=digest(route), player=build["binaries"][player.name], calls=len(calls), pictures=pictures))
    print("New Game through the bonus ending and back to the title. Saved",path)


def check_playthrough(calls, rows):
    frame = min(LEVEL_STARTS)
    pictures = {}
    for (name, args), row in zip(calls, rows, strict=True):
        state = row["state"]
        if name=="status":
            if state.get("session") is not None:
                raise ValueError("Expected an idle test server")
            continue
        if name=="port_stop":
            if not state.get("stopped"):
                raise ValueError("The test session did not close")
            continue
        frame += args.get("frames", 0)
        if state.get("frame") != frame or (name=="port_step" and set(state["buttons"]) != set(args["buttons"])):
            raise ValueError(f"Unexpected frame or buttons at {frame}")
        if "hero" in state and (state["difficulty"] != 2 or state["lives"] != 2 or state["credits"] != 1 or state["hero"]["health"] <= 0):
            raise ValueError(f"Changed difficulty, lost life or used credit at {frame}")
        if name=="port_look":
            pictures[frame] = state
    for at, level in LEVEL_STARTS.items():
        if pictures.get(at,{}).get("level") != level or "hero" not in pictures[at]:
            raise ValueError(f"Expected {level} at frame {at}")
    start = pictures[min(LEVEL_STARTS)]
    if start.get("stage") != 1 or start.get("experience") != 0 or start["hero"]["health"] != 166:
        raise ValueError("Expected a fresh start in the Temple")
    amulet, *hits, gate, ending, bonus, title = (pictures.get(f,{}) for f in FINAL_PICTURES)
    health = [next((foe["health"] for foe in state.get("opponents",[]) if foe["who"]=="giant Shinnok"), None) for state in hits]
    if (not amulet.get("amulet_taken") or health != [498,398,298,198,98,0] or gate.get("escape") != 2 or
            not all(s.get("at")=="ending" and s.get("bonus") for s in (ending, bonus)) or title.get("at") != "menu"):
        raise ValueError("The run did not complete the giant fight, bonus films and return to the title")
    return pictures


def main(work, args):
    if args.write_config:
        path = work/"openmkzero.mcp.json"
        save(path,dict(mcpServers=dict(openmkzero=client(work))))
        print("Saved",path)
    elif args.smoke:
        smoke(work)
    elif args.playthrough:
        playthrough(work)
    else:
        serve(work)
    return 0
