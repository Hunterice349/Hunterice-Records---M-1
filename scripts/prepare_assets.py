#!/usr/bin/env python3
"""Extract the supplied M-1 artwork and prepare compact JUCE BinaryData images."""
import argparse
import shutil
import subprocess
import sys
import tempfile
import unicodedata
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
    "ButtonD.png": ("D.png", "Блоки/Блок A/Кнопки A/D", 192),
    "ButtonMK.png": ("MK.png", "Блоки/Блок A/Кнопки A/MK", 192),
    "ArrowLeft.png": ("Стрелка 1.png", "Блоки/Блок A/Кнопки A/Стрелка 1", 128),
    "ArrowRight.png": ("Стрелка 2.png", "Блоки/Блок A/Кнопки A/Стрелка 2", 128),
    "BpmScreen.png": ("Экран BPM.png", "Блоки/Блок A/Кнопки A", 256),
    "WaveA.png": ("Track A.png", "Визуал/Экраны/Экран A", 1000),
    "WaveB.png": ("Track B.png", "Визуал/Экраны/Экран B", 1000),
}

IMAGE_SUFFIXES = {".png", ".jpg", ".jpeg", ".webp"}


def normalise(value):
    return unicodedata.normalize("NFC", str(value)).casefold()


def extract(archive, dest):
    commands = []
    if shutil.which("bsdtar"):
        commands.append(["bsdtar", "-xf", str(archive), "-C", str(dest)])
    if shutil.which("7z"):
        commands.append(["7z", "x", str(archive), f"-o{dest}", "-y"])
    if shutil.which("7za"):
        commands.append(["7za", "x", str(archive), f"-o{dest}", "-y"])
    if sys.platform == "darwin" and shutil.which("tar"):
        commands.append(["tar", "-xf", str(archive), "-C", str(dest)])
    if not commands:
        raise RuntimeError("Install bsdtar/libarchive-tools or 7-Zip to extract the supplied RAR archive.")

    errors = []
    for command in commands:
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode == 0:
            return
        errors.append(result.stderr or result.stdout or f"exit code {result.returncode}")
    raise RuntimeError("Could not extract artwork archive: " + "\n".join(errors))


def image_files(root):
    return [p for p in root.rglob("*") if p.is_file() and p.suffix.casefold() in IMAGE_SUFFIXES]


def find_case(root):
    files = image_files(root)
    exact = [p for p in files if normalise(p.name) == normalise("Корпус.png")]
    if exact:
        return exact[0]

    # Archives sometimes contain a renamed/exported chassis image or a different
    # extension. Only accept an unambiguous chassis-named image; never guess.
    candidates = [
        p for p in files
        if "корпус" in normalise(p.stem) or "chassis" in normalise(p.stem)
    ]
    if len(candidates) == 1:
        return candidates[0]
    if len(candidates) > 1:
        raise FileNotFoundError(
            "Several possible chassis images were found; refusing to choose one: "
            + ", ".join(str(p.relative_to(root)) for p in candidates)
        )

    listing = ", ".join(str(p.relative_to(root)) for p in files[:80]) or "(no images extracted)"
    raise FileNotFoundError(
        "The supplied archive contains no Корпус.png/chassis image. "
        f"Extracted image files: {listing}"
    )


def find_asset(root, filename, folder):
    files = image_files(root)
    wanted = normalise(filename)
    folder_parts = [normalise(part) for part in folder.split("/") if part]

    exact = [p for p in files if normalise(p.name) == wanted]
    in_folder = [
        p for p in exact
        if any(
            [normalise(part) for part in p.parts[i:i + len(folder_parts)]] == folder_parts
            for i in range(max(0, len(p.parts) - len(folder_parts) + 1))
        )
    ]
    if len(in_folder) == 1:
        return in_folder[0]
    if len(in_folder) > 1:
        return sorted(in_folder, key=lambda p: str(p))[0]
    if len(exact) == 1:
        return exact[0]
    if len(exact) > 1:
        raise FileNotFoundError(
            f"Ambiguous asset {filename}; found: "
            + ", ".join(str(p.relative_to(root)) for p in exact)
        )
    raise FileNotFoundError(
        f"Required artwork file {folder}/{filename} is missing. "
        "Available images: "
        + ", ".join(str(p.relative_to(root)) for p in files[:80])
    )


def save_rgb_case(source, destination):
    with Image.open(source) as opened:
        case = opened.convert("RGBA")
    background = Image.new("RGBA", case.size, (5, 6, 8, 255))
    background.alpha_composite(case)
    background = background.convert("RGB")
    if background.width > 1600:
        background = background.resize(
            (1600, round(background.height * 1600 / background.width)),
            Image.Resampling.LANCZOS,
        )
    background.save(destination, quality=91, optimize=True, progressive=True)


def save_knob(source, destination, width):
    with Image.open(source) as opened:
        image = opened.convert("RGBA")
    if image.width > width:
        image = image.resize(
            (width, round(image.height * width / image.width)),
            Image.Resampling.LANCZOS,
        )
    image.save(destination, optimize=True, compress_level=9)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--archive", type=Path, default=Path("Hunterice Records - M-1.rar"))
    parser.add_argument("--output", type=Path, default=Path("Assets"))
    args = parser.parse_args()
    archive = args.archive.resolve()
    output = args.output.resolve()

    if not archive.is_file():
        raise FileNotFoundError(f"Supplied artwork archive not found: {archive}")

    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        extract(archive, root)

        # The new M-1 chassis is a distinct, required asset. Never silently
        # substitute the legacy chassis from the artwork archive: that would
        # mix old and new enclosure designs. Keep legacy artwork in the archive
        # only for explicit future reuse, not as a build fallback.
        supplied_case = output / "Chassis" / "M1_chassis_front.webp"
        if not supplied_case.is_file():
            raise FileNotFoundError(
                "Required new M-1 chassis is missing: "
                f"{supplied_case}. Legacy archive chassis will not be substituted."
            )
        save_rgb_case(supplied_case, output / "Case.jpg")

        for target, (filename, folder, width) in FILES.items():
            source = find_asset(root, filename, folder)
            save_knob(source, output / target, width)

    total = sum(path.stat().st_size for path in output.iterdir() if path.is_file())
    print(f"M-1 artwork prepared: {total // 1024} KiB")


if __name__ == "__main__":
    main()
