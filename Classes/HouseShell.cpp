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
constexpr float hall=1.42f, gap=.43f;
struct Wing {float width=0,depth=0;};
Wing wing(bool north) {
    Wing a;
    for (auto &r:ice::roomSpecs) if(r.north==north) {
        if (a.width>0) a.width+=gap;
        a.width+=r.width;a.depth=std::max(a.depth,r.depth);
    }
    return a;
}
float hallY() { return 345.f+(wing(false).depth-wing(true).depth)*planScale()*.5f; }
float sideWidth(const ice::RoomSpec &r,float y) {
    return r.width/2-std::max(0.f,r.bay-(y+r.depth/2));
}
template<class P> void boards(DrawNode *d,const ice::RoomSpec &r,P point,Color4F color) {
    const float y0=-r.depth/2;
    const int rows=int(std::ceil(r.depth/.39f));
    for(int j=0;j<rows;++j) {
        float start=y0+r.depth*j/rows,end=y0+r.depth*(j+1)/rows;
        // Split the plank exactly at the bay shoulder.
        for (int k=0;k<2;++k) {
            const float a=k?std::max(start,y0+r.bay):start;
            const float b=k?end:std::min(end,y0+r.bay);
            if(b<=a) continue;
            float wa=sideWidth(r,a),wb=sideWidth(r,b);
            auto light=shade(color,.945f+.012f*((j*5)%8));
            poly(d,{point(-wa,a),point(wa,a),point(wb,b),point(-wb,b)},light);
        }
        float w=sideWidth(r,start),v=sideWidth(r,end);
        d->drawSegment(point(-w,start),point(w,start),.62f,shade(color,.84f));
        for(float x=-r.width/2+.42f+(j%3)*.63f;x<r.width/2;x+=2.13f)
            if(std::abs(x)<std::min(w,v)-.08f)
                d->drawSegment(point(x,start),point(x,end),.6f,shade(color,.83f));
    }
}
template<class P> void wallPanel(DrawNode *d,P p,float begin,float end,const Palette &colors,bool window,bool gable=false,bool pegRail=false) {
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
    if (pegRail) {
        const float mid=(begin+end)/2;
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
    const float center=window?-.52f:end*.48f, half=window?1.05f:.49f;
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
    auto n=wing(true),s=wing(false);
    return std::min(615.f/(std::max(n.width,s.width)+.65f),555.f/(n.depth+s.depth+hall));
}
Rect planRoom(int id) {
    const auto &r=ice::roomSpecs[id];
    const float scale=planScale();float x=360-wing(r.north).width*scale/2;
    for(int i=0;i<id;++i) if(ice::roomSpecs[i].north==r.north) x+=(ice::roomSpecs[i].width+gap)*scale;
    float y=hallY()+(r.north?hall/2:-(hall/2+r.depth))*scale;
    return {x,y,r.width*scale,r.depth*scale};
}
Vec2 project(float x,float y,float z,int id,View view) {
    auto p=lens(view).screen({x,y,z},ice::roomSpecs[id]);
    return {p.x,p.y};
}
Vec2 planPoint(float x,float y,int id) {
    auto b=planRoom(id);float k=planScale()*(ice::roomSpecs[id].north?-1:1);
    return {b.getMidX()+k*x,b.getMidY()+k*y};
}
void garden(Node *parent,bool overhead) {
    auto d=DrawNode::create();parent->addChild(d,-1);
    if (!overhead) return;
    // Hedges, a front walk, and a runner establish one connected house.
    float k=planScale(),mid=hallY(),width=std::max(wing(true).width,wing(false).width)*k;
    float left=360-width/2-6,right=360+width/2+6;
    d->drawSolidRect({0,mid-12},{left,mid+12},paint(0xeed5aa));
    for(float x=left-9;x>0;x-=13) d->drawSegment({x,mid-11},{x,mid+11},.8f,paint(0xc3a17e));
    d->drawSolidRect({left,mid-hall*k/2-2},{right,mid+hall*k/2+2},timber);
    d->drawSolidRect({left+2,mid-hall*k/2},{right-2,mid+hall*k/2},paint(0xf6d4a1));
    d->drawSolidRect({left+6,mid-7},{right-6,mid+7},paint(0xdc7666));
    for(float x=left+9;x<right-6;x+=10) d->drawDot({x,mid},1.35f,cream);
    for(int side:{-1,1}) for(int j=0;j<7;++j) {
        float x=360+side*(width/2+16+4*(j%2)),y=mid+(j-3)*61;
        if (j==3) continue;
        d->drawSolidCircle({x,y},12,0,24,paint(0x70a782));
        d->drawSolidCircle({x-3,y+3},9.2f,0,24,paint(0xa9cd8b));
        for(int f=0;f<3;++f) d->drawDot({x-5+f*4,y+3*(f%2)},2,paint(j%2?0xffab9e:0xffdf81));
    }
}
void shell(Node *parent,int theme,Rect frame,int id,View view) {
    const auto &r=ice::roomSpecs[id];const auto &pal=finishes[theme];
    float w=r.width/2,h=r.depth/2,b=r.bay;
    auto d=DrawNode::create();parent->addChild(d);
    d->setScaleX(frame.size.width/720);d->setScaleY(frame.size.height/720);d->setPosition(frame.origin);
    auto p=[&](float x,float y,float z=0.f){return project(x,y,z,id,view);};
    std::array<Vec2,6> ring{{{-w,-h+b},{-w+b,-h},{w-b,-h},{w,-h+b},{w,h},{-w,h}}};
    for(int j=0;j<6;++j) {
        auto a=ring[j],v=ring[(j+1)%6];
        poly(d,{p(a.x,a.y),p(v.x,v.y),p(v.x,v.y,-.25f),p(a.x,a.y,-.25f)},j%2?timber:shade(timber,.89f));
        d->drawSegment(p(a.x,a.y,-.18f),p(v.x,v.y,-.18f),1.2f,shade(timber,.79f));
    }
    auto floor=[&](float x,float y){return p(x,y,0);};
    boards(d,r,floor,paint(pal.floor));
    for(int j=0;j<5;++j) {
        auto a=ring[j],v=ring[j+1];d->drawSegment(floor(a.x,a.y),floor(v.x,v.y),1.9f,cream);
    }
    if (view==View::Opposite) {
        wallPanel(d,[&](float u,float z){return p(w,u,z);},-h+b,h,pal,false,false,true);
        auto bay=[&](float u,float z){return p(w-b+b*u,-h+b*u,z);};
        poly(d,{bay(0,0),bay(1,0),bay(1,2.82f),bay(0,2.82f)},paint(pal.paper));
        poly(d,{bay(0,.06f),bay(1,.06f),bay(1,.69f),bay(0,.69f)},paint(pal.panel));
        for (float z:{.05f,.70f,2.79f}) d->drawSegment(bay(0,z),bay(1,z),2.6f,cream);
        wallPanel(d,[&](float u,float z){return p(u,-h,z);},-w+b,w-b,pal,true,true);
    } else {
        wallPanel(d,[&](float u,float z){return p(-w,u,z);},-h+b,h,pal,true);
        wallPanel(d,[&](float u,float z){return p(u,h,z);},-w,w,pal,false,true);
    }
}
void floorPlan(Node *parent,int id,int theme) {
    const auto &r=ice::roomSpecs[id];const auto &pal=finishes[theme];
    const float w=r.width/2,h=r.depth/2,b=r.bay,door=r.width*.24f;
    auto p=[&](float x,float y){return planPoint(x,y,id);};
    auto d=DrawNode::create();parent->addChild(d);
    boards(d,r,p,paint(pal.floor));
    auto segment=[&](float x,float y,float xx,float yy,Color4F c,float thick) {
        d->drawSegment(p(x,y),p(xx,yy),thick,c);
    };
    auto wall=[&](float x,float y,float xx,float yy) {
        segment(x,y,xx,yy,edge,3.6f);segment(x,y,xx,yy,paint(pal.panel),2.25f);
    };
    wall(-w,-h+b,-w+b,-h);wall(-w+b,-h,w-b,-h);wall(w-b,-h,w,-h+b);
    segment(-1.57f,-h,.53f,-h,paint(0x73bac6),2.75f);
    segment(-1.57f,-h,.53f,-h,paint(0xd1f6ed),1.1f);
    segment(-.52f,-h-.05f,-.52f,-h+.05f,edge,1.f);
    wall(w,-h+b,w,h);wall(w,h,door+.51f,h);wall(door-.51f,h,-w,h);
    wall(-w,h,-w,.6f);wall(-w,-1.65f,-w,-h+b);
    segment(-w,-1.65f,-w,.6f,paint(0x62acbe),2.5f);
    segment(-w,-1.65f,-w,.6f,paint(0xd1f6ed),1.25f);
    segment(-w-.05f,-.52f,-w+.05f,-.52f,edge,1.f);
    segment(door-.51f,h,door-.51f,h-1.02f,timber,1.5f);
    Vec2 last=p(door+.51f,h);
    for(int j=1;j<=16;++j) {
        float a=j*1.5707963f/16;
        Vec2 next=p(door-.51f+1.02f*std::cos(a),h-1.02f*std::sin(a));
        d->drawSegment(last,next,.55f,shade(paint(pal.floor),.71f));last=next;
    }
}
}
