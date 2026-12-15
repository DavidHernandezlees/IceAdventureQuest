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
namespace {
// Restage a preset around the actual doors and cutouts of the selected room.
void fitPreset(RoomDesign &room,int id) {
    const auto &r=roomSpecs[id];
    for(int i=0;i<int(room.pieces.size());++i) {
        if(canPlace(room,i,id)) continue;
        auto &item=room.pieces[i];
        const auto origin=roomPosition(item,id);
        float best=1e9f;
        auto closest=item;
        auto tryPosition=[&]() {
            auto p=roomPosition(item,id);
            float dx=p.x-origin.x,dy=p.y-origin.y,dz=p.z-origin.z;
            float distance=dx*dx+dy*dy+dz*dz;
            if(distance<best && canPlace(room,i,id)) { best=distance;closest=item; }
        };
        if(item.onWall()) {
            for(auto side:{North,East,South,West}) for(int j=0;j<=20;++j) {
                float u=j/20.f-.5f;
                mount(item,{u*r.width,u*r.depth,origin.z},side,id);tryPosition();
            }
        } else {
            for(int row=0;row<=16;++row) for(int col=0;col<=16;++col) {
                setRoomPosition(item,{(col/16.f-.5f)*r.width,(row/16.f-.5f)*r.depth,0},false,id);
                tryPosition();
            }
        }
        if(best<1e9f) item=closest;
        else {
            room.pieces.erase(room.pieces.begin()+i);
            --i;
        }
    }
}
}
bool roomUnlocked(int id,int mapLevel) {
    // Opening level N is not a win on N. The first 82 map slots are consecutive.
    return id>=0 && id<houseRoomCount && (id==Lounge || mapLevel>roomSpecs[id].clearLevel);
}
int nextRoom(int current,int mapLevel) {
    // Preserve old room IDs in the save, but navigate in progression order.
    int first=-1,next=-1;
    auto before=[](int a,int b) {
        int left=roomSpecs[a].clearLevel,right=roomSpecs[b].clearLevel;
        return left<right || (left==right && a<b);
    };
    for(int id=0;id<houseRoomCount;++id) if(roomUnlocked(id,mapLevel)) {
        if(first<0 || before(id,first)) first=id;
        if(before(current,id) && (next<0 || before(id,next))) next=id;
    }
    return next<0?first:next;
}
RoomDesign villageLounge() {return furnished(roomSpecs[Lounge].theme,Lounge);}
RoomDesign furnished(int theme,int id) {
    RoomDesign d;
    d.theme=theme;
    // Furniture anchors in metres. Orientation is measured clockwise from south.
    auto put=[&](int kind,float x,float y,int turns=0,int scale=100) {
        if(kind>=decorSlots)return;
        d.pieces.emplace_back(kind,360,112,scale);
        auto &piece=d.pieces.back();
        piece.turns=turns;
        setRoomPosition(piece,{x,y,0},false,id);
    };
    auto art=[&](Wall wall,float along,float z) {
        if(Print>=decorSlots)return;
        d.pieces.emplace_back(Print,480,450);
        mount(d.pieces.back(),{along,along,z},wall,id);
    };
    switch(id) {
    case Lounge:
        put(Wool,-.60f,.43f,0,120);
        put(Cloud,-.75f,1.8f);put(Travertine,-.63f,.46f);
        put(Reading,-2.29f,-.25f,3);put(Brass,-2.54f,1.65f);
        put(Olive,-2.69f,2.46f);put(Hearth,2.84f,1.47f,1);
        put(Sideboard,-1.35f,-2.61f,2);art(North,-.73f,1.26f);
        break;
    case Bedroom:
        put(Wool,-.79f,.20f,0,116);put(Linen,-.79f,1.27f);
        put(Nightstand,-2.22f,1.99f);put(Nightstand,.64f,1.99f);
        put(Closet,1.74f,2.07f,0,96);put(Sideboard,-.89f,-2.13f,2);
        put(Olive,-2.09f,-1.88f);art(North,-.79f,1.43f);
        break;
    case RightLounge:
        put(Media,-2.52f,1.29f,3);put(Wool,-.46f,.82f,1,116);
        put(Cloud,.99f,.82f,1);put(Travertine,-.48f,.85f,1);
        put(Reading,-.43f,-1.42f,2);put(Brass,2.34f,.13f);
        put(Olive,-2.26f,-2.20f);put(Library,1.95f,2.68f);
        art(North,-1.44f,1.22f);
        break;
    case Kitchen:
        put(RangeHood,-.74f,2.09f);put(Fridge,-2.53f,2.02f);
        put(Sink,-2.75f,.12f,3);put(Island,-.12f,-.22f);
        put(OakChair,-.75f,-1.23f,2);put(OakChair,.48f,-1.23f,2);
        put(Olive,2.66f,-1.98f);put(Sideboard,2.91f,1.39f,1);
        break;
    case Bathroom:
        put(Bath,-.11f,1.88f);put(Vanity,-1.21f,.35f,3);
        put(Toilet,1.13f,.36f,1);put(Wool,.37f,.61f,0,52);
        put(Olive,1.03f,-1.92f,0,85);break;
    case Dining:
        put(Wool,0,0,0,120);put(OakTable,0,0);
        for(int i:{-1,1}) {
            put(OakChair,i*.54f,.91f);put(OakChair,i*.54f,-.91f,2);
            put(OakChair,i*1.48f,0,i<0?3:1);
        }
        put(Sideboard,-.21f,2.18f);art(North,-.21f,1.34f);
        put(Olive,-2.35f,2.08f);put(Brass,2.31f,-2.03f);break;
    case Study:
        put(Library,-1.51f,1.22f,3);put(Work,.28f,1.65f);
        put(OakChair,.29f,.71f,2);put(Wool,.28f,.61f,0,83);
        put(Reading,.91f,-1.56f,1);put(Brass,.06f,-1.99f);
        put(Olive,1.29f,-.34f,0,82);art(West,-.81f,1.22f);
        break;
    }
    fitPreset(d,id);
    return d;
}
}

