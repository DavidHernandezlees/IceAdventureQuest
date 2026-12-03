#include "InteriorRoom.h"
#include "InteriorView.h"
#include "Interface.h"
#include "RewardStore.h"
#include <algorithm>
#include <cmath>

USING_NS_CC;
namespace {
using gameUI::tr;
const char *themes[]={"roomChalet","roomAurora","roomSakura","roomCoast","roomManor"};
const char *groups[]={"roomLiving","roomBedroom","roomAccent","roomDetails"};
const int catalog[4][4] = {
    {ice::Chair,ice::Sofa,ice::Table,ice::Stool},
    {ice::Bed,ice::Wardrobe,ice::Dresser,ice::Desk},
    {ice::Fire,ice::Books,ice::Rug,ice::Plant},
    {ice::Lamp,ice::Art,ice::Clock,ice::Mirror}
};
constexpr float floorY=460;
const char *roomNames[]={"roomLounge","roomBedroom","roomDining","roomStudy"};
const char *styleKeys[] = {"roomPine","roomGlacier","roomEmber"};
const Color4F navy(.055f,.19f,.28f,1), teal(.03f,.43f,.45f,1);
const Color4F paper(.97f,.97f,.93f,1), seafoam(.82f,.92f,.89f,1), white(1,1,1,1);
const Color3B ink(22,61,72), muted(65,99,105);
Label *caption(Node *parent, const std::string &s,float size,float x,float y,float maxWidth,
               Color3B color = Color3B::WHITE) {
    auto text = gameUI::label(parent,s,size,x,y,color);
    text->setScale(std::min(1.f,maxWidth/std::max(1.f,text->getContentSize().width)));
    return text;
}
ui::Layout *hit(const Size &size,const std::function<void()> &action) {
    auto area = ui::Layout::create();
    area->setContentSize(size);
    area->setTouchEnabled(true);
    area->addClickEventListener([action](Ref *) { action(); });
    return area;
}
void ellipse(Node *parent,float x,float y,float rx,float ry,Color4F color) {
    auto dot = DrawNode::create();
    dot->drawSolidCircle(Vec2(x,y),1,0,56,rx,ry,color);
    parent->addChild(dot);
}
void coin(Node *parent,float x,float y,float r) {
    ellipse(parent,x,y-1,r,r,Color4F(.78f,.44f,.09f,1));
    ellipse(parent,x,y+1,r-1,r-1,Color4F(1,.81f,.28f,1));
    ellipse(parent,x,y+1,r*.72f,r*.72f,Color4F(.91f,.58f,.09f,1));
    auto star = DrawNode::create();
    Vec2 pts[]={{x,y+r*.59f},{x+r*.34f,y+1},{x,y-r*.47f},{x-r*.34f,y+1}};
    star->drawSolidPoly(pts,4,Color4F(1,.9f,.47f,1));parent->addChild(star);
}
}

ui::Widget *InteriorRoom::mapButton(const std::function<void()> &open) {
    auto item=hit({126,126},open);
    item->setAnchorPoint({.5f,.5f});
    ellipse(item,63,64,53,53,Color4F(.08f,.30f,.42f,1));
    ellipse(item,63,67,53,53,Color4F(1,.78f,.27f,1));
    ellipse(item,63,68,48,48,Color4F(.11f,.55f,.62f,1));
    ellipse(item,62,73,42,39,Color4F(.45f,.83f,.84f,1));
    interior::thumbnail(item,0,0,{22,34,82,76});
    auto text=caption(item,tr("roomMap"),30,63,26,118);
    text->enableOutline(Color4B(73,44,31,255),3);
    return item;
}

namespace {
void card(Node *node,Rect box,bool active) {
    gameUI::panel(node,box.origin.x,box.origin.y,box.size.width,box.size.height,
                  active?teal:seafoam,18);
    gameUI::panel(node,box.origin.x+4,box.origin.y+4,box.size.width-8,box.size.height-8,white,15);
}
}

