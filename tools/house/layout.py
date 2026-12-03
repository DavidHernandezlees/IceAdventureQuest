"""Build one floor plan for both the desktop preview and the Android game."""
from math import isfinite

SIDES = ("north", "east", "south", "west")
DOOR_WIDTH = 1.02
MIN_SIZE, MAX_SIZE = .25, 100.
MAX_COORD = 100000.

def is_free(room):
    return room.get("mode", "free" if room["id"]==0 else "attached")=="free"

def check_range(value, low, high, label):
    if type(value) not in (int,float) or not isfinite(value) or not low <= value <= high:
        raise ValueError(f"{label} must be between {low:g} and {high:g} metres.")


def bands(room):
    w, d = room["width"], room["depth"]
    x, y = round(w / 2, 5), round(d / 2, 5)
    return [[-y, y, -x, x, -x, x]]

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
    defaults = [(-1,"north",0),(0,"north",2.7),(0,"east",-1.35),(2,"north",2.0)]
    for i,r in enumerate(rooms):
        if "shape" in r:
            continue
        if i<4:
            parent,side,offset = defaults[i]
        else:
            plan=geometry(rooms[:i])
            parent=max(range(i),key=lambda j: plan[j]["center"][1]+rooms[j]["depth"]/2)
            side,offset="north",0
        r.update(shape="Rectangle",attach=parent,edge=side,offset=offset)
        for key in ("bay","side"):
            r.pop(key,None)
        try:
            geometry(rooms[:i+1])
        except ValueError:
            # Older custom sizes can invalidate the shipped offsets.
            plan=geometry(rooms[:i])
            parent=max(range(i),key=lambda j: plan[j]["center"][1]+rooms[j]["depth"]/2)
            r.update(attach=parent,edge="north",offset=0)

def upgrade_catalog(data):
    if data["version"] == 5:
        data["version"] = 6
        return
    if data["version"] not in (1, 2, 3, 4):
        return
    rooms = data["rooms"]
    if data["version"] == 1:
        setup_legacy(rooms)
    halls = data.setdefault("hallways", [])
    # Older offsets were measured from the middle of a shortened wall segment.
    # Keep the physical doorway in place when that wall grows to the full width.
    for hall in halls:
        for end in ("start", "end"):
            room = rooms[hall[end]]
            low, high = wall_span(room, room["layout"]["bands"], hall[end + "Wall"])
            hall[end + "Shift"] = round(hall[end + "Shift"] + (low + high) / 2, 5)
    for room in rooms:
        room["shape"] = "Rectangle"
    data["version"] = 6

def geometry(rooms):
    """Resolve attachments, then reject overlap and narrow or obstructed doors."""
    positions = {}
    for r in rooms:
        check_range(r["width"], MIN_SIZE, MAX_SIZE, "Width")
        check_range(r["depth"], MIN_SIZE, MAX_SIZE, "Depth")
        if r.get("mode","free" if r["id"]==0 else "attached") not in ("free","attached"):
            raise ValueError("Choose Free position or Attach to wall.")
    def locate(i, visiting):
        if i in positions:
            return positions[i]
        if i in visiting:
            raise ValueError("These room connections form a loop. Choose a different neighbor.")
        r = rooms[i]
        if r["shape"] != "Rectangle":
            raise ValueError("Each room must have a rectangular floor.")
        if r["edge"] not in SIDES or not isfinite(r["offset"]):
            raise ValueError("Choose a wall and a finite offset.")
        parent = r["attach"]
        if is_free(r):
            pos = (r.get("x",0.),r.get("y",0.))
            for label,value in zip(("X","Y"),pos):
                check_range(value,-MAX_COORD,MAX_COORD,label)
        else:
            if type(parent) is not int or not 0<=parent<len(rooms) or parent==i:
                raise ValueError("Choose another room to connect to.")
            x,y = locate(parent,visiting | {i})
            other = rooms[parent]
            w,d = (r["width"]+other["width"])/2,(r["depth"]+other["depth"])/2
            off = r["offset"]
            dx,dy = {"north":(off,d),"east":(w,off),"south":(off,-d),"west":(-w,off)}[r["edge"]]
            pos = (round(x+dx,5),round(y+dy,5))
        for label,value in zip(("X","Y"),pos):
            check_range(value,-MAX_COORD,MAX_COORD,label)
        positions[i] = pos
        return pos
    plan = [dict(center=locate(i,set()),bands=bands(r),doors=[]) for i,r in enumerate(rooms)]
    for i,r in enumerate(rooms):
        x,y = positions[i]
        for j in range(i):
            xj,yj=positions[j]
            if is_free(r) or is_free(rooms[j]):
                continue
            if abs(x-xj)<(r["width"]+rooms[j]["width"])/2-.0001 and abs(y-yj)<(r["depth"]+rooms[j]["depth"])/2-.0001:
                raise ValueError(f'{r["name"]} overlaps {rooms[j]["name"]}. Change the wall or slide the room.')
        if is_free(r): continue
        p,side = r["attach"],r["edge"]
        opposite = SIDES[(SIDES.index(side)+2)%4]
        axis = 0 if side in ("north","south") else 1
        delta = positions[i][axis]-positions[p][axis]
        a,b = wall_span(rooms[p],plan[p]["bands"],side)
        c,d = wall_span(r,plan[i]["bands"],opposite)
        lo,hi=max(a,c+delta),min(b,d+delta)
        if hi-lo<DOOR_WIDTH+.24:
            raise ValueError("The rooms need at least 1.26 m of shared straight wall for a doorway.")
        shift = r.get("doorShift", 0)
        clearance = (hi - lo - DOOR_WIDTH - .24) / 2
        check_range(shift, -clearance, clearance, "Shared door shift")
        mid=(lo+hi)/2 + shift
        for k,wall,at in ((i,opposite,mid-delta),(p,side,mid)):
            if any(v[0]==SIDES.index(wall) and abs(v[1]-at)<DOOR_WIDTH+.12 for v in plan[k]["doors"]):
                raise ValueError("Two doorways overlap. Slide one of the adjoining rooms.")
            plan[k]["doors"].append([SIDES.index(wall),round(at,5)])
    return plan

