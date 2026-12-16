#pragma once
#include <algorithm>

namespace interior {
// A single fixed fit. Opening a popup never changes the room camera.
struct Frame {
    float cx,cy,scale;
    float left(float width) const { return width*.5f-cx*scale; }
    float bottom(float height) const { return height*.5f-cy*scale; }
};
inline Frame fitFrame(float width,float height,float imageWidth,float imageHeight) {
    return {imageWidth*.5f,imageHeight*.5f,std::min(width/imageWidth,height/imageHeight)};
}
}
