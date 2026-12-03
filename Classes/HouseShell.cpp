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
struct Palette {
    int paper, panel, accent, contrast, floor;
    const char *scenery;
    float horizon; // Pixel Y from the top of the original 720 × 1285 stage painting.
};
const Palette finishes[]={
    {0xcce8e6,0x396e7c,0xe69a4f,0xe7cf8b,0xdcb48c,"images/background/bg_01.jpg",955},
    {0xd0ddec,0x404e78,0x72cebc,0xacc2eb,0xcaa884,"images/background/bg_2.jpg",865},
    {0xffe0bc,0x915d65,0xf5b658,0xafd6d4,0xd7a980,"images/background/bg_5.jpg",820},
    {0xcbe7e9,0x38677e,0xe9a365,0xc5ece6,0xd0af89,"images/background/bg_3.jpg",775},
    {0xdce8db,0x526f72,0xc98265,0xf1c97c,0xd6b996,"images/background/bg_4.jpg",695}
};
const auto cream=paint(0xfaf1d9), timber=paint(0x906948), edge=paint(0x584b42);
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
template<class P> void boards(DrawNode *d,const ice::RoomSpec &r,P point,Color4F color) {
    int rows=int(std::ceil(r.depth/.39f));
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
                d->drawSegment(point(a.low,y),point(a.high,y),.62f,shade(color,.84f));
            for(float x=-r.width/2+.42f+(j%3)*.63f;x<r.width/2;x+=2.13f)
                if(x>std::max(a.low,z.low)+.03f && x<std::min(a.high,z.high)-.03f)
                    d->drawSegment(point(x,y),point(x,yy),.6f,shade(color,.83f));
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
// Map a section of a stage painting onto the two projected axes of a wall.
void wallPicture(Node *layer,const Palette &style,Vec2 lowerLeft,Vec2 lowerRight,Vec2 upperLeft,
                 float metresWide,float metresHigh,float sourceHeight,GLubyte opacity) {
    float h=std::min(sourceHeight,720.f*metresHigh/metresWide);
    float w=h*metresWide/metresHigh;
    auto art=Sprite::create(style.scenery,Rect((720-w)/2,style.horizon-h/2,w,h));
    if(!art) return;
    Vec2 across=(lowerRight-lowerLeft)/w,up=(upperLeft-lowerLeft)/h;
    art->setAnchorPoint(Vec2::ZERO);
    // Read the painting left-to-right from either camera.
    if(across.x<0) {lowerLeft=lowerRight;across=-across;}
    art->setAdditionalTransform(AffineTransformMake(across.x,across.y,up.x,up.y,lowerLeft.x,lowerLeft.y));
    art->setOpacity(opacity);
    layer->addChild(art);
}

template<class P> void wallPanel(Node *layer,P p,float begin,float end,const Palette &style,
                                const std::vector<WallDetail> &details,bool scenic) {
    const float top=2.82f;
    auto under=DrawNode::create();layer->addChild(under);
    const auto paper=paint(style.paper),panel=paint(style.panel),accent=paint(style.accent);
    poly(under,{p(begin,0),p(end,0),p(end,top),p(begin,top)},paper);
    if(scenic && end-begin>.18f)
        wallPicture(layer,style,p(begin,.74f),p(end,.74f),p(begin,top),end-begin,top-.74f,420,205);

    auto d=DrawNode::create();layer->addChild(d);
    auto rect=[&](float a,float b,float z,float height,Color4F c){
        poly(d,{p(a,z),p(b,z),p(b,height),p(a,height)},c);
    };
    auto line=[&](float a,float z,float b,float t,float radius,Color4F c){
        d->drawSegment(p(a,z),p(b,t),radius,c);
    };
    auto fish=[&](float x,float z,float size,bool reverse,Color4F color) {
        float t=reverse?-size:size;
        poly(d,{p(x-.54f*t,z),p(x-.11f*t,z+size*.27f),p(x+.53f*t,z),p(x-.11f*t,z-size*.27f)},color);
        poly(d,{p(x+.42f*t,z),p(x+.82f*t,z+size*.29f),p(x+.82f*t,z-size*.29f)},color);
        d->drawDot(p(x-.31f*t,z+.035f*size),.9f,edge);
    };
    if(!scenic) {
        // A two-color fish print stays legible behind player-placed wall art.
        for(int row=0;row<3;++row)
            for(float u=begin+.34f+(row%2)*.45f;u<end-.29f;u+=.95f)
                fish(u,1.05f+row*.62f,.32f,row%2,shade(paper,.82f));
    }
    rect(begin,end,0,.74f,panel);
    for(float u=begin+.30f;u<end-.03f;u+=.30f)
        line(u,.08f,u,.69f,.65f,shade(panel,.78f));
    rect(begin,end,.035f,.115f,timber);
    rect(begin,end,.67f,.76f,timber);
    rect(begin,end,.74f,.78f,cream);
    // Flat timber beams outline the shelter, including the stepped returns.
    rect(begin,end,top-.13f,top+.025f,timber);
    rect(begin,end,top-.055f,top+.025f,cream);
    if(end-begin>.25f) {
        rect(begin,begin+.075f,.10f,top-.08f,timber);
        rect(end-.075f,end,.10f,top-.08f,timber);
    }

    for(const auto &detail:details) {
        const auto fixture=detail.fixture;
        const auto center=detail.center;
        if(fixture==Window) {
            const float l=center-1.05f,r=center+1.05f;
            rect(l-.12f,r+.12f,.95f,2.43f,timber);
            rect(l-.045f,r+.045f,1.01f,2.37f,cream);
            wallPicture(layer,style,p(l,1.08f),p(r,1.08f),p(l,2.30f),2.1f,1.22f,550,255);
            d=DrawNode::create();layer->addChild(d);
            rect(center-.035f,center+.035f,1.08f,2.30f,cream);
            rect(l,r,1.83f,1.89f,cream);
            rect(l-.16f,r+.16f,.92f,1.04f,timber);
            continue;
        }
        if(fixture==Opening) {
            rect(center-.57f,center+.57f,0,2.18f,edge);
            rect(center-.52f,center+.52f,0,2.12f,cream);
            rect(center-.46f,center+.46f,0,2.05f,panel);
            for(float u=center-.32f;u<center+.45f;u+=.20f)
                line(u,.06f,u,2.f,.65f,shade(panel,.77f));
            rect(center-.30f,center+.30f,1.24f,1.75f,timber);
            rect(center-.25f,center+.25f,1.29f,1.70f,accent);
            fish(center,1.50f,.32f,false,cream);
            d->drawDot(p(center+.34f,.94f),2.6f,paint(0xffca70));
            continue;
        }
        if(fixture==Pegs) {
            // Drying rail for the resident's scarf, fish satchel and trail map.
            rect(center-1.08f,center+1.08f,1.66f,1.83f,timber);
            for(int j=-1;j<=1;++j) {
                const float u=center+j*.68f;
                line(u-.13f,1.51f,u,1.77f,1.1f,edge);
                line(u,1.77f,u+.13f,1.51f,1.1f,edge);
                rect(u-.16f,u+.16f,j<0?.83f:1.04f,1.52f,j==0?panel:j<0?accent:cream);
                if(j<0) for(float z=.9f;z<1.47f;z+=.19f) rect(u-.16f,u+.16f,z,z+.065f,cream);
                if(j==0) fish(u,1.28f,.17f,false,cream);
                if(j>0) line(u-.12f,1.12f,u+.10f,1.42f,1.f,panel);
            }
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
void winterScenery(Node *viewport,bool overhead) {
    // These are the same painted coastline and frozen river used on the campaign map.
    const char *path=overhead?"images/background/map_background_3.jpg":"images/background/bg_01.jpg";
    auto scenery=Sprite::create(path);
    if(!scenery) return;
    Size size=scenery->getContentSize();
    scenery->setScale(std::max(720.f/size.width,720.f/size.height));
    scenery->setAnchorPoint({.5f,0});
    scenery->setPosition(360,0);viewport->addChild(scenery,-2);
    auto frost=LayerColor::create(overhead?Color4B(227,242,247,215):Color4B(224,241,247,137),720,720);
    viewport->addChild(frost,-1);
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
    boards(d,r,floor,paint(pal.floor));
    std::vector<Vec2> projected;
    for(auto point:ring) projected.push_back(floor(point.x,point.y));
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
        wallPanel(layer,wall,0,length,pal,details,scenic);
    }
}
void floorPlan(Node *parent,int id,int theme) {
    const auto &r=ice::roomSpecs[id];const auto &pal=finishes[theme];
    auto p=[&](float x,float y){return planPoint(x,y,id);};
    auto d=DrawNode::create();parent->addChild(d);
    boards(d,r,p,paint(pal.floor));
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