const ice::RoomDesign &InteriorRoom::saved() const { return market::wallet().room(roomId); }
void InteriorRoom::switchView() {
    overview=!overview;
    home();
}
InteriorRoom *InteriorRoom::create(int level,const std::function<void()> &back) {
    auto room=new (std::nothrow) InteriorRoom;
    if (!room || !room->init()) { CC_SAFE_DELETE(room); return nullptr; }
    room->autorelease();
    room->mapLevel=level;
    room->back=back;
    room->setContentSize({720,1280});
    room->home();
    room->listen();
    return room;
}
void InteriorRoom::home() {
    draft=saved();
    selected=-1;
    page=Catalog;
    render();
}
bool InteriorRoom::goBack() {
    if (finger!=-1) {
        end(start,true);
        finger=-1;
        return true;
    }
    if (page==Catalog && overview) { switchView(); return true; }
    if (page==Catalog) return false;
    home();
    return true;
}
bool InteriorRoom::save(int approvedCoins) {
    if (draft==saved()) return true;
    const auto previous=saved();
    if (!market::change([&](ice::Rewards &r){return r.applyRoom(draft,mapLevel,approvedCoins,roomId);})) {
        notice=tr("roomSaveError");
        return false;
    }
    auto &history=histories[roomId];
    if (history.size()==16) history.erase(history.begin());
    history.push_back(previous);
    return true;
}
void InteriorRoom::undo() {
    if (!(draft==saved())) { home(); return; }
    auto &history=histories[roomId];
    if (history.empty()) return;
    if (market::change([&](ice::Rewards &r){return r.applyRoom(history.back(),mapLevel,0,roomId);}))
        history.pop_back();
    else notice=tr("roomSaveError");
    home();
}
bool InteriorRoom::pendingStyle() const {
    return selected>=int(saved().pieces.size()) ||
           draft.pieces[selected].style!=saved().pieces[selected].style;
}
void InteriorRoom::select(int index) {
    if (page!=Editor || selected!=index) draft=saved();
    page=Editor;
    selected=index;
    render();
}
bool InteriorRoom::add(ice::PlacedItem p,bool findSpace) {
    if (saved().pieces.size()>=ice::roomCapacity) {
        notice=tr("roomFull"); home(); return false;
    }
    draft=saved();
    p.constrain();
    selected=int(draft.pieces.size());
    draft.pieces.push_back(p);
    if (findSpace && !ice::canPlace(draft,selected)) {
        auto &piece=draft.pieces.back();
        bool fits=false;
        for (int row=0;row<11 && !fits;++row) for (int col=0;col<11 && !fits;++col) {
            ice::setRoomPosition(piece,{(col-5)*.52f,(row-5)*.52f,0},false);
            fits=ice::canPlace(draft,selected);
        }
        if (!fits) { notice=tr("roomBlocked"); home();return false; }
    }
    page=Editor;
    render();
    return true;
}
void InteriorRoom::adjust(int delta) {
    auto &p=draft.pieces[selected];
    const auto before=p;
    auto position=ice::roomPosition(p);
    if (delta) p.scale+=delta;
    else p.flipped=!p.flipped;
    p.constrain();
    bool left=before.x<360;
    if (!delta && p.onWall()) {
        left=!left;
        std::swap(position.x,position.y);
        position.x=-position.x;position.y=-position.y;
    }
    ice::setRoomPosition(p,position,left);
    if (!ice::canPlace(draft,selected)) { p=before;notice=tr("roomBlocked"); }
    else if (!pendingStyle() && !save()) draft=saved();
    render();
}
void InteriorRoom::previewRoom(int theme,bool furnished) {
    preset=furnished;
    page=Rooms;
    selected=-1;
    draft=preset?ice::furnished(theme):saved();
    draft.theme=theme;
    if (preset) for (auto &p:draft.pieces) p.style=collection;
    render();
}
void InteriorRoom::button(Rect box,const std::string &text,bool active,std::function<void()> action) {
    gameUI::panel(this,box.origin.x,box.origin.y,box.size.width,box.size.height,
                  active?teal:seafoam,21);
    caption(this,text,27,box.getMidX(),box.getMidY(),box.size.width-16,
            active?Color3B::WHITE:action?ink:muted);
    if (action) targets.push_back({box,action,-1});
}
void InteriorRoom::drawPiece(int i) {
    pieces.push_back(interior::piece(scene,draft.pieces[i],overview,roomId,i==selected));
}
void InteriorRoom::render() {
    pieces.clear(); targets.clear(); removeAllChildren();
    scene=Node::create(); scene->setPositionY(floorY); addChild(scene);
    auto ground=LayerGradient::create(Color4B(217,229,224,255),Color4B(173,195,194,255),Vec2(0,-1));
    ground->setContentSize({720,720}); scene->addChild(ground,-2);
    if (overview) {
        for (int id=0;id<4;++id) {
            const auto &design=id==roomId?draft:market::wallet().room(id);
            interior::floorPlan(scene,id,design.theme);
            if (id!=roomId) for (const auto &p:design.pieces) interior::piece(scene,p,true,id,false);
        }
    } else {
        ellipse(scene,360,182,265,68,Color4F(.20f,.30f,.29f,.09f));
        interior::shell(scene,draft.theme,{0,0,720,720});
    }
    for (int i=0;i<int(draft.pieces.size());++i) drawPiece(i);
    if (overview) {
        auto labels=Node::create();scene->addChild(labels,4000);
        for (int i=0;i<4;++i) {
            auto rect=interior::planRoom(i);
            float x=rect.getMidX(),y=rect.getMinY()+18;
            gameUI::panel(labels,x-72,y-14,144,28,i==roomId?teal:navy,12);
            caption(labels,tr(roomNames[i]),20,x,y,134);
        }
    }
    gameUI::panel(this,0,1180,720,100,navy,0);
    button({14,1194,70,70},"",true,back);
    auto arrow=DrawNode::create();
    arrow->drawSegment({55,1242},{42,1229},4,white);
    arrow->drawSegment({42,1229},{55,1216},4,white);
    addChild(arrow);
    caption(this,tr(overview?"roomPlan":roomNames[roomId]),33,247,1242,298);
    caption(this,tr(overview?roomNames[roomId]:themes[draft.theme]),23,247,1203,298,Color3B(165,215,212));
    if (!histories[roomId].empty() || !(draft==saved()))
        button({408,1197,112,63},tr("roomUndo"),true,[this]{undo();});
    gameUI::panel(this,534,1204,169,53,Color4F(.03f,.13f,.2f,1),25);
    coin(this,560,1230,17);
    caption(this,std::to_string(market::wallet().gold),27,635,1230,106,Color3B(255,220,110));
    gameUI::panel(this,0,0,720,floorY,paper,0);
    gameUI::panel(this,0,floorY-5,720,5,Color4F(.88f,.65f,.31f,1),0);
    if (page==Catalog || (page==Editor && draft==saved()))
        button({474,1127,226,46},tr(overview?"roomCutaway":"roomPlan"),true,[this]{switchView();});
    if (page==Catalog) showCatalog();
    else if (page==Editor) showEditor();
    else showRooms();
    if (!notice.empty()) {
        gameUI::panel(this,22,floorY+10,676,64,navy,20);
        caption(this,notice,25,360,floorY+42,644);
        notice.clear();
    }
}
void InteriorRoom::showCatalog() {
    caption(this,tr("roomFurniture"),33,155,405,270,ink);
    caption(this,std::to_string(pieces.size())+" / "+std::to_string(ice::roomCapacity),24,348,405,132,muted);
    button({449,371,252,69},tr("roomSettings"),true,[this]{collection=0;overview=false;previewRoom(draft.theme,false);});
    for (int i=0;i<4;++i) {
        const float x=14+i*175;
        button({x,286,166,69},tr(groups[i]),i==group,[this,i]{group=i;render();});
        const int kind=catalog[group][i];
        const Rect box(x,80,166,189);
        card(this,box,false);
        interior::thumbnail(this,kind,0,{x+10,136,146,119});
        caption(this,tr(ice::furnishings[kind].name),24,x+83,109,153,ink);
        targets.push_back({box,[this,kind]{
            ice::PlacedItem p(kind,360,112);
            if (p.onWall()) {p.x=469;p.y=465;}
            add(p);
        },kind});
    }
    caption(this,tr(overview?"roomPlanHint":"roomDrag"),25,360,41,686,muted);
}
void InteriorRoom::showRooms() {
    button({15,371,142,68},tr("roomCancel"),false,[this]{home();});
    button({173,371,254,68},tr("roomKeep"),!preset,[this]{previewRoom(draft.theme,false);});
    button({438,371,267,68},tr("roomPreset"),preset,[this]{previewRoom(draft.theme,true);});
    for (int i=0;i<ice::themeCount;++i) {
        const float x=14+140*i;
        const Rect box(x,218,131,131);
        card(this,box,i==draft.theme);
        interior::shell(this,i,{x+9,227,113,113});
        targets.push_back({box,[this,i]{previewRoom(i,preset);},-1});
    }
    if (preset) {
        for (int i=0;i<ice::decorStyles;++i) {
            button({17.f+i*232,130,221,67},tr(styleKeys[i]),collection==i,[this,i] {
                collection=i;
                previewRoom(draft.theme,true);
            });
        }
    } else caption(this,tr(themes[draft.theme]),31,360,164,648,ink);
    confirm({66,22,588,86},tr(preset?"roomReplace":"roomApply"));
}
void InteriorRoom::showEditor() {
    const auto &p=draft.pieces[selected];
    const auto &wallet=market::wallet();
    bool fresh=selected>=int(saved().pieces.size());
    bool pending=!(draft==saved());
    caption(this,tr(ice::furnishings[p.kind].name),31,360,413,364,ink);
    button({15,380,155,63},tr(pending?"roomCancel":"roomCatalog"),false,[this]{home();});
    if (!pending && pieces.size()>1)
        button({550,380,155,63},tr("roomNext"),false,[this]{select((selected+1)%pieces.size());});
    button({15,298,76,66},"−",false,[this]{adjust(-10);});
    caption(this,std::to_string(p.scale)+"%",24,138,330,86,ink);
    button({186,298,76,66},"+",false,[this]{adjust(10);});
    button({273,298,130,66},tr("roomFlip"),p.flipped,[this]{adjust(0);});
    if (!pending) {
        button({416,298,132,66},tr("roomCopy"),false,[this] {
            auto copy=draft.pieces[selected];
            copy.x+=copy.x>360?-78:78;
            copy.y-=30;
            add(copy);
        });
        button({562,298,143,66},tr("roomStore"),false,[this]{
            draft.pieces.erase(draft.pieces.begin()+selected);
            save();home();
        });
    } else caption(this,tr("roomPreview"),25,554,329,285,muted);
    for (int i=0;i<ice::decorStyles;++i) {
        const float x=17+232*i;
        const Rect box(x,105,221,177);
        card(this,box,p.style==i);
        interior::thumbnail(this,p.kind,i,{x+10,172,201,100});
        caption(this,tr(styleKeys[i]),24,x+110,150,198,ink);
        std::string status;
        if (!fresh && saved().pieces[selected].style==i) status=tr("roomInUse");
        else if (wallet.ownsDecor(p.kind,i)) status=tr("owned");
        else if (mapLevel<ice::decorUnlocks[i]) status=tr("level")+" "+std::to_string(ice::decorUnlocks[i]);
        else status=std::to_string(ice::decorPrice(p.kind,i))+" "+tr("coins");
        caption(this,status,20,x+110,124,198,muted);
        targets.push_back({box,[this,i]{draft.pieces[selected].style=i;render();},-1});
    }
    confirm({85,14,550,76},tr(fresh?"roomPlace":"roomUse"));
}

