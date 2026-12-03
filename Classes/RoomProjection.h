#pragma once
#include "RoomDesign.h"
#include <algorithm>
#include <cmath>

namespace interior {
enum class View { Corner, Opposite, Plan };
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
    ice::RoomPoint wall(float x,float y,const ice::RoomSpec &r,bool &left) const {
        const float k=scale(r),a=(x-360)/k,west=-r.width/2+.16f,north=r.depth/2-.16f;
        left=(a-rightX*west-rightY*north)*rightY<0;
        const float px=left?west:(a-rightY*north)/rightX;
        const float py=left?(a-rightX*west)/rightY:north;
        return {px,py,((y-295)/k-tilt*(rightX*py-rightY*px))/lift};
    }
};
inline Lens lens(View view) {
    // Opposing floor diagonals share the same elevation and orthographic distance.
    const float axis=view==View::Opposite?-.70710678f:.70710678f;
    return {axis,axis,.57735027f,.81649658f};
}
}
