#include "InteriorView.h"
#include <algorithm>
#include <cmath>
#include <string>

USING_NS_CC;
namespace interior {
namespace {
#include "InteriorSprites.inc"
constexpr float unit=720.f/9.7f, across=.70710678f, rise=.40824829f, vertical=.81649658f;
constexpr float tile=320, tileMetres=3.36f, isoAnchor=tile*(.5f+.60f/tileMetres);
const Color4F trim(.88f,.83f,.73f,1), wall(.26f,.32f,.31f,1);
Sprite *model(int kind,int style,bool top) {
    const auto &r=spriteRects[top?1:0][style][kind];
    const auto path=std::string("interior/iso/")+(top?"top":"iso")+std::to_string(style)+".webp";
    return Sprite::create(path,Rect((kind%4)*tile+r[0],(kind/4)*tile+r[1],r[2],r[3]));
}
Vec2 floorFromScreen(Vec2 q) {
    float a=(q.x-360)/(unit*across), b=(q.y-295)/(unit*rise);
    return {(a-b)/2,(a+b)/2};
}
int depth(const ice::PlacedItem &p) {
    if (p.kind==ice::Rug) return 4;
    if (p.onWall()) return 6;
    auto q=ice::roomPosition(p);
    return 2000+int(std::round(80*(q.x-q.y)));
}
}
Rect planRoom(int id) { return {48.f+312*(id%2),38.f+(id<2?312:0),312,312}; }
int roomAt(Vec2 q) {
    for(int i=0;i<4;++i) if(planRoom(i).containsPoint(q)) return i;
    return -1;
}
bool onFloor(Vec2 point,bool overhead,int room) {
    if (overhead) return planRoom(room).containsPoint(point);
    auto q=floorFromScreen(point);
    return std::abs(q.x)<=3.10f && std::abs(q.y)<=3.10f;
}
Vec2 position(const ice::PlacedItem &p,bool overhead,int id) {
    auto q=ice::roomPosition(p);
    if (overhead) {
        auto frame=planRoom(id);
        return {frame.getMidX()+52*q.x,frame.getMidY()+52*q.y};
    }
    return {360+unit*across*(q.x+q.y),295+unit*(rise*(q.y-q.x)+vertical*q.z)};
}
void positionAt(ice::PlacedItem &p,Vec2 point,bool overhead,int id) {
    auto q=ice::roomPosition(p);
    bool left=false;
    if (overhead) {
        auto frame=planRoom(id);
        q.x=(point.x-frame.getMidX())/52; q.y=(point.y-frame.getMidY())/52;
        left=q.x+3<3-q.y;
    } else if (p.onWall()) {
        left=point.x<360;
        float sum=(point.x-360)/(unit*across);
        q.x=left?-2.84f:sum-2.84f; q.y=left?sum+2.84f:2.84f;
        q.z=((point.y-295)/unit-rise*(q.y-q.x))/vertical;
    } else {
        auto xy=floorFromScreen(point); q.x=xy.x; q.y=xy.y;
    }
    ice::setRoomPosition(p,q,left);
}
void thumbnail(Node *parent,int kind,int style,Rect box) {
    auto sprite=model(kind,style,false);
    if (!sprite) return;
    auto size=sprite->getContentSize();
    sprite->setScale(std::min(box.size.width/size.width,box.size.height/size.height));
    sprite->setPosition(box.getMidX(),box.getMidY());
    parent->addChild(sprite);
}
void shell(Node *parent,int theme,Rect frame) {
    auto sprite=Sprite::create("interior/iso/shell"+std::to_string(theme)+".webp");
    if (!sprite) return;
    sprite->setAnchorPoint(Vec2::ZERO); sprite->setPosition(frame.origin);
    sprite->setScaleX(frame.size.width/sprite->getContentSize().width);
    sprite->setScaleY(frame.size.height/sprite->getContentSize().height);
    parent->addChild(sprite);
}
void floorPlan(Node *parent,int id,int theme) {
    auto frame=planRoom(id);
    const float x=frame.getMinX(),y=frame.getMinY(),s=frame.size.width;
    auto d=DrawNode::create(); parent->addChild(d);
    const Color4F boards[]={{.71f,.57f,.43f,1},{.65f,.60f,.54f,1},{.74f,.59f,.45f,1},
                            {.75f,.65f,.50f,1},{.59f,.47f,.35f,1}};
    auto base=boards[theme];
    d->drawSolidRect({x,y},{x+s,y+s},Color4F(base.r*.82f,base.g*.82f,base.b*.82f,1));
    for(int row=0;row<16;++row) {
        float start=0;
        for(int col=0;start<s;++col) {
            float stop=std::min(s,start+(col?103.f:48.f+25*(row%3)));
            float shade=.96f+.014f*((row*11+col*7)%7);
            d->drawSolidRect({x+start+.45f,y+row*s/16+.5f},{x+stop-.45f,y+(row+1)*s/16-.5f},
                             Color4F(base.r*shade,base.g*shade,base.b*shade,1));
            start=stop;
        }
    }
    Vec2 corners[]={{x,y},{x+s,y},{x+s,y+s},{x,y+s}};
    for(int j=0;j<4;++j) {
        auto a=corners[j],b=corners[(j+1)%4];
        d->drawSegment(a,b,4.2f,wall);
        d->drawSegment(a,b,1.9f,trim);
    }
    // Glazed openings on exterior walls. Interior openings share a single hinge symbol.
    float sill=y+s/2;
    d->drawSegment({x,sill-89},{x,sill+35},3.2f,Color4F(.65f,.86f,.89f,1));
    d->drawSegment({x-3,sill-27},{x+3,sill-27},1,wall);
    auto door=[&](Vec2 hinge,Vec2 closed,Vec2 open) {
        d->drawSegment(hinge,hinge+closed,4.6f,base);
        Vec2 prev=hinge+closed;
        for(int i=1;i<=14;++i) {
            float a=i*1.5707963f/14;
            auto next=hinge+closed*std::cos(a)+open*std::sin(a);
            d->drawSegment(prev,next,.65f,wall);prev=next;
        }
        d->drawSegment(hinge,hinge+open,1.2f,wall);
    };
    door({x+208,y+s},{51,0},{0,-51});
}
void updateDrag(Node *node,const ice::PlacedItem &p,bool overhead,int id,bool available) {
    node->setPosition(position(p,overhead,id));
    node->setLocalZOrder(depth(p));
    auto model=node->getChildByName("model");
    if (!model) return;
    model->setColor(available?Color3B::WHITE:Color3B(255,169,148));
    if (p.onWall()) return;
    auto guide=static_cast<DrawNode *>(node->getChildByName("footprint"));
    if (!guide) {
        guide=DrawNode::create();guide->setName("footprint");node->addChild(guide,1);
    }
    guide->clear();
    const auto f=ice::footprint(p);
    const float x=f.width/2+.035f,y=f.depth/2+.035f;
    Vec2 vertices[]={{-x,-y},{x,-y},{x,y},{-x,y}};
    for (auto &v:vertices) {
        if (overhead) v*=52;
        else v={unit*across*(v.x+v.y),unit*rise*(v.y-v.x)};
    }
    Color4F color=available?Color4F(.17f,.66f,.55f,.22f):Color4F(.84f,.28f,.20f,.36f);
    guide->drawSolidPoly(vertices,4,color);
    color.a=.95f;
    guide->drawPoly(vertices,4,true,color);
}
Node *piece(Node *parent,const ice::PlacedItem &p,bool overhead,int id,bool selected) {
    auto node=Node::create();
    parent->addChild(node,depth(p));
    node->setPosition(position(p,overhead,id));
    auto sprite=model(p.kind,p.style,overhead);
    if (!sprite) return node;
    const auto &r=spriteRects[overhead?1:0][p.style][p.kind];
    const float scale=(overhead?52:unit)*tileMetres/tile*p.scale/100.f;
    bool turn=p.onWall()?p.x<360:p.flipped;
    Vec2 center((r[0]+r[2]*.5f-tile*.5f)*scale,((overhead?tile*.5f:isoAnchor)-r[1]-r[3]*.5f)*scale);
    if (turn) {
        if (overhead) {
            // Mirroring across the isometric centreline swaps x and -y in world space.
            std::swap(center.x,center.y); center=-center;
            sprite->setFlippedX(true);sprite->setRotation(-90);
        } else { center.x=-center.x; sprite->setFlippedX(true); }
    }
    sprite->setName("model"); sprite->setPosition(center);sprite->setScale(scale);
    node->addChild(sprite,2);
    auto f=ice::footprint(p);
    if (p.kind!=ice::Rug && !p.onWall()) {
        auto shadow=DrawNode::create();
        node->addChild(shadow);
        const float rx=overhead?26*f.width:unit*across*(f.width+f.depth)*.42f;
        const float ry=overhead?26*f.depth:unit*rise*(f.width+f.depth)*.38f;
        for (float factor:{1.f,.83f,.65f})
            shadow->drawSolidCircle({-1,1},1,0,32,rx*factor,ry*factor,Color4F(.13f,.09f,.06f,.13f));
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