void InteriorRoom::confirm(Rect box,const std::string &label) {
    if (draft==saved()) {
        button(box,tr("roomDone"),true,[this]{home();});
        return;
    }
    if (page==Editor && !ice::canPlace(draft,selected)) {
        button(box,tr("roomBlocked"),false,nullptr);
        return;
    }
    const auto &wallet=market::wallet();
    int price=wallet.roomPrice(draft,mapLevel);
    if (price<0) {
        button(box,tr("unlockAt")+" "+std::to_string(ice::decorUnlocks[2]),false,nullptr);
        return;
    }
    const auto amount="  ·  "+std::to_string(price)+" "+tr("coins");
    if (wallet.gold<price) {
        button(box,tr("lowGold")+amount,false,nullptr);
        return;
    }
    const auto text=price==0 ? label : tr(page==Rooms?"roomBuySet":"roomBuy")+amount;
    button(box,text,true,[this,price] {
        if (save(price) && page==Rooms) home();
        else render();
    });
}

void InteriorRoom::listen() {
    auto touches=EventListenerTouchOneByOne::create();
    touches->setSwallowTouches(true);
    touches->onTouchBegan=[this](Touch *t,Event *) {
        if (finger==-1) {
            finger=t->getID();
            begin(convertToNodeSpace(t->getLocation()));
        }
        return true;
    };
    touches->onTouchMoved=[this](Touch *t,Event *) {
        if (t->getID()==finger) move(convertToNodeSpace(t->getLocation()));
    };
    touches->onTouchEnded=[this](Touch *t,Event *) {
        if (t->getID()!=finger) return;
        finger=-1;
        end(convertToNodeSpace(t->getLocation()),false);
    };
    touches->onTouchCancelled=[this](Touch *t,Event *) {
        if (t->getID()!=finger) return;
        finger=-1;
        end(start,true);
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(touches,this);
}
void InteriorRoom::begin(Vec2 point) {
    start=point;
    pressed=grabbed=touchedRoom=-1;
    dragging=fromCatalog=false;
    for (int i=0;i<int(targets.size());++i) {
        if (targets[i].box.containsPoint(point)) {pressed=i;return;}
    }
    if (page==Rooms || point.y<floorY || point.y>1180) return;
    const Vec2 local=point-Vec2(0,floorY);
    if (overview) {
        touchedRoom=interior::roomAt(local);
        if (touchedRoom<0) return;
        if (touchedRoom!=roomId) {roomId=touchedRoom;home();}
    }
    int best=-1;
    for (int i=0;i<int(pieces.size());++i) {
        auto node=pieces[i];
        auto sprite=node->getChildByName("model");
        if (!sprite) continue;
        auto box=sprite->getBoundingBox();
        const float pad=overview?4:5;
        Rect hit(box.origin.x-pad,box.origin.y-pad,box.size.width+2*pad,box.size.height+2*pad);
        const int z=i==selected?10000:node->getLocalZOrder();
        if (hit.containsPoint(local-node->getPosition()) && z>=best) {
            best=z;grabbed=i;origin=node->getPosition();
        }
    }
}
void InteriorRoom::move(Vec2 point) {
    Vec2 local=point-Vec2(0,floorY);
    if (!dragging) {
        if (point.distance(start)<12) return;
        if (pressed>=0 && targets[pressed].kind>=0 && point.y>=floorY) {
            int dest=overview?interior::roomAt(local):roomId;
            if (dest<0) return;
            const int kind=targets[pressed].kind;
            pressed=-1;roomId=dest;
            if (!add(ice::PlacedItem(kind,360,112),false)) return;
            grabbed=selected;fromCatalog=true;
        } else if (grabbed<0) return;
        else select(grabbed);
        originalPiece=draft.pieces[grabbed];
        dragging=true;
    }
    if (overview && fromCatalog) {
        int dest=interior::roomAt(local);
        if (dest>=0 && dest!=roomId && market::wallet().room(dest).pieces.size()<ice::roomCapacity) {
            auto piece=draft.pieces[grabbed];
            roomId=dest;add(piece,false);grabbed=selected;
        }
    }
    auto &p=draft.pieces[grabbed];
    const auto anchor=fromCatalog?local:origin+(point-start);
    bool wasLeft=p.x<360;
    interior::positionAt(p,anchor,overview,roomId);
    auto &node=pieces[grabbed];
    if (p.onWall() && wasLeft!=(p.x<360)) {
        node->removeFromParent();
        node=interior::piece(scene,p,overview,roomId,true);
    }
    const bool within=overview?interior::roomAt(local)==roomId:
        (p.onWall()?Rect(34,218,652,405).containsPoint(anchor):interior::onFloor(anchor,false,roomId));
    interior::updateDrag(node,p,overview,roomId,within && ice::canPlace(draft,grabbed));
}
void InteriorRoom::end(Vec2 point,bool cancelled) {
    if (!cancelled) move(point);
    if (dragging) {
        const auto local=point-Vec2(0,floorY);
        const auto anchor=fromCatalog?local:origin+(point-start);
        auto &p=draft.pieces[grabbed];
        bool inside=overview?interior::roomAt(local)==roomId:
            (p.onWall()?Rect(34,218,652,405).containsPoint(anchor):interior::onFloor(anchor,false,roomId));
        inside=inside && point.y>=floorY && point.y<1180;
        bool blocked=!ice::canPlace(draft,grabbed);
        if (cancelled || !inside || blocked) {
            if (!cancelled && blocked && inside) notice=tr("roomBlocked");
            if (fromCatalog) { home();return; }
            p=originalPiece;
        } else if (fromCatalog || !pendingStyle()) {
            if (!save()) {home();return;}
            gameUI::effect("Click-Button");
        }
        render();
        return;
    }
    if (cancelled || point.distance(start)>22) return;
    if (pressed>=0 && targets[pressed].box.containsPoint(point)) {
        auto tap=targets[pressed].tap;
        gameUI::effect("Click-Button");tap();
    } else if (overview && touchedRoom>=0) {
        roomId=touchedRoom;overview=false;home();
    } else if (grabbed>=0) select(grabbed);
    else if (page==Editor && point.y>floorY && point.y<1180) home();
}
