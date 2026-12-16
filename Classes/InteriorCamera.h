#pragma once
#include <algorithm>

namespace interior {
// A single fixed fit. Viewport size can change when the drawer opens, but
// there is no player zoom or pan to persist between rooms.
struct Frame {
    float cx,cy,scale;
    float left(float width) const { return width*.5f-cx*scale; }
    float bottom(float height) const { return height*.5f-cy*scale; }
};
inline Frame fitFrame(float width,float height,float imageWidth,float imageHeight) {
    return {imageWidth*.5f,imageHeight*.5f,std::min(width/imageWidth,height/imageHeight)};
}
}
