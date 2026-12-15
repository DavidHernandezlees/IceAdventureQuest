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
struct Palette {int plaster, panel, bronze, oak, floor;};
const Palette finishes[]={
    {0xf6eee1,0xab7952,0xb28c56,0xc79970,0xe1c39d},
    {0xf4ebe2,0xb99f89,0x9b7950,0xcda584,0xdec5ab},
    {0xeadecb,0x71503c,0xc19763,0x987154,0xc49a77},
    {0xe8e2d6,0xb1a598,0xa38355,0xb9a38c,0xd9d0c1},
    {0xe8e8db,0x788471,0xb09364,0xa99474,0xdcc3a6}
};
const auto cream=paint(0xfff8ed), timber=paint(0x926f52), edge=paint(0x453b32);
Color4F shade(Color4F c,float factor) {
    return {std::min(1.f,c.r*factor),std::min(1.f,c.g*factor),std::min(1.f,c.b*factor),c.a};
}
void poly(DrawNode *d,std::initializer_list<Vec2> points,Color4F color) {
    d->drawSolidPoly(points.begin(),unsigned(points.size()),color);
}
struct Bounds {float left,right,low,high;};
const Bounds &houseBounds() {
    static const Bounds bounds=[] {
        const auto &first=ice::roomSpecs[0];
        Bounds box{first.x,first.x,first.y,first.y};
        for(const auto &r:ice::roomSpecs) {
            box.left=std::min(box.left,r.x-r.width/2); box.right=std::max(box.right,r.x+r.width/2);
            box.low=std::min(box.low,r.y-r.depth/2); box.high=std::max(box.high,r.y+r.depth/2);
        }
        for(int i=0;i<ice::hallwayCount;++i) {
            const auto &h=ice::hallways[i];
            for(int j=0;j<h.count;++j) {
                const auto pt=h.path[j];float r=h.width/2;
                box.left=std::min(box.left,pt.x-r);box.right=std::max(box.right,pt.x+r);
                box.low=std::min(box.low,pt.y-r);box.high=std::max(box.high,pt.y+r);
            }
        }
        return box;
    }();
    return bounds;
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
int outerWall(Vec2 a,Vec2 b,const ice::RoomSpec &r) {
    const Vec2 mid=(a+b)*.5f;
    if(std::abs(mid.x-r.width/2)<.0001f) return ice::East;
    if(std::abs(mid.x+r.width/2)<.0001f) return ice::West;
    if(std::abs(mid.y-r.depth/2)<.0001f) return ice::North;
    if(std::abs(mid.y+r.depth/2)<.0001f) return ice::South;
    return -1;
}
enum Fixture { Window, Pegs, Opening };
struct WallDetail { Fixture fixture; float center; };
// Coordinates on a cutaway wall are in metres along the wall and above the floor.
template<class P> void wallPanel(Node *layer,P p,float begin,float end,const Palette &style,
                                const std::vector<WallDetail> &details,bool accentWall,bool wet) {
    auto d=DrawNode::create();layer->addChild(d);
    auto rect=[&](float a,float b,float z,float height,Color4F c){
        poly(d,{p(a,z),p(b,z),p(b,height),p(a,height)},c);
    };
    const float top=2.82f;
    const auto paper=shade(paint(style.plaster),accentWall?1.f:.912f);
    const auto panel=paint(style.panel),oak=paint(style.oak),bronze=paint(style.bronze);
    rect(begin,end,0,top,paper);
    if(wet) {
        for(float u=begin+.61f;u<end;u+=.61f)rect(u-.008f,u,0,top,shade(paper,.82f));
        for(float z=.47f;z<top;z+=.47f)rect(begin,end,z-.009f,z,shade(paper,.84f));
    } else if(accentWall) {
        // Quarter-sawn slats on a single feature wall with a recessed shadow gap.
        float stop=std::min(end,begin+(end-begin)*.28f);
        rect(begin,stop,0,top,shade(panel,.63f));
        for(float u=begin;u+.075f<stop;u+=.102f) {
            rect(u,u+.077f,.05f,top-.08f,panel);
            rect(u,u+.014f,.05f,top-.08f,shade(oak,1.14f));
        }
    }
    for(int j=0;j<12;++j) {
        float f=j*.025f;
        auto shadow=Color4F(.2f,.13f,.08f,.09f*(1-j/12.f));
        rect(begin+f,begin+f+.025f,0,top,shadow);
        rect(end-f-.025f,end-f,0,top,shadow);
        rect(begin,end,f,f+.025f,shadow);
    }
    rect(begin,end,0,.097f,shade(oak,.88f));
    rect(begin,end,.096f,.12f,cream);
    rect(begin,end,top-.087f,top,shade(oak,.75f));
    rect(begin,end,top-.047f,top+.026f,cream);
    for(const auto &detail:details) {
        const float c=detail.center;
        if(detail.fixture==Window) {
            const float l=c-1.05f,r=c+1.05f;
            rect(l-.104f,r+.104f,.397f,2.53f,shade(panel,.68f));
            rect(l-.05f,r+.05f,.426f,2.48f,edge);
            rect(l,r,.48f,2.42f,paint(0xb7d4db));
            // A snowy ridge seen through bronze-framed glazing.
            for(int n=0;n<20;++n){
                const float a=l+2.10f*n/20,b=l+2.10f*(n+1)/20;
                float z=1.63f+.29f*std::cos(n*.34f);
                rect(a,b,.48f,z,paint(0xe1eeeb));
                rect(a,b,.48f,1.09f+.12f*std::sin(n*.33f),paint(0x91afa4));
            }
            for(int n=0;n<11;++n) {
                float u=l+.10f+n*.19f;
                float h=.79f+.66f*std::abs(std::cos(n*.84f));
                poly(d,{p(u-.095f,.48f),p(u,h),p(u+.095f,.48f)},paint(n%2?0x526f63:0x638675));
            }
            for(float u:{c-.40f,c+.40f})rect(u-.016f,u+.016f,.48f,2.42f,edge);
            rect(l-.126f,r+.126f,.385f,.455f,oak);
            // Relaxed linen shades, stitched hems and narrow curtain folds.
            rect(l-.105f,r+.105f,2.32f,2.57f,cream);
            for(int i=0;i<3;++i)rect(l-.105f,r+.105f,2.32f+.069f*i,2.34f+.069f*i,shade(cream,.87f));
            for(int i=0;i<6;++i) {
                float u=.047f*i;
                for(float a:{l-.134f+u,r+.087f-u})
                    rect(a,a+.048f,.095f,2.59f,shade(cream,i%2?.93f:.84f));
            }
        } else if(detail.fixture==Opening) {
            rect(c-.57f,c+.57f,0,2.22f,edge);
            rect(c-.53f,c+.53f,0,2.19f,shade(oak,1.09f));
            rect(c-.485f,c+.485f,0,2.135f,shade(oak,.66f));
            rect(c-.461f,c+.461f,.021f,2.12f,oak);
            for(int i=0;i<7;++i) {
                float u=c-.409f+i*.131f;
                rect(u,u+.012f,.022f,2.119f,shade(oak,.912f));
            }
            rect(c+.321f,c+.375f,.858f,1.045f,edge);
            rect(c+.168f,c+.375f,.961f,1.002f,bronze);
        } else {
            // The original rail's reserved wall space now holds a recessed display shelf.
            rect(c-1.07f,c+1.07f,1.04f,1.83f,shade(panel,.76f));
            rect(c-.99f,c+1.f,1.11f,1.74f,panel);
            rect(c-1.09f,c+1.09f,1.02f,1.13f,oak);
            rect(c-.99f,c+1.f,1.70f,1.74f,paint(0xffdfa5));
            for(int j=0;j<6;++j) {
                float u=c-.77f+.105f*j;
                rect(u,u+.095f,1.13f,1.44f+.05f*(j%3),j%2?cream:shade(oak,.77f));
            }
            rect(c+.46f,c+.72f,1.13f,1.39f,cream);
            rect(c+.54f,c+.64f,1.39f,1.49f,cream);
        }
    }
}
}
float planScale() {
    const auto &b=houseBounds();
    return std::min(615.f/(b.right-b.left+.3f),550.f/(b.high-b.low+.3f));
}
Rect planRoom(int id) {
    const auto &r=ice::roomSpecs[id];
    const auto &b=houseBounds();
    const float k=planScale();
    return {360+(r.x-r.width/2-(b.left+b.right)/2)*k,342+(r.y-r.depth/2-(b.low+b.high)/2)*k,
            r.width*k,r.depth*k};
}
Vec2 project(float x,float y,float z,int id,View view) {
    auto p=lens(view).screen({x,y,z},ice::roomSpecs[id]);
    return {p.x,p.y};
}
Vec2 planPoint(float x,float y,int id) {
    auto b=planRoom(id);float k=planScale();
    return {b.getMidX()+k*x,b.getMidY()+k*y};
}
void backdrop(Node *viewport,bool overhead) {
    auto gradient=LayerGradient::create(
        overhead?Color4B(232,227,213,255):Color4B(245,240,230,255),
        overhead?Color4B(204,202,185,255):Color4B(212,205,188,255));
    gradient->setContentSize({720,720});
    viewport->addChild(gradient,-2);
}
void garden(Node *parent,bool overhead) {
    auto d=DrawNode::create();parent->addChild(d,-1);
    if (!overhead) return;
    const auto &bounds=houseBounds();
    float k=planScale();
    auto screen=[&](ice::PlanPoint pt) {
        return Vec2(360+(pt.x-(bounds.left+bounds.right)/2)*k,342+(pt.y-(bounds.low+bounds.high)/2)*k);
    };
    for(int pass=0;pass<3;++pass) for(int i=0;i<ice::hallwayCount;++i) {
        const auto &hall=ice::hallways[i];
        float half=hall.width*k/2;
        float radius=pass==0?half+1.6f:pass==1?half:half*.45f;
        const auto color=pass==0?edge:pass==1?paint(0xe9c9a1):paint(0x4f8895);
        for(int j=1;j<hall.count;++j) {
            Vec2 a=screen(hall.path[j-1]),b=screen(hall.path[j]);
            Vec2 lo(std::min(a.x,b.x),std::min(a.y,b.y)),hi(std::max(a.x,b.x),std::max(a.y,b.y));
            Vec2 across=std::abs(a.x-b.x)<.001f?Vec2(radius,0):Vec2(0,radius);
            d->drawSolidRect(lo-across,hi+across,color);
            if(j<hall.count-1) d->drawSolidRect(b-Vec2(radius,radius),b+Vec2(radius,radius),color);
        }
    }
}
void shell(Node *parent,int theme,Rect frame,int id,View view) {
    const auto &r=ice::roomSpecs[id];const auto &pal=finishes[theme];
    const auto ring=perimeter(r);
    auto d=DrawNode::create();parent->addChild(d);
    d->setScaleX(frame.size.width/720);d->setScaleY(frame.size.height/720);d->setPosition(frame.origin);
    auto p=[&](float x,float y,float z=0.f){return project(x,y,z,id,view);};
    for(int i=0;i<r.bandCount;++i) {
        const auto &b=r.bands[i];
        Vec2 offset(7,-13);
        poly(d,{p(b.left0,b.y0)+offset,p(b.right0,b.y0)+offset,
                p(b.right1,b.y1)+offset,p(b.left1,b.y1)+offset},Color4F(.13f,.26f,.32f,.18f));
    }
    for(size_t j=0;j<ring.size();++j) {
        auto a=ring[j],v=ring[(j+1)%ring.size()];
        poly(d,{p(a.x,a.y),p(v.x,v.y),p(v.x,v.y,-.25f),p(a.x,a.y,-.25f)},j%2?timber:shade(timber,.89f));
        d->drawSegment(p(a.x,a.y,-.18f),p(v.x,v.y,-.18f),1.2f,shade(timber,.79f));
    }
    auto floor=[&](float x,float y){return p(x,y,0);};
    boards(d,r,floor,paint(pal.floor),id==ice::Bathroom || id==ice::Kitchen);
    std::vector<Vec2> projected;
    for(auto point:ring) projected.push_back(floor(point.x,point.y));
    // A soft contact shadow at the two rear edges grounds the walls.
    for(int n=0;n<12;++n) {
        float inset=(n+.5f)*.033f;
        float sign=view==View::Opposite?-1.f:1.f;
        float x=(r.width/2-inset)*sign,y=(r.depth/2-inset)*sign;
        Color4F shadow(.13f,.07f,.03f,.14f*(1-n/12.f));
        d->drawSegment(floor(-x,-y),floor(-x,y),1.25f,shadow);
        d->drawSegment(floor(-x,y),floor(x,y),1.25f,shadow);
    }
    strokeRing(d,projected,1.8f,cream);
    // Paint only the rear-facing cutaway walls, including returns at inside corners.
    std::vector<size_t> visible;
    for(size_t j=0;j<ring.size();++j) {
        auto a=ring[j],b=ring[(j+1)%ring.size()];
        float facing=(b-a).dot(Vec2(1,1));
        if((view==View::Opposite?facing:-facing)>.001f) visible.push_back(j);
    }
    auto depth=[&](size_t j) {
        auto m=(ring[j]+ring[(j+1)%ring.size()])*.5f;
        return floor(m.x,m.y).y;
    };
    std::sort(visible.begin(),visible.end(),[&](size_t a,size_t b){return depth(a)>depth(b);});
    for(auto j:visible) {
        auto a=ring[j],b=ring[(j+1)%ring.size()];
        const float length=a.distance(b);
        const int side=outerWall(a,b,r);
        bool vertical=side==ice::East || side==ice::West;
        if((vertical?a.y>b.y:a.x>b.x)) std::swap(a,b);
        const auto dir=(b-a)/length;
        auto wall=[&](float u,float z){return p(a.x+dir.x*u,a.y+dir.y*u,z);};
        float start=vertical?a.y:a.x;
        const bool scenic=side==ice::North || side==ice::South;
        auto layer=Node::create();d->addChild(layer);
        std::vector<WallDetail> details;
        for(int n=0;n<r.doorCount;++n)
            if(r.doors[n].wall==side) details.push_back({Opening,r.doors[n].at-start});
        for(int n=0;n<r.windowCount;++n)
            if(r.windows[n].wall==side) details.push_back({Window,r.windows[n].at-start});
        float center=0;
        if(side>=0 && ice::pegRail(r,ice::Wall(side),center)) details.push_back({Pegs,center-start});
        wallPanel(layer,wall,0,length,pal,details,scenic,id==ice::Bathroom);
    }
}
void floorPlan(Node *parent,int id,int theme) {
    const auto &r=ice::roomSpecs[id];const auto &pal=finishes[theme];
    auto p=[&](float x,float y){return planPoint(x,y,id);};
    auto d=DrawNode::create();parent->addChild(d);
    boards(d,r,p,paint(pal.floor),id==ice::Bathroom || id==ice::Kitchen);
    const auto ring=perimeter(r);
    std::vector<Vec2> projected;
    for(auto point:ring) projected.push_back(p(point.x,point.y));
    strokeRing(d,projected,3.6f,edge);strokeRing(d,projected,2.25f,paint(pal.panel));
    for(size_t j=0;j<ring.size();++j) {
        auto a=ring[j],b=ring[(j+1)%ring.size()];
        int side=outerWall(a,b,r);
        auto line=[&](Vec2 v,Vec2 w,float rad,Color4F color){d->drawSegment(p(v.x,v.y),p(w.x,w.y),rad,color);};
        if(side<0) continue;
        bool vertical=side==ice::East || side==ice::West;
        auto along=[&](float u){return vertical?Vec2(a.x,u):Vec2(u,a.y);};
        for(int n=0;n<r.windowCount;++n) {
            if(r.windows[n].wall!=side) continue;
            const float center=r.windows[n].at;
            line(along(center-1.05f),along(center+1.05f),2.8f,paint(0x69abb8));
            line(along(center-1.05f),along(center+1.05f),1.2f,paint(0xd1f6ed));
        }
        for(int n=0;n<r.doorCount;++n) {
            const auto &door=r.doors[n];
            if(door.wall!=side) continue;
            Vec2 hinge=along(door.at-.51f),closed=along(door.at+.51f);
            line(hinge,closed,3.9f,cream);
            if(!door.exterior && (side==ice::South || side==ice::West)) continue;
            Vec2 inward=vertical?Vec2(side==ice::East?-1.02f:1.02f,0):Vec2(0,side==ice::North?-1.02f:1.02f);
            line(hinge,hinge+inward,1.35f,timber);
            Vec2 last=closed;
            for(int k=1;k<=12;++k) {
                float angle=k*1.5707963f/12;
                Vec2 next=hinge+(closed-hinge)*std::cos(angle)+inward*std::sin(angle);
                line(last,next,.55f,timber);last=next;
            }
        }
    }
}
}
