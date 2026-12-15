#include "HouseShell.h"
#include "InteriorView.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

USING_NS_CC;
namespace interior {
namespace {
Color4F paint(int rgb) {return Color4F((rgb>>16)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,1);}
const auto edge=paint(0x322f29), cream=paint(0xfff8ed);
const Color3B finishes[]={{255,249,237},{255,255,255},{172,136,110},{254,248,239},{226,232,214}};
Color4F shade(Color4F c,float factor) {
    return {std::min(1.f,c.r*factor),std::min(1.f,c.g*factor),std::min(1.f,c.b*factor),c.a};
}
void poly(DrawNode *d,std::initializer_list<Vec2> points,Color4F color) {
    d->drawSolidPoly(points.begin(),unsigned(points.size()),color);
}
std::vector<Vec2> perimeter(const ice::RoomSpec &r) {
    std::vector<Vec2> points;
    auto add=[&](float x,float y) {
        Vec2 q(x,y);
        if(!points.empty() && points.back().distance(q)<.0001f) return;
        if(points.size()>1 && std::abs((points.back()-points[points.size()-2]).cross(q-points.back()))<.0001f)
            points.pop_back();
        points.push_back(q);
    };
    for(int i=0;i<r.bandCount;++i) {
        const auto &b=r.bands[i]; add(b.right0,b.y0); add(b.right1,b.y1);
    }
    for(int i=r.bandCount-1;i>=0;--i) {
        const auto &b=r.bands[i]; add(b.left1,b.y1); add(b.left0,b.y0);
    }
    return points;
}
// Miter both sides of the perimeter, including the inside elbows of stepped rooms.
void strokeRing(DrawNode *d,const std::vector<Vec2> &ring,float radius,Color4F color) {
    std::vector<Vec2> offsets;
    for(size_t j=0;j<ring.size();++j) {
        Vec2 incoming=(ring[j]-ring[(j+ring.size()-1)%ring.size()]).getNormalized();
        Vec2 outgoing=(ring[(j+1)%ring.size()]-ring[j]).getNormalized();
        Vec2 n1(-incoming.y,incoming.x),n2(-outgoing.y,outgoing.x);
        offsets.push_back((n1+n2)*(radius/std::max(.20f,1+n1.dot(n2))));
    }
    for(size_t j=0;j<ring.size();++j) {
        size_t k=(j+1)%ring.size();
        poly(d,{ring[j]+offsets[j],ring[k]+offsets[k],ring[k]-offsets[k],ring[j]-offsets[j]},color);
    }
}
template<class P> void boards(DrawNode *d,const ice::RoomSpec &r,P point,Color4F color,bool tiled) {
    int rows=int(std::ceil(r.depth/(tiled?.69f:.265f)));
    if(tiled) color=shade(paint(0xe6e0d7),.95f+.05f*color.r);
    for(int j=0;j<rows;++j) {
        float start=r.depth*(float(j)/rows-.5f),end=r.depth*(float(j+1)/rows-.5f);
        for(int i=0;i<r.bandCount;++i) {
            const auto &b=r.bands[i];
            float y=std::max(start,b.y0),yy=std::min(end,b.y1);
            if(yy<=y) continue;
            auto span=[&](float v) {
                float t=(v-b.y0)/(b.y1-b.y0);
                return ice::Span{b.left0+t*(b.left1-b.left0),b.right0+t*(b.right1-b.right0)};
            };
            auto a=span(y),z=span(yy);
            poly(d,{point(a.low,y),point(a.high,y),point(z.high,yy),point(z.low,yy)},
                 shade(color,.945f+.012f*((j*5)%8)));
            if(std::abs(y-start)<.0001f)
                d->drawSegment(point(a.low,y),point(a.high,y),.42f,shade(color,.88f));
            for(float x=-r.width/2+(tiled?.69f:.42f+(j%3)*.63f);x<r.width/2;x+=tiled?.69f:2.13f)
                if(x>std::max(a.low,z.low)+.03f && x<std::min(a.high,z.high)-.03f)
                    d->drawSegment(point(x,y),point(x,yy),.39f,shade(color,.87f));
        }
    }
}

bool rectangle(const ice::RoomSpec &r) {
    if (r.bandCount!=1) return false;
    const auto &b=r.bands[0];
    return b.left0==b.left1 && b.right0==b.right1;
}
void finish(Node *parent,int theme,bool stone,Rect rect) {
    auto tile=surface(parent,stone?"stone.webp":"oak.webp",rect);
    if (tile) tile->setColor(finishes[theme]);
    if(stone) {
        auto lines=DrawNode::create();parent->addChild(lines);
        const auto grout=Color4F(.27f,.24f,.19f,.26f);
        const int cols=std::max(1,int(std::round(rect.size.width/106)));
        const int rows=std::max(1,int(std::round(rect.size.height/106)));
        for(int i=1;i<cols;++i) {
            float x=rect.getMinX()+i*rect.size.width/cols;
            lines->drawSegment({x,rect.getMinY()},{x,rect.getMaxY()},.65f,grout);
        }
        for(int i=1;i<rows;++i) {
            float y=rect.getMinY()+i*rect.size.height/rows;
            lines->drawSegment({rect.getMinX(),y},{rect.getMaxX(),y},.65f,grout);
        }
    }
    surface(parent,"edge.png",rect,1);
}
void openings(Node *parent,const ice::RoomSpec &r,Rect rect) {
    auto walls=DrawNode::create();parent->addChild(walls,4);
    float rail;
    if (ice::pegRail(r,ice::East,rail)) {
        const float x=rect.getMaxX()-16,y=rect.getMidY()+rail*metre;
        walls->drawSegment({x,y-108},{x,y+108},4,paint(0x815733));
        for (int i=-3;i<=3;++i) walls->drawDot({x-4,y+30*i},3,paint(0xf3c477));
    }
    for(int n=0;n<r.windowCount+r.doorCount;++n) {
        const bool window=n<r.windowCount;
        const int i=window?n:n-r.windowCount;
        auto side=window?r.windows[i].wall:r.doors[i].wall;
        float at=metre*(window?r.windows[i].at:r.doors[i].at);
        bool vertical=side==ice::East || side==ice::West;
        Vec2 along=vertical?Vec2(0,1):Vec2(1,0);
        Vec2 in=vertical?Vec2(side==ice::East?-1:1,0):Vec2(0,side==ice::North?-1:1);
        Vec2 center=Vec2(rect.getMidX(),rect.getMidY())+along*at-in*(vertical?rect.size.width:rect.size.height)*.5f;
        auto p=[&](float u,float v){return center+along*u+in*v;};
        auto strip=[&](float a,float b,float offset,float radius,Color4F color){
            walls->drawSegment(p(a,offset),p(b,offset),radius,color);
        };
        if(window) {
            strip(-102,102,0,10,paint(0xb9a58c));
            strip(-106,106,0,7,paint(0x587075));
            strip(-104,104,0,5,paint(0xd1eff2));
            strip(-104,104,2,1,cream);
            for(float u:{-105,-35,35,105}) walls->drawSegment(p(u,-6),p(u,6),2,edge);
            for(int sign:{-1,1}) for(int j=0;j<7;++j) {
                float u=sign*(100+j*4.f);
                walls->drawSegment(p(u,11),p(u+sign*2,17+(j%3)*1.4f),3,shade(cream,j%2?.83f:.97f));
            }
            if (rectangle(r)) {
                float h=std::min(319.f,(vertical?rect.size.width:rect.size.height)*.84f);
                Vec2 mid=center+in*(h/2+10);
                auto light=surface(parent,"sun.png",{mid.x-121,mid.y-h/2,242,h},2);
                if(light) light->setRotation(side*90.f);
            }
        } else {
            strip(-46,46,0,12,paint(0xb08a62));
            strip(-42,42,0,11,paint(0xe2c8a6));
            for(int sign:{-1,1}) walls->drawSegment(p(52*sign,-9),p(52*sign,9),3,edge);
            // A paired opening has a single hinged panel on the side with clearance.
            if(!r.doors[i].exterior && (side==ice::South || side==ice::West)) continue;
            auto hinge=p(-48,5),end=p(6,82);
            walls->drawSegment(hinge+along*4,end+along*7,6,Color4F(.16f,.10f,.05f,.17f));
            walls->drawSegment(hinge,end,4.2f,paint(0x563e2c));
            walls->drawSegment(hinge,end,2.5f,paint(0xbb8556));
            walls->drawSegment(p(-7,76),p(8,65),2.9f,paint(0x49372c));
            walls->drawSegment(p(-7,76),p(8,65),1.6f,paint(0xf3c477));
        }
    }
}
}
Rect planRoom(int id) {
    const auto &r=ice::roomSpecs[id];
    return {(r.x-r.width/2)*metre,(r.y-r.depth/2)*metre,r.width*metre,r.depth*metre};
}
Vec2 planPoint(float x,float y,int id) {
    auto &r=ice::roomSpecs[id];return {(x+r.x)*metre,(y+r.y)*metre};
}
Sprite *surface(Node *parent,const char *name,Rect box,int z) {
    auto s=Sprite::create(std::string("interior/portrait/")+name);
    if (!s) return nullptr;
    s->setScaleX(box.size.width/s->getContentSize().width);
    s->setScaleY(box.size.height/s->getContentSize().height);
    s->setPosition(box.getMidX(),box.getMidY());parent->addChild(s,z);
    return s;
}
void garden(Node *parent) {
    const auto &b=houseBounds();
    float left=b.left*metre,right=b.right*metre,top=b.high*metre,bottom=b.low*metre;
    auto d=DrawNode::create();parent->addChild(d,-3);
    d->drawSolidRect({left-2000,bottom-2000},{right+2000,top+2000},paint(0xb4b198));
    // A slatted terrace surrounds the home, edged by planting beds.
    for(int i=0;i<17;++i) {
        Color4F timber=shade(paint(0xd9b18a),.88f+.017f*((i*7)%9));
        for(int side:{-1,1}) {
            float y=(side>0?top:bottom)+side*(i*16+8);
            d->drawSolidRect({left-40,y-7.5f},{right+40,y+7.5f},timber);
        }
    }
    for(int side:{-1,1}) {
        float x=side>0?right:left;
        for(int i=0;i<33;++i) {
            float y=bottom-197+(top-bottom+394)*i/32;
            float size=135+((i*31)%65);
            thumbnail(parent,ice::Olive,0,{x+side*(75+i%4*9)-size/2,y-size/2,size,size});
        }
        float y=side>0?top:bottom;
        for(int i=0;i<13;++i) {
            float u=left+(right-left)*i/12;
            float size=172+(i*29)%48;
            float distance=(i<3 || i>9)?133:238;
            thumbnail(parent,ice::Olive,0,{u-size/2,y+side*(distance+(i%3)*18)-size/2,size,size});
        }
    }
    auto screen=[](ice::PlanPoint pt){return Vec2(pt.x*metre,pt.y*metre);};
    for(int pass=0;pass<2;++pass) for(int i=0;i<ice::hallwayCount;++i) {
        const auto &hall=ice::hallways[i];
        float half=hall.width*metre/2;
        float radius=pass==0?half+8:half;
        const auto color=pass==0?edge:paint(0xe9c9a1);
        for(int j=1;j<hall.count;++j) {
            Vec2 a=screen(hall.path[j-1]),b=screen(hall.path[j]);
            Vec2 lo(std::min(a.x,b.x),std::min(a.y,b.y)),hi(std::max(a.x,b.x),std::max(a.y,b.y));
            Vec2 across=std::abs(a.x-b.x)<.001f?Vec2(radius,0):Vec2(0,radius);
            d->drawSolidRect(lo-across,hi+across,color);
            if(j<hall.count-1) d->drawSolidRect(b-Vec2(radius,radius),b+Vec2(radius,radius),color);
        }
    }
}

void floorPlan(Node *parent,int id,int theme) {
    const auto &r=ice::roomSpecs[id];
    const Rect box=planRoom(id);
    bool tiled=(theme==3 || (id==ice::Kitchen && theme==4));
    if(rectangle(r)) finish(parent,theme,tiled,box);
    else {
        // Keep editor-authored stepped and sloped plans inside their floor bands.
        auto floor=DrawNode::create();parent->addChild(floor);
        boards(floor,r,[id](float x,float y){return planPoint(x,y,id);},Color4F(Color4B(finishes[theme])),tiled);
    }
    auto ring=perimeter(r);
    for(auto &point:ring) point=planPoint(point.x,point.y,id);
    auto wall=DrawNode::create();parent->addChild(wall,3);
    strokeRing(wall,ring,13,paint(0xa08b71));
    strokeRing(wall,ring,11,paint(0xfff6e0));
    strokeRing(wall,ring,8,edge);
    strokeRing(wall,ring,6,paint(0x504a40));
    openings(parent,r,box);
}
void shadeRoom(Node *parent,int id,float opacity) {
    const auto &r=ice::roomSpecs[id];
    auto shade=DrawNode::create();parent->addChild(shade);
    for(int i=0;i<r.bandCount;++i) {
        auto &b=r.bands[i];
        poly(shade,{planPoint(b.left0,b.y0,id),planPoint(b.right0,b.y0,id),
             planPoint(b.right1,b.y1,id),planPoint(b.left1,b.y1,id)},Color4F(.055f,.108f,.103f,opacity));
    }
}
void swatch(Node *parent,int theme,Rect box) {
    finish(parent,theme,theme==3,box);
}
}
