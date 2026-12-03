"""Maintainer's desktop editor, run from edit-house.cmd or with Python 3."""
import base64
from copy import deepcopy
import json
from pathlib import Path
import sys
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from catalog import Catalog

VIEWS = ("iso", "top", "reverse", "ne", "sw")
FINISHES = ("Honey Cottage", "Lilac Loft", "Rose Garden", "Seaside Mint", "Orchard Green")
COLORS = ("#f6cc89", "#c9b9eb", "#f6b5bf", "#8dcfca", "#b5d79e")


def read_picture(root, path):
    payload = Path(path).read_bytes()
    if not payload.startswith(b"\x89PNG\r\n\x1a\n") or len(payload)<24 or int.from_bytes(payload[16:20], "big") != 320 or int.from_bytes(payload[20:24], "big") != 320:
        raise ValueError("Each PNG must be 320 × 320 pixels.")
    img = tk.PhotoImage(master=root, data=base64.b64encode(payload), format="png")
    x0 = y0 = 320
    x1 = y1 = -1
    for y in range(320):
        for x in range(320):
            if not img.transparency_get(x, y):
                x0, x1 = min(x0, x), max(x1, x)
                y0, y1 = min(y0, y), max(y1, y)
    if x1 < x0 or min(x0, y0, 319-x1, 319-y1) < 1:
        raise ValueError("Keep the artwork visible with a transparent margin on every edge.")
    return payload, [x0, y0, x1-x0+1, y1-y0+1]


