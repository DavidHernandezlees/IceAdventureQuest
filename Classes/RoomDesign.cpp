#include "RoomDesign.h"
#include <algorithm>
#include <cmath>

namespace ice {
const int decorUnlocks[decorStyles]={1,1,5};
int decorPrice(int kind,int style) {
    if (style==0) return 0;
    return style==1 ? furnishings[kind].glacier : furnishings[kind].ember;
}

PlacedItem::PlacedItem(int k,int x,int y,int scale,int style,bool flip)
    : kind(k),style(style),x(x),y(y),scale(scale),flipped(flip) {}
int PlacedItem::width() const { return furnishings[kind].width*scale/100; }
int PlacedItem::height() const { return furnishings[kind].height*scale/100; }
bool PlacedItem::onWall() const { return furnishings[kind].placement=='w'; }
void PlacedItem::constrain() {
    scale=std::max(50,std::min(120,scale));
    const int margin=(width()+1)/2+6;
    x=std::max(margin,std::min(roomSize-margin,x));
    const int bottom=onWall()?350:12;
    const int top=onWall()?roomSize-18-height():furnishings[kind].placement=='r'?330-height():310;
    y=std::max(bottom,std::min(top,y));
}
bool PlacedItem::operator==(const PlacedItem &p) const {
    return kind==p.kind && style==p.style && x==p.x && y==p.y &&
           scale==p.scale && flipped==p.flipped && turns==p.turns;
}
bool PlacedItem::valid() const {
    if (kind<0 || kind>=decorSlots || style<0 || style>=decorStyles || turns<0 || turns>3) return false;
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
RoomDesign villageLounge() {
    auto room=chalet();
    room.pieces.emplace_back(SledBench,360,112);
    setRoomPosition(room.pieces.back(),{-1.6f,1.91f,0},false);
    room.pieces.emplace_back(PenguinPlush,360,112);
    setRoomPosition(room.pieces.back(),{.94f,-1.51f,0},false);
    room.pieces.emplace_back(SnowFir,360,112);
    setRoomPosition(room.pieces.back(),{.24f,2.40f,0},false);
    return room;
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
    auto f=furnishings[p.kind].shape;
    if (!p.onWall() && (p.flipped!=bool(p.turns%2))) std::swap(f.width,f.depth);
    float scale=p.scale/100.f;
    return {f.width*scale,f.depth*scale,f.height*scale};
}
// Narrow the playable strip at the two clipped corners, including the full footprint.
float halfSpan(const RoomSpec &r,const Footprint &f,float y) {
    float cut=std::max(0.f,r.bay-(y+.5f*r.depth-.5f*f.depth-.06f));
    return std::max(.01f,(r.width-.12f-f.width)*.5f-cut);
}
float frontLimit(const RoomSpec &r,const Footprint &f) {
    float straightHalf=(r.width-.12f-f.width)*.5f;
    return -(r.depth-.12f-f.depth)*.5f+std::max(0.f,r.bay-straightHalf);
}
Wall wallSide(const PlacedItem &p) {
    const int base=p.x<roomSize/2?West:North;
    return static_cast<Wall>((base+p.turns)%4);
}
bool oppositeWall(Wall side) { return side==East || side==South; }
namespace {
bool sideWall(Wall side) { return side==East || side==West; }
struct WallRange {float from,to;};
WallRange wallRange(Wall side,const RoomSpec &room,const Footprint &f) {
    const float margin=.12f+f.width/2;
    if (sideWall(side)) return {-room.depth/2+room.bay+margin,room.depth/2-margin};
    const float bay=side==South?room.bay:0.f;
    return {-room.width/2+bay+margin,room.width/2-bay-margin};
}
}
RoomPoint roomPosition(const PlacedItem &p,int id) {
    const auto &room=roomSpecs[id];
    const auto r=savedRange(p); const auto f=footprint(p);
    float u=ratio(p.x,r.xmin,r.xmax), v=ratio(p.y,r.ymin,r.ymax);
    if (p.onWall()) {
        const auto side=wallSide(p);
        const auto span=wallRange(side,room,f);
        float along=p.x<roomSize/2?2*u:2*u-1;
        if (oppositeWall(side)) along=1-along;
        along=span.from+along*(span.to-span.from);
        const float z=.88f+v*(2.65f-f.height-.88f);
        if (sideWall(side)) return {(side==West?-1:1)*(room.width/2-.16f),along,z};
        return {along,(side==South?-1:1)*(room.depth/2-.16f),z};
    }
    const float front=frontLimit(room,f),back=(room.depth-.12f-f.depth)*.5f;
    const float y=front+v*(back-front);
    return {(2*u-1)*halfSpan(room,f,y),y,0};
}
void mount(PlacedItem &p,RoomPoint q,Wall side,int id) {
    const auto r=savedRange(p);const auto f=footprint(p);
    const auto span=wallRange(side,roomSpecs[id],f);
    float along=ratio(sideWall(side)?q.y:q.x,span.from,span.to);
    if (oppositeWall(side)) along=1-along;
    const bool baseWest=p.x<roomSize/2;
    const float u=(along+(baseWest?0:1))*.5f;
    p.x=int(std::lround(r.xmin+u*(r.xmax-r.xmin)));
    p.x=baseWest?std::min(p.x,roomSize/2-1):std::max(p.x,roomSize/2);
    p.y=int(std::lround(r.ymin+ratio(q.z,.88f,2.65f-f.height)*(r.ymax-r.ymin)));
    p.turns=(side-(baseWest?West:North)+4)%4;
    p.constrain();
}
void setRoomPosition(PlacedItem &p,RoomPoint q,bool leftWall,int id) {
    if (p.onWall()) {mount(p,q,leftWall?West:North,id);return;}
    const auto r=savedRange(p);const auto f=footprint(p);
    const auto &room=roomSpecs[id];
    const float front=frontLimit(room,f),back=(room.depth-.12f-f.depth)*.5f;
    const float v=ratio(q.y,front,back);
    const float dx=halfSpan(room,f,front+v*(back-front));
    const float u=ratio(q.x,-dx,dx);
    p.x=int(std::lround(r.xmin+u*(r.xmax-r.xmin)));
    p.y=int(std::lround(r.ymin+v*(r.ymax-r.ymin)));
    p.constrain();
}
void rotateItem(PlacedItem &p,int id) {
    const auto anchor=roomPosition(p,id);
    p.turns=(p.turns+1)%4;
    if (!p.onWall()) setRoomPosition(p,anchor,false,id);
}
bool canPlace(const RoomDesign &room,int index,int id) {
    const auto &p=room.pieces[index];
    if (furnishings[p.kind].placement=='r') return true;
    auto a=roomPosition(p,id); auto f=footprint(p);
    if (p.onWall()) {
        const auto side=wallSide(p);
        const bool left=sideWall(side);
        const float along=left?a.y:a.x;
        const float low=along-f.width/2, high=along+f.width/2;
        // Keep artwork on plaster, clear of the window and door casing.
        if ((side==West || side==South) && high>-1.79f && low<.75f && a.z<2.49f && a.z+f.height>.94f) return false;
        if (side==North && high>roomSpecs[id].width*.24f-.55f && low<roomSpecs[id].width*.24f+.55f && a.z<2.12f) return false;
        if (side==East && high>-1.1f && low<1.1f && a.z<1.83f && a.z+f.height>1.01f) return false;
        for (int i=0;i<int(room.pieces.size());++i) {
            const auto &other=room.pieces[i];
            if (i==index || !other.onWall() || wallSide(other)!=side) continue;
            auto b=roomPosition(other,id); auto g=footprint(other);
            float center=left?b.y:b.x;
            if (high>center-g.width/2 && low<center+g.width/2 &&
                a.z+f.height>b.z && a.z<b.z+g.height) return false;
        }
        return true;
    }
    // Preserve clearance for the inward-opening door on the far wall.
    if (a.x+f.width/2>roomSpecs[id].width*.24f-.47f && a.x-f.width/2<roomSpecs[id].width*.24f+.47f && a.y+f.depth/2>roomSpecs[id].depth/2-.97f)
        return false;
    for (int i=0;i<int(room.pieces.size());++i) {
        const auto &other=room.pieces[i];
        if (i==index || other.onWall() || furnishings[other.kind].placement=='r') continue;
        auto b=roomPosition(other,id);auto g=footprint(other);
        if (std::abs(a.x-b.x)<(f.width+g.width)*.5f-.08f &&
            std::abs(a.y-b.y)<(f.depth+g.depth)*.5f-.08f) return false;
    }
    return true;
}
}
