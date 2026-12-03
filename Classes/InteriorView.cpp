#include "InteriorView.h"
#include "HouseShell.h"
#include <algorithm>
#include <cmath>
#include <string>

USING_NS_CC;
namespace interior {
namespace {
#include "InteriorSprites.inc"
constexpr float tile=320, tileMetres=3.36f, isoAnchor=tile*(.5f+.60f/tileMetres);
const char *const viewFiles[]={"iso","top","reverse","ne","sw"};
const int *crop(int kind,int style,int imageView) {
    const auto &f=ice::furnishings[kind];
    return f.art<0?f.crop[imageView]:spriteRects[imageView][style][f.art];
}
Sprite *model(int kind,int style,int imageView) {
    const auto &f=ice::furnishings[kind];const auto r=crop(kind,style,imageView);
    if(f.art<0) {
        auto path=std::string("interior/custom/")+f.image+"-"+viewFiles[imageView]+".png";
        auto sprite=Sprite::create(path,Rect(r[0],r[1],r[2],r[3]));
        return sprite;
    }
    const auto path=std::string("interior/iso/")+viewFiles[imageView]+std::to_string(style)+".webp";
    return Sprite::create(path,Rect((f.art%4)*tile+r[0],(f.art/4)*tile+r[1],r[2],r[3]));
}
Color3B finishColor(int kind,int style) {
    if(ice::furnishings[kind].art>=0 || style==0) return Color3B::WHITE;
    return style==1?Color3B(189,245,226):Color3B(251,203,232);
}
Vec2 floorFromScreen(Vec2 point,View view,int id) {
    if(view==View::Plan) {
        auto frame=planRoom(id);auto k=planScale()*(ice::roomSpecs[id].north?-1:1);
        return {(point.x-frame.getMidX())/k,(point.y-frame.getMidY())/k};
    }
    auto p=lens(view).floor(point.x,point.y,ice::roomSpecs[id]);
    return {p.x,p.y};
}
int depth(const ice::PlacedItem &p,int id,View view) {
    if (ice::furnishings[p.kind].placement=='r') return 4;
    if (p.onWall()) return 6;
    auto q=ice::roomPosition(p,id);
    return 2000+int(std::round(110*(lens(view).rightY*q.x-lens(view).rightX*q.y)));
}
}
int roomAt(Vec2 q) {
    for(int i=0;i<ice::houseRoomCount;++i) if(onFloor(q,View::Plan,i)) return i;
    return -1;
}
bool onWall(Vec2 point,View view,int id) {
    ice::Wall side;const auto &r=ice::roomSpecs[id];
    const auto p=lens(view).wall(point.x,point.y,r,side);
    if (p.z<0 || p.z>2.85f) return false;
    if (side==ice::East || side==ice::West) return p.y>=-r.depth/2+r.bay && p.y<=r.depth/2;
    const float limit=r.width/2-(side==ice::South?r.bay:0);
    return std::abs(p.x)<=limit;
}
bool onFloor(Vec2 point,View view,int id) {
    auto q=floorFromScreen(point,view,id);auto &r=ice::roomSpecs[id];
    return std::abs(q.y)<=r.depth/2 && std::abs(q.x)<=r.width/2-std::max(0.f,r.bay-q.y-r.depth/2);
}
Vec2 position(const ice::PlacedItem &p,View view,int id) {
    auto q=ice::roomPosition(p,id);
    return view==View::Plan?planPoint(q.x,q.y,id):project(q.x,q.y,q.z,id,view);
}
void positionAt(ice::PlacedItem &p,Vec2 point,View view,int id) {
    auto q=ice::roomPosition(p,id); const auto &r=ice::roomSpecs[id];
    ice::Wall side=ice::North;
    if (view==View::Plan || !p.onWall()) {
        auto xy=floorFromScreen(point,view,id);q.x=xy.x;q.y=xy.y;
        float distances[]={r.depth/2-q.y,r.width/2-q.x,r.depth/2+q.y,r.width/2+q.x};
        side=static_cast<ice::Wall>(std::min_element(distances,distances+4)-distances);
    } else {
        q=lens(view).wall(point.x,point.y,r,side);
    }
    if (p.onWall()) ice::mount(p,q,side,id);
    else ice::setRoomPosition(p,q,false,id);
}
void thumbnail(Node *parent,int kind,int style,Rect box) {
    auto sprite=model(kind,style,0);
    if (!sprite) return;
    sprite->setColor(finishColor(kind,style));
    auto size=sprite->getContentSize();
    sprite->setScale(std::min(box.size.width/size.width,box.size.height/size.height));
    sprite->setPosition(box.getMidX(),box.getMidY());
    parent->addChild(sprite);
}
void updateDrag(Node *node,const ice::PlacedItem &p,View view,int id,bool available) {
    node->setPosition(position(p,view,id));
    node->setLocalZOrder(depth(p,id,view));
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
    for (auto &v:vertices) {
        if (view==View::Plan) v*=planScale();
        else v=project(v.x,v.y,0,id,view)-Vec2(360,295);
    }
    Color4F color=available?Color4F(.17f,.66f,.55f,.22f):Color4F(.84f,.28f,.20f,.36f);
    guide->drawSolidPoly(vertices,4,color);
    color.a=.95f;
    guide->drawPoly(vertices,4,true,color);
}
Node *piece(Node *parent,const ice::PlacedItem &p,View view,int id,bool selected) {
    auto node=Node::create();
    parent->addChild(node,depth(p,id,view));
    node->setPosition(position(p,view,id));
    const bool overhead=view==View::Plan;
    if (!overhead && p.onWall() && (view==View::Opposite)!=ice::oppositeWall(ice::wallSide(p))) return node;
    auto facing=pose(p);
    int imageView=facing.image(view);
    const auto &asset=ice::furnishings[p.kind];
    if (asset.art<0 && imageView>=3 && !asset.crop[imageView][2]) {
        // Legacy three-image custom catalogs can be upgraded in the desktop editor.
        imageView=imageView==3?0:2;
        facing.mirrored=!facing.mirrored;
    }
    auto sprite=model(p.kind,p.style,imageView);
    if (!sprite) return node;
    if(overhead && ice::roomSpecs[id].north) node->setRotation(180);
    sprite->setColor(finishColor(p.kind,p.style));
    const auto r=crop(p.kind,p.style,imageView);
    const auto camera=lens(view);
    const float unit=camera.scale(ice::roomSpecs[id]);
    const float scale=(overhead?planScale():unit)*tileMetres/tile*p.scale/100.f;
    Vec2 center((r[0]+r[2]*.5f-tile*.5f)*scale,((overhead?tile*.5f:isoAnchor)-r[1]-r[3]*.5f)*scale);
    sprite->setFlippedX(facing.mirrored);
    if (overhead) {
        if (facing.mirrored) center={-center.y,-center.x};
        for (int i=0;i<facing.turns;++i) center={center.y,-center.x};
        sprite->setRotation(90.f*(facing.turns-int(facing.mirrored)));
    } else if (facing.mirrored) center.x=-center.x;
    sprite->setName("model"); sprite->setPosition(center);sprite->setScale(scale);
    node->addChild(sprite,2);
    auto f=ice::footprint(p);
    if (ice::furnishings[p.kind].placement!='r' && !p.onWall()) {
        auto shadow=DrawNode::create();
        node->addChild(shadow);
        const float rx=overhead?planScale()*.5f*f.width:unit*(std::abs(camera.rightX)*f.width+std::abs(camera.rightY)*f.depth)*.42f;
        const float ry=overhead?planScale()*.5f*f.depth:unit*camera.tilt*(std::abs(camera.rightY)*f.width+std::abs(camera.rightX)*f.depth)*.38f;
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
