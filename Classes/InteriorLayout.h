#pragma once
#include <algorithm>

namespace interior {
constexpr const char *surfaceChanged="ice.petHome.surfaceChanged";

// Coordinates are relative to the safe area. Controls keep the same local
// units for drawing and hit testing, whether below or beside the room.
struct Layout {
    bool wide;
    float panelX,panelWidth,panelScale,headerY;
    float roomWidth,roomY,roomHeight;
};
inline Layout layout(float width,float height,float drawer) {
    const bool wide=width>height;
    const float panelWidth=wide?std::min(height*.94f,width*.46f):std::min(width,720.f);
    const float scale=std::min(panelWidth/720.f,height/690.f);
    const float x=wide?width-panelWidth+(panelWidth-720*scale)*.5f:(width-720*scale)*.5f;
    const float top=height/scale-96;
    const float floor=wide?0:drawer*scale;
    return {wide,x,panelWidth,scale,top,wide?width-panelWidth:width,
            floor,wide?height:top*scale-floor};
}
}
