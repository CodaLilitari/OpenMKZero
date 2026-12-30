"""Build the original Windows front end outside the checkout. No development SDK on end-user machines."""
from __future__ import annotations

import os
from pathlib import Path
import subprocess
import sys
import tempfile
from work import ROOT, WINDOWS, atomic, files_id, run, sha

SOURCES = ROOT / "launcher"
TITLE = "OpenMKZero Launcher.exe"
ART = ("MoonGate.png", "Frost.png")


def window_inputs(source):
    """Keep the installed and test executables on exactly the same art and code."""
    return [*(f"/resource:{source / name},OpenMKZero.{name}" for name in ART),
            source/"Ice.cs", source/"Temple.cs", source/"Menu.cs", source/"Keyboard.cs", source/"Launcher.cs"]


def compile_gui(dest, source=SOURCES):
    csc = Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe"
    flags = [csc, "/nologo", "/platform:x64", "/optimize+", "/codepage:65001", "/warnaserror+"]
    dest.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as scratch:
        root = Path(scratch)
        ico, icon, exe = root/"Ice.ico", root/"Ice.exe", root/TITLE
        run([*flags, "/target:exe", "/out:"+str(icon), source/"Ice.cs", source/"Icon.cs"], root, timeout=60)
        run([icon, ico], root, timeout=60)
        run([*flags, "/target:winexe", "/r:System.Web.Extensions.dll", "/win32icon:"+str(ico),
             "/win32manifest:"+str(source/"Launcher.manifest"), "/out:"+str(exe),
             *window_inputs(source)], root, timeout=60)
        exe.replace(dest)


def start(work, capture):
    if not WINDOWS:
        raise ValueError("Use the CLI outside Windows")
    runtime = ROOT / "runtime/python/python.exe"
    if runtime.is_file() and (ROOT/"portable.json").is_file():
        binary = ROOT.parent/TITLE
    else:
        binary = work/"launcher"/TITLE
        receipt = binary.with_suffix(".txt")
        signature = files_id([*SOURCES.glob("*.cs"), *(SOURCES/name for name in ART),
                              SOURCES/"Launcher.manifest", Path(__file__)])
        if (not receipt.is_file() or not binary.is_file() or
                receipt.read_text() != signature+" "+sha(binary)):
            compile_gui(binary)
            atomic(receipt, signature+" "+sha(binary))
        # A shortcut for this checkout. Always use the interpreter that built it.
        atomic(work/"OpenMKZero Launcher.cmd",
               '@echo off\r\nsetlocal DisableDelayedExpansion\r\n' +
               'set "OPENMKZERO_WORK=%~dp0."\r\n' +
               'start "" "%~dp0launcher\\'+TITLE+'" --root "' + str(ROOT).replace("%", "%%") +
               '" --python "' + str(Path(sys.executable).resolve()).replace("%", "%%") + '"\r\n')
    command = [binary, "--root", ROOT, "--python", sys.executable]
    if capture:
        command.extend(["--capture", capture])
    work.mkdir(parents=True, exist_ok=True)
    return subprocess.call(command, cwd=work, env=dict(os.environ, OPENMKZERO_WORK=str(work)),
                           timeout=90 if capture else None)
