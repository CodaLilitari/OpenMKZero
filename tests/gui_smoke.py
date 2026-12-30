"""Test the actual WinForms controls offscreen. Optional install uses a fresh disposable work area."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"tools"))
from work import ROOT, workspace
from gui import window_inputs


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--work",type=Path,required=True)
    p.add_argument("--kit",type=Path,help="extracted directory containing the portable launcher")
    p.add_argument("--psx",type=Path)
    p.add_argument("--n64",type=Path)
    p.add_argument("--compare",action="store_true",help="verify both report variants during a fresh install")
    args = p.parse_args()
    if (args.psx or args.n64 or args.compare) and not (args.psx and args.n64 and args.kit):
        p.error("Full install test requires --kit, --psx and --n64")
    work = workspace(args.work)
    out = work/"checks/gui"
    out.mkdir(exist_ok=True,parents=True)
    root = args.kit.resolve()/"app" if args.kit else ROOT
    python = root/"runtime/python/python.exe" if args.kit else sys.executable
    csc = Path(os.environ["SystemRoot"])/"Microsoft.NET/Framework64/v4.0.30319/csc.exe"
    # An interrupted player may still have its trace open on Windows. Preserve
    # the real test failure if Windows can't remove that file immediately.
    with tempfile.TemporaryDirectory(dir=out, ignore_cleanup_errors=True) as td:
        tmp = Path(td)
        exe = tmp/"Test.exe"
        subprocess.run([csc,"/nologo","/platform:x64","/target:exe","/main:OpenMKZero.GuiTest","/codepage:65001",
                        "/warnaserror+","/r:System.Web.Extensions.dll","/out:"+str(exe),
                        *window_inputs(root/"launcher"),ROOT/"tests/LauncherSmoke.cs"],
                       cwd=tmp,check=True,timeout=60)
        library = tmp/"First run" if args.psx else work
        argv = [exe,root,python,out,tmp/"preferences"]
        if args.psx:
            argv += [args.psx.resolve(strict=True),args.n64.resolve(strict=True)]
            if args.compare:
                argv += ["--compare"]
        try:
            # Fresh media installs include the full replay suite and optional pack comparisons.
            timeout = 90*60 if args.psx else 25*60
            subprocess.run(argv,cwd=tmp,env=dict(os.environ,OPENMKZERO_WORK=str(library)),check=True,timeout=timeout)
        except (subprocess.CalledProcessError,subprocess.TimeoutExpired):
            log = library/"launcher/last-run.log"
            if args.psx and log.is_file():
                # The temporary library goes away on exit. Retain the failing command's log locally.
                failure = out/"install-failure.log"
                failure.write_bytes(log.read_bytes())
                print("Last launcher log saved to",failure,file=sys.stderr)
            raise


if __name__=="__main__":
    main()
