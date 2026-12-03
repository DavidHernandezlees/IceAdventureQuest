import json
import sys
import unittest
from copy import deepcopy
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/house"))
from layout import SIDES, geometry, setup_legacy, snap_room, passages, bake, upgrade_catalog, outline, place_openings

class RoomLayoutTests(unittest.TestCase):
    def setUp(self):
        self.rooms = [
            dict(id=0,name="Lounge",width=6,depth=6,shape="Rectangle",attach=-1,edge="north",offset=0),
            dict(id=1,name="Dining",width=6,depth=6,shape="Rectangle",attach=0,edge="east",offset=0),
            dict(id=2,name="Study",width=6,depth=6,shape="Rectangle",attach=1,edge="north",offset=1),
        ]

    def test_shared_doors_follow_attached_rooms(self):
        before=geometry(self.rooms)
        self.rooms[1].update(edge="west",offset=.5)
        after=geometry(self.rooms)
        self.assertNotEqual(after[2]["center"],before[2]["center"])
        for child in (1,2):
            parent=self.rooms[child]["attach"]
            side=SIDES.index(self.rooms[child]["edge"])
            axis=1 if side%2 else 0
            parent_at=next(at for wall,at in after[parent]["doors"] if wall==side)
            child_at=next(at for wall,at in after[child]["doors"] if wall==(side+2)%4)
            self.assertAlmostEqual(after[parent]["center"][axis]+parent_at,
                                   after[child]["center"][axis]+child_at)

    def test_invalid_connections(self):
        for edits in (dict(attach=2),dict(edge="east",offset=30)):
            rooms=deepcopy(self.rooms)
            rooms[1].update(edits)
            with self.assertRaises(ValueError):
                geometry(rooms)
        self.rooms[2].update(attach=0,edge="east",offset=0)
        with self.assertRaises(ValueError):
            geometry(self.rooms)

    def test_drag_snap_keeps_original_until_save(self):
        plan=geometry(self.rooms)
        other,updated=snap_room(self.rooms,2,-6,0,plan)
        self.assertEqual((other["attach"],other["edge"],other["offset"]),(0,"west",0))
        self.assertEqual(updated[2]["center"],(-6,0))
        self.assertEqual(self.rooms[2]["attach"],1)
        self.assertIsNone(snap_room(self.rooms,2,100,100,plan))

    def test_baked_catalog_matches_editor(self):
        with (ROOT/"content/house.json").open(encoding="utf-8") as source:
            data=json.load(source)
        rooms=data["rooms"]
        plan=geometry(rooms)
        paths=passages(rooms,plan,data["hallways"])
        place_openings(rooms,plan)
        self.assertEqual(json.loads(json.dumps(plan)),[r["layout"] for r in rooms])
        self.assertEqual(json.loads(json.dumps(paths)),[h["path"] for h in data["hallways"]])

    def test_free_rooms_can_overlap_and_move_off_origin(self):
        self.rooms[0].update(mode="free",x=-14.75,y=29)
        self.rooms[1].update(mode="free",x=-14.75,y=29,width=3.5,depth=19)
        p=geometry(self.rooms)
        self.assertEqual(p[1]["center"],p[0]["center"])
        self.assertEqual(p[0]["doors"],[])
        self.assertEqual(p[2]["center"],(-13.75,41.5))

    def test_straight_passage_resizes_and_deletes(self):
        self.rooms=self.rooms[:2]
        self.rooms[1].update(mode="free",x=11,y=0)
        h=dict(id=0,name="Link",start=0,end=1,startWall="east",endWall="west",
               startShift=0,endShift=0,width=1.2,route="Straight")
        bake(self.rooms,[h])
        self.assertEqual(h["path"],[(3.,0.),(8.,0.)])
        self.rooms[1]["x"]=15
        bake(self.rooms,[h])
        self.assertEqual(h["path"][-1],(12.,0.))
        with self.assertRaises(ValueError):
            bake(self.rooms,[dict(h,width=9)])
        blocking=dict(self.rooms[1],id=2,name="Block",x=7.5,y=0,width=2,depth=2)
        with self.assertRaises(ValueError):
            bake(self.rooms+[blocking],[h])
        bake(self.rooms,[])
        self.assertFalse(any(r["layout"]["doors"] for r in self.rooms))

    def test_shipped_rooms_have_four_full_sides(self):
        data=json.loads((ROOT/"content/house.json").read_text(encoding="utf-8"))
        for room in data["rooms"]:
            w, d = room["width"]/2, room["depth"]/2
            self.assertEqual(room["shape"], "Rectangle")
            self.assertEqual(set(outline(room["layout"]["bands"])),
                             {(-w,-d), (w,-d), (w,d), (-w,d)})

    def test_migration_retains_a_straight_hall_with_an_off_center_door(self):
        rooms=deepcopy(self.rooms[:2])
        rooms[0].update(shape="Stepped bay",layout={"bands":[[-3,-1,-2,2,-2,2],[-1,3,-3,3,-3,3]]})
        rooms[1].update(shape="Octagonal",mode="free",x=11,y=0,
                        layout={"bands":[[-3,-1,-2,2,-3,3],[-1,1,-3,3,-3,3],[1,3,-3,3,-2,2]]})
        hall=dict(start=0,end=1,startWall="east",endWall="west",startShift=-1,endShift=0,
                  width=1.2,route="Straight")
        data=dict(version=4,rooms=rooms,hallways=[hall])
        upgrade_catalog(data)
        bake(rooms,[hall])
        self.assertEqual(hall["path"],[(3,0),(8,0)])
        self.assertEqual([r["shape"] for r in rooms],["Rectangle"]*2)
        snapshot=deepcopy(data)
        upgrade_catalog(data)
        self.assertEqual(snapshot,data)

    def test_shared_door_moves_on_both_sides(self):
        before=geometry(self.rooms)
        self.rooms[1]["doorShift"]=.75
        after=geometry(self.rooms)
        for i,wall in ((0,1),(1,3)):
            self.assertAlmostEqual(dict(after[i]["doors"])[wall]-dict(before[i]["doors"])[wall],.75)
        self.rooms[1]["doorShift"]=3.1
        with self.assertRaises(ValueError): geometry(self.rooms)

    def test_authored_openings_and_conflicts(self):
        r=self.rooms[0]
        r["openings"]=[dict(kind="Window",wall="south",at=-1.4),
                       dict(kind="Exterior door",wall="south",at=1)]
        bake(self.rooms)
        self.assertEqual(r["layout"]["windows"],[[2,-1.4]])
        self.assertEqual(r["layout"]["entrances"],[[2,1]])
        for change in (dict(at=-1),dict(at=3),dict(wall="east",at=0),
                       dict(wall="east",at=1.8)):
            saved=r["openings"][1]
            r["openings"][1]=dict(saved,**change)
            with self.assertRaises(ValueError): bake(self.rooms)
            r["openings"][1]=saved
        r["openings"]=[]
        bake(self.rooms)
        self.assertEqual(r["layout"]["windows"],[])

    def test_large_legacy_house(self):
        rooms=[dict(id=i,name=str(i),width=5.5+i*.2,depth=5.5+i*.3,bay=1,side="north") for i in range(10)]
        setup_legacy(rooms)
        plan=geometry(rooms)
        self.assertEqual([r["id"] for r in rooms],list(range(10)))
        self.assertEqual(sum(len(g["doors"]) for g in plan),18)

if __name__=="__main__":
    unittest.main()
