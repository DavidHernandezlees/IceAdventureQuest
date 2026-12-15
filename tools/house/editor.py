"""Maintainer's desktop editor, run from edit-house.cmd or with Python 3."""
import base64
from copy import deepcopy
import json
from pathlib import Path
import sys
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from catalog import Catalog
from openings import edit_openings
from layout import place_openings, SIDES, geometry, outline, snap_room, is_free, MIN_SIZE, MAX_SIZE, ROUTES, passages

VIEWS = ("iso", "top", "reverse", "ne", "sw")
FINISHES = ("Natural oak", "Linen", "Walnut", "Travertine", "Soft sage")
COLORS = ("#e5c5a1", "#ebd8c7", "#bb9579", "#dcd6ca", "#b7c3ab")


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
        for text, section in (("Rooms", "rooms"), ("Hallways", "hallways"), ("Furniture", "furniture")):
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
        self.plan_screen = None
        self.room_drag = None
        self.preview.bind("<ButtonPress-1>", self.pick_room)
        self.preview.bind("<B1-Motion>", self.drag_room)
        self.preview.bind("<ButtonRelease-1>", self.drop_room)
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
            top = max(rows, key=lambda r: r["layout"]["center"][1]+r["depth"]/2)
            self.entry = dict(id=index, name="Playroom", width=6.2, depth=5.8, shape="Rectangle",
                              mode="free", x=top["layout"]["center"][0],
                              y=top["layout"]["center"][1]+top["depth"]/2+3.4,
                              attach=top["id"], edge="north", offset=0, theme=0)
        elif self.section=="hallways":
            room_count=len(self.store.data["rooms"])
            self.entry=dict(id=index,name="New hallway",width=1.25,start=0,end=room_count-1,
                            startWall="east",endWall="west",startShift=0,endShift=0,route="Automatic")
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
        self.fields = {}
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
            self.fields[key] = field
            self.line += 1
            var.trace_add("write", self.change)
        e = self.entry
        row("Name or language key", "name", e["name"])
        if self.section == "rooms":
            for key, label in (("width","Width (m)"), ("depth","Depth (m)")):
                row(label, key, e[key])
            row("Placement", "mode", "Free position" if is_free(e) else "Attach to wall",
                ["Free position","Attach to wall"])
            cx,cy=e.get("layout",{}).get("center",(e.get("x",0),e.get("y",0)))
            row("Center X (m)", "x", cx)
            row("Center Y (m)", "y", cy)
            self.neighbors = {f"{r['id']+1}. {self.words.get(r['name'],r['name'])}": r["id"]
                              for r in rows if r["id"] != index}
            neighbor = next((k for k,v in self.neighbors.items() if v==e.get("attach")),next(iter(self.neighbors)))
            row("Connect to", "neighbor", neighbor, list(self.neighbors))
            row("Wall of neighbor", "edge", e["edge"], SIDES)
            row("Slide along wall (m)", "offset", e["offset"])
            row("Shared door shift (m)", "doorShift", e.get("doorShift",0))
            self.update_fields()
            if e["id"]!=0:
                row("Level to clear", "clearLevel", e.get("clearLevel", 0))
            row("Default finish", "theme", FINISHES[e["theme"]], FINISHES)
            ttk.Button(self.form,text="Windows and doors…",command=self.openings).grid(row=self.line,columnspan=2,sticky="w",pady=5)
        elif self.section=="hallways":
            rooms=self.store.data["rooms"]
            self.neighbors={f"{r['id']+1}. {self.words.get(r['name'],r['name'])}":r["id"] for r in rooms}
            for key,label in (("start","From"),("end","To")):
                name=next(n for n,i in self.neighbors.items() if i==e[key])
                row(label+" room",key,name,list(self.neighbors))
                row(label+" wall",key+"Wall",e[key+"Wall"],SIDES)
                row(label+" offset (m)",key+"Shift",e[key+"Shift"])
            row("Hallway width (m)","width",e["width"])
            row("Route","route",e["route"],ROUTES)
            if index<len(rows):
                ttk.Button(self.form,text="Delete hallway",command=self.delete_hall).grid(row=self.line,columnspan=2,sticky="w",pady=8)
        else:
            choices = self.art_names()
            row("Artwork", "art", choices[e["art"]], choices)
            row("Placement", "placement", e["placement"], ["floor", "rug", "wall"], index < len(rows))
            for i, label in enumerate(("Width (m)", "Depth (m)", "Height (m)")):
                row(label, "size"+str(i), e["size"][i])
            row("Mint finish (coins)", "price0", e["prices"][0])
            row("Berry finish (coins)", "price1", e["prices"][1])
            ttk.Button(self.form, text="Import 5 PNG views…", command=self.import_art).grid(row=self.line, columnspan=2, sticky="w", pady=8)
        self.last_mode = self.vars["mode"].get() if self.section=="rooms" else ""
        self.dirty = False
        self.status.set("Drag the room to move it. Drag the corner handle to resize." if self.section=="rooms" else "")
        self.draw()

    def art_names(self):
        return [f"{i:02}  {self.words.get(f['name'], f['name'])}" for i,f in enumerate(self.store.data["furniture"][:24])] + ["Custom PNG artwork"]

    def update_fields(self):
        free = self.vars["mode"].get()=="Free position"
        for key in ("x","y","neighbor","edge","offset","doorShift"):
            enabled = free if key in ("x","y") else not free
            state = ("readonly" if key in ("neighbor","edge") else "normal") if enabled else "disabled"
            self.fields[key].configure(state=state)

    def change(self, *_):
        self.dirty = True
        if self.section=="rooms" and "offset" in self.fields:
            mode=self.vars["mode"].get()
            if self.last_mode!=mode:
                self.last_mode=mode
                if mode=="Free position" and self.plan_screen:
                    current=self.plan_screen[1][self.entry["id"]]["center"]
                    self.vars["x"].set(str(current[0]))
                    self.vars["y"].set(str(current[1]))
            self.update_fields()
        self.status.set("Unsaved changes")
        self.draw()

    def openings(self):
        try:
            current = self.values()
            index = current["id"]
            rooms = self.store.data["rooms"][:]
            rooms[index:index+1] = [current]
            plan = geometry(rooms)
            passages(rooms, plan, self.store.data["hallways"])
            items = edit_openings(self.root, rooms, plan, index)
        except (ValueError, KeyError) as exc:
            messagebox.showerror("Windows and doors",str(exc),parent=self.root)
            return
        if items is not None:
            self.entry["openings"] = items
            self.change()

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
            e.update(width=float(v["width"]), depth=float(v["depth"]),
                     theme=FINISHES.index(v["theme"]), clearLevel=int(v.get("clearLevel",0)))
            free = v["mode"]=="Free position"
            e.update(mode="free" if free else "attached",
                     attach=self.neighbors[v["neighbor"]],edge=v["edge"])
            if free:
                e.update(x=float(v["x"]),y=float(v["y"]))
            else:
                e["offset"]=float(v["offset"])
                e["doorShift"]=float(v["doorShift"])
        elif self.section=="hallways":
            for key in ("start","end"):
                e[key]=self.neighbors[v[key]]
                e[key+"Wall"]=v[key+"Wall"]
                e[key+"Shift"]=float(v[key+"Shift"])
            e.update(width=float(v["width"]),route=v["route"])
        else:
            art = self.art_names().index(v["art"])
            e.update(placement=v["placement"], art=-1 if art==24 else art,
                     size=[float(v["size"+str(i)]) for i in range(3)],
                     prices=[int(v["price"+str(i)]) for i in range(2)])
            if e["art"] != -1:
                e.pop("image", None)
                e.pop("crop", None)
        return e

    def delete_hall(self):
        if not messagebox.askyesno("Delete hallway?", "Remove this passage and its two doorways?",parent=self.root):
            return
        try:
            self.store.delete_hall(self.entry["id"])
        except (ValueError,OSError) as error:
            messagebox.showerror("Unable to save",str(error),parent=self.root)
            return
        self.open(0)
        self.status.set("Hallway removed")

    def save(self):
        try:
            entry = self.values()
            self.store.save(self.section, entry, self.images if entry.get("art") == -1 else None)
        except (KeyError, ValueError, OSError) as exc:
            messagebox.showerror("Unable to save", str(exc), parent=self.root)
            return
        self.open(entry["id"])
        self.status.set("Saved to project")

    def pick_room(self, event):
        self.room_drag = None
        if not self.plan_screen or self.section!="rooms":
            return
        hits = self.preview.find_overlapping(event.x,event.y,event.x,event.y)
        tags = [tag for item in reversed(hits) for tag in self.preview.gettags(item)
                if tag.startswith("room-")]
        resize = any("resize" in self.preview.gettags(item) for item in hits)
        if not tags and not resize:
            return
        current = self.entry["id"]
        index = current if resize or f"room-{current}" in tags else int(tags[0][5:])
        if index != self.entry["id"]:
            if not self.leave():
                return
            self.open(index)
        if self.plan_screen:
            self.room_drag = (event.x,event.y,index,resize)

    def drag_room(self, event):
        if not self.room_drag or not self.plan_screen:
            return
        x0,y0,index,resize = self.room_drag
        dx,dy = event.x-x0,event.y-y0
        if abs(dx)+abs(dy)<6:
            return
        rooms,plan,k,project = self.plan_screen
        x,y = plan[index]["center"]
        x,y = x+dx/k,y-dy/k
        free = is_free(rooms[index])
        if resize or free:
            # The resize handle changes both half-extents about the fixed center.
            proposed = dict(rooms[index])
            if resize:
                proposed["width"] = round(max(MIN_SIZE,min(MAX_SIZE,proposed["width"]+2*dx/k)),2)
                proposed["depth"] = round(max(MIN_SIZE,min(MAX_SIZE,proposed["depth"]+2*dy/k)),2)
            else:
                proposed.update(x=round(x,2),y=round(y,2))
            changes = rooms[:]
            changes[index] = proposed
            try:
                snap = proposed,geometry(changes)
            except ValueError as error:
                self.status.set(str(error))
                self.preview.delete("ghost")
                return None
        else:
            snap = snap_room(rooms,index,x,y,plan)
        self.preview.delete("ghost")
        if snap:
            proposed,new_plan = snap
            staged=rooms[:]
            staged[index]=proposed
            try:
                paths=passages(staged,new_plan,self.store.data["hallways"])
                place_openings(staged,new_plan)
            except ValueError as error:
                self.status.set(str(error))
                return None
            for path in paths:
                coords=[v for px,py in path for v in project(px,py)]
                self.preview.create_line(*coords,fill="#7d6754",dash=(4,2),width=2,tags=("ghost",))
            if resize:
                self.status.set(f'{proposed["width"]:.2f} × {proposed["depth"]:.2f} m')
            elif free:
                self.status.set(f'Center ({proposed["x"]:.2f}, {proposed["y"]:.2f}) m')
            else:
                name = rooms[proposed["attach"]]["name"]
                self.status.set(f"Release to connect to {self.words.get(name,name)} on the {proposed['edge']} wall.")
            outlines = [(i,g["center"]) for i,g in enumerate(new_plan)
                        if i==index or g["center"]!=plan[i]["center"]]
        else:
            self.status.set("Move closer to a free wall.")
            outlines = [(index,(x,y))]
        for i,(cx,cy) in outlines:
            shape = new_plan[i]["bands"] if snap else plan[i]["bands"]
            points = [v for a,b in outline(shape) for v in project(cx+a,cy+b)]
            self.preview.create_polygon(*points,fill="",outline="#26776b" if snap else "#b24938",
                                        width=3,dash=(6,3),tags=("ghost",))
        return snap

    def drop_room(self, event):
        if not self.room_drag:
            return
        x,y,index,resize = self.room_drag
        moved = abs(event.x-x)+abs(event.y-y)>=6
        snap = self.drag_room(event) if moved else None
        self.room_drag = None
        self.preview.delete("ghost")
        if snap:
            proposed,_ = snap
            if resize:
                for key in ("width","depth"):
                    self.vars[key].set(str(proposed[key]))
            elif is_free(proposed):
                for key in ("x","y"):
                    self.vars[key].set(str(proposed[key]))
            else:
                self.vars["neighbor"].set(next(k for k,v in self.neighbors.items() if v==proposed["attach"]))
                self.vars["edge"].set(proposed["edge"])
                self.vars["offset"].set(str(proposed["offset"]))
        elif moved:
            self.status.set("No connection here. Drag beside a free wall.")

    def draw(self):
        c = self.preview
        self.plan_screen = None
        c.delete("all")
        self.photo = None
        w, h = c.winfo_width(), c.winfo_height()
        if w<10 or not self.vars:
            return
        try:
            current = self.values()
            if self.section in ("rooms","hallways"):
                rooms = self.store.data["rooms"][:]
                halls = self.store.data["hallways"][:]
                entries = rooms if self.section=="rooms" else halls
                entries[current["id"]:current["id"]+1] = [current]
                try:
                    plan=geometry(rooms)
                except ValueError as error:
                    c.create_text(w/2,h/2,width=w-35,text=str(error),fill="#8d3527")
                    return
                error_text=""
                try:
                    paths=passages(rooms,plan,halls)
                    place_openings(rooms,plan)
                except ValueError as error:
                    error_text=str(error)
                    paths=[]
                left = min(g["center"][0]-r["width"]/2 for r,g in zip(rooms,plan))
                right = max(g["center"][0]+r["width"]/2 for r,g in zip(rooms,plan))
                low = min(g["center"][1]-r["depth"]/2 for r,g in zip(rooms,plan))
                high = max(g["center"][1]+r["depth"]/2 for r,g in zip(rooms,plan))
                # Leave enough garden around the house to drag a room onto an exterior wall.
                margin_x = max(r["width"] for r in rooms)
                margin_y = max(r["depth"] for r in rooms)
                k = min((w-30)/max(.01,right-left+margin_x),(h-30)/max(.01,high-low+margin_y))
                def project(x,y):
                    return (w/2+(x-(right+left)/2)*k,h/2-(y-(high+low)/2)*k)
                self.plan_screen = (rooms,plan,k,project)
                for hall,path in zip(halls,paths):
                    coords=[v for px,py in path for v in project(px,py)]
                    active=self.section=="hallways" and current["id"]==hall["id"]
                    c.create_line(*coords,width=hall["width"]*k+3,fill="#275d61" if active else "#98795e",joinstyle="miter")
                    c.create_line(*coords,width=max(1,hall["width"]*k),fill="#efd2a4",joinstyle="miter")
                for r,g in zip(rooms,plan):
                    tag = f"room-{r['id']}"
                    x,y = g["center"]
                    points = [v for dx,dy in outline(g["bands"]) for v in project(x+dx,y+dy)]
                    c.create_polygon(*points,fill=COLORS[r["theme"]],outline="#80685c",width=2,tags=(tag,))
                    if self.section=="rooms" and r["id"]==current["id"]:
                        selected=points
                        handle=project(x+r["width"]/2,y-r["depth"]/2)
                    c.create_text(*project(x,y),text=self.words.get(r["name"],r["name"]),
                                  width=max(15,r["width"]*k*.74),fill="#423334",tags=(tag,))
                if self.section=="rooms":
                    c.create_line(*(selected+selected[:2]),fill="#275d61",width=3)
                    hx,hy=handle
                    c.create_rectangle(hx-5,hy-5,hx+5,hy+5,fill="#fff5da",outline="#275d61",width=2,tags=("resize",))
                if error_text:
                    c.create_text(w/2,h-12,width=w-16,text=error_text,fill="#8d3527",anchor="s")
                for r,g in zip(rooms,plan):
                    x,y = g["center"]
                    markers = [(wall,at,.51,"#fff3cf") for wall,at in g["doors"]+g.get("entrances",[])]
                    markers += [(wall,at,1.05,"#146a88") for wall,at in g.get("windows",[])]
                    for side,at,half,color in markers:
                        vertical = side in (1,3)
                        dx = (r["width"]/2 if side==1 else -r["width"]/2) if vertical else at
                        dy = at if vertical else (r["depth"]/2 if side==0 else -r["depth"]/2)
                        ax,ay = project(x+dx,y+dy)
                        hx,hy = (0,half*k) if vertical else (half*k,0)
                        c.create_line(ax-hx,ay-hy,ax+hx,ay+hy,fill=color,width=5)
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
