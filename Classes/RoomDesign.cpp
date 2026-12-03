#include "RoomDesign.h"
#include <algorithm>
#include <cmath>

namespace ice {
const Furnishing furnishings[decorSlots] = {
    {"roomChair",267,304,100,180}, {"roomRug",565,196,60,100},
    {"roomLamp",175,313,80,140}, {"roomArt",214,169,50,90},
    {"roomSofa",375,255,140,240}, {"roomBed",350,300,150,260},
    {"roomFire",300,255,120,200}, {"roomBooks",235,316,100,180},
    {"roomWardrobe",247,324,120,210}, {"roomDresser",228,196,85,150},
    {"roomTable",226,146,70,125}, {"roomDesk",264,194,90,155},
    {"roomStool",138,116,45,80}, {"roomPlant",128,206,45,80},
    {"roomClock",116,116,45,80}, {"roomMirror",158,180,65,115}
};
const int decorUnlocks[decorStyles]={1,1,5};
int decorPrice(int kind,int style) {
    if (style==0) return 0;
    return style==1 ? furnishings[kind].glacier : furnishings[kind].ember;
}

PlacedItem::PlacedItem(int k,int x,int y,int scale,int style,bool flip)
    : kind(k),style(style),x(x),y(y),scale(scale),flipped(flip) {}
int PlacedItem::width() const { return furnishings[kind].width*scale/100; }
int PlacedItem::height() const { return furnishings[kind].height*scale/100; }
bool PlacedItem::onWall() const { return kind==Art || kind==Clock || kind==Mirror; }
void PlacedItem::constrain() {
    scale=std::max(50,std::min(120,scale));
    const int margin=(width()+1)/2+6;
    x=std::max(margin,std::min(roomSize-margin,x));
    const int bottom=onWall()?350:12;
    const int top=onWall()?roomSize-18-height():kind==Rug?330-height():310;
    y=std::max(bottom,std::min(top,y));
}
bool PlacedItem::operator==(const PlacedItem &p) const {
    return kind==p.kind && style==p.style && x==p.x && y==p.y &&
           scale==p.scale && flipped==p.flipped;
}
bool PlacedItem::valid() const {
    if (kind<0 || kind>=decorSlots || style<0 || style>=decorStyles) return false;
    auto bounded=*this;
    bounded.constrain();
    return bounded==*this;
}
bool RoomDesign::operator==(const RoomDesign &other) const {
    return theme==other.theme && pieces==other.pieces;
}
RoomDesign chalet() {
    RoomDesign d;
    d.pieces={{Chair,303,150},{Rug,330,56},{Lamp,568,198},{Art,467,468}};
    return d;
}
RoomDesign furnished(int theme) {
    RoomDesign d;
    d.theme=theme;
    switch (theme) {
    case 0:
        d.pieces={{Rug,306,35,100},{Sofa,218,196,90},{Table,280,83,80},
                  {Fire,301,289,88},{Art,462,505,85},{Plant,628,123,72}};
        break;
    case 1:
        d.pieces={{Rug,355,58,110},{Bed,286,138,105},{Wardrobe,323,290,87},
                  {Lamp,83,235,72},{Stool,460,72,86},{Clock,467,584,80}};
        break;
    case 2:
        d.pieces={{Books,333,294,92},{Desk,218,240,95},{Rug,282,37,95},
                  {Stool,210,151,90},{Chair,521,56,66},{Plant,74,112,84}};
        break;
    case 3:
        d.pieces={{Rug,358,55,105},{Chair,152,123,82},{Chair,565,123,82,0,true},
                  {Table,354,105,82},{Plant,370,280,92},{Art,459,456,100}};
        break;
    case 4:
        d.pieces={{Mirror,460,498,95},{Dresser,300,288,102},{Bed,234,163,102},
                  {Stool,493,134,89},{Plant,635,85,80},{Rug,318,37,108}};
        break;
    }
    return d;
}
}

