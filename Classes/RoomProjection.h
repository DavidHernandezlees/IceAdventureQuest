#pragma once
#include "RoomDesign.h"
#include <algorithm>
#include <cmath>

namespace interior {
constexpr float metre=100.f;
struct FurniturePose {
    int turns;
    bool mirrored;
    int rotation() const { return (turns+4-int(mirrored))%4; }
};
inline FurniturePose pose(const ice::PlacedItem &p) {
    if (!p.onWall()) return {p.turns,p.flipped};
    const bool mirror=(p.x<ice::roomSize/2)!=p.flipped;
    return {(ice::wallSide(p)+int(mirror))%4,mirror};
}
struct Bounds {float left,right,low,high;};
inline const Bounds &houseBounds() {
    static const Bounds bounds=[] {
        const auto &first=ice::roomSpecs[0];
        Bounds box{first.x,first.x,first.y,first.y};
        for(const auto &r:ice::roomSpecs) {
            box.left=std::min(box.left,r.x-r.width/2); box.right=std::max(box.right,r.x+r.width/2);
            box.low=std::min(box.low,r.y-r.depth/2); box.high=std::max(box.high,r.y+r.depth/2);
        }
        for(int i=0;i<ice::hallwayCount;++i) {
            const auto &h=ice::hallways[i];
            for(int j=0;j<h.count;++j) {
                const auto pt=h.path[j];float r=h.width/2;
                box.left=std::min(box.left,pt.x-r);box.right=std::max(box.right,pt.x+r);
                box.low=std::min(box.low,pt.y-r);box.high=std::max(box.high,pt.y+r);
            }
        }
        return box;
    }();
    return bounds;
}

// The plan and the room editor use a single world space. Only the frame changes.
struct Frame {
    float cx,cy,scale,fill;
};
inline Frame frame(int id,float width,float height) {
    auto bounds=houseBounds();
    if (id>=0) {
        const auto &r=ice::roomSpecs[id];
        bounds={r.x-r.width/2,r.x+r.width/2,r.y-r.depth/2,r.y+r.depth/2};
    }
    const float w=metre*(bounds.right-bounds.left),h=metre*(bounds.high-bounds.low);
    const float fit=std::min(width/(w+40),height/(h+40));
    return {(bounds.left+bounds.right)*metre/2,(bounds.low+bounds.high)*metre/2,
            fit, std::max(width/w,height/h)/fit};
}
// The level camera looks north from just outside the south wall. The vertical
// lens shift keeps wall edges upright. Match the lens in tools/house/bake_walls.py.
constexpr float frontWidth=1536, frontHeight=1280;
struct FrontPoint {
    float x,y,unit;
    bool visible;
};
inline FrontPoint frontProject(ice::RoomPoint point,int id) {
    const float depth=ice::roomSpecs[id].depth;
    // Use a longer lens for the movable layers to keep the near seats and
    // resident in frame. The wall plane retains exactly .143 image heights/m.
    const float setback=4.30f;
    const float distance=point.y+depth*.5f+setback;
    const float unit=.143f*(depth+setback)*frontHeight/std::max(1.f,distance);
    return {frontWidth/2+point.x*unit,.735f*frontHeight+(point.z-2.25f)*unit,
            unit,distance>=setback+.91f};
}
inline Frame frontFrame(float width,float height) {
    return {frontWidth/2,frontHeight/2,std::max(width/frontWidth,height/frontHeight),1};
}

inline ice::Wall nearestWall(float x,float y,const ice::RoomSpec &r) {
    float distances[]={r.depth/2-y,r.width/2-x,r.depth/2+y,r.width/2+x};
    return static_cast<ice::Wall>(std::min_element(distances,distances+4)-distances);
}
}
