"""Build one floor plan for both the desktop preview and the Android game."""
from math import isfinite

# Each horizontal strip has bottom/top Y and left/right X limits at each end.
# Fractions measure across the room's full bounding box, from its southwest corner.
SHAPES = {
    "Bow front": [(0,.07,.22,.78,.11,.89), (.07,.17,.11,.89,.035,.965),
                  (.17,.31,.035,.965,0,1), (.31,1,0,1,0,1)],
    "L-shaped": [(0,.43,0,.70,0,.70), (.43,1,0,1,0,1)],
    "Octagonal": [(0,.24,.15,.85,0,1), (.24,.76,0,1,0,1), (.76,1,0,1,.15,.85)],
    "T-shaped": [(0,.57,.15,.85,.15,.85), (.57,1,0,1,0,1)],
}
SIDES = ("north", "east", "south", "west")
DOOR_WIDTH = 1.02

def bands(room):
    w, d = room["width"], room["depth"]
    return [[round((y-.5)*d,5) for y in row[:2]] + [round((x-.5)*w,5) for x in row[2:]]
            for row in SHAPES[room["shape"]]]

def outline(strips):
    right, left = [], []
    for y0,y1,l0,r0,l1,r1 in strips:
        for path, a, b in ((left,l0,l1),(right,r0,r1)):
            if not path or path[-1] != (a,y0):
                path.append((a,y0))
            path.append((b,y1))
    return right + list(reversed(left))

def wall_span(room, strips, side):
    if side=="north":
        return strips[-1][4:6]
    if side=="south":
        return strips[0][2:4]
    west = side=="west"
    target = room["width"]*(-.5 if west else .5)
    col = 2 if west else 3
    straight = [s for s in strips if abs(s[col]-target)<.0001 and abs(s[col+2]-target)<.0001]
    return straight[0][0],straight[-1][1]

def setup_legacy(rooms):
    # Preserve permanent IDs, names and sizes from hallway-era catalogs.
    defaults = [("Bow front",-1,"north",0),("L-shaped",0,"north",2.7),
                ("Octagonal",0,"east",-1.35),("T-shaped",2,"north",2.0)]
    for i,r in enumerate(rooms):
        if "shape" in r:
            continue
        if i<4:
            shape,parent,side,offset = defaults[i]
        else:
            plan=geometry(rooms[:i])
            parent=max(range(i),key=lambda j: plan[j]["center"][1]+rooms[j]["depth"]/2)
            shape,side,offset="Octagonal","north",0
        r.update(shape=shape,attach=parent,edge=side,offset=offset)
        for key in ("bay","side"):
            r.pop(key,None)
        try:
            geometry(rooms[:i+1])
        except ValueError:
            # Older custom sizes can invalidate the shipped offsets.
            plan=geometry(rooms[:i])
            parent=max(range(i),key=lambda j: plan[j]["center"][1]+rooms[j]["depth"]/2)
            r.update(attach=parent,edge="north",offset=0)

def geometry(rooms):
    """Resolve attachments, then reject overlap and narrow or obstructed doors."""
    positions = {}
    def locate(i, visiting):
        if i in positions:
            return positions[i]
        if i in visiting:
            raise ValueError("These room connections form a loop. Choose a different neighbor.")
        r = rooms[i]
        if r["shape"] not in SHAPES or r["edge"] not in SIDES or not isfinite(r["offset"]):
            raise ValueError("Choose a room shape, a wall and a finite offset.")
        parent = r["attach"]
        if i==0 and parent==-1:
            pos = (0.,0.)
        else:
            if type(parent) is not int or not 0<=parent<len(rooms) or parent==i or i==0:
                raise ValueError("Choose another room to connect to.")
            x,y = locate(parent,visiting | {i})
            other = rooms[parent]
            w,d = (r["width"]+other["width"])/2,(r["depth"]+other["depth"])/2
            off = r["offset"]
            dx,dy = {"north":(off,d),"east":(w,off),"south":(off,-d),"west":(-w,off)}[r["edge"]]
            pos = (round(x+dx,5),round(y+dy,5))
        positions[i] = pos
        return pos
    plan = [dict(center=locate(i,set()),bands=bands(r),doors=[]) for i,r in enumerate(rooms)]
    for i,r in enumerate(rooms):
        x,y = positions[i]
        for j in range(i):
            xj,yj=positions[j]
            if abs(x-xj)<(r["width"]+rooms[j]["width"])/2-.0001 and abs(y-yj)<(r["depth"]+rooms[j]["depth"])/2-.0001:
                raise ValueError(f'{r["name"]} overlaps {rooms[j]["name"]}. Change the wall or slide the room.')
        if i==0: continue
        p,side = r["attach"],r["edge"]
        opposite = SIDES[(SIDES.index(side)+2)%4]
        axis = 0 if side in ("north","south") else 1
        delta = positions[i][axis]-positions[p][axis]
        a,b = wall_span(rooms[p],plan[p]["bands"],side)
        c,d = wall_span(r,plan[i]["bands"],opposite)
        lo,hi=max(a,c+delta),min(b,d+delta)
        if hi-lo<DOOR_WIDTH+.24:
            raise ValueError("The rooms need at least 1.26 m of shared straight wall for a doorway.")
        mid=(lo+hi)/2
        for k,wall,at in ((i,opposite,mid-delta),(p,side,mid)):
            if any(v[0]==SIDES.index(wall) and abs(v[1]-at)<DOOR_WIDTH+.12 for v in plan[k]["doors"]):
                raise ValueError("Two doorways overlap. Slide one of the adjoining rooms.")
            plan[k]["doors"].append([SIDES.index(wall),round(at,5)])
    return plan

def snap_room(rooms, index, x, y, plan):
    """Find the closest valid shared wall to the dragged room's desired center."""
    room = rooms[index]
    best = None
    reach = min(room["width"],room["depth"])*.45
    for i, neighbor in enumerate(rooms):
        if i==index:
            continue
        nx,ny = plan[i]["center"]
        for side in SIDES:
            vertical = side in ("east","west")
            width = room["width"]+neighbor["width"]
            depth = room["depth"]+neighbor["depth"]
            target = {"north":ny+depth/2,"east":nx+width/2,
                      "south":ny-depth/2,"west":nx-width/2}[side]
            distance = abs((x if vertical else y)-target)
            if distance>reach or best and distance>=best[0]:
                continue
            slide = round((y-ny if vertical else x-nx)*4)/4
            proposed = rooms[:]
            proposed[index] = dict(room,attach=i,edge=side,offset=slide)
            try:
                preview = geometry(proposed)
            except ValueError:
                continue
            best = distance,proposed[index],preview
    return best[1:] if best else None


def bake(rooms):
    for room,layout in zip(rooms,geometry(rooms)):
        room["layout"]=layout

if __name__=="__main__":
    import json
    from pathlib import Path
    import sys
    data=json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
    setup_legacy(data["rooms"])
    bake(data["rooms"])
    data["version"]=2
    print(json.dumps(data,ensure_ascii=True))
