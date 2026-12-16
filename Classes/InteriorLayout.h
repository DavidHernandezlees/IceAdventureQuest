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

struct Focus { float left,bottom,right,top; };
// Position the carousel on the physical display centre. A notch on one
// side can limit its size, but must not push the selected room off centre.
constexpr float neighborScale=.66f;
struct PlanLayout { float x,y,scale,radius,spacing; };
inline PlanLayout planLayout(float width,float height,Focus safe) {
    const float x=width*.5f,y=height*.5f;
    const float halfWidth=std::min(x-safe.left,safe.right-x);
    const float halfHeight=std::min(y-safe.bottom,safe.top-y);
    const float scale=std::min(1.22f,std::min(halfWidth/360,halfHeight/400));
    const float radius=std::min(halfWidth*.61f,halfHeight*.5f);
    // Leave a 98-unit gap between the large circle and its smaller
    // neighbours for the navigation arrows and their touch areas.
    return {x,y,scale,radius,(1+neighborScale)*radius+98*scale};
}

// Popup coordinates are relative to the safe area, in screen units. Keep
// popups next to the subject, even if it is partly outside the camera.
enum class Side { Below,Above,Right,Left,None };
struct Popup { float x,y,scale; Side side; };
constexpr float itemWidth=500, itemHeight=292;
inline Popup popup(float width,float height,float w,float h,const Focus *item=nullptr) {
    const float pad=std::min(18.f,std::min(width,height)*.04f);
    const float limit=std::min((width-2*pad)/w,(height-2*pad)/h);
    const bool wide=width>height;
    if (!item) {
        const float scale=std::min(limit,wide?.91f:1.f);
        return {(width-w*scale)*.5f,pad+(height-h*scale-2*pad)*.10f,scale,Side::None};
    }

    const float gap=26;
    const float preferred=std::min(limit,wide?.98f:1.04f);
    const float below=(item->bottom-pad-gap)/h, above=(height-item->top-pad-gap)/h;
    const float right=(width-item->right-pad-gap)/w, left=(item->left-pad-gap)/w;
    const float vertical=std::max(below,above), horizontal=std::max(left,right);
    // Prefer a stable position below in portrait and to the right in
    // landscape. Use the opposite axis if it fits at a more legible size.
    const bool beside=std::min(preferred,horizontal)>std::min(preferred,vertical) ||
                      (wide && horizontal>=preferred);
    const float available=beside?horizontal:vertical;
    const float scale=std::min(preferred,std::max(available,.82f));
    const float pw=w*scale,ph=h*scale;
    float x=(item->left+item->right-pw)*.5f,y=(item->bottom+item->top-ph)*.5f;
    Side side;
    if (beside) {
        const bool after=right>=preferred || right>=left;
        x=after?item->right+gap:item->left-gap-pw;
        side=after?Side::Right:Side::Left;
    } else {
        const bool under=below>=preferred || below>=above;
        y=under?item->bottom-gap-ph:item->top+gap;
        side=under?Side::Below:Side::Above;
    }
    // An oversized model can fill the entire frame. Keep the buttons
    // reachable and omit the pointer if the card must overlap its subject.
    return {std::max(pad,std::min(width-pad-pw,x)),std::max(pad,std::min(height-pad-ph,y)),
            scale,available+.001f<scale?Side::None:side};
}
}