class Studio:
    def __init__(self, root, store):
        self.root, self.store = root, store
        self.words = json.loads((store.project / "Resources/text/en.json").read_text(encoding="utf-8"))
        self.sheet = tk.PhotoImage(file=str(Path(__file__).with_name("toys.png")))
        self.section, self.entry, self.dirty, self.images = "rooms", {}, False, None
        self.vars = {}
        root.title("Playhouse Studio · Ice Adventure Quest")
        root.minsize(850, 570)
        root.geometry("1020x645")
        self.main = ttk.Frame(root, padding=18)
        self.main.pack(expand=True, fill="both")
        ttk.Label(self.main, text="Playhouse Studio", font=("TkDefaultFont", 22, "bold")).pack(anchor="w")
        ttk.Label(self.main, text="House content for the next game build").pack(anchor="w", pady=(0, 14))
        tools = ttk.Frame(self.main)
        tools.pack(fill="x")
        for text, section in (("Rooms", "rooms"), ("Furniture", "furniture")):
            ttk.Button(tools, text=text, command=lambda s=section: self.switch(s)).pack(side="left", padx=(0, 5))
        ttk.Button(tools, text="Add new…", command=self.new).pack(side="left", padx=8)
        self.status = tk.StringVar(value="")
        ttk.Label(tools, textvariable=self.status).pack(side="right")
        cols = ttk.Frame(self.main)
        cols.pack(expand=True, fill="both", pady=12)
        left = ttk.Frame(cols)
        left.pack(side="left", fill="y")
        self.list = tk.Listbox(left, width=22, exportselection=False, activestyle="none")
        scroll = ttk.Scrollbar(left, orient="vertical", command=self.list.yview)
        self.list.configure(yscrollcommand=scroll.set)
        self.list.pack(side="left", fill="y")
        scroll.pack(side="right", fill="y")
        self.list.bind("<<ListboxSelect>>", self.browse)
        self.form = ttk.Frame(cols, padding=(18, 0))
        self.form.pack(side="left", fill="y")
        self.preview = tk.Canvas(cols, width=300, bg="#f5edde", highlightthickness=0)
        self.preview.pack(side="right", fill="both", expand=True)
        self.preview.bind("<Configure>", lambda _: self.draw())
        bottom = ttk.Frame(self.main)
        bottom.pack(fill="x")
        ttk.Label(bottom, text="Saves to content/house.json in the selected project.").pack(side="left")
        ttk.Button(bottom, text="Save to project", command=self.save).pack(side="right")
        root.protocol("WM_DELETE_WINDOW", lambda: root.destroy() if self.leave() else None)
        self.open(0)

    def leave(self):
        return not self.dirty or messagebox.askyesno("Discard edits?", "Discard the changes to this entry?", parent=self.root)

    def switch(self, section):
        if self.leave():
            self.section = section
            self.open(0)

    def browse(self, _):
        selected = self.list.curselection()
        if not selected or self.entry.get("id") == selected[0]:
            return
        if self.leave():
            self.open(selected[0])
        else:
            self.list.selection_clear(0, "end")
            self.list.selection_set(self.entry["id"])

    def new(self):
        if self.leave():
            self.open(len(self.store.data[self.section]))

    def open(self, index):
        rows = self.store.data[self.section]
        self.images = None
        self.list.delete(0, "end")
        for item in rows:
            self.list.insert("end", self.words.get(item["name"], item["name"]))
        if index < len(rows):
            self.entry = deepcopy(rows[index])
        elif self.section == "rooms":
            self.entry = dict(id=index, name="Playroom", width=6.2, depth=5.8, bay=1.0, side="south", theme=0)
        else:
            self.entry = dict(id=index, name="New chair", art=0, placement="floor", size=[1.1, .87, 1.07],
                              legacy=[210, 160], prices=[75, 140], shelf=index)
        if index == len(rows):
            self.list.insert("end", self.entry["name"])
        self.list.selection_set(index)
        self.list.see(index)
        for child in self.form.winfo_children():
            child.destroy()
        self.vars = {}
        self.line = 0
        def row(label, key, value, choices=None, frozen=False):
            var = self.vars[key] = tk.StringVar(value=str(value))
            ttk.Label(self.form, text=label).grid(row=self.line, column=0, sticky="w", pady=6)
            if choices:
                field = ttk.Combobox(self.form, values=choices, width=18, textvariable=var,
                                     state="disabled" if frozen else "readonly")
            else:
                field = ttk.Entry(self.form, width=21, textvariable=var)
            field.grid(row=self.line, column=1, sticky="ew", padx=(7, 0), pady=4)
            self.line += 1
            var.trace_add("write", self.change)
        e = self.entry
        row("Name or language key", "name", e["name"])
        if self.section == "rooms":
            for key, label in (("width","Width (m)"), ("depth","Depth (m)"), ("bay","Bay corner (m)")):
                row(label, key, e[key])
            row("Hallway wing", "side", e["side"], ["north", "south"])
            row("Default finish", "theme", FINISHES[e["theme"]], FINISHES)
        else:
            choices = self.art_names()
            row("Artwork", "art", choices[e["art"]], choices)
            row("Placement", "placement", e["placement"], ["floor", "rug", "wall"], index < len(rows))
            for i, label in enumerate(("Width (m)", "Depth (m)", "Height (m)")):
                row(label, "size"+str(i), e["size"][i])
            row("Mint finish (coins)", "price0", e["prices"][0])
            row("Berry finish (coins)", "price1", e["prices"][1])
            ttk.Button(self.form, text="Import 5 PNG views…", command=self.import_art).grid(row=self.line, columnspan=2, sticky="w", pady=8)
        self.dirty = False
        self.status.set("")
        self.draw()

    def art_names(self):
        return [f"{i:02}  {self.words.get(f['name'], f['name'])}" for i,f in enumerate(self.store.data["furniture"][:24])] + ["Custom PNG artwork"]

    def change(self, *_):
        self.dirty = True
        self.status.set("Unsaved changes")
        self.draw()

    def import_art(self):
        try:
            picked = []
            for view in VIEWS:
                path = filedialog.askopenfilename(title="Choose "+view+" view (320 × 320 PNG)", filetypes=[("PNG image", "*.png")])
                if not path:
                    return
                picked.append(read_picture(self.root, path))
            self.images = picked
            self.vars["art"].set(self.art_names()[-1])
        except (OSError, ValueError, tk.TclError) as exc:
            messagebox.showerror("Artwork", str(exc), parent=self.root)

    def values(self):
        e = deepcopy(self.entry)
        v = {k: var.get().strip() for k, var in self.vars.items()}
        e["name"] = v["name"]
        if self.section == "rooms":
            e.update({k: float(v[k]) for k in ("width","depth","bay")})
            e.update(side=v["side"], theme=FINISHES.index(v["theme"]))
        else:
            art = self.art_names().index(v["art"])
            e.update(placement=v["placement"], art=-1 if art==24 else art,
                     size=[float(v["size"+str(i)]) for i in range(3)],
                     prices=[int(v["price"+str(i)]) for i in range(2)])
            if e["art"] != -1:
                e.pop("image", None)
                e.pop("crop", None)
        return e

    def save(self):
        try:
            entry = self.values()
            self.store.save(self.section, entry, self.images if entry.get("art") == -1 else None)
        except (KeyError, ValueError, OSError) as exc:
            messagebox.showerror("Unable to save", str(exc), parent=self.root)
            return
        self.open(entry["id"])
        self.status.set("Saved to project")

    def draw(self):
        c = self.preview
        c.delete("all")
        self.photo = None
        w, h = c.winfo_width(), c.winfo_height()
        if w<10 or not self.vars:
            return
        try:
            current = self.values()
            if self.section == "rooms":
                rooms = self.store.data["rooms"][:]
                rooms[current["id"]:current["id"]+1] = [current]
                wings = [[r for r in rooms if r["side"]==s] for s in ("north","south")]
                widths = [sum(r["width"]+.43 for r in row)-.43 if row else 0 for row in wings]
                depths = [max((r["depth"] for r in row),default=0) for row in wings]
                k = min((w-38)/max(1,*widths),(h-70)/(sum(depths)+1.42))
                mid = h/2+(depths[0]-depths[1])*k/2
                c.create_rectangle(w/2-max(widths)*k/2, mid-.71*k, w/2+max(widths)*k/2, mid+.71*k, fill="#df9f77", outline="")
                for j, row in enumerate(wings):
                    x = w/2-widths[j]*k/2
                    for r in row:
                        a, d, b = r["width"]*k, r["depth"]*k, r["bay"]*k
                        y = mid + (.71*k if j else -.71*k)
                        sign = 1 if j else -1
                        c.create_polygon(x,y,x+a,y,x+a,y+sign*(d-b),x+a-b,y+sign*d,
                                         x+b,y+sign*d,x,y+sign*(d-b),fill=COLORS[r["theme"]],
                                         outline="#275d61" if r["id"]==current["id"] else "#967960",width=3)
                        door=x+a*(.74 if j else .26)
                        c.create_line(door-k/2,y,door+k/2,y,fill="#ffecd2",width=4)
                        c.create_text(x+a/2,y+sign*d*.48,text=self.words.get(r["name"],r["name"]),
                                      width=max(12,a-5),fill="#493a3b")
                        x+=a+.43*k
            else:
                art = current["art"]
                if art<0 and self.images:
                    img=tk.PhotoImage(data=base64.b64encode(self.images[0][0]), format="png")
                elif art<0 and "image" in current:
                    path=self.store.project/"Resources/interior/custom"/(current["image"]+"-iso.png")
                    img=tk.PhotoImage(file=str(path))
                elif art>=0:
                    img=tk.PhotoImage(width=96,height=96)
                    x,y=art%4*96,art//4*96
                    img.tk.call(img,"copy",self.sheet,"-from",x,y,x+96,y+96, "-to",0,0)
                    img=img.zoom(2)
                else:
                    c.create_text(w/2,h/2,text="Import the five artwork views.",fill="#544646")
                    return
                self.photo=img
                c.create_image(w/2,h/2-18,image=img)
                c.create_text(w/2,h-35,text=self.words.get(current["name"],current["name"]),width=w-16,
                              fill="#48383a",font=("TkDefaultFont",12,"bold"))
        except (KeyError, ValueError, OverflowError, IndexError, tk.TclError):
            # Numeric fields may be blank while someone types a new value.
            return


def main():
    root = tk.Tk()
    root.withdraw()
    project = Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[2]
    if not (project/"content/house.json").is_file():
        selected = filedialog.askdirectory(title="Choose your IceAdventureQuest source folder")
        if not selected:
            return
        project = Path(selected)
    try:
        Studio(root, Catalog(project))
    except (ValueError, KeyError, OSError, tk.TclError) as exc:
        messagebox.showerror("Cannot open house project", str(exc), parent=root)
        return
    root.deiconify()
    root.mainloop()


if __name__ == "__main__":
    main()
