"""Bake the 24 modern models with the same custom asset format as Playhouse Studio.

Build modern.cpp as a C++17 console program (-O2), then run
python tools/house/bake_modern.py /path/to/modern
Requires Pillow on the authoring machine only. Writes the five projections and
updates the published IDs in content/house.json. Existing room edits are kept.
"""
from pathlib import Path
from hashlib import sha256
from io import BytesIO
from tempfile import TemporaryDirectory
import json
import subprocess
import sys
from PIL import Image
from catalog import validate

ROOT = Path(__file__).resolve().parents[2]
PIECES = [
    ("Cloud",2.55,1.04,.99), ("Reading",1.09,1.04,.99), ("Wool",2.77,1.85,.04),
    ("Travertine",1.43,.86,.73), ("Brass",.56,.56,1.77), ("Olive",.86,.86,2),
    ("Linen",2.06,2.18,1.24), ("Nightstand",.62,.48,1.09), ("Closet",1.72,.65,2.10),
    ("Sideboard",1.84,.49,1.27), ("Media",2.32,.53,1.70), ("Island",2.38,1.03,1.34),
    ("Range",2.29,.80,2.18), ("Sink",1.95,.76,1.33), ("Fridge",.97,.84,2),
    ("Bath",1.91,.96,1), ("Vanity",1.62,.65,2.10), ("Toilet",.47,.81,.94),
    ("OakTable",2.17,1.07,1.17), ("OakChair",.57,.57,.94), ("Library",1.60,.43,2.07),
    ("Work",1.82,.80,1.39), ("Print",1.63,.11,1.06), ("Hearth",2.19,.61,1.68),
]

def bake(tmp):
    manifest = ROOT / "content/house.json"
    data = json.loads(manifest.read_text(encoding="utf-8"))
    furniture = data["furniture"]
    if len(furniture)==24:
        for old in furniture:
            old["shelf"] += len(PIECES)
    dest = ROOT / "Resources/interior/custom"
    dest.mkdir(parents=True,exist_ok=True)
    for i,(key,w,d,h) in enumerate(PIECES):
        images, crops, digest = {}, [], sha256()
        for v,name in enumerate(("iso","top","reverse","ne","sw")):
            im = Image.frombytes("RGBA",(320,320),(tmp/f"{i:02}-{v}.rgba").read_bytes())
            a,b,c,e = im.getbbox()
            if min(a,b,320-c,320-e)<1:
                raise ValueError(f"{key} clipped in {name}")
            crops.append([a,b,c-a,e-b])
            buf = BytesIO()
            im.save(buf,format="PNG",compress_level=9)
            images[name] = buf.getvalue()
            digest.update(sha256(images[name]).digest())
        code = digest.hexdigest()[:32]
        for name, payload in images.items():
            (dest/f"{code}-{name}.png").write_bytes(payload)
        index = i+24
        if len(furniture)==index:
            furniture.append(dict(id=index,name="room"+key,shelf=i,
                placement={"Wool":"rug","Print":"wall"}.get(key,"floor"),
                size=[w,d,h],legacy=[max(64,int(w*118)),min(231,int(h*125)+40)],
                prices=[90,160]))
        if furniture[index]["name"]!="room"+key:
            raise ValueError(f"Unexpected catalog item at ID {index}")
        furniture[index].update(art=-1,image=code,crop=crops)
    validate(data)
    manifest.write_text(json.dumps(data,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")

if __name__=="__main__":
    with TemporaryDirectory() as tmp:
        subprocess.run([str(Path(sys.argv[1]).resolve())],cwd=tmp,check=True)
        bake(Path(tmp))
