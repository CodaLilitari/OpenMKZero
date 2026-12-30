"""Assemble a Windows launcher kit and submodule-complete source ZIP from one Git commit."""
from __future__ import annotations

import argparse
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import tempfile
import zipfile

import gui
import psx
from work import ROOT, atomic, digest, save, sha, verified, workspace

PYTHON = "d1f04d990aee1253d8569e8e5104e30fa9f5fa830899f14843448872d936a2cf"
COMPILER = "3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797"
KIT = "llvm-mingw-20261215-ucrt-x86_64"
PROJECTS = ("psyq-recomp","r4300-recomp")
NOTICES = ("LICENSE", "LICENSE-ADDENDUM.md", "NOTICE")
FORBIDDEN = {".bin",".cue",".chd",".zip",".iso",".z64",".v64",".n64",".ovr",".str",".ram",".mcd",
             ".txp",".mkz",".htm",
             ".sav",".sra",".ppm",".bmp",".tim",".wav",".mp3",".srm",".dll",".exe",".o",".obj",".pyc"}
SCREENS = {
    "launcher.png", "enhancements.png", "test-lab.png", "temple.png",
    "cinema.png", "n64.png", "native-fire.png", "wind-43.png",
    "wind-wide.png", "water-base.png", "water-hd.png", "bridge-4k.png",
    "film-original.png", "film-enhanced.png", "keyboard.png",
}
# Original illustrations. The renderer embeds these in the executable.
ARTWORK = {
    "launcher/MoonGate.png": "bb9c006656ed8c4bef35282b645b9da190249be2328409ea6324ea3a1462233d",
    "launcher/Frost.png": "eb4bb18e0c4e9db36a9631fb67555e4e7d4e1864ba37b8cccf3abf244cd756d8",
}
APPROVED_PNG = set(ARTWORK) | {"docs/screenshots/"+name for name in SCREENS}


def git(path, *args):
    return subprocess.run(["git","-C",path,*args],check=True,capture_output=True,timeout=50).stdout


def safe(name):
    path = PurePosixPath(name)
    if not name or ":" in name or "\\" in name or path.is_absolute() or ".." in path.parts:
        raise ValueError(f"Unsafe file name {name!r}")
    return path


def collect():
    """Read only the committed trees. Submodules use gitlink commits, never the current branch tip."""
    rev = git(ROOT,"rev-parse","--verify","HEAD^{commit}").decode().strip()
    ids = {}
    for row in git(ROOT,"ls-tree",rev,"--",*PROJECTS).decode().splitlines():
        mode, kind, oid, path = row.split()
        if mode!="160000" or kind!="commit" or not re.fullmatch("[0-9a-f]{40}",oid):
            raise ValueError("Invalid submodule reference")
        ids[path]=oid
    if set(ids)!=set(PROJECTS):
        raise ValueError("Missing submodules")
    source = {}
    for prefix, oid in [("",rev), *ids.items()]:
        data = git(ROOT/prefix,"archive","--format=zip",oid)
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for item in z.infolist():
                if item.is_dir():
                    continue
                name = (PurePosixPath(prefix)/safe(item.filename)).as_posix()
                path = PurePosixPath(name)
                if (path.suffix.lower() in FORBIDDEN or path.name.upper().startswith("SLUS_") or
                        ".git" in path.parts or (item.external_attr>>28)==10 or name in source or
                        (path.suffix.lower()==".png" and name not in APPROVED_PNG)):
                    raise ValueError("Unexpected file in source package: "+name)
                source[name] = z.read(item)
                if path.suffix.lower()==".html" and (name!="tools/compare.html" or
                        len(source[name])>65536 or source[name].count(b"@REPORT@")!=1):
                    raise ValueError("Only the empty comparison template can be packaged")
    for file, expected in ARTWORK.items():
        if digest(source.get(file,b""))!=expected:
            raise ValueError("Unexpected launcher illustration: "+file)
    for file in ("tools/package.py","tools/gui.py","tools/psx.py","tools/work.py"):
        if source[file]!=(ROOT/file).read_bytes():
            raise ValueError("Commit the packaging tools before assembling the release")
    return source, dict(commit=rev, submodules=ids)


def runtime_source(name):
    """Only sources needed for local generation, patches, GUI rebuild and checks."""
    for prefix in ("", "psyq-recomp/", "r4300-recomp/"):
        if name in (prefix+n for n in NOTICES):
            return True
    return (name.startswith(("tools/", "checks/", "src/", "port/", "symbols/", "recipes/", "patches/", "config/", "n64/",
                             "psyq-recomp/recomp/", "psyq-recomp/runtime/", "r4300-recomp/vr4300/",
                             "r4300-recomp/runtime/", "r4300-recomp/frontend/"))
            or name in ("r4300-recomp/r4300.py","psyq-recomp/tools/psxagent.py","psyq-recomp/tools/psxmcp.py",
                        "psyq-recomp/tools/psxdisc.py")
            or name.startswith("launcher/"))


def extract(archive, picks, dest):
    with zipfile.ZipFile(archive) as z:
        for original, rel in picks:
            filename = dest / safe(rel)
            filename.parent.mkdir(parents=True,exist_ok=True)
            with z.open(original) as src, filename.open("wb") as f:
                shutil.copyfileobj(src,f,1024*1024)