namespace ice {
namespace {
float ratio(float value, float low, float high) {
    return high > low ? std::max(0.f,std::min(1.f,(value-low)/(high-low))) : .5f;
}
struct Range {
    int xmin, xmax, ymin, ymax;
};
Range savedRange(const PlacedItem &p) {
    auto lo=p, hi=p;
    lo.x=lo.y=-1000; hi.x=hi.y=1000;
    lo.constrain(); hi.constrain();
    return {lo.x,hi.x,lo.y,hi.y};
}
}
Footprint footprint(const PlacedItem &p) {
    static const Footprint size[decorSlots] = {
        {1.10f,.87f,1.07f},{2.70f,1.72f,.05f},{.66f,.66f,1.80f},{.98f,.085f,.66f},
        {2.08f,.87f,1.07f},{1.70f,2.13f,1.03f},{1.57f,.66f,1.52f},{1.27f,.58f,1.79f},
        {1.41f,.67f,1.99f},{1.32f,.62f,1.26f},{1.35f,.68f,.85f},{1.49f,.73f,1.04f},
        {.48f,.48f,.54f},{.72f,.72f,1.25f},{.58f,.10f,.58f},{.64f,.09f,1.03f}
    };
    auto f=size[p.kind];
    if (p.flipped && !p.onWall()) std::swap(f.width,f.depth);
    float scale=p.scale/100.f;
    return {f.width*scale,f.depth*scale,f.height*scale};
}
RoomPoint roomPosition(const PlacedItem &p) {
    const auto r=savedRange(p); auto f=footprint(p);
    float u=ratio(p.x,r.xmin,r.xmax), v=ratio(p.y,r.ymin,r.ymax);
    if (p.onWall()) {
        float span=5.76f-f.width;
        float z=.88f+v*(2.65f-f.height-.88f);
        if (u<.5f) return {-2.84f,(u*2-.5f)*span,z};
        return {((u-.5f)*2-.5f)*span,2.84f,z};
    }
    return {(u-.5f)*(5.88f-f.width),(v-.5f)*(5.88f-f.depth),0};
}
void setRoomPosition(PlacedItem &p,RoomPoint q,bool leftWall) {
    const auto r=savedRange(p);auto f=footprint(p);
    float u,v;
    if (p.onWall()) {
        float half=(5.76f-f.width)/2;
        u=leftWall?.5f*ratio(q.y,-half,half):.5f+.5f*ratio(q.x,-half,half);
        v=ratio(q.z,.88f,2.65f-f.height);
    } else {
        float dx=(5.88f-f.width)/2,dy=(5.88f-f.depth)/2;
        u=ratio(q.x,-dx,dx);v=ratio(q.y,-dy,dy);
    }
    p.x=int(std::lround(r.xmin+u*(r.xmax-r.xmin)));
    if (p.onWall() && leftWall) p.x=std::min(p.x,(r.xmin+r.xmax-1)/2);
    p.y=int(std::lround(r.ymin+v*(r.ymax-r.ymin)));
    p.constrain();
}
bool canPlace(const RoomDesign &room,int index) {
    const auto &p=room.pieces[index];
    if (p.kind==Rug) return true;
    auto a=roomPosition(p); auto f=footprint(p);
    if (p.onWall()) {
        const bool left=p.x<360;
        const float along=left?a.y:a.x;
        const float low=along-f.width/2, high=along+f.width/2;
        // Keep artwork on plaster, clear of the window and door casing.
        if (left && high>-1.79f && low<.75f && a.z<2.49f && a.z+f.height>.94f) return false;
        if (!left && high>.95f && low<2.04f && a.z<2.12f) return false;
        for (int i=0;i<int(room.pieces.size());++i) {
            const auto &other=room.pieces[i];
            if (i==index || !other.onWall() || (other.x<360)!=left) continue;
            auto b=roomPosition(other); auto g=footprint(other);
            float center=left?b.y:b.x;
            if (high>center-g.width/2 && low<center+g.width/2 &&
                a.z+f.height>b.z && a.z<b.z+g.height) return false;
        }
        return true;
    }
    // Preserve clearance for the inward-opening door on the far wall.
    if (a.x+f.width/2>1.03f && a.x-f.width/2<1.97f && a.y+f.depth/2>2.03f)
        return false;
    for (int i=0;i<int(room.pieces.size());++i) {
        const auto &other=room.pieces[i];
        if (i==index || other.onWall() || other.kind==Rug) continue;
        auto b=roomPosition(other);auto g=footprint(other);
        if (std::abs(a.x-b.x)<(f.width+g.width)*.5f-.08f &&
            std::abs(a.y-b.y)<(f.depth+g.depth)*.5f-.08f) return false;
    }
    return true;
}
}
