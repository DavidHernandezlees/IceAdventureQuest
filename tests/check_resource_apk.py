"""Verify every source resource in a split APK + OBB or a standalone APK."""
import argparse
from contextlib import ExitStack
import hashlib
from pathlib import Path
from zipfile import BadZipFile, ZIP_STORED, ZipFile

RESOURCES = Path(__file__).resolve().parents[1] / "Resources"
INFO = "assets/game-obb.properties"


def digest(stream):
    value = hashlib.sha256()
    for block in iter(lambda: stream.read(256 * 1024), b""):
        value.update(block)
    return value.digest()


def expansion(apk_path, apk, obb_path):
    info = dict(line.split("=", 1) for line in apk.read(INFO).decode("ascii").splitlines())
    name = info["name"]
    if not name.startswith("main.") or not name.endswith(".obb") or Path(name).name != name:
        raise ValueError("Invalid expansion filename")
    if obb_path is None:
        # A downloaded pair can share a folder. Gradle puts them in sibling output trees.
        obb_path = apk_path.with_name(name)
        if not obb_path.exists() and apk_path.parent.parent.name == "apk":
            obb_path = apk_path.parents[2] / "obb" / apk_path.parent.name / name
    if obb_path.name != name:
        raise ValueError(f"Wrong expansion name. Expected {name}")
    if obb_path.stat().st_size != int(info["size"]):
        raise ValueError("Expansion size differs from the APK manifest")
    with obb_path.open("rb") as stream:
        if digest(stream).hex() != info["sha256"]:
            raise ValueError("Expansion SHA-256 differs from the APK manifest")
    return obb_path


def check(apk_path, obb_path):
    sources = {f.relative_to(RESOURCES).as_posix(): f for f in RESOURCES.rglob("*") if f.is_file()}
    with ExitStack() as stack:
        apk = stack.enter_context(ZipFile(apk_path))
        assets = {name[7:] for name in apk.namelist() if name.startswith("assets/")}
        if INFO in apk.namelist():
            # Incremental ZIP updates can remove entries but leave their full
            # space allocated. Allow signing data, headers and native alignment.
            overhead = apk_path.stat().st_size - sum(entry.compress_size for entry in apk.infolist())
            if overhead > 8 * 1024 * 1024:
                raise ValueError("Excessive APK padding. Run a clean build and verify again.")
            duplicates = assets.intersection(sources)
            if duplicates:
                raise ValueError("Resource still inside APK: " + min(duplicates))
            obb_path = expansion(apk_path, apk, obb_path)
            bundle = stack.enter_context(ZipFile(obb_path))
            prefix = ""
            entries = [e.filename for e in bundle.infolist() if not e.is_dir()]
            if len(entries) != len(set(entries)) or set(entries) != set(sources):
                raise ValueError("Expansion has missing, unexpected or duplicate resources")
            for entry in bundle.infolist():
                if entry.filename.lower().endswith((".mp3", ".ogg", ".wav")) and entry.compress_type != ZIP_STORED:
                    raise ValueError("Cocos needs uncompressed audio: " + entry.filename)
        else:
            if obb_path is not None:
                raise ValueError("APK has no expansion manifest")
            bundle, prefix = apk, "assets/"
        stages = bundle.read(prefix + "original-index.txt").decode("utf-8").splitlines()
        if not stages or any(stage not in sources for stage in stages):
            raise ValueError("Incomplete original campaign")
        for name, file in sources.items():
            with file.open("rb") as original, bundle.open(prefix + name) as bundled:
                if digest(original) != digest(bundled):
                    raise ValueError("Asset differs from source: " + name)
        print(f"Verified {len(sources)} resources and {len(stages)} indexed stages in {bundle.filename}.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk", type=Path)
    parser.add_argument("obb", nargs="?", type=Path)
    args = parser.parse_args()
    try:
        check(args.apk.resolve(), args.obb)
    except (KeyError, OSError, ValueError, BadZipFile) as error:
        raise SystemExit(str(error))
