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
struct Palette {int paper, panel, accent, contrast, floor;};
const Palette finishes[]={
    {0xffe2ac,0x75cbbb,0xe96856,0xf9b94b,0xf4c182},
    {0xe5dafa,0xaaa0dc,0xea83ab,0x6bbec9,0xf3cda1},
    {0xffd9df,0xf48c93,0x53a99c,0xf3b744,0xeeb87e},
    {0xcdece4,0x64bcc0,0xf18a62,0xf4be4e,0xf2cba2},
    {0xf8dfad,0x9bc17b,0xd279a7,0x6fb3b6,0xeabb88}
};
const auto cream=paint(0xfff2d8), timber=paint(0xbb7952), edge=paint(0x96614b);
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
enum Fixture { Plain, Window, Pegs, Opening };
template<class P> void wallPanel(DrawNode *d,P p,float begin,float end,const Palette &colors,Fixture fixture,float center,bool gable) {
    const bool window=fixture==Window;
    const float ceiling=2.82f;
    auto rect=[&](float a,float b,float z,float top,Color4F c){
        poly(d,{p(a,z),p(b,z),p(b,top),p(a,top)},c);
    };
    auto line=[&](float a,float z,float b,float t,float radius,Color4F c){
        d->drawSegment(p(a,z),p(b,t),radius,c);
    };
    auto paper=paint(colors.paper),panel=paint(colors.panel),accent=paint(colors.accent);
    rect(begin,end,0,ceiling,window?shade(paper,.97f):paper);
    for(float a=begin+.19f;a<end-.08f;a+=.35f) {
        rect(a,a+.045f,.68f,ceiling,shade(paper,.956f));
        for(float z=1.1f;z<ceiling;z+=.48f) {
            poly(d,{p(a-.047f,z),p(a,z+.055f),p(a+.047f,z),p(a,z-.055f)},cream);
        }
    }
    rect(begin,end,.045f,.69f,panel);
    for(float a=begin+.27f;a<end-.04f;a+=.27f)
        line(a,.08f,a,.65f,.75f,shade(panel,.86f));
    rect(begin,end,0,.105f,cream);rect(begin,end,.65f,.74f,cream);
    rect(begin,end,ceiling-.11f,ceiling+.055f,cream);
    line(begin,ceiling+.06f,end,ceiling+.06f,3.1f,timber);
    // A shallow timber gable gives the cutaway the profile of a dollhouse.
    if(gable) {
        const float mid=(begin+end)/2;
        poly(d,{p(begin,ceiling+.07f),p(mid,3.40f),p(end,ceiling+.07f)},paint(colors.contrast));
        line(begin,ceiling+.08f,mid,3.4f,3.4f,edge);
        line(mid,3.4f,end,ceiling+.08f,3.4f,edge);
        line(begin,ceiling+.13f,mid,3.45f,2.6f,accent);
        line(mid,3.45f,end,ceiling+.13f,2.6f,accent);
        // Small white louvres under the ridge.
        for(int j=0;j<3;++j) rect(mid-.22f+j*.035f,mid+.22f-j*.035f,2.94f+j*.077f,2.975f+j*.077f,cream);
    }
    if (fixture==Plain) return;
    if (fixture==Pegs) {
        const float mid=center;
        rect(mid-1.08f,mid+1.08f,1.68f,1.80f,timber);
        for (int j=-1;j<=1;++j) {
            float u=mid+j*.69f;
            d->drawDot(p(u,1.76f),3.1f,cream);
            // Little canvas satchels on the built-in wooden peg rail.
            line(u-.19f,1.45f,u,1.72f,1.5f,edge);
            line(u,1.72f,u+.19f,1.45f,1.5f,edge);
            rect(u-.22f,u+.22f,1.04f,1.47f,j==0?accent:j==1?panel:paint(colors.contrast));
            line(u-.18f,1.37f,u+.18f,1.37f,1.f,cream);
            d->drawDot(p(u,1.30f),2.f,cream);
        }
        return;
    }
    const float half=window?1.05f:.49f;
    const float bottom=window?1.02f:0.f, shoulder=window?1.92f:1.71f;
    const float crest=window?.45f:.30f;
    auto arch=[&](float radius,float z0,float z1,float lift,Color4F color) {
        std::vector<Vec2> v{p(center-radius,z0),p(center+radius,z0)};
        for(int i=0;i<=20;++i) {
            float a=3.141593f*i/20;
            v.push_back(p(center+radius*std::cos(a),z1+lift*std::sin(a)));
        }
        d->drawSolidPoly(v.data(),unsigned(v.size()),color);
    };
    arch(half+.10f,bottom,shoulder,crest+.08f,timber);
    arch(half+.062f,bottom+.035f,shoulder,crest+.045f,cream);
    arch(half,bottom+.065f,shoulder,crest,window?paint(0x92dbe5):accent);
    if(window) {
        auto pane=[&](float u,float z){return p(center+u,z);};
        poly(d,{pane(-1,1.08f),pane(-1,1.33f),pane(-.52f,1.60f),pane(-.12f,1.42f),pane(.30f,1.53f),pane(1,1.24f),pane(1,1.08f)},paint(0x7ab596));
        rect(center-.033f,center+.033f,1.05f,2.36f,cream);
        rect(center-half,center+half,1.69f,1.76f,cream);
        for(int side:{-1,1}) {
            float e=center+side*half;
            poly(d,{p(e+side*.12f,2.28f),p(e-side*.65f,2.28f),p(e-side*.10f,1.57f),
                    p(e-side*.27f,1.12f),p(e+side*.10f,1.12f)},accent);
            line(e,1.55f,e-side*.11f,1.58f,2,paint(colors.contrast));
        }
        line(center-half-.13f,2.32f,center+half+.13f,2.32f,2.1f,timber);
        rect(center-half-.14f,center+half+.14f,.91f,1.04f,cream);
    } else {
        rect(center-half+.11f,center+half-.11f,.22f,.87f,shade(accent,.86f));
        rect(center-half+.15f,center+half-.15f,.27f,.82f,accent);
        rect(center-half+.13f,center+half-.13f,1.16f,1.66f,cream);
        rect(center-half+.18f,center+half-.18f,1.21f,1.61f,paint(0x9bdddf));
        rect(center-.021f,center+.021f,1.18f,1.64f,cream);
        d->drawDot(p(center+.34f,.97f),3.4f,paint(0xffce4d));
        // A cotton pennant garland hangs from the opposite half of the wall.
        const float a=begin+.21f,b=center-half-.25f;
        for(int j=0;j<8;++j) {
            auto y=[](float t){return 2.58f-.30f*std::sin(t*3.141593f);};
            float t=j/8.f,u=(j+1)/8.f,x=a+(b-a)*t, xx=a+(b-a)*u;
            line(x,y(t),xx,y(u),.9f,timber);
            poly(d,{p(x+.028f,y(t)-.025f),p(xx-.028f,y(u)-.025f),p((x+xx)/2,y((t+u)/2)-.25f)},
                 j%3==0?accent:j%3==1?panel:paint(colors.contrast));
        }
    }
    line(begin,0,begin,ceiling,2.f,cream);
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
        for(int j=1;j<hall.count;++j) {
            Vec2 a=screen(hall.path[j-1]),b=screen(hall.path[j]);
            float half=hall.width*k/2;
            if(pass==0) d->drawSegment(a,b,half+1.7f,edge);
            else if(pass==1) d->drawSegment(a,b,half,paint(0xf5d4a5));
            else d->drawSegment(a,b,half*.48f,paint(0xd8866d));
        }
    }
    for(int side:{-1,1}) for(int j=0;j<7;++j) {
        float x=360+side*(322+4*(j%2)),y=342+(j-3)*76;
        d->drawSolidCircle({x,y},12,0,24,paint(0x70a782));
        d->drawSolidCircle({x-3,y+3},9.2f,0,24,paint(0xa9cd8b));
        for(int f=0;f<3;++f) d->drawDot({x-5+f*4,y+3*(f%2)},2,paint(j%2?0xffab9e:0xffdf81));
    }
}
void shell(Node *parent,int theme,Rect frame,int id,View view) {
    const auto &r=ice::roomSpecs[id];const auto &pal=finishes[theme];
    const auto ring=perimeter(r);
    auto d=DrawNode::create();parent->addChild(d);
    d->setScaleX(frame.size.width/720);d->setScaleY(frame.size.height/720);d->setPosition(frame.origin);
    auto p=[&](float x,float y,float z=0.f){return project(x,y,z,id,view);};
    for(size_t j=0;j<ring.size();++j) {
        auto a=ring[j],v=ring[(j+1)%ring.size()];
        poly(d,{p(a.x,a.y),p(v.x,v.y),p(v.x,v.y,-.25f),p(a.x,a.y,-.25f)},j%2?timber:shade(timber,.89f));
        d->drawSegment(p(a.x,a.y,-.18f),p(v.x,v.y,-.18f),1.2f,shade(timber,.79f));
    }
    auto floor=[&](float x,float y){return p(x,y,0);};
    boards(d,r,floor,paint(pal.floor));
    // Paint only the rear-facing cutaway walls, including returns at inside corners.
    std::vector<size_t> visible;
    for(size_t j=0;j<ring.size();++j) {
        auto a=ring[j],b=ring[(j+1)%ring.size()];
        d->drawSegment(floor(a.x,a.y),floor(b.x,b.y),1.9f,cream);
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
        auto gable=(side==ice::North || side==ice::South) && length>3.3f;
        std::vector<float> doors;
        for(int n=0;n<r.doorCount;++n)
            if(r.doors[n].wall==side) doors.push_back(r.doors[n].at-start);
        if(doors.empty()) {
            Fixture fixture=Plain;
            float center=0;
            if(side>=0 && ice::wallFixture(r,ice::Wall(side),center))
                fixture=side==ice::East?Pegs:Window;
            wallPanel(d,wall,0,length,pal,fixture,center-start,gable);
        } else {
            std::sort(doors.begin(),doors.end());
            for(size_t i=0;i<doors.size();++i) {
                float lo=i?(doors[i-1]+doors[i])/2:0,hi=i+1<doors.size()?(doors[i]+doors[i+1])/2:length;
                wallPanel(d,wall,lo,hi,pal,Opening,doors[i],gable && doors.size()==1);
            }
        }
    }
}
void floorPlan(Node *parent,int id,int theme) {
    const auto &r=ice::roomSpecs[id];const auto &pal=finishes[theme];
    auto p=[&](float x,float y){return planPoint(x,y,id);};
    auto d=DrawNode::create();parent->addChild(d);
    boards(d,r,p,paint(pal.floor));
    const auto ring=perimeter(r);
    for(size_t j=0;j<ring.size();++j) {
        auto a=ring[j],b=ring[(j+1)%ring.size()];
        int side=outerWall(a,b,r);
        auto line=[&](Vec2 v,Vec2 w,float rad,Color4F color){d->drawSegment(p(v.x,v.y),p(w.x,w.y),rad,color);};
        line(a,b,3.6f,edge);line(a,b,2.25f,paint(pal.panel));
        if(side<0) continue;
        bool vertical=side==ice::East || side==ice::West;
        auto along=[&](float u){return vertical?Vec2(a.x,u):Vec2(u,a.y);};
        float center=0;
        if(side!=ice::East && ice::wallFixture(r,ice::Wall(side),center)) {
            line(along(center-1.05f),along(center+1.05f),2.8f,paint(0x69abb8));
            line(along(center-1.05f),along(center+1.05f),1.2f,paint(0xd1f6ed));
        }
        for(int n=0;n<r.doorCount;++n) {
            const auto &door=r.doors[n];
            if(door.wall!=side) continue;
            Vec2 hinge=along(door.at-.51f),closed=along(door.at+.51f);
            line(hinge,closed,3.9f,cream);
            if(side==ice::South || side==ice::West) continue;
            Vec2 inward=side==ice::North?Vec2(0,-1.02f):Vec2(-1.02f,0);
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
