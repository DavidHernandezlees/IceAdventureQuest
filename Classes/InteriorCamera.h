#pragma once
#include <algorithm>

namespace interior {
// Origin in viewport units. The same transform is inverted for picking and placement.
struct Camera {
    float zoom=1, x=0, y=0;
    static float offset(float position,float scale,float extent) {
        const float spare=extent*(1.f-scale);
        return spare>=0 ? spare*.5f : std::max(spare,std::min(0.f,position));
    }
    void focus(float oldX,float oldY,float newX,float newY,float scale,float width=720,float height=720) {
        scale=std::max(.75f,std::min(2.5f,scale));
        const float ratio=scale/zoom;
        x=offset(newX-(oldX-x)*ratio,scale,width);
        y=offset(newY-(oldY-y)*ratio,scale,height);
        zoom=scale;
    }
};
}
