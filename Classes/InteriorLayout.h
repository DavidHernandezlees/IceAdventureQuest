#pragma once
#include <algorithm>

namespace interior {
// A tap on the neighboring room or a deliberate horizontal swipe advances
// by one. Short and predominantly vertical gestures stay on the same room.
inline int swipeStep(float dx,float dy,float spacing) {
    const float travel=dx<0?-dx:dx;
    if (travel<std::min(76.f,.17f*spacing) || travel<(dy<0?-dy:dy)) return 0;
    return dx<0?1:-1;
}
constexpr const char *surfaceChanged="ice.petHome.surfaceChanged";

// Coordinates are relative to the safe area. Controls keep the same local
// units for drawing and hit testing, whether below or beside the room.
struct Layout {
    bool wide;
    float panelX,panelWidth,panelScale,headerY;
    float roomWidth,roomY,roomHeight;
};
inline Layout layout(float width,float height,float drawer,bool folded=false) {
    const bool wide=width>height;
    const float panelWidth=wide?std::min(height*.85f,width*.415f):std::min(width,720.f);
    const float scale=std::min(panelWidth/720.f,height/690.f);
    const float x=wide?width-panelWidth+(panelWidth-720*scale)*.5f:(width-720*scale)*.5f;
    const float top=height/scale-96;
    const float floor=wide?0:drawer*scale;
    const float reserved=wide && folded?0:panelWidth;
    return {wide,x,reserved,scale,top,wide?width-reserved:width,
            floor,wide?height:top*scale-floor};
}
}