ROUTES = ("Automatic", "Straight", "Horizontal first", "Vertical first")
NORMALS = ((0,1),(1,0),(0,-1),(-1,0))

def compact_path(points):
    short=[]
    for p in points:
        if short and p==short[-1]:
            continue
        if len(short)>1:
            a,b=short[-2:]
            # Only collapse continuing straight lines, never a U-turn.
            if (a[0]==b[0]==p[0] and (b[1]-a[1])*(p[1]-b[1])>0 or
                a[1]==b[1]==p[1] and (b[0]-a[0])*(p[0]-b[0])>0):
                short.pop()
        short.append(p)
    return short

def pathway_rects(points,width):
    half=width/2
    for a,b in zip(points,points[1:]):
        if a[0]==b[0]:
            yield a[0]-half,min(a[1],b[1]),a[0]+half,max(a[1],b[1])
        else:
            yield min(a[0],b[0]),a[1]-half,max(a[0],b[0]),a[1]+half
    for x,y in points[1:-1]:
        yield x-half,y-half,x+half,y+half

def crosses_floor(rect,room):
    x,y=room["center"]
    left,bottom,right,top=rect
    for y0,y1,l0,r0,l1,r1 in room["bands"]:
        lo,hi=max(bottom-y,y0),min(top-y,y1)
        if hi-lo<=.0001:
            continue
        u,v=(lo-y0)/(y1-y0),(hi-y0)/(y1-y0)
        low=min(l0+u*(l1-l0),l0+v*(l1-l0))
        high=max(r0+u*(r1-r0),r0+v*(r1-r0))
        if min(right-x,high)-max(left-x,low)>.0001:
            return True
    return False

