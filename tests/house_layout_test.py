import json
import sys
import unittest
from copy import deepcopy
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/house"))
from layout import SIDES, geometry, setup_legacy, snap_room

class RoomLayoutTests(unittest.TestCase):
    def setUp(self):
        self.rooms = [
            dict(id=0,name="Lounge",width=6,depth=6,shape="Bow front",attach=-1,edge="north",offset=0),
            dict(id=1,name="Dining",width=6,depth=6,shape="Octagonal",attach=0,edge="east",offset=0),
            dict(id=2,name="Study",width=6,depth=6,shape="T-shaped",attach=1,edge="north",offset=1),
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
            rooms=json.load(source)["rooms"]
        self.assertEqual(json.loads(json.dumps(geometry(rooms))),[r["layout"] for r in rooms])

    def test_large_legacy_house(self):
        rooms=[dict(id=i,name=str(i),width=5.5+i*.2,depth=5.5+i*.3,bay=1,side="north") for i in range(10)]
        setup_legacy(rooms)
        plan=geometry(rooms)
        self.assertEqual([r["id"] for r in rooms],list(range(10)))
        self.assertEqual(sum(len(g["doors"]) for g in plan),18)

if __name__=="__main__":
    unittest.main()
