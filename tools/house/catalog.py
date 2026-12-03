"""Offline penguin home catalog. IDs and save-coordinate ranges are permanent."""
from contextlib import contextmanager
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import re
import tempfile

from layout import bake, setup_legacy, migrate_floor_shapes


def validate(data):
    if data.get("version") != 4:
        raise ValueError("Unsupported house catalog version.")
    for collection, minimum in (("rooms", 4), ("furniture", 24)):
        rows = data[collection]
        if not isinstance(rows, list) or len(rows) < minimum:
            raise ValueError(f"The original {minimum} entries in {collection} must be kept.")
        for i, entry in enumerate(rows):
            if type(entry.get("id")) is not int or entry["id"] != i:
                raise ValueError(f"Keep existing {collection} IDs in order. Append new entries.")
            name = entry["name"]
            if not isinstance(name, str) or not (1 <= len(name.strip()) <= 64) or not all(c.isprintable() for c in name):
                raise ValueError("Each name must have 1 to 64 printable characters.")
    for r in data["rooms"]:
        if r["theme"] not in range(5):
            raise ValueError("Choose a room finish.")
    for i,hall in enumerate(data["hallways"]):
        if hall["id"]!=i or not isinstance(hall["name"],str) or not hall["name"].strip():
            raise ValueError("Give the hallway a name.")
    bake(data["rooms"],data["hallways"])
    if sorted(f["shelf"] for f in data["furniture"]) != list(range(len(data["furniture"]))):
        raise ValueError("Shelf positions must form a complete sequence.")
    for f in data["furniture"]:
        if f["placement"] not in ("wall", "floor", "rug"):
            raise ValueError("Choose floor, wall, or rug placement.")
        if len(f["size"]) != 3 or len(f["prices"]) != 2 or len(f["legacy"]) != 2:
            raise ValueError("Incomplete furniture dimensions or prices.")
        for dimension in f["size"]:
            number(dimension, .03, 3, "Furniture size")
        for price in f["prices"]:
            if type(price) is not int or not 0 <= price <= 100000:
                raise ValueError("Finish prices must be whole coin amounts from 0 to 100000.")
        if type(f["art"]) is not int or not -1 <= f["art"] < 24:
            raise ValueError("Unknown furniture artwork.")
        if f["art"] == -1:
            if not re.fullmatch(r"[a-f0-9]{32}", f.get("image", "")):
                raise ValueError("Import all five furniture views.")
            crops = f.get("crop", [])
            if len(crops) not in (3,5):
                raise ValueError("Supply a complete set of image bounds.")
            for x, y, w, h in crops:
                if min(x,y)<0 or min(w,h)<1 or x+w>320 or y+h>320:
                    raise ValueError("Image bounds must fit inside 320 × 320.")


def number(value, low, high, label):
    if type(value) not in (float, int) or not math.isfinite(value) or not low <= value <= high:
        raise ValueError(f"{label.capitalize()} must be between {low} and {high}.")


def atomically_write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        temp = Path(f.name)
        try:
            f.write(content)
        except BaseException:
            f.close()
            temp.unlink(missing_ok=True)
            raise
    try:
        os.replace(temp, path)
    finally:
        temp.unlink(missing_ok=True)


@contextmanager
def catalog_lock(path):
    # OS locks release automatically if an editor closes unexpectedly.
    with (path.parent / ".house-editor.lock").open("a+b") as lock:
        if os.name == "nt":
            import msvcrt
            if lock.tell() == 0:
                lock.write(b"0")
                lock.flush()
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_LOCK, 1)
        else:
            import fcntl
            fcntl.flock(lock, fcntl.LOCK_EX)
        yield


class Catalog:
    def __init__(self, project):
        self.project = Path(project)
        self.path = self.project / "content" / "house.json"
        self.original = self.path.read_bytes()
        self.data = json.loads(self.original)
        if self.data.get("version")==1:
            setup_legacy(self.data["rooms"])
            self.data["version"]=2
        if self.data.get("version")==2:
            self.data.setdefault("hallways",[])
            self.data["version"]=3
        if self.data.get("version")==3:
            migrate_floor_shapes(self.data["rooms"])
            self.data["version"]=4
        validate(self.data)

    def save(self, section, entry, images=None):
        from copy import deepcopy
        data = deepcopy(self.data)
        entry = deepcopy(entry)
        if entry["id"] == len(data[section]):
            data[section].append(entry)
        else:
            old = data[section][entry["id"]]
            if section == "furniture" and (old["legacy"] != entry["legacy"] or old["placement"] != entry["placement"]):
                raise ValueError("Published furniture keeps its placement type for saved games.")
            data[section][entry["id"]] = entry
        if images:
            digest = sha256()
            for payload, _ in images:
                digest.update(sha256(payload).digest())
            entry.update(art=-1, image=digest.hexdigest()[:32], crop=[bounds for _, bounds in images])
        self.write(data,images,entry)

    def delete_hall(self,index):
        from copy import deepcopy
        data=deepcopy(self.data)
        del data["hallways"][index]
        for i,h in enumerate(data["hallways"]):
            h["id"]=i
        self.write(data,None,None)

    def write(self,data,images,entry):
        validate(data)
        with catalog_lock(self.path):
            if self.path.read_bytes() != self.original:
                raise ValueError("The catalog changed on disk. Reopen the project before saving.")
            if images:
                folder = self.project / "Resources" / "interior" / "custom"
                for view, (payload, _) in zip(("iso", "top", "reverse", "ne", "sw"), images):
                    atomically_write(folder / f"{entry['image']}-{view}.png", payload)
            payload = (json.dumps(data, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
            atomically_write(self.path, payload)
            self.original = payload
            self.data = data
