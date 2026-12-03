"""Edit wall openings in a single room, with distances measured from wall centers."""
from copy import deepcopy
import tkinter as tk
from tkinter import messagebox, ttk

from layout import SIDES, default_openings, place_openings


def edit_openings(parent, rooms, plan, index):
    room, geometry = rooms[index], plan[index]
    items = deepcopy(room.get("openings", default_openings(room, geometry)))
    dialog = tk.Toplevel(parent)
    dialog.title("Windows and doors")
    dialog.transient(parent)
    panel = ttk.Frame(dialog, padding=12)
    panel.pack(fill="both", expand=True)
    ttk.Label(panel, text="Select an opening to move it, or choose a wall and add one.").pack(anchor="w")
    canvas = tk.Canvas(panel, width=430, height=214, bg="#f7f4ea", highlightthickness=0)
    canvas.pack(fill="x", pady=6)
    listing = tk.Listbox(panel, height=4, exportselection=False)
    listing.pack(fill="x")
    fields = ttk.Frame(panel)
    fields.pack(fill="x", pady=6)
    kind, side, offset = (tk.StringVar(dialog, value=v) for v in ("Window", "north", "0"))
    ttk.Combobox(fields, textvariable=kind, values=("Window", "Exterior door"), state="readonly", width=13).pack(side="left")
    ttk.Combobox(fields, textvariable=side, values=SIDES, state="readonly", width=7).pack(side="left", padx=5)
    ttk.Label(fields, text="Offset (m)").pack(side="left")
    ttk.Entry(fields, textvariable=offset, width=8).pack(side="left", padx=4)
    note = tk.StringVar(dialog, value="Click a wall to set the offset. Positive goes east or north.")
    ttk.Label(panel, textvariable=note, wraplength=425).pack(anchor="w")
    actions = ttk.Frame(panel)
    actions.pack(fill="x", pady=(8,0))
    result = None
    scale = min(338/room["width"], 150/room["depth"])
    x0, y0 = 215, 106
    halfx, halfy = room["width"]*scale/2, room["depth"]*scale/2

    def selected():
        return next(iter(listing.curselection()), None)

    def marker(wall, at, half, color):
        vertical = wall in ("east","west")
        x = x0 + (halfx if wall=="east" else -halfx) if vertical else x0 + at*scale
        y = y0 - at*scale if vertical else y0 + (halfy if wall=="south" else -halfy)
        dx, dy = (0, half*scale) if vertical else (half*scale, 0)
        canvas.create_line(x-dx,y-dy,x+dx,y+dy,fill=color,width=6)

    def draw():
        canvas.delete("all")
        canvas.create_rectangle(x0-halfx,y0-halfy,x0+halfx,y0+halfy,fill="#e7d1ae",outline="#53493f",width=3)
        for text,x,y in (("North",x0,y0-halfy-14),("South",x0,y0+halfy+14),
                         ("West",x0-halfx-20,y0),("East",x0+halfx+20,y0)):
            canvas.create_text(x,y,text=text)
        for wall,at in geometry["doors"]:
            marker(SIDES[wall],at,.51,"#775542")
        for i,item in enumerate(items):
            color="#136f84" if item["kind"]=="Window" else "#b76725"
            marker(item["wall"],item["at"],1.05 if item["kind"]=="Window" else .51,color)
            if i==selected():
                marker(item["wall"],item["at"],.09,"#fff8d7")

    def choose(event=None):
        i=selected()
        if i is not None:
            item=items[i]
            kind.set(item["kind"]);side.set(item["wall"]);offset.set(str(item["at"]))
        draw()

    def refresh(i=None):
        listing.delete(0,"end")
        for item in items:
            listing.insert("end",f'{item["kind"]}    {item["wall"]}    {item["at"]:+.2f} m')
        if i is not None:
            listing.selection_set(i)
            listing.see(i)
        choose()

    def proposed(rows):
        staged=rooms[:]
        staged[index]=dict(room,openings=rows)
        place_openings(staged,deepcopy(plan))

    def update(action):
        i=selected()
        if action!="Add" and i is None:
            note.set("Select an opening in the list first.")
            return
        rows=items[:]
        try:
            if action=="Remove":
                rows.pop(i)
            else:
                new=dict(kind=kind.get(),wall=side.get(),at=round(float(offset.get()),5))
                if action=="Add":
                    i=len(rows);rows.append(new)
                else:
                    rows[i]=new
            proposed(rows)
        except ValueError as exc:
            note.set(str(exc))
            return
        items[:]=rows
        refresh(min(i,len(rows)-1) if rows else None)
        note.set("Click Done to apply these openings to the room draft.")

    def pick(event):
        x,y=event.x-x0,y0-event.y
        wall=min(zip(SIDES,(abs(y-halfy),abs(x-halfx),abs(y+halfy),abs(x+halfx))),key=lambda pair:pair[1])
        if wall[1]>14: return
        side.set(wall[0]);offset.set(f'{(x if wall[0] in ("north","south") else y)/scale:.2f}')
        note.set("Choose Add or Move selected to use this point.")

    def done():
        nonlocal result
        try: proposed(items)
        except ValueError as exc:
            messagebox.showerror("Windows and doors",str(exc),parent=dialog)
            return
        result=items
        dialog.destroy()

    for text,op in (("Add","Add"),("Move selected","Move"),("Remove","Remove")):
        ttk.Button(actions,text=text,command=lambda a=op:update(a)).pack(side="left")
    ttk.Button(actions,text="Done",command=done).pack(side="right")
    ttk.Button(actions,text="Cancel",command=dialog.destroy).pack(side="right")
    canvas.bind("<Button-1>",pick)
    listing.bind("<<ListboxSelect>>",choose)
    refresh()
    dialog.grab_set()
    parent.wait_window(dialog)
    return result