def passages(rooms,plan,halls):
    """Route each passage in garden space and cut a doorway in each endpoint."""
    paths=[]
    for h in halls:
        width=h["width"]
        check_range(width,DOOR_WIDTH,10,"Hallway width")
        if h["start"]==h["end"] or h["route"] not in ROUTES:
            raise ValueError("Choose two different rooms and a hallway route.")
        ends=[]
        for key in ("start","end"):
            i=h[key]
            if type(i) is not int or not 0<=i<len(rooms) or h[key+"Wall"] not in SIDES:
                raise ValueError("Choose a room and wall for each end.")
            side=h[key+"Wall"]
            wall=SIDES.index(side)
            room=rooms[i]
            lo,hi=wall_span(room,plan[i]["bands"],side)
            shift=h[key+"Shift"]
            check_range(shift,-MAX_SIZE,MAX_SIZE,"Door offset")
            at=(lo+hi)/2+shift
            if at-width/2<lo+.05 or at+width/2>hi-.05:
                raise ValueError("The hallway is wider than the available wall at this offset.")
            if any(w==wall and abs(door-at)<DOOR_WIDTH+.12 for w,door in plan[i]["doors"]):
                raise ValueError("A doorway already occupies this part of the wall.")
            x,y=plan[i]["center"]
            nx,ny=NORMALS[wall]
            point=(round(x+(nx*room["width"]/2 if nx else at),5),
                   round(y+(ny*room["depth"]/2 if ny else at),5))
            ends.append((point,(nx,ny),i,wall,round(at,5)))
        a,na=ends[0][:2]; b,nb=ends[1][:2]
        def valid(points):
            if len(points)<2: return False
            for p,q,z in zip(points,points[1:],points[2:]):
                if (q[0]-p[0])*(z[0]-q[0])+(q[1]-p[1])*(z[1]-q[1]) < 0:
                    return False
            return not any(crosses_floor(rect,room) for rect in pathway_rects(points,width) for room in plan)
        choices=[]
        if (a[0]==b[0] or a[1]==b[1]) and a!=b:
            choices.append([a,b])
        if h["route"]!="Straight":
            lead=width/2+.14
            u=(a[0]+lead*na[0],a[1]+lead*na[1])
            v=(b[0]+lead*nb[0],b[1]+lead*nb[1])
            horizontal=[(v[0],u[1])]
            vertical=[(u[0],v[1])]
            options=[]
            if h["route"]!="Vertical first": options.append(horizontal)
            if h["route"]!="Horizontal first": options.append(vertical)
            if h["route"]=="Automatic":
                mx,my=(u[0]+v[0])/2,(u[1]+v[1])/2
                options.extend([[(mx,u[1]),(mx,v[1])],[(u[0],my),(v[0],my)]])
            choices.extend(compact_path([a,u]+j+[v,b]) for j in options)
        # Prefer the simplest clear route, with its first/last legs facing out of the doors.
        path=None
        for points in sorted(choices,key=len):
            if not valid(points): continue
            if sum((points[1][j]-a[j])*na[j] for j in (0,1))<=0: continue
            if sum((points[-2][j]-b[j])*nb[j] for j in (0,1))<=0: continue
            path=points
            break
        if path is None:
            raise ValueError("No clear hallway between these doors. Move a room or choose different walls.")
        for _,_,i,wall,at in ends:
            plan[i]["doors"].append([wall,at])
        paths.append(path)
    return paths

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
            proposed[index] = dict(room,mode="attached",attach=i,edge=side,offset=slide)
            try:
                preview = geometry(proposed)
            except ValueError:
                continue
            best = distance,proposed[index],preview
    return best[1:] if best else None


def default_openings(room, layout):
    windows = []
    for side in ("south", "west"):
        if any(wall == SIDES.index(side) for wall, at in layout["doors"]):
            continue
        low, high = wall_span(room, layout["bands"], side)
        if high - low >= 2.55:
            at = max(low + 1.25, min(high - 1.25, -.52))
            windows.append(dict(kind="Window", wall=side, at=round(at, 5)))
    return windows


def place_openings(rooms, plan):
    for room, layout in zip(rooms, plan):
        occupied = [(side, at, .57) for side, at in layout["doors"]]
        layout["windows"], layout["entrances"] = [], []
        items = room.get("openings")
        if items is None:
            items = default_openings(room, layout)
        for item in items:
            kind, wall, at = item["kind"], item["wall"], item["at"]
            if kind not in ("Window", "Exterior door") or wall not in SIDES:
                raise ValueError("Choose an opening type and wall.")
            side = SIDES.index(wall)
            half = 1.21 if kind == "Window" else .57
            low, high = wall_span(room, layout["bands"], wall)
            check_range(at, low + half + .035, high - half - .035, f"{kind} center on {wall} wall")
            if any(other == side and abs(at - middle) < half + radius + .04
                   for other, middle, radius in occupied):
                raise ValueError(f"{kind} on the {wall} wall overlaps another window or door.")
            if kind == "Exterior door":
                # The far side of an exterior door must open onto outdoor space.
                x, y = layout["center"]
                nx, ny = NORMALS[side]
                px = x + (nx * room["width"]/2 if nx else at)
                py = y + (ny * room["depth"]/2 if ny else at)
                x1, x2 = sorted((px, px + nx * .12))
                y1, y2 = sorted((py, py + ny * .12))
                area = (x1 - abs(ny)*half, y1 - abs(nx)*half, x2 + abs(ny)*half, y2 + abs(nx)*half)
                if any(other is not layout and crosses_floor(area, other) for other in plan):
                    raise ValueError("This door faces another room. Use a shared door or another wall.")
            occupied.append((side, at, half))
            layout["windows" if kind == "Window" else "entrances"].append([side, at])


def bake(rooms, halls=()):
    plan=geometry(rooms)
    paths=passages(rooms,plan,halls)
    place_openings(rooms,plan)
    for hall,path in zip(halls,paths):
        hall["path"]=path
    for room,layout in zip(rooms,plan):
        room["layout"]=layout

if __name__=="__main__":
    import json
    from pathlib import Path
    import sys
    data=json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
    upgrade_catalog(data)
    bake(data["rooms"],data.get("hallways",[]))
    print(json.dumps(data,ensure_ascii=True))
