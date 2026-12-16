#pragma once
#include "cocos2d.h"
#include "RoomProjection.h"

// Wall masks follow the fixed fixtures in tools/house/bake_walls.py. Use
// 720 x 600 drawing units for both the samples and the in-room patterns.
namespace interior {
namespace paper {
using cocos2d::Color4F;
using cocos2d::DrawNode;
using cocos2d::Node;
using cocos2d::Vec2;
using cocos2d::ClippingNode;

inline void pattern(DrawNode *d,int style,float w,float h) {
    const Color4F colors[]={{.93f,.86f,.76f,1},{.31f,.47f,.39f,.76f},
        {.79f,.60f,.40f,.58f},{.17f,.34f,.44f,.86f},{.69f,.36f,.28f,.71f},
        {.032f,.178f,.184f,.94f}};
    const auto line=Color4F(1,.935f,.764f,.53f);
    d->drawSolidRect({0,0},{w,h},colors[style]);
    if(style==0) return;
    if(style==ice::gildedSilk) {
        // Woven vertical bands and staggered brass leaf inlay. Keep the
        // motif inside its repeat for both the full wall and small swatches.
        const Color4F gold(.94f,.76f,.46f,.46f);
        for(float x=0;x<w;x+=7)
            d->drawSolidRect({x,0},{std::min(w,x+3),h},{.34f,.60f,.54f,.075f});
        for(int row=0;row*36<h;++row) {
            const float y=18+row*36;
            for(float x=18+(row%2)*36;x+17<w;x+=72) {
                if(y+17>h) continue;
                for(int side:{-1,1}) {
                    const Vec2 base(x,y-16);
                    for(int j=1;j<=3;++j) {
                        const Vec2 tip(x+side*5*j,y+16-4*j);
                        d->drawSegment(base,tip,.56f,gold);
                        d->drawSegment(tip,{x,y+16},.56f,gold);
                    }
                }
                d->drawDot({x,y+2},1.65f,gold);
            }
        }
        return;
    }
    if(style==2) {
        for(float x=7;x<w-6;x+=18) {
            d->drawSegment({x,1},{x,h-1},1.5f,line);
            d->drawSegment({x+4,1},{x+4,h-1},.52f,line);
        }
        return;
    }
    const float step=style==1?36.f:style==3?28.f:30.f;
    for(int row=0;row*step<h;++row) {
        float y=(row+.5f)*step;
        for(float x=step/2+(row%2)*step/2;x<w-6;x+=step) {
            Vec2 a(x,y);
            if(style==1) {
                d->drawSegment(a+Vec2(0,-13),a+Vec2(0,10),.65f,line);
                for(int j=0;j<4;++j) {
                    float sign=j%2?1.f:-1.f;
                    Vec2 b=a+Vec2(0,-10+j*4);
                    Vec2 leaf[]={b,b+Vec2(sign*6,2),b+Vec2(sign*9,8),b+Vec2(sign*3,6)};
                    d->drawSolidPoly(leaf,4,line);
                }
            } else if(style==3) {
                for(float r:{6.f,10.f,14.f}) {
                    Vec2 previous=a+Vec2(r,-7);
                    for(int k=1;k<=12;++k) {
                        const float t=k*.2617994f;
                        Vec2 q=a+Vec2(r*std::cos(t),r*std::sin(t)-7);
                        d->drawSegment(previous,q,.55f,line);
                        previous=q;
                    }
                }
            } else {
                Vec2 diamond[]={a+Vec2(-14,0),a+Vec2(0,14),a+Vec2(14,0),a+Vec2(0,-14)};
                d->drawPoly(diamond,4,true,line);
                d->drawDot(a,2.25f,line);
            }
        }
    }
}

inline void install(Node *parent,int id,int style,const cocos2d::Rect &visible) {
    if (style<=0 || style>=ice::wallpaperCount) return;
    const auto &r=ice::roomSpecs[id];
    const float left=360-r.width*42.9f,right=720-left;
    const float trim=id==ice::Lounge || id==ice::RightLounge?62:
                     id==ice::Bedroom || id==ice::Dining?46:0;
    auto wall=DrawNode::create();
    wall->drawSolidRect({left+trim,260},{right-trim,509},Color4F::WHITE);
    // Continue the finish onto the visible return walls. Leave window
    // casings, curtains and the doorway in the bathroom untouched.
    float minX=0, minY=0, maxX=720, maxY=600;
    for(int sign:{-1,1}) {
        const auto side=sign<0?ice::West:ice::East;
        float endX=-360;
        // Stop at the first casing. In landscape an extra door or window
        // can become visible beyond the original 720-unit field of view.
        auto trimAt=[&](float at,float span,float inset) {
            float unit=85.8f*(r.depth+.5f)/(r.depth*.5f+.5f+at+span);
            endX=std::max(endX,360-(r.width*.5f-inset)*unit);
        };
        for(int i=0;i<r.doorCount;++i)
            if(r.doors[i].wall==side) trimAt(r.doors[i].at,.61f,.115f);
        for(int i=0;i<r.windowCount;++i)
            if(r.windows[i].wall==side) trimAt(r.windows[i].at,1.38f,.30f);
        endX=std::max(endX,sign<0?visible.getMinX():720-visible.getMaxX());
        if(endX>=left) continue;
        const float ratio=(360-endX)/(360-left);
        const float low=441-181*ratio,high=441+68*ratio;
        Vec2 edge[]={{left,260},{endX,low},{endX,high},{left,509}};
        if(sign>0) for(auto &v:edge) v.x=720-v.x;
        wall->drawSolidPoly(edge,4,Color4F::WHITE);
        minX=std::min(minX,edge[1].x); maxX=std::max(maxX,edge[1].x);
        minY=std::min(minY,low); maxY=std::max(maxY,high);
    }
    auto fixtures=DrawNode::create();
    auto exclude=[fixtures](float x,float y,float w,float h) {
        fixtures->drawSolidRect({x,y},{x+w,y+h},Color4F::WHITE);
    };
    for(int i=0;i<r.doorCount;++i)
        if(r.doors[i].wall==ice::North) exclude(360+r.doors[i].at*87-54,246,108,212);
    if(id==ice::Bedroom) exclude(0,240,511,116);
    if(id==ice::Kitchen) exclude(66,290,335,204);
    if(id==ice::Study || id==ice::Bathroom) exclude(222,247,279,270);
    if(trim>0) for(float x:{left+77,right-77}) exclude(x-6,377,12,61);
    if(id==ice::Lounge || id==ice::RightLounge) {
        const float shift=id==ice::Lounge?0:28;
        for (auto light:{Vec2(302,457),Vec2(351,474),Vec2(387,488)}) {
            light.x+=shift;
            float radius=light.y<470?30.f:light.y<480?24.f:18.f;
            fixtures->drawSolidCircle(light,radius,0,32,Color4F::WHITE);
            exclude(light.x-1.6f,light.y,3.2f,70);
        }
    } else if(id==ice::Bedroom || id==ice::Kitchen || id==ice::Dining) {
        const float x=id==ice::Bedroom?455:id==ice::Dining?355:448;
        exclude(x-2,480,4,42);
        Vec2 shade[]={{x-38,452},{x-31,467},{x-13,480},{x+13,480},{x+31,467},{x+38,452}};
        fixtures->drawSolidPoly(shade,6,Color4F::WHITE);
    }
    auto clip=ClippingNode::create(wall);
    clip->setScale(frontWidth/720);
    parent->addChild(clip,0);
    auto clear=ClippingNode::create(fixtures);
    clear->setInverted(true);
    clip->addChild(clear);
    auto d=DrawNode::create();
    // Continue the pattern to both sides in the wide camera gate.
    // Snap to whole repeats so the pattern stays still as the panel slides.
    const float period=(style==1 || style==ice::gildedSilk)?72.f:style==2?18.f:style==3?56.f:60.f;
    minX=std::floor(minX/period)*period;
    minY=std::floor(std::max(minY,visible.getMinY())/period)*period;
    d->setPosition(minX,minY);
    pattern(d,style,maxX-minX,maxY-minY);
    clear->addChild(d);
    if (style==ice::gildedSilk && trim>0) {
        // Restore the warm falloff of the existing wall sconces over the
        // dark fabric. The fixture mask keeps the bulbs and trim intact.
        auto light=DrawNode::create();
        clear->addChild(light);
        for(float x:{left+77,right-77})
            for(int i=1;i<=12;++i)
                light->drawSegment({x,385},{x,430},i*4.f,{1,.81f,.49f,.03f*(1-i/13.f)});
    }
}
}
}
