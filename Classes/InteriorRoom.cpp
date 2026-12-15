#include "InteriorRoom.h"
#include "InteriorView.h"
#include "HouseShell.h"
#include "Interface.h"
#include "editor-support/spine/SkeletonAnimation.h"
#include "RewardStore.h"
#include <algorithm>
#include <cmath>

USING_NS_CC;
namespace {
using gameUI::tr;
const char *themes[]={"roomChalet","roomAurora","roomSakura","roomCoast","roomManor"};
constexpr int shelfSize=8;
constexpr int shelfCount=(ice::decorSlots+shelfSize-1)/shelfSize;
constexpr float floorY=460;
const char *styleKeys[] = {"roomPine","roomGlacier","roomEmber"};
const Color4F navy(.124f,.195f,.176f,1), teal(.197f,.355f,.30f,1);
const Color4F paper(.965f,.949f,.910f,1), seafoam(.856f,.87f,.812f,1), white(1,.995f,.976f,1);
const Color3B ink(41,57,51), muted(70,86,75);
std::string clearLabel(int id) {
    return tr("roomClear")+" "+std::to_string(ice::roomSpecs[id].clearLevel);
}
void padlock(Node *layer,float x,float y) {
    auto lock=DrawNode::create();
    lock->setPosition(x,y);
    const Color4F brass(.99f,.82f,.52f,1);
    lock->drawCircle({0,4},8,0,24,false,brass);
    lock->drawCircle({0,4},7,0,24,false,brass);
    lock->drawSolidRect({-12,-12},{12,4},brass);
    lock->drawDot({0,-3},2.4f,navy);
    lock->drawSegment({0,-3},{0,-8},1.3f,navy);
    layer->addChild(lock);
}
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
    interior::thumbnail(item,ice::PenguinPlush,0,{22,34,82,76});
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
    if (gesture) {finger=second=-1;gesture=false;return true;}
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
    if (!overview && draft.pieces[index].onWall()) opposite[roomId]=ice::oppositeWall(ice::wallSide(draft.pieces[index]));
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
    if (findSpace && !ice::canPlace(draft,selected,roomId)) {
        auto &piece=draft.pieces.back();
        bool fits=false;
        for (int row=0;row<11 && !fits;++row) for (int col=0;col<11 && !fits;++col) {
            const auto &r=ice::roomSpecs[roomId];
            bool left=piece.onWall() && row<5;
            ice::setRoomPosition(piece,{(col-5)*r.width/10,(row-5)*r.depth/10,1.f+(col%4)*.25f},left,roomId);
            fits=ice::canPlace(draft,selected,roomId);
        }
        if (!fits) { notice=tr("roomBlocked"); home();return false; }
    }
    if (!overview && p.onWall()) opposite[roomId]=ice::oppositeWall(ice::wallSide(draft.pieces.back()));
    page=Editor;
    render();
    return true;
}
void InteriorRoom::adjust(int delta) {
    auto &p=draft.pieces[selected];
    const auto before=p;
    auto position=ice::roomPosition(p,roomId);
    if (delta) p.scale+=delta;
    else p.flipped=!p.flipped;
    p.constrain();
    if (p.onWall()) ice::mount(p,position,ice::wallSide(before),roomId);
    else ice::setRoomPosition(p,position,false,roomId);
    if (!ice::canPlace(draft,selected,roomId)) { p=before;notice=tr("roomBlocked"); }
    else if (!pendingStyle() && !save()) draft=saved();
    render();
}
void InteriorRoom::rotateSelected() {
    auto &p=draft.pieces[selected];
    ice::rotateItem(p,roomId);
    if (p.onWall() && !overview) opposite[roomId]=ice::oppositeWall(ice::wallSide(p));
    if (!ice::canPlace(draft,selected,roomId)) notice=tr("roomBlocked");
    else if (!pendingStyle() && !save()) draft=saved();
    render();
}
void InteriorRoom::previewRoom(int theme,bool furnished) {
    preset=furnished;
    page=Rooms;
    selected=-1;
    draft=preset?ice::furnished(theme,roomId):saved();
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
    pieces.push_back(interior::piece(overview?planLayers[roomId]:scene,draft.pieces[i],view(),roomId,i==selected));
}
void InteriorRoom::showResident() {
    if(!resident) {
        const auto &wallet=market::wallet();
        auto actor=gameUI::makePenguin(wallet.pet);
        gameUI::setPenguinHat(actor,wallet.hats[wallet.pet]);
        actor->setAnimation(0,"idle1",true);
        actor->update(0);
        auto box=actor->getBoundingBox();
        const float scale=1.52f/std::max(1.f,box.size.height);
        actor->setScale(scale);
        actor->setPosition(-box.getMidX()*scale,-box.getMinY()*scale);
        resident=Node::create();
        ellipse(resident.get(),0,.015f,.42f,.13f,Color4F(.12f,.20f,.24f,.19f));
        resident->addChild(actor,1);
    }
    const auto &room=ice::roomSpecs[roomId];
    // Use the same door and furniture clearance rules as the penguin-sized plush.
    // The resident is scenery and never uses a furniture slot in the player's save.
    auto occupied=draft;
    int index=int(occupied.pieces.size());
    occupied.pieces.emplace_back(ice::PenguinPlush,360,112);
    auto &probe=occupied.pieces.back();
    const float unit=interior::lens(view()).scale(room);
    float best=1e20f;
    ice::RoomPoint at{0,-room.depth/2-.70f,0}; // Wait outside if the room is packed.
    for(int row=0;row<7;++row) for(int col=0;col<7;++col) {
        ice::setRoomPosition(probe,{(col-3)*room.width/8,(row-3)*room.depth/8,0},false,roomId);
        if(!ice::canPlace(occupied,index,roomId)) continue;
        auto q=ice::roomPosition(probe,roomId);
        float dx=q.x-room.width*.16f,dy=q.y+room.depth*.22f;
        float distance=dx*dx+dy*dy;
        // Even a clear floor tile can be hidden behind tall furniture in this view.
        const auto foot=interior::project(q.x,q.y,0,roomId,view());
        const Rect body(foot.x-.33f*unit,foot.y+.23f*unit,.66f*unit,1.14f*unit);
        const int depth=interior::floorDepth(q,view());
        for(auto item:pieces) {
            if(item->getLocalZOrder()<=depth) continue;
            auto model=item->getChildByName("model");
            if(!model) continue;
            auto bounds=model->getBoundingBox();
            bounds.origin+=item->getPosition();
            if(bounds.intersectsRect(body)) distance+=100.f;
        }
        if(distance<best) {best=distance;at=q;}
    }
    resident->setScale(unit);
    resident->setPosition(interior::project(at.x,at.y,0,roomId,view()));
    scene->addChild(resident.get(),interior::floorDepth(at,view()));
}
Vec2 InteriorRoom::scenePoint(Vec2 p) const {
    const auto &c=cameras[cameraIndex()];
    return {(p.x-c.x)/c.zoom,(p.y-floorY-c.y)/c.zoom};
}
void InteriorRoom::cameraMove(Vec2 from,Vec2 to,float zoom) {
    camera().focus(from.x,from.y-floorY,to.x,to.y-floorY,zoom);
    updateCamera();
}
void InteriorRoom::updateCamera() {
    const auto &c=camera();
    scene->setPosition(c.x,c.y);scene->setScale(c.zoom);
    if (zoomLabel) zoomLabel->setString(std::to_string(int(std::lround(c.zoom*100)))+"%");
}
void InteriorRoom::render() {
    if(resident) resident->removeFromParentAndCleanup(false);
    for (auto &items:planPieces) items.clear();
    pieces.clear(); targets.clear(); zoomLabel=nullptr;scene=nullptr;removeAllChildren();
    if (page==Inventory) {showInventory();return;}
    auto viewport=ui::Layout::create();
    viewport->setContentSize({720,720});viewport->setPosition({0,floorY});
    viewport->setClippingType(ui::Layout::ClippingType::SCISSOR);viewport->setClippingEnabled(true);
    addChild(viewport);
    interior::backdrop(viewport,overview);
    scene=Node::create();viewport->addChild(scene);updateCamera();
    interior::garden(scene,overview);
    int openRooms=0;
    for(int i=0;i<ice::houseRoomCount;++i) if(ice::roomUnlocked(i,mapLevel)) ++openRooms;
    const auto progress=std::to_string(openRooms)+" / "+std::to_string(ice::houseRoomCount);
    if (overview) {
        for (int id=0;id<ice::houseRoomCount;++id) {
            const auto &design=id==roomId?draft:market::wallet().room(id);
            auto layer=Node::create();
            planLayers[id]=layer;
            scene->addChild(layer,id==roomId?ice::houseRoomCount+1:id+1);
            interior::floorPlan(layer,id,design.theme);
            if (id!=roomId && ice::roomUnlocked(id,mapLevel)) for (const auto &p:design.pieces)
                planPieces[id].push_back(interior::piece(layer,p,interior::View::Plan,id,false));
        }
    } else {
        interior::shell(scene,draft.theme,{0,0,720,720},roomId,view());
    }
    for (int i=0;i<int(draft.pieces.size());++i) drawPiece(i);
    if (!overview) showResident();
    if (overview) {
        for (int i=0;i<ice::houseRoomCount;++i) {
            auto labels=Node::create();planLayers[i]->addChild(labels,4000);
            auto rect=interior::planRoom(i);
            float x=rect.getMidX(),y=rect.getMidY();
            if (!ice::roomUnlocked(i,mapLevel)) {
                auto shade=DrawNode::create();
                shade->drawSolidRect(rect.origin+Vec2(3,3),{rect.getMaxX()-3,rect.getMaxY()-3},
                                     Color4F(.105f,.16f,.15f,.83f));
                labels->addChild(shade);
                padlock(labels,x,y+31);
                caption(labels,tr(ice::roomSpecs[i].name),22,x,y-1,rect.size.width-9);
                caption(labels,clearLabel(i),19,x,y-29,rect.size.width-9,Color3B(255,221,166));
            } else {
                y+=rect.size.height*.28f;
                float width=std::max(14.f,std::min(164.f,rect.size.width-8));
                gameUI::panel(labels,x-width/2,y-15,width,30,i==roomId?teal:navy,12);
                caption(labels,tr(ice::roomSpecs[i].name),21,x,y,width-8);
            }
        }
    }
    gameUI::panel(this,0,1180,720,100,navy,0);
    button({14,1194,70,70},"",true,back);
    auto arrow=DrawNode::create();
    arrow->drawSegment({55,1242},{42,1229},4,white);
    arrow->drawSegment({42,1229},{55,1216},4,white);
    addChild(arrow);
    caption(this,tr(overview?"roomPlan":ice::roomSpecs[roomId].name),33,247,1242,298);
    caption(this,overview?progress+"  ·  "+tr(ice::roomSpecs[roomId].name):tr(themes[draft.theme]),23,247,1203,298,Color3B(232,212,174));
    if (!histories[roomId].empty() || !(draft==saved()))
        button({408,1197,112,63},tr("roomUndo"),true,[this]{undo();});
    gameUI::panel(this,534,1204,169,53,Color4F(.064f,.117f,.109f,1),25);
    coin(this,560,1230,17);
    caption(this,std::to_string(market::wallet().gold),27,635,1230,106,Color3B(255,220,110));
    gameUI::panel(this,0,0,720,floorY,paper,0);
    gameUI::panel(this,0,floorY-5,720,5,Color4F(.88f,.65f,.31f,1),0);
    button({15,1120,66,55},"−",false,[this]{cameraMove({360,820},{360,820},camera().zoom/1.25f);});
    const Rect reset(84,1120,100,55);
    gameUI::panel(this,84,1120,100,55,navy,20);
    zoomLabel=caption(this,"100%",24,134,1148,91);
    targets.push_back({reset,[this]{camera()={};updateCamera();},-1});
    button({187,1120,66,55},"+",false,[this]{cameraMove({360,820},{360,820},camera().zoom*1.25f);});
    updateCamera();
    if (overview && page==Catalog) {
        if (openRooms>1)
            button({262,1120,198,55},tr("roomNextRoom"),true,[this]{roomId=ice::nextRoom(roomId,mapLevel);home();});
        else
            button({262,1120,198,55},progress,false,nullptr);
    }
    if (!overview)
        button({262,1120,198,55},tr(opposite[roomId]?"roomCornerView":"roomOppositeView"),true,[this]{
            opposite[roomId]=!opposite[roomId];render();
        });
    if (page==Catalog || (page==Editor && draft==saved()))
        button({474,1127,226,46},overview?tr("roomCutaway"):tr("roomPlan")+"  "+progress,true,[this]{switchView();});
    if (page==Catalog) showCatalog();
    else if (page==Editor) showEditor();
    else showRooms();
    if (!notice.empty()) {
        auto toast=Node::create();
        addChild(toast,10);
        gameUI::panel(toast,22,floorY+10,676,64,navy,20);
        caption(toast,notice,25,360,floorY+42,644);
        toast->runAction(Sequence::create(DelayTime::create(2.4f),RemoveSelf::create(),nullptr));
        notice.clear();
    }
}
void InteriorRoom::catalogTile(int index,Rect box,bool full) {
    int kind=ice::shelfOrder[index];
    card(this,box,false);
    interior::thumbnail(this,kind,0,{box.getMinX()+10,box.getMinY()+44,box.size.width-20,box.size.height-55});
    caption(this,tr(ice::furnishings[kind].name),23,box.getMidX(),box.getMinY()+24,box.size.width-14,ink);
    targets.push_back({box,[this,kind,index]{
        shelf=index/shelfSize;
        ice::PlacedItem p(kind,360,112);
        if (p.onWall()) {p.x=469;p.y=465;}
        add(p);
    },full?-1:kind});
}
void InteriorRoom::showCatalog() {
    button({14,381,262,65},tr("roomBrowse"),true,[this]{inventoryPage=shelf/3;page=Inventory;render();});
    caption(this,std::to_string(pieces.size())+" / "+std::to_string(ice::roomCapacity),23,354,414,125,muted);
    button({447,381,257,65},tr("roomSettings"),true,[this]{collection=0;overview=false;previewRoom(draft.theme,false);});
    for (int i=0;i<shelfSize && shelf*shelfSize+i<ice::decorSlots;++i)
        catalogTile(shelf*shelfSize+i,{14.f+(i%4)*175,220.f-(i/4)*150,166,144},false);
    button({16,7,94,53},"‹",true,[this]{shelf=(shelf+shelfCount-1)%shelfCount;render();});
    caption(this,std::to_string(shelf*shelfSize+1)+"–"+std::to_string(std::min(ice::decorSlots,(shelf+1)*shelfSize))+" / "+
            std::to_string(ice::decorSlots),25,360,34,320,ink);
    button({610,7,94,53},"›",true,[this]{shelf=(shelf+1)%shelfCount;render();});
}
void InteriorRoom::showInventory() {
    gameUI::panel(this,0,0,720,1280,paper,0);
    gameUI::panel(this,0,1170,720,110,navy,0);
    button({16,1192,94,66},"‹",true,[this]{home();});
    caption(this,tr("roomBrowse"),34,388,1226,490);
    for (int i=0;i<24 && 24*inventoryPage+i<ice::decorSlots;++i)
        catalogTile(24*inventoryPage+i,{14.f+(i%4)*175,972.f-(i/4)*179,166,171},true);
    caption(this,tr("roomPick"),25,360,40,450,ink);
    if (inventoryPage>0) button({16,8,88,60},"‹",true,[this]{--inventoryPage;render();});
    if ((inventoryPage+1)*24<ice::decorSlots)
        button({616,8,88,60},"›",true,[this]{++inventoryPage;render();});
}
void InteriorRoom::showRooms() {
    button({15,371,142,68},tr("roomCancel"),false,[this]{home();});
    button({173,371,254,68},tr("roomKeep"),!preset,[this]{previewRoom(draft.theme,false);});
    button({438,371,267,68},tr("roomPreset"),preset,[this]{previewRoom(draft.theme,true);});
    for (int i=0;i<ice::themeCount;++i) {
        const float x=14+140*i;
        const Rect box(x,218,131,131);
        card(this,box,i==draft.theme);
        interior::shell(this,i,{x+9,227,113,113},roomId,view());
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
    button({12,298,55,66},"−",false,[this]{adjust(-10);});
    caption(this,std::to_string(p.scale)+"%",23,107,330,68,ink);
    button({147,298,55,66},"+",false,[this]{adjust(10);});
    button({210,298,88,66},tr("roomFlip"),p.flipped,[this]{adjust(0);});
    button({305,298,154,66},tr("roomRotate")+" "+std::to_string(p.turns*90)+"°",false,[this]{rotateSelected();});
    if (!pending) {
        button({468,298,100,66},tr("roomCopy"),false,[this] {
            auto copy=draft.pieces[selected];
            copy.x+=copy.x>360?-78:78;
            copy.y-=30;
            add(copy);
        });
        button({575,298,133,66},tr("roomStore"),false,[this]{
            draft.pieces.erase(draft.pieces.begin()+selected);
            save();home();
        });
    } else caption(this,tr("roomPreview"),24,585,329,230,muted);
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
    if (page==Editor && !ice::canPlace(draft,selected,roomId)) {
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
        auto point=convertToNodeSpace(t->getLocation());
        if (!gesture && finger<0) {
            finger=t->getID();primaryPoint=point;begin(point);
        } else if (!gesture && second<0 && page!=Inventory &&
                   Rect(0,floorY,720,720).containsPoint(primaryPoint) &&
                   Rect(0,floorY,720,720).containsPoint(point)) {
            if (dragging) end(primaryPoint,true);
            pressed=grabbed=touchedRoom=-1;dragging=panning=false;
            second=t->getID();secondPoint=point;gesture=true;
        }
        return true;
    };
    touches->onTouchMoved=[this](Touch *t,Event *) {
        const int id=t->getID();
        if (id!=finger && id!=second) return;
        auto point=convertToNodeSpace(t->getLocation());
        if (gesture) {
            if (finger<0 || second<0) return;
            auto center=(primaryPoint+secondPoint)*.5f;
            float before=primaryPoint.distance(secondPoint);
            (id==finger?primaryPoint:secondPoint)=point;
            if (before>3) cameraMove(center,(primaryPoint+secondPoint)*.5f,
                camera().zoom*primaryPoint.distance(secondPoint)/before);
        } else {primaryPoint=point;move(point);}
    };
    touches->onTouchEnded=[this](Touch *t,Event *) {lift(t,false);};
    touches->onTouchCancelled=[this](Touch *t,Event *) {lift(t,true);};
    _eventDispatcher->addEventListenerWithSceneGraphPriority(touches,this);
    auto wheel=EventListenerMouse::create();
    wheel->onMouseScroll=[this](EventMouse *event) {
        if (page==Inventory || finger>=0 || gesture || !event->getScrollY()) return;
        auto point=convertToNodeSpace({event->getCursorX(),event->getCursorY()});
        if (!Rect(0,floorY,720,720).containsPoint(point)) return;
        cameraMove(point,point,camera().zoom*std::pow(1.18f,clampf(-event->getScrollY(),-4,4)));
        event->stopPropagation();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(wheel,this);
}
void InteriorRoom::lift(Touch *t,bool cancelled) {
    int id=t->getID();
    if (id!=finger && id!=second) return;
    if (gesture) {
        if (id==second) second=-1;else finger=-1;
        if (finger<0 && second<0) gesture=false;
        return;
    }
    finger=-1;
    end(convertToNodeSpace(t->getLocation()),cancelled);
}
void InteriorRoom::begin(Vec2 point) {
    start=panPoint=point; panning=false;
    pressed=grabbed=touchedRoom=-1;
    dragging=fromCatalog=false;
    for (int i=0;i<int(targets.size());++i) {
        if (targets[i].box.containsPoint(point)) {pressed=i;return;}
    }
    if (page==Inventory || page==Rooms || point.y<floorY || point.y>1180) return;
    const Vec2 local=scenePoint(point);
    if (overview) {
        touchedRoom=interior::roomAt(local,roomId);
        if (!ice::roomUnlocked(touchedRoom,mapLevel)) return;
    }
    const auto &items=overview && touchedRoom!=roomId?planPieces[touchedRoom]:pieces;
    int best=-1;
    for (int i=0;i<int(items.size());++i) {
        auto node=items[i];
        auto sprite=node->getChildByName("model");
        if (!sprite) continue;
        auto box=sprite->getBoundingBox();
        const float pad=overview?4:5;
        Rect hit(box.origin.x-pad,box.origin.y-pad,box.size.width+2*pad,box.size.height+2*pad);
        const int z=i==selected && (!overview || touchedRoom==roomId)?10000:node->getLocalZOrder();
        if (hit.containsPoint(node->convertToNodeSpace(scene->convertToWorldSpace(local))) && z>=best) {
            best=z;grabbed=i;origin=node->getPosition();
        }
    }
}
void InteriorRoom::move(Vec2 point) {
    if (page==Inventory) return;
    if (panning || (camera().zoom>1.f && pressed<0 && grabbed<0 &&
        Rect(0,floorY,720,720).containsPoint(start) && point.distance(start)>12)) {
        panning=true;
        cameraMove(panPoint,point,camera().zoom);panPoint=point;
        return;
    }
    Vec2 local=scenePoint(point);
    if (!dragging) {
        if (point.distance(start)<12) return;
        if (pressed>=0 && targets[pressed].kind>=0 && point.y>=floorY) {
            int dest=overview?interior::roomAt(local,roomId):roomId;
            if (!ice::roomUnlocked(dest,mapLevel)) return;
            const int kind=targets[pressed].kind;
            pressed=-1;roomId=dest;
            if (!add(ice::PlacedItem(kind,360,112),false)) return;
            grabbed=selected;fromCatalog=true;
        } else if (grabbed<0) return;
        else {
            if (overview && touchedRoom!=roomId) {
                roomId=touchedRoom;selected=-1;page=Catalog;
            }
            select(grabbed);
        }
        originalPiece=draft.pieces[grabbed];
        dragging=true;
    }
    if (overview && fromCatalog) {
        int dest=interior::roomAt(local,roomId);
        if (ice::roomUnlocked(dest,mapLevel) && dest!=roomId && market::wallet().room(dest).pieces.size()<ice::roomCapacity) {
            auto piece=draft.pieces[grabbed];
            roomId=dest;add(piece,false);grabbed=selected;
        }
    }
    auto &p=draft.pieces[grabbed];
    const auto anchor=fromCatalog?local:origin+local-scenePoint(start);
    const auto previousWall=ice::wallSide(p);
    interior::positionAt(p,anchor,view(),roomId);
    auto &node=pieces[grabbed];
    if (p.onWall() && previousWall!=ice::wallSide(p)) {
        node->removeFromParent();
        node=interior::piece(overview?planLayers[roomId]:scene,p,view(),roomId,true);
    }
    const bool within=overview?interior::roomAt(local,roomId)==roomId:
        (p.onWall()?interior::onWall(anchor,view(),roomId):interior::onFloor(anchor,view(),roomId));
    interior::updateDrag(node,p,view(),roomId,within && ice::canPlace(draft,grabbed,roomId));
}
void InteriorRoom::end(Vec2 point,bool cancelled) {
    if (!cancelled) move(point);
    if (panning) {panning=false;return;}
    if (dragging) {
        const auto local=scenePoint(point);
        const auto anchor=fromCatalog?local:origin+local-scenePoint(start);
        auto &p=draft.pieces[grabbed];
        bool inside=overview?interior::roomAt(local,roomId)==roomId:
            (p.onWall()?interior::onWall(anchor,view(),roomId):interior::onFloor(anchor,view(),roomId));
        inside=inside && point.y>=floorY && point.y<1180;
        bool blocked=!ice::canPlace(draft,grabbed,roomId);
        if (cancelled || !inside || blocked) {
            if (!cancelled && blocked && inside) notice=tr("roomBlocked");
            if (!cancelled && overview && !inside) {
                int dest=interior::roomAt(local,roomId);
                if(dest>=0 && !ice::roomUnlocked(dest,mapLevel))
                    notice=tr(ice::roomSpecs[dest].name)+"  ·  "+clearLabel(dest);
            }
            if (fromCatalog) { home();return; }
            p=originalPiece;
        } else if (fromCatalog || !pendingStyle()) {
            if (!save()) {home();return;}
            gameUI::effect("Click-Button");
        }
        render();
        return;
    }
    if (!cancelled && overview && pressed>=0 && targets[pressed].kind>=0 &&
        point.y>=floorY && point.y<1180) {
        int dest=interior::roomAt(scenePoint(point),roomId);
        if(dest>=0 && !ice::roomUnlocked(dest,mapLevel)) {
            notice=tr(ice::roomSpecs[dest].name)+"  ·  "+clearLabel(dest);
            render();return;
        }
    }
    if (cancelled || point.distance(start)>22) return;
    if (pressed>=0 && targets[pressed].box.containsPoint(point)) {
        auto tap=targets[pressed].tap;
        gameUI::effect("Click-Button");tap();
    } else if (overview && touchedRoom>=0) {
        if (!ice::roomUnlocked(touchedRoom,mapLevel)) {
            notice=tr(ice::roomSpecs[touchedRoom].name)+"  ·  "+clearLabel(touchedRoom);
            render();
            return;
        }
        roomId=touchedRoom;overview=false;home();
    } else if (grabbed>=0) select(grabbed);
    else if (page==Editor && point.y>floorY && point.y<1180) home();
}
