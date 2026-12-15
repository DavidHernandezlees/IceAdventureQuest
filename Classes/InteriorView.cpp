#include "InteriorView.h"
#include "HouseShell.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

USING_NS_CC;
namespace interior {
namespace {
#include "InteriorSprites.inc"
#include "PortraitModels.inc"
constexpr float tileMetres=3.36f;
bool builtInModel(int kind) {
    const auto &f=ice::furnishings[kind];
    return kind>=ice::Cloud && kind<=ice::Hearth && f.art<0 &&
           std::strcmp(f.image,modelSources[kind-ice::Cloud])==0;
}
Sprite *model(int kind,int style,Vec2 &offset,float &pixels) {
    const auto &f=ice::furnishings[kind];
    if(builtInModel(kind)) {
        pixels=512;
        int n=kind-ice::Cloud;
        float x=std::ceil(f.shape.width*pixels/(2*tileMetres))+3;
        float y=std::ceil(f.shape.depth*pixels/(2*tileMetres))+3;
        return Sprite::create(n<12?"interior/portrait/furniture0.webp":"interior/portrait/furniture1.webp",
            Rect((n%4+.5f)*pixels-x,((n%12)/4+.5f)*pixels-y,2*x,2*y));
    }
    pixels=320;
    auto r=f.art<0?f.crop[1]:spriteRects[1][style][f.art];
    offset={r[0]+r[2]*.5f-pixels*.5f,pixels*.5f-r[1]-r[3]*.5f};
    if(f.art<0) return Sprite::create(std::string("interior/custom/")+f.image+"-top.png",Rect(r[0],r[1],r[2],r[3]));
    return Sprite::create("interior/iso/top"+std::to_string(style)+".webp",
        Rect((f.art%4)*pixels+r[0],(f.art/4)*pixels+r[1],r[2],r[3]));
}
Color3B finishColor(int kind,int style) {
    if(ice::furnishings[kind].art>=0 || style==0) return Color3B::WHITE;
    return style==1?Color3B(189,245,226):Color3B(251,203,232);
}
int depth(const ice::PlacedItem &p) {
    if(ice::furnishings[p.kind].placement=='r') return 10;
    return p.onWall()?30:20;
}
Vec2 position(const ice::PlacedItem &p,int id) {
    auto q=ice::roomPosition(p,id);
    return planPoint(q.x,q.y,id);
}
}
int roomAt(Vec2 q,int foreground) {
    if(onFloor(q,foreground)) return foreground;
    for(int i=ice::houseRoomCount-1;i>=0;--i) if(onFloor(q,i)) return i;
    return -1;
}
bool onFloor(Vec2 point,int id) {
    auto q=(point-planPoint(0,0,id))/metre;
    return ice::insideFloor(ice::roomSpecs[id],q.x,q.y);
}
void positionAt(ice::PlacedItem &p,Vec2 point,int id) {
    auto xy=(point-planPoint(0,0,id))/metre;
    ice::RoomPoint q{xy.x,xy.y,ice::roomPosition(p,id).z};
    if (p.onWall()) ice::mount(p,q,nearestWall(q.x,q.y,ice::roomSpecs[id]),id);
    else ice::setRoomPosition(p,q,false,id);
}
void thumbnail(Node *parent,int kind,int style,Rect box) {
    if(kind<0 || kind>=ice::decorSlots) return;
    float pixels;Vec2 offset;
    auto sprite=model(kind,style,offset,pixels);
    if (!sprite) return;
    sprite->setColor(finishColor(kind,style));
    auto size=sprite->getContentSize();
    sprite->setScale(std::min(box.size.width/size.width,box.size.height/size.height));
    sprite->setPosition(box.getMidX(),box.getMidY());
    parent->addChild(sprite);
}
void updateDrag(Node *node,const ice::PlacedItem &p,int id,bool available) {
    node->setPosition(position(p,id));
    node->setLocalZOrder(depth(p));
    auto model=node->getChildByName("model");
    if (!model) return;
    model->setColor(available?finishColor(p.kind,p.style):Color3B(255,169,148));
    if (p.onWall()) return;
    auto guide=static_cast<DrawNode *>(node->getChildByName("footprint"));
    if (!guide) {
        guide=DrawNode::create();guide->setName("footprint");node->addChild(guide,1);
    }
    guide->clear();
    const auto f=ice::footprint(p);
    const float x=f.width/2+.035f,y=f.depth/2+.035f;
    Vec2 vertices[]={{-x,-y},{x,-y},{x,y},{-x,y}};
    for (auto &v:vertices) v*=metre;
    Color4F color=available?Color4F(.17f,.66f,.55f,.22f):Color4F(.84f,.28f,.20f,.36f);
    guide->drawSolidPoly(vertices,4,color);
    color.a=.95f;
    guide->drawPoly(vertices,4,true,color);
}
Node *piece(Node *parent,const ice::PlacedItem &p,int id,bool selected) {
    auto node=Node::create();
    parent->addChild(node,depth(p));
    node->setPosition(position(p,id));
    auto facing=pose(p);
    Vec2 center;
    float pixels;
    auto sprite=model(p.kind,p.style,center,pixels);
    if (!sprite) return node;
    sprite->setColor(finishColor(p.kind,p.style));
    const float scale=metre*tileMetres/pixels*p.scale/100.f;
    if (facing.mirrored) center.x=-center.x;
    for (int i=0;i<facing.rotation();++i) center={center.y,-center.x};
    sprite->setFlippedX(facing.mirrored);
    sprite->setRotation(90.f*facing.rotation());
    sprite->setName("model");sprite->setPosition(center*scale);sprite->setScale(scale);
    node->addChild(sprite,2);
    const auto f=ice::footprint(p);
    if (!p.onWall()) {
        const float size=ice::furnishings[p.kind].placement=='r'?1.39f:1.59f;
        float w=f.width*metre*size,h=f.depth*metre*size;
        bool round=p.kind==ice::Bath || p.kind==ice::OakTable || p.kind==ice::OakChair ||
                   p.kind==ice::Travertine || p.kind==ice::Brass || p.kind==ice::Olive || p.kind==ice::Toilet;
        auto shadow=surface(node,round?"round.png":"contact.png",{-w/2+4,-h/2-6,w,h});
        if(shadow) shadow->setOpacity(size<1.4f?88:180);
        if(p.kind==ice::Brass || p.kind==ice::Nightstand || p.kind==ice::Lamp)
            surface(node,"glow.png",{-110,-110,220,220},1);
    }
    if (selected) {
        const auto box=sprite->getBoundingBox();
        auto guides=DrawNode::create();
        node->addChild(guides,3);
        for (int dx:{-1,1}) for (int dy:{-1,1}) {
            const Vec2 c(dx<0?box.getMinX()-2:box.getMaxX()+2,dy<0?box.getMinY()-2:box.getMaxY()+2);
            for (auto v:{Vec2(-dx*10,0),Vec2(0,-dy*10)}) {
                guides->drawSegment(c,c+v,2.4f,Color4F(.05f,.29f,.30f,1));
                guides->drawSegment(c,c+v,1.15f,Color4F(.94f,1,.92f,1));
            }
        }
    }
    return node;
}
}