namespace ice {
namespace {
float ratio(float value, float low, float high) {
    if (high<=low) return .5f;
    if (value<=low) return 0.f;
    if (value>=high) return 1.f;
    return (value-low)/(high-low);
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
// Intersect every strip crossed by the footprint, including the inside corners.
Span floorSpan(const RoomSpec &r,float lowY,float highY) {
    Span span{-r.width/2,r.width/2};
    for(int i=0;i<r.bandCount;++i) {
        const auto &b=r.bands[i];
        const float lo=std::max(lowY,b.y0),hi=std::min(highY,b.y1);
        if (lo>hi) continue;
        for(float y:{lo,hi}) {
            float t=(y-b.y0)/(b.y1-b.y0);
            span.low=std::max(span.low,b.left0+t*(b.left1-b.left0));
            span.high=std::min(span.high,b.right0+t*(b.right1-b.right0));
        }
    }
    return span;
}
bool insideFloor(const RoomSpec &r,float x,float y) {
    for(int i=0;i<r.bandCount;++i) {
        const auto &b=r.bands[i];
        if(y<b.y0 || y>b.y1) continue;
        const float t=(y-b.y0)/(b.y1-b.y0);
        if(x>=b.left0+t*(b.left1-b.left0) && x<=b.right0+t*(b.right1-b.right0)) return true;
    }
    return false;
}
Span wallSpan(const RoomSpec &r,Wall side) {
    const auto &top=r.bands[r.bandCount-1],&bottom=r.bands[0];
    if(side==North) return {top.left1,top.right1};
    if(side==South) return {bottom.left0,bottom.right0};
    Span result{r.depth/2,-r.depth/2};
    const bool west=side==West;
    for(int i=0;i<r.bandCount;++i) {
        const auto &b=r.bands[i];
        if(west ? std::abs(b.left0+r.width/2)<.0001f && std::abs(b.left1+r.width/2)<.0001f
                : std::abs(b.right0-r.width/2)<.0001f && std::abs(b.right1-r.width/2)<.0001f) {
            result.low=std::min(result.low,b.y0); result.high=std::max(result.high,b.y1);
        }
    }
    return result;
}
bool pegRail(const RoomSpec &r,Wall wall,float &center) {
    if(wall!=East) return false;
    for(int i=0;i<r.windowCount;++i) if(r.windows[i].wall==wall) return false;
    for(int i=0;i<r.doorCount;++i) if(r.doors[i].wall==wall) return false;
    auto span=wallSpan(r,wall);
    if(span.high-span.low<2.55f) return false;
    center=std::max(span.low+1.25f,std::min(span.high-1.25f,0.f));
    return true;
}
namespace {
Span floorCenters(const RoomSpec &r,const Footprint &f,float y) {
    auto span=floorSpan(r,y-f.depth/2-.06f,y+f.depth/2+.06f);
    span.low+=f.width/2+.06f; span.high-=f.width/2+.06f;
    return span;
}
float frontLimit(const RoomSpec &r,const Footprint &f) {
    float front=-(r.depth-.12f-f.depth)/2;
    // Very wide custom toys may need to stand behind the narrow bow.
    auto span=floorCenters(r,f,front);
    if(span.low<=span.high) return front;
    float hi=0;
    for(int i=0;i<16;++i) {
        float mid=(front+hi)/2;
        auto band=floorCenters(r,f,mid);
        if(band.low<=band.high) hi=mid; else front=mid;
    }
    return hi;
}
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
    const auto span=wallSpan(room,side);
    if (span.high-span.low < 2*margin) return {(span.low+span.high)/2,(span.low+span.high)/2};
    return {span.low+margin,span.high-margin};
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
    const auto span=floorCenters(room,f,y);
    return {span.low+u*(span.high-span.low),y,0};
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
    p.y=int(std::lround(r.ymin+v*(r.ymax-r.ymin)));
    // Use the saved row before mapping X. A one-pixel rounding difference can
    // cross a square inside corner and change the available width immediately.
    float savedY=front+ratio(p.y,r.ymin,r.ymax)*(back-front);
    const auto span=floorCenters(room,f,savedY);
    const float u=ratio(q.x,span.low,span.high);
    p.x=int(std::lround(r.xmin+u*(r.xmax-r.xmin)));
    p.constrain();
}
void rotateItem(PlacedItem &p,int id) {
    const auto anchor=roomPosition(p,id);
    p.turns=(p.turns+1)%4;
    if (!p.onWall()) setRoomPosition(p,anchor,false,id);
}
bool canPlace(const RoomDesign &room,int index,int id) {
    const auto &p=room.pieces[index];
    const auto &spec=roomSpecs[id];
    auto a=roomPosition(p,id); auto f=footprint(p);
    if (p.onWall()) {
        const auto side=wallSide(p);
        const bool left=sideWall(side);
        const float along=left?a.y:a.x;
        const float low=along-f.width/2, high=along+f.width/2;
        // Keep artwork on plaster, clear of the window and door casing.
        float fixture=0;
        if(pegRail(spec,side,fixture) && high>fixture-1.16f && low<fixture+1.16f &&
           a.z<1.83f && a.z+f.height>1.01f) return false;
        for(int i=0;i<spec.windowCount;++i) {
            const auto &window=spec.windows[i];
            if(side==window.wall && high>window.at-1.21f && low<window.at+1.21f &&
               a.z<2.59f && a.z+f.height>.39f) return false;
        }
        const auto span=wallSpan(spec,side);
        if(low<span.low || high>span.high) return false;
        for(int i=0;i<spec.doorCount;++i) {
            const auto &door=spec.doors[i];
            if(side==door.wall && high>door.at-.56f && low<door.at+.56f && a.z<2.22f) return false;
        }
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
    if(std::abs(a.y)+f.depth/2+.059f>spec.depth/2) return false;
    const auto span=floorCenters(spec,f,a.y);
    if(a.x<span.low-.001f || a.x>span.high+.001f) return false;
    if (furnishings[p.kind].placement=='r') return true;
    for(int i=0;i<spec.doorCount;++i) {
        const auto &door=spec.doors[i];
        const bool vertical=sideWall(door.wall);
        float along=vertical?a.y:a.x;
        float reach=(vertical?f.width:f.depth)/2;
        float distance=door.wall==North?spec.depth/2-a.y:door.wall==South?spec.depth/2+a.y:
                       door.wall==East?spec.width/2-a.x:spec.width/2+a.x;
        if(std::abs(along-door.at)<.48f+(vertical?f.depth:f.width)/2 && distance<reach+.82f) return false;
    }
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
