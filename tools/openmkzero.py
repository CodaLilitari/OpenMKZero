"""Local build, research and verification entry point."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import zipfile

sys.dont_write_bytecode = True
from work import MEDIA, workspace
import media
import native
import psx
import library


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--work", type=Path, default=os.getenv("OPENMKZERO_WORK", Path.home() / "OpenMKZero-work"),
                   help="dedicated folder outside any Git working tree")
    cmds = p.add_subparsers(dest="command", required=True)
    setup = cmds.add_parser("setup", help="verify US media and prepare private inputs")
    setup.add_argument("--psx", type=Path, help="US raw BIN, single-track CUE or ZIP")
    setup.add_argument("--n64", type=Path, help="US Z64, V64, N64 or ZIP")
    setup.add_argument("--build", action="store_true", help="also build the selected players: for a disc the native one")
    setup.add_argument("--recomp", action="store_true", help="with --build: the recompiled PS1 player instead")
    cmds.add_parser("status", help="inspect installed editions and local packs as JSON")
    launcher = cmds.add_parser("launcher", help="build and open the Windows launcher")
    launcher.add_argument("--capture", choices=("play", "psx", "n64", "packs", "lab"),
                          help="save a launcher-only PNG under checks instead of opening a window")
    recipes = cmds.add_parser("packs", help="prepare optional local PlayStation enhancements")
    recipes.add_argument("kind", nargs="?", choices=("all", *library.packs.KINDS), default="all")
    recipes.add_argument("--source", choices=("auto", "psx"), default="auto")
    recipes.add_argument("--force", action="store_true", help="regenerate even if a pack verifies")
    server = cmds.add_parser("mcp", help="run a local test server on stdin/stdout")
    mode = server.add_mutually_exclusive_group()
    mode.add_argument("--write-config", action="store_true", help="write a client configuration to the work folder")
    mode.add_argument("--smoke", action="store_true", help="exercise the stdio transport with installed players")
    mode.add_argument("--playthrough", action="store_true", help="play the full input-only native route over stdio, from New Game through the bonus ending")
    cmds.add_parser("assets", help="compare PS1 and N64 files and pose metadata")
    build = cmds.add_parser("build", help="build the native player, or with --recomp the recompiled PS1 player")
    build.add_argument("--recomp", action="store_true", help="translate the disc's program instead, as a reference and a second way to play")
    build.add_argument("--jobs", type=int, choices=range(1, 9), default=3)
    build.add_argument("--sdl", type=Path, help="Windows SDL3 VC SDK root")
    build.add_argument("--headless", action="store_true", help="skip SDL and build only what runs without a window")
    nbuild = cmds.add_parser("build-n64", help="translate and compile the US N64 cartridge")
    nbuild.add_argument("--jobs", type=int, choices=range(1, 9), default=3)
    nbuild.add_argument("--sdl", type=Path, help="Windows SDL3 VC SDK root")
    nbuild.add_argument("--headless", action="store_true", help="skip the N64 preview window")
    nplay = cmds.add_parser("play-n64", help="launch the N64 preview with cartridge audio")
    nplay.add_argument("--silent", action="store_true", help="skip sound tasks and use legacy AI timing")
    ncheck = cmds.add_parser("check-n64", help="verify N64 startup, Temple, input, stereo audio and SDL output")
    ncheck.add_argument("--headless", action="store_true")
    play = cmds.add_parser("play", help="launch the native port, or with --recomp the recompiled PS1 game")
    play.add_argument("--recomp", action="store_true", help="the recompiled player")
    play.add_argument("--pictures", choices=native.PICTURES, default=native.PICTURES[0],
                      help="how many a second: as many as the screen shows (60 to 240), 60, 30 with none in between, or shown as on the console")
    play.add_argument("--turning", choices=native.TURNING, default=native.TURNING[0], help="turn button only (default) or automatic turning")
    play.add_argument("--level", help="where a new game begins: a level, or a stage of it, as in 3 or 3/2")
    play.add_argument("--no-films", action="store_true")
    play.add_argument("--classic", action="store_true", help="the native port as the console showed and played it")
    play.add_argument("--packs", default="", help="all or any combination of textures,movies,sounds")
    play.add_argument("--fullscreen", action="store_true")
    play.add_argument("--edges", action="store_true", help="smooth high contrast corners and refine scene detail")
    play.add_argument("options", nargs=argparse.REMAINDER, help="player flags after --")
    ours = cmds.add_parser("check-native", help="play parts of every level with the native port and compare its memory with the original's")
    ours.add_argument("routes", nargs="*", help="routes in checks/native.json. Defaults to the short checks. Use unassisted for the full game.")
    ours.add_argument("--pictures", choices=native.PICTURES, default=native.PICTURES[0])
    ours.add_argument("--beside", action="store_true", help="translate the original and run it at the same time, instead of what is written down")
    check = cmds.add_parser("check", help="verify Temple and the recompiled PS1 build using digital input")
    check.add_argument("--headless", action="store_true")
    check.add_argument("--pad", choices=["both", "native", "reference"], default="both")
    gpu = cmds.add_parser("check-gpu", help="verify optional 4x PS1 SDL3 GPU readback")
    gpu.add_argument("--driver", choices=("direct3d12", "vulkan", "both"),
                     default="direct3d12" if os.name == "nt" else "vulkan")
    hd = cmds.add_parser("check-packs", help="verify 16:9, cinematic reconstruction and audio replacements")
    hd.add_argument("--driver", choices=("direct3d12", "vulkan", "both"),
                    default="direct3d12" if os.name == "nt" else "vulkan")
    hd.add_argument("--scale", type=int, choices=(4, 6, 9), default=6)
    args = p.parse_args()
    work = workspace(args.work)
    if args.command == "setup":
        if not args.psx and not args.n64:
            p.error("supply --psx and/or --n64")
        for key in MEDIA:
            path = getattr(args, key)
            if path:
                target = media.install(work, key, path)
                if key == "psx":
                    media.prepare_psx(work)
                print("Verified", MEDIA[key]["serial"], target)
                if args.build:
                    if key == "psx":
                        (psx if args.recomp else native).build(work)
                    else:
                        import cartridge
                        cartridge.build(work)
    elif args.command == "status":
        print(json.dumps(library.status(work)))
    elif args.command == "launcher":
        import gui
        return gui.start(work, args.capture)
    elif args.command == "packs":
        library.packs.build(work, args.kind, args.source, args.force)
    elif args.command == "mcp":
        import mkzero_mcp
        return mkzero_mcp.main(work, args)
    elif args.command == "assets":
        import assets
        assets.compare(work)
    elif args.command == "build":
        (psx if args.recomp else native).build(work, args.jobs, args.sdl.resolve() if args.sdl else None, args.headless)
    elif args.command == "build-n64":
        import cartridge
        cartridge.build(work, args.jobs, args.sdl.resolve() if args.sdl else None, args.headless)
    elif args.command == "play-n64":
        import cartridge
        return cartridge.play(work, args.silent)
    elif args.command == "check-n64":
        import cartcheck
        cartcheck.check(work, args.headless)
    elif args.command == "play":
        flags, env = library.presentation(work, args.packs, args.fullscreen, args.edges)
        flags += args.options[1:] if args.options[:1] == ["--"] else args.options
        if args.recomp:
            return psx.play(work, flags, env)
        return native.play(work, flags, env, pictures=args.pictures, turning=args.turning, begin=args.level, films=not args.no_films,
                           classic=args.classic)
    elif args.command == "check-native":
        if args.beside:
            import port
            player = native.names(work)[0]
            native.validate(work, [player])
            return port.compare(work, args.routes or ["temple_2"], alone=player, extra=["pictures=" + args.pictures]) is not None
        native.check(work, args.routes, args.pictures)
    elif args.command == "check":
        import replay
        if args.pad != "native":
            replay.check(work, args.headless)
        if args.pad != "reference":
            replay.check(work, args.headless, native=True)
    elif args.command == "check-gpu":
        import gpucheck
        for driver in (("direct3d12", "vulkan") if args.driver == "both" else [args.driver]):
            gpucheck.check(work, driver)
    elif args.command == "check-packs":
        import enhanced
        enhanced.check(work, args.driver, args.scale)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, RuntimeError, zipfile.BadZipFile, subprocess.SubprocessError) as exc:
        sys.exit(f"OpenMKZero: {exc}")
