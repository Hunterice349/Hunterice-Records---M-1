#!/usr/bin/env python3
"""Extract the original RAR artwork and prepare compact JUCE BinaryData images."""
import argparse, shutil, subprocess, sys, tempfile
from pathlib import Path
from PIL import Image

FILES = {
 "KnobColor.png": ("Color.png", "Визуал/Крутилки/Color", 256),
 "KnobScratch.png": ("Scratch.png", "Визуал/Крутилки/Scratch", 256),
 "KnobMixA.png": ("Mix Track A.png", "Блок A", 192),
 "KnobPanA.png": ("Pan Track A.png", "Блок A", 192),
 "KnobMixB.png": ("Mix Track B.png", "Блок B", 192),
 "KnobPanB.png": ("Pan Track B.png", "Блок B", 192),
 "ButtonDU.png": ("Download Up.png", "Блок A", 256),
}

def extract(archive, dest):
    commands=[]
    if shutil.which("bsdtar"): commands.append(["bsdtar","-xf",str(archive),"-C",str(dest)])
    if shutil.which("7z"): commands.append(["7z","x",str(archive),f"-o{dest}","-y"])
    if shutil.which("7za"): commands.append(["7za","x",str(archive),f"-o{dest}","-y"])
    if sys.platform=="darwin" and shutil.which("tar"): commands.append(["tar","-xf",str(archive),"-C",str(dest)])
    if not commands: raise RuntimeError("Install bsdtar/libarchive-tools or 7-Zip to extract the RAR5 archive.")
    for cmd in commands:
        r=subprocess.run(cmd,capture_output=True,text=True)
        if r.returncode==0: return
    raise RuntimeError(r.stderr or r.stdout)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--archive",type=Path,default=Path("Hunterice Records - M-1.rar"))
    ap.add_argument("--output",type=Path,default=Path("Assets"))
    a=ap.parse_args(); archive=a.archive.resolve(); out=a.output.resolve()
    if not archive.is_file(): raise FileNotFoundError(archive)
    out.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        root=Path(td); extract(archive,root)
        cases=list(root.rglob("Корпус.png"))
        if not cases: raise FileNotFoundError("Корпус.png missing in supplied archive")
        case=Image.open(next((p for p in cases if "Визуал" in str(p)),cases[0])).convert("RGBA")
        bg=Image.new("RGBA",case.size,(5,6,8,255)); bg.alpha_composite(case)
        bg=bg.convert("RGB")
        if bg.width>1600: bg=bg.resize((1600,round(bg.height*1600/bg.width)),Image.Resampling.LANCZOS)
        bg.save(out/"Case.jpg",quality=91,optimize=True,progressive=True)
        for target,(filename,folder,width) in FILES.items():
            matches=[p for p in root.rglob(filename) if folder.replace("/","\\") in str(p).replace("/","\\")]
            if not matches: raise FileNotFoundError(f"{folder}/{filename}")
            im=Image.open(matches[0]).convert("RGBA")
            if im.width>width: im=im.resize((width,round(im.height*width/im.width)),Image.Resampling.LANCZOS)
            im.save(out/target,optimize=True,compress_level=9)
    print("M-1 artwork prepared:",sum(p.stat().st_size for p in out.iterdir())//1024,"KiB")
if __name__=="__main__": main()