def deps(app, args):
    folder = app/"runtime"
    names = (app/"launcher/llvm-mingw-files.txt").read_text().splitlines()
    if not names or len(names)!=len(set(names)):
        raise ValueError("Invalid compiler subset")
    extract(verified(args.compiler,COMPILER),[(KIT+"/"+name,name) for name in names],folder/"cc")
    shutil.copyfile(app/"launcher/llvm-mingw-wrapper-LICENSE.txt",folder/"cc/llvm-mingw-wrapper-LICENSE.txt")
    with zipfile.ZipFile(verified(args.python,PYTHON)) as z:
        python_files = [(f.filename,f.filename) for f in z.infolist() if not f.is_dir()]
    extract(args.python,python_files,folder/"python")
    atomic(folder/"python/python313._pth", "python313.zip\n.\n../../tools\n../../psyq-recomp\n"
                                          "../../psyq-recomp/recomp\n../../psyq-recomp/tools\n../../r4300-recomp\n")
    with zipfile.ZipFile(verified(args.sdl,psx.SDK_HASH)) as z:
        sdl = [(name,name) for name in z.namelist() if name.startswith(psx.SDK+"/") and
               (name.startswith(psx.SDK+"/include/SDL3/") and name.endswith(".h") or
                name in (psx.SDK+"/lib/x64/SDL3.dll",psx.SDK+"/lib/x64/SDL3.lib",psx.SDK+"/LICENSE.txt"))]
    extract(args.sdl,sdl,folder)
    for rel in ("cc/bin/clang.exe","python/python.exe","python/LICENSE.txt",
                psx.SDK+"/lib/x64/SDL3.dll",psx.SDK+"/LICENSE.txt"):
        if not (folder/rel).is_file():
            raise ValueError(f"Incomplete dependency {rel}")


def assemble(root, source, metadata, args):
    app = root/"app"
    for filename, data in source.items():
        if runtime_source(filename):
            path = app/filename
            path.parent.mkdir(exist_ok=True,parents=True)
            path.write_bytes(data)
    deps(app,args)
    save(app/"portable.json",dict(metadata,python=PYTHON,compiler=COMPILER,SDL3=psx.SDK_HASH))
    # Compile from the packaged files with no system compiler on PATH, the whole native player included, which needs no disc.
    # This catches missing SDK headers before the first media-dependent check.
    with tempfile.TemporaryDirectory(dir=root.parent) as probe:
        env = dict(os.environ, PATH=os.environ["SystemRoot"]+"\\System32", TEMP=probe, TMP=probe,
                   PYTHONPATH="", PYTHONHOME="", CC="unavailable")
        subprocess.run([app/"runtime/python/python.exe", "-X", "utf8", "-B", "-c",
                        "import audition, native, pathlib; audition.build_probe(pathlib.Path.cwd()); "
                        "native.build(pathlib.Path.cwd() / 'native')"],
                       check=True, cwd=probe, env=env, timeout=600)
    gui.compile_gui(root/gui.TITLE,app/"launcher")
    for f in NOTICES:
        shutil.copyfile(app/f,root/f)
    atomic(root/"Read me.txt",source["launcher/Readme.txt"].replace(b"\n",b"\r\n"))
    atomic(root/"OpenMKZero CLI.cmd",'@echo off\r\nsetlocal DisableDelayedExpansion\r\n'
          '"%~dp0app\\runtime\\python\\python.exe" -X utf8 -B "%~dp0app\\tools\\openmkzero.py" %*\r\n'
          'exit /b %errorlevel%\r\n')


def package(args):
    out = workspace(args.out)
    out.mkdir(exist_ok=True,parents=True)
    source, metadata = collect()
    version = json.loads(source["config/release.json"])["version"]
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+(-preview\.[0-9]+)?",version):
        raise ValueError("Invalid version number")
    base = "OpenMKZero-v"+version
    names = [base+"-windows-x64.zip",base+"-source.zip",base+"-SHA256SUMS.txt"]
    for name in names:
        if (out/name).exists():
            raise FileExistsError("Use a fresh output directory")
    with tempfile.TemporaryDirectory(dir=out) as d:
        tmp = Path(d)
        root = tmp/base
        assemble(root,source,metadata,args)
        with zipfile.ZipFile(tmp/names[0],"w",compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
            for p in sorted(root.rglob("*")):
                if p.is_file():
                    z.write(p,p.relative_to(tmp).as_posix())
        with zipfile.ZipFile(tmp/names[1],"w",compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
            for filename,data in sorted(source.items()):
                z.writestr(base+"-source/"+filename,data)
        for name in names[:2]:
            with zipfile.ZipFile(tmp/name) as z:
                if z.testzip() is not None:
                    raise ValueError("Corrupt ZIP")
                print(name,len(z.infolist()),"files",(tmp/name).stat().st_size,"bytes",flush=True)
        sums = "".join(sha(tmp/name)+"  "+name+"\n" for name in names[:2])
        atomic(tmp/names[2],sums)
        print(sums,flush=True)
        for name in names:
            (tmp/name).rename(out/name)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("out","python","compiler","sdl"):
        parser.add_argument("--"+arg,required=True,type=Path)
    package(parser.parse_args())
