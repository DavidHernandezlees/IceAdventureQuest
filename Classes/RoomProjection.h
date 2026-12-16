#pragma once
#include "RoomDesign.h"
#include "InteriorCamera.h"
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

inline Frame planFrame(float width,float height) {
    const auto bounds=houseBounds();
    const float w=metre*(bounds.right-bounds.left),h=metre*(bounds.high-bounds.low);
    return {(bounds.left+bounds.right)*metre/2,(bounds.low+bounds.high)*metre/2,
            std::min(width/(w+40),height/(h+40))};
}
// The level camera looks north from just outside the south wall. The vertical
// lens shift keeps wall edges upright. Match the lens in tools/house/bake_walls.py.
constexpr float frontWidth=1536, frontHeight=1280;
struct FrontPoint {
    float x,y,unit;
    bool visible;
};
constexpr float setback=4.30f, eyeHeight=2.25f, horizon=.735f*frontHeight;
inline float lens(float depth) {return .143f*(depth+setback)*frontHeight;}
inline FrontPoint frontProject(ice::RoomPoint point,int id) {
    const float depth=ice::roomSpecs[id].depth;
    const float distance=point.y+depth*.5f+setback;
    const float unit=lens(depth)/std::max(1.f,distance);
    return {frontWidth/2+point.x*unit,horizon+(point.z-eyeHeight)*unit,
            unit,distance>=setback+.91f};
}
// The floor, side walls and furniture all share the architectural camera.
// Distances here are metres. FrontPoint coordinates are in the camera gate.
inline ice::RoomPoint floorPoint(ice::RoomPoint origin,FurniturePose facing,float x,float y,float z) {
    if(facing.mirrored) x=-x;
    for(int i=0;i<facing.rotation();++i) {
        const float temp=x;
        x=y; y=-temp;
    }
    return {origin.x+x,origin.y+y,origin.z+z};
}
inline ice::RoomPoint wallPoint(ice::RoomPoint origin,ice::Wall wall,float along,float high) {
    switch(wall) {
        case ice::East:return {origin.x,origin.y-along,origin.z+high};
        case ice::West:return {origin.x,origin.y+along,origin.z+high};
        default:return {origin.x+along,origin.y,origin.z+high};
    }
}
// Intersect a ray from the orthographic furniture bake with the three
// visible faces of the model. The horizontal surface can sit below a
// headboard, cushions or objects on a counter. Points above its far edge
// continue up the back rather than stretching the top across the whole piece.
struct FurnitureSurface {
    float halfWidth,halfDepth,top,sine,cosine;
    ice::RoomPoint local(float u,float v) const {
        // bake_front.py and bake_luxe.py use 18 degrees of elevation.
        constexpr float sp=.309016994f,cp=.951056516f;
        float nearY=-halfDepth,farY=halfDepth;
        if (sine!=0) {
            const float edge=std::copysign(halfWidth*cosine,sine);
            nearY=std::max(nearY,(-edge-u)/sine);
            farY=std::min(farY,(edge-u)/sine);
        }
        const float atTop=(v-top*cp)*cosine/sp-u*sine;
        const float y=std::min(halfDepth,std::max(-halfDepth,std::min(farY,std::max(nearY,atTop))));
        return {(u+y*sine)/cosine,y,(v-sp*(y+u*sine)/cosine)/cp};
    }
};
inline FurnitureSurface furnitureSurface(ice::Footprint bounds,int turn,float top) {
    // The two side bakes look inward by 16 degrees.
    const float yaw=turn==1?.275637356f:turn==3?-.275637356f:0.f;
    return {bounds.width*.5f,bounds.depth*.5f,top,yaw,yaw==0?1.f:.961261696f};
}

// Keep the original camera gate and every piece at one uniform scale. The
// larger room render supplies floor, ceiling and walls beyond that gate.
constexpr float shellWidth=3072, shellHeight=4096, shellCenterY=358.4f;
inline Frame frontFrame(float width,float height) {
    auto frame=fitFrame(width,height,frontWidth,frontHeight);
    // Only extreme split screens can be wider/taller than the panorama.
    frame.scale=std::max(frame.scale,std::max(width/shellWidth,height/shellHeight));
    const float half=height/(2*frame.scale);
    frame.cy=std::max(shellCenterY-shellHeight/2+half,
                      std::min(shellCenterY+shellHeight/2-half,frontHeight*.6f-.2f*half));
    return frame;
}

// Invert the perspective at the furniture's feet. The back edge is also
// the farthest legal drop, so dragging above it never crosses the horizon.
inline void placeFront(ice::PlacedItem &p,float x,float y,int id) {
    const auto &room=ice::roomSpecs[id];
    const float dx=x-frontWidth/2, focal=lens(room.depth);
    const float back=room.depth*.5f;
    if (!p.onWall()) {
        const float unit=std::max(focal/(room.depth+setback),(horizon-y)/eyeHeight);
        ice::setRoomPosition(p,{dx/unit,focal/unit-back-setback,0},false,id);
        return;
    }
    // Intersect the ray with the back or a side wall. The wall nearest the
    // camera is cut away, so never place new wall art behind the viewer.
    const float half=room.width*.5f-.16f;
    const float wallUnit=focal/(room.depth+setback-.16f);
    const float unit=std::max(wallUnit,std::abs(dx)/half);
    const auto side=std::abs(dx)>half*wallUnit
                   ? (dx<0?ice::West:ice::East) : ice::North;
    ice::mount(p,{dx/unit,focal/unit-back-setback,eyeHeight+(y-horizon)/unit},side,id);
}

inline bool inFront(const ice::PlacedItem &p,int id) {
    const auto a=frontProject(ice::roomPosition(p,id),id);
    return a.visible && a.x>=0 && a.x<=frontWidth && a.y>=0 && a.y<=frontHeight &&
           (!p.onWall() || ice::wallSide(p)!=ice::South);
}

inline ice::Wall nearestWall(float x,float y,const ice::RoomSpec &r) {
    float distances[]={r.depth/2-y,r.width/2-x,r.depth/2+y,r.width/2+x};
    return static_cast<ice::Wall>(std::min_element(distances,distances+4)-distances);
}
}
