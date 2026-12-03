#pragma once
#include "RoomDesign.h"
#include <algorithm>
#include <cmath>

namespace interior {
enum class View { Corner, Opposite, Plan };
// The four azimuths are indexed clockwise around the model as its facing turns.
struct FurniturePose {
    int turns;
    bool mirrored;
    int image(View view) const {
        if (view==View::Plan) return 1;
        const int direction=(turns+(view==View::Opposite?2:0))%4;
        constexpr int images[]={0,3,2,4}; // SE, NE, NW, SW.
        return images[mirrored?(4-direction)%4:direction];
    }
};
inline FurniturePose pose(const ice::PlacedItem &p) {
    if (!p.onWall()) return {p.turns,p.flipped};
    const bool mirror=(p.x<ice::roomSize/2)!=p.flipped;
    return {(ice::wallSide(p)+int(mirror))%4,mirror};
}
struct Lens {
    float rightX,rightY,tilt,lift;
    float scale(const ice::RoomSpec &r) const {
        return std::min(84.f,665.f/(std::abs(rightX)*r.width+std::abs(rightY)*r.depth));
    }
    ice::RoomPoint screen(ice::RoomPoint p,const ice::RoomSpec &r) const {
        const float k=scale(r);
        return {360+k*(rightX*p.x+rightY*p.y),
                295+k*(tilt*(rightX*p.y-rightY*p.x)+lift*p.z),0};
    }
    ice::RoomPoint floor(float x,float y,const ice::RoomSpec &r) const {
        const float k=scale(r),a=(x-360)/k,b=(y-295)/(tilt*k);
        return {rightX*a-rightY*b,rightY*a+rightX*b,0};
    }
    ice::RoomPoint wall(float x,float y,const ice::RoomSpec &r,ice::Wall &side) const {
        const bool reverse=rightX<0;
        const float k=scale(r),a=(x-360)/k;
        const float sideX=(reverse?1:-1)*(r.width/2-.16f);
        const float endY=(reverse?-1:1)*(r.depth/2-.16f);
        const bool sidePlane=a<rightX*sideX+rightY*endY;
        side=sidePlane?(reverse?ice::East:ice::West):(reverse?ice::South:ice::North);
        const float px=sidePlane?sideX:(a-rightY*endY)/rightX;
        const float py=sidePlane?(a-rightX*sideX)/rightY:endY;
        return {px,py,((y-295)/k-tilt*(rightX*py-rightY*px))/lift};
    }
};
inline Lens lens(View view) {
    // Opposing floor diagonals share the same elevation and orthographic distance.
    const float axis=view==View::Opposite?-.70710678f:.70710678f;
    return {axis,axis,.57735027f,.81649658f};
}
}
