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
    overview=!overview;drawer=false;
    home();
}
InteriorRoom *InteriorRoom::create(int level,const std::function<void()> &back) {
    auto room=new (std::nothrow) InteriorRoom;
    if (!room || !room->init()) { CC_SAFE_DELETE(room); return nullptr; }
    room->autorelease();
    room->mapLevel=level;
    room->back=back;
    // The map uses SHOW_ALL. Expand only this modal to the physical display.
    auto view=Director::getInstance()->getOpenGLView();
    room->previousSize=view->getDesignResolutionSize();
    room->previousPolicy=view->getResolutionPolicy();
    auto frame=view->getFrameSize();
    view->setDesignResolutionSize(720,1280,frame.width*1280>frame.height*720?
                                  ResolutionPolicy::FIXED_HEIGHT:ResolutionPolicy::FIXED_WIDTH);
    const auto size=view->getDesignResolutionSize();
    const auto safe=view->getSafeAreaRect();
    const float left=(size.width-720)/2;
    room->setAnchorPoint(Vec2::ZERO);
    room->setPosition({left,safe.getMinY()});
    room->setContentSize({720,safe.size.height});
    room->display={-left,-safe.getMinY(),size.width,size.height};
    room->top=safe.size.height-96;
    room->home();
    room->listen();
    return room;
}
void InteriorRoom::onExit() {
    releaseFrontRoom();
    ui::Layout::onExit();
    auto view=Director::getInstance()->getOpenGLView();
    view->setDesignResolutionSize(previousSize.width,previousSize.height,previousPolicy);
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
    if (page==Catalog && drawer) {drawer=false;home();return true;}
    if (page==Catalog && !overview) { switchView(); return true; }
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
    pieces.push_back(interior::piece(planLayers[roomId],draft.pieces[i],roomId,i==selected));
}
void InteriorRoom::showResident() {
    if(!resident) {
        const auto &wallet=market::wallet();
        auto actor=gameUI::makePenguin(wallet.pet);
        gameUI::setPenguinHat(actor,wallet.hats[wallet.pet]);
        actor->setAnimation(0,"idle1",true);
        actor->update(0);
        auto box=actor->getBoundingBox();
        const float scale=.99f/std::max(1.f,box.size.height);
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
    const bool facing=frontView();
    float best=1e20f;
    ice::RoomPoint at{0,-room.depth/2-.70f,0}; // Wait outside if the room is packed.
    const int steps=facing?10:4;
    for(int row=1-steps;row<steps;++row) for(int col=1-steps;col<steps;++col) {
        ice::setRoomPosition(probe,{col*room.width/(2*steps),row*room.depth/(2*steps),0},false,roomId);
        if(!ice::canPlace(occupied,index,roomId)) continue;
        auto q=ice::roomPosition(probe,roomId);
        auto projection=interior::frontProject(q,roomId);
        const float unit=facing?projection.unit*.72f:interior::metre;
        const auto foot=facing?Vec2(projection.x,projection.y):interior::planPoint(q.x,q.y,roomId);
        float dx=q.x-room.width*.08f,dy=q.y+room.depth*.22f;
        if (facing) {
            if (!projection.visible || foot.y<18) continue;
            // Prefer a clear foreground spot inside the initial portrait crop.
            dx=(foot.x-interior::frontWidth/2+camera().x/framing.scale)/82.f;
            dy=(foot.y-92)/52.f;
        }
        float distance=dx*dx+dy*dy;
        const Rect body(foot.x-.33f*unit,foot.y+(facing?.15f:.23f)*unit,
                        .66f*unit,(facing?.84f:1.14f)*unit);
        const int depth=facing?1:10; // Rugs may sit under the penguin.
        for(auto item:pieces) {
            if(item->getLocalZOrder()<=depth) continue;
            auto model=item->getChildByName("model");
            if(!model) continue;
            auto bounds=model->getBoundingBox();
            bounds.origin+=item->getPosition();
            if(bounds.intersectsRect(body))
                distance+=facing?(item->getLocalZOrder()>1000-int(q.y*100)?40.f:.55f):100.f;
        }
        if(distance<best) {best=distance;at=q;}
    }
    if (facing) {
        if (best==1e20f) return;
        auto q=interior::frontProject(at,roomId);
        resident->setScale(q.unit*.72f);
        resident->setPosition(q.x,q.y);
        scene->addChild(resident.get(),1001-int(std::round(at.y*100)));
        return;
    }
    resident->setScale(interior::metre);
    resident->setPosition(interior::planPoint(at.x,at.y,roomId));
    planLayers[roomId]->addChild(resident.get(),40);
}
Vec2 InteriorRoom::scenePoint(Vec2 p) const {
    return (p-viewportRect.origin-scene->getPosition())/scene->getScale();
}
void InteriorRoom::cameraMove(Vec2 from,Vec2 to,float zoom) {
    from-=viewportRect.origin;to-=viewportRect.origin;
    const auto size=viewportRect.size;
    if(frontView())
        camera().frontFocus(from.x,from.y,to.x,to.y,zoom,size.width,size.height,
                            framing.scale*interior::frontWidth,framing.scale*interior::frontHeight);
    else camera().focus(from.x,from.y,to.x,to.y,zoom,size.width,size.height);
    updateCamera();
}
void InteriorRoom::updateCamera() {
    auto &c=camera();
    const auto size=viewportRect.size;
    if (zoomLabel) zoomLabel->setString(std::to_string(int(std::lround(c.zoom*100)))+"%");
    if(frontView()) {
        const float k=framing.scale*c.zoom;
        scene->setScale(k);
        scene->setPosition(c.x+size.width/2-framing.cx*k,c.y+size.height/2-framing.cy*k);
        return;
    }
    c.x=interior::Camera::offset(c.x,c.zoom,size.width);
    c.y=interior::Camera::offset(c.y,c.zoom,size.height);
    const float k=framing.scale*c.zoom;
    if (!overview && !expanded() && c.zoom+.001f>=framing.fill) {
        // In fill mode the viewport must stay inside the room even after a swipe.
        const auto rect=interior::planRoom(roomId);
        auto clampRoom=[](float offset,float viewport,float room,float zoom) {
            float center=viewport*(1-zoom)*.5f;
            float range=std::max(0.f,(room-viewport)*.5f);
            return std::max(center-range,std::min(center+range,offset));
        };
        c.x=clampRoom(c.x,size.width,rect.size.width*k,c.zoom);
        c.y=clampRoom(c.y,size.height,rect.size.height*k,c.zoom);
    }
    scene->setPosition(c.x+size.width*.5f*c.zoom-framing.cx*k,c.y+size.height*.5f*c.zoom-framing.cy*k);
    scene->setScale(k);
    // Avoid submitting distant room meshes and labels when the player pans.
    Rect visible(-scene->getPosition().x/k-32,-scene->getPosition().y/k-32,
                 size.width/k+64,size.height/k+64);
    for (int id=0;id<ice::houseRoomCount;++id)
        if(planLayers[id]) planLayers[id]->setVisible(visible.intersectsRect(interior::planRoom(id)));
}
void InteriorRoom::releaseFrontRoom() {
    if (frontBackground<0) return;
    Director::getInstance()->getTextureCache()->removeTextureForKey(
        "interior/front/room"+std::to_string(frontBackground)+".webp");
    frontBackground=-1;
}
void InteriorRoom::drawFront() {
    framing=interior::frontFrame(viewportRect.size.width,viewportRect.size.height);
    if(!seenFront[roomId]) {
        seenFront[roomId]=true;
        for (const auto &p:draft.pieces) {
            if (p.kind!=ice::Cloud && p.kind!=ice::Linen) continue;
            auto where=interior::frontProject(ice::roomPosition(p,roomId),roomId);
            if (!where.visible) continue;
            float delta=std::max(-142.f,std::min(142.f,framing.cx-where.x));
            cameraMove(Vec2::ZERO,Vec2(delta*framing.scale,0),1);
            break;
        }
    }
    interior::frontRoom(scene,roomId,draft.theme);
    frontBackground=roomId;
    for(const auto &p:draft.pieces) pieces.push_back(interior::frontPiece(scene,p,roomId));
    showResident();
}
void InteriorRoom::drawPlan() {
    const float width=viewportRect.size.width;
    framing=interior::frame(overview?-1:roomId,width,viewportRect.size.height);
    if (!overview && !expanded() && !visited[roomId]) {
        visited[roomId]=true;
        const auto center=Vec2(360,viewportRect.getMidY());
        cameraMove(center,center,framing.fill);
    }
    interior::garden(scene);
    for(int id=0;id<ice::houseRoomCount;++id) {
        bool open=ice::roomUnlocked(id,mapLevel);
        const auto &design=id==roomId?draft:market::wallet().room(id);
        auto layer=Node::create();
        planLayers[id]=layer;
        scene->addChild(layer,id==roomId?ice::houseRoomCount+1:id+1);
        interior::floorPlan(layer,id,design.theme);
        if (id==roomId) {
            for (int i=0;i<int(draft.pieces.size());++i) drawPiece(i);
            if (!overview) showResident();
        } else {
            for (const auto &p:design.pieces)
                planPieces[id].push_back(interior::piece(layer,p,id,false));
        }
        auto labels=Node::create();layer->addChild(labels,100);
        if (!open || (!overview && id!=roomId)) interior::shadeRoom(labels,id,open?.44f:.69f);
        if(!overview) continue;
        // Size labels in display units at the fitted plan scale.
        auto rect=interior::planRoom(id);
        auto tag=Node::create();labels->addChild(tag);
        tag->setScale(1/framing.scale);
        const float maxWidth=rect.size.width*framing.scale-14;
        if (!open) {
            tag->setPosition(rect.getMidX(),rect.getMidY());
            padlock(tag,0,36);
            caption(tag,tr(ice::roomSpecs[id].name),23,0,0,maxWidth);
            caption(tag,clearLabel(id),20,0,-29,maxWidth,Color3B(255,221,166));
        } else if(!expanded()) {
            float w=std::min(162.f,maxWidth);
            tag->setPosition(rect.getMidX(),rect.getMinY()+31/framing.scale);
            gameUI::panel(tag,-w/2,-17,w,34,id==roomId?teal:navy,16);
            caption(tag,tr(ice::roomSpecs[id].name),21,0,0,w-14);
        }
    }
}
void InteriorRoom::render() {
    if(resident) resident->removeFromParentAndCleanup(false);
    for (auto &items:planPieces) items.clear();
    planLayers.fill(nullptr);
    pieces.clear();targets.clear();zoomLabel=nullptr;scene=nullptr;removeAllChildren();
    // Release the previous panorama when leaving its room (7.5 MiB decoded).
    if(!frontView() || frontBackground!=roomId) releaseFrontRoom();
    const float left=display.getMinX(),width=display.size.width;
    gameUI::panel(this,left,display.getMinY(),width,display.size.height,paper,0);
    if (page==Inventory) {showInventory();return;}
    floorY=expanded()?460:96;
    viewportRect={left,floorY,width,top-floorY};
    auto viewport=ui::Layout::create();
    viewport->setContentSize(viewportRect.size);viewport->setPosition(viewportRect.origin);
    viewport->setClippingType(ui::Layout::ClippingType::SCISSOR);viewport->setClippingEnabled(true);
    addChild(viewport);
    scene=Node::create();viewport->addChild(scene);
    if (frontView()) drawFront();
    else drawPlan();
    int openRooms=0;
    for(int id=0;id<ice::houseRoomCount;++id) if(ice::roomUnlocked(id,mapLevel)) ++openRooms;
    gameUI::panel(this,left,top,width,display.getMaxY()-top,navy,0);
    button({14,top+13,70,70},"",true,back);
    auto arrow=DrawNode::create();
    arrow->drawSegment({55,top+61},{42,top+48},4,white);
    arrow->drawSegment({42,top+48},{55,top+35},4,white);addChild(arrow);
    const auto progress=std::to_string(openRooms)+" / "+std::to_string(ice::houseRoomCount);
    caption(this,tr(overview?"roomPlan":ice::roomSpecs[roomId].name),32,233,top+63,275);
    caption(this,overview?progress+"  ·  "+tr(ice::roomSpecs[roomId].name):tr(themes[draft.theme]),
            21,233,top+27,275,Color3B(232,212,174));
    if (!histories[roomId].empty() || !(draft==saved()))
        button({378,top+18,100,60},tr("roomUndo"),true,[this]{undo();});
    if (expanded()) {
        gameUI::panel(this,510,top+21,189,54,Color4F(.064f,.117f,.109f,1),25);
        coin(this,541,top+48,17);
        caption(this,std::to_string(market::wallet().gold),27,638,top+48,110,Color3B(255,220,110));
    } else {
        const auto mid=Vec2(360,viewportRect.getMidY());
        button({487,top+18,60,60},"−",true,[this,mid]{cameraMove(mid,mid,camera().zoom/1.25f);});
        zoomLabel=caption(this,"100%",23,597,top+48,87);
        targets.push_back({{549,top+15,95,66},[this,mid]{
            bool fill=!overview && !frontView() && camera().zoom==1;
            camera()={};cameraMove(mid,mid,fill?framing.fill:1.f);
        },-1});
        button({646,top+18,60,60},"+",true,[this,mid]{cameraMove(mid,mid,camera().zoom*1.25f);});
    }
    updateCamera();
    gameUI::panel(this,left,floorY-4,width,4,Color4F(.88f,.65f,.31f,1),0);
    if (!expanded()) {
        const bool showToggle=!overview && roomId<=ice::Dining;
        const float w=showToggle?163:211;
        button({14,14,w,65},tr(overview?"roomView":"roomPlan"),false,[this]{switchView();});
        button({showToggle?189.f:237.f,14,showToggle?165.f:245.f,65},tr("roomCatalog"),true,[this]{drawer=true;render();});
        if (showToggle)
            button({544,14,162,65},tr(frontView()?"roomOverhead":"roomFront"),false,[this]{
                front[roomId]=!front[roomId];render();
            });
        if (overview && openRooms>1)
            button({494,14,212,65},tr("roomNextRoom"),false,[this]{roomId=ice::nextRoom(roomId,mapLevel);home();});
        else
            button({showToggle?366.f:494.f,14,showToggle?166.f:212.f,65},tr("roomSettings"),false,[this]{
                collection=0;overview=false;previewRoom(draft.theme,false);
            });
    } else if (page==Catalog) showCatalog();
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
    button({288,381,147,65},tr("roomDone"),false,[this]{drawer=false;home();});
    button({447,381,257,65},tr("roomSettings"),true,[this]{collection=0;overview=false;previewRoom(draft.theme,false);});
    for (int i=0;i<shelfSize && shelf*shelfSize+i<ice::decorSlots;++i)
        catalogTile(shelf*shelfSize+i,{14.f+(i%4)*175,220.f-(i/4)*150,166,144},false);
    button({16,7,94,53},"‹",true,[this]{shelf=(shelf+shelfCount-1)%shelfCount;render();});
    caption(this,std::to_string(shelf*shelfSize+1)+"–"+std::to_string(std::min(ice::decorSlots,(shelf+1)*shelfSize))+" / "+
            std::to_string(ice::decorSlots),25,360,34,320,ink);
    button({610,7,94,53},"›",true,[this]{shelf=(shelf+1)%shelfCount;render();});
}
void InteriorRoom::showInventory() {
    float header=top-14;
    gameUI::panel(this,display.getMinX(),header,display.size.width,display.getMaxY()-header,navy,0);
    button({16,header+22,94,66},"‹",true,[this]{home();});
    caption(this,tr("roomBrowse"),34,388,header+56,490);
    for (int i=0;i<24 && 24*inventoryPage+i<ice::decorSlots;++i)
        catalogTile(24*inventoryPage+i,{14.f+(i%4)*175,header-188-(i/4)*(header-88)/6,166,171},true);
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
        interior::swatch(this,i,{x+9,227,113,113});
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
    button({15,380,155,63},tr(pending?"roomCancel":"roomCatalog"),false,[this,pending]{
        if(!pending) drawer=true;
        home();
    });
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
        button(box,tr("roomDone"),true,[this]{drawer=false;home();});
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
                   viewportRect.containsPoint(primaryPoint) &&
                   viewportRect.containsPoint(point)) {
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
        if (!viewportRect.containsPoint(point)) return;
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
    if (page==Inventory || page==Rooms || !viewportRect.containsPoint(point)) return;
    const Vec2 local=scenePoint(point);
    if (overview) {
        touchedRoom=interior::roomAt(local,roomId);
        if (!ice::roomUnlocked(touchedRoom,mapLevel)) return;
    }
    if (overview && !expanded()) return;
    const auto &items=overview && touchedRoom!=roomId?planPieces[touchedRoom]:pieces;
    int best=-1;
    for (int i=0;i<int(items.size());++i) {
        auto node=items[i];
        auto sprite=node->getChildByName("model");
        if (!sprite) continue;
        auto box=sprite->getBoundingBox();
        const float pad=8/scene->getScale();
        Rect hit(box.origin.x-pad,box.origin.y-pad,box.size.width+2*pad,box.size.height+2*pad);
        const int z=i==selected && (!overview || touchedRoom==roomId)?10000:node->getLocalZOrder();
        if (hit.containsPoint(node->convertToNodeSpace(scene->convertToWorldSpace(local))) && z>=best) {
            best=z;grabbed=i;origin=node->getPosition();
        }
    }
}
void InteriorRoom::move(Vec2 point) {
    if (page==Inventory) return;
    if (panning || ((frontView() || camera().zoom>1.f) && pressed<0 && (grabbed<0 || !expanded()) &&
        viewportRect.containsPoint(start) && point.distance(start)>12)) {
        panning=true;
        cameraMove(panPoint,point,camera().zoom);panPoint=point;
        return;
    }
    Vec2 local=scenePoint(point);
    if (!dragging) {
        if (point.distance(start)<12) return;
        if (pressed>=0 && targets[pressed].kind>=0 && viewportRect.containsPoint(point)) {
            int dest=overview?interior::roomAt(local,roomId):roomId;
            if (!ice::roomUnlocked(dest,mapLevel)) return;
            const int kind=targets[pressed].kind;
            pressed=-1;roomId=dest;
            if (!add(ice::PlacedItem(kind,360,112),false)) return;
            grabbed=selected;fromCatalog=true;
        } else if (grabbed<0) return;
        else if (!expanded()) return;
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
    interior::positionAt(p,anchor,roomId);
    auto &node=pieces[grabbed];
    if (p.onWall() && previousWall!=ice::wallSide(p)) {
        node->removeFromParent();
        node=interior::piece(planLayers[roomId],p,roomId,true);
    }
    const bool within=overview?interior::roomAt(local,roomId)==roomId:interior::onFloor(anchor,roomId);
    interior::updateDrag(node,p,roomId,within && ice::canPlace(draft,grabbed,roomId));
}
void InteriorRoom::end(Vec2 point,bool cancelled) {
    if (!cancelled) move(point);
    if (panning) {panning=false;return;}
    if (dragging) {
        dragging=false;
        const auto local=scenePoint(point);
        const auto anchor=fromCatalog?local:origin+local-scenePoint(start);
        auto &p=draft.pieces[grabbed];
        bool inside=overview?interior::roomAt(local,roomId)==roomId:interior::onFloor(anchor,roomId);
        inside=inside && viewportRect.containsPoint(point);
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
        viewportRect.containsPoint(point)) {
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
        roomId=touchedRoom;overview=false;drawer=false;home();
    } else if (grabbed>=0) select(grabbed);
    else if (page==Editor && viewportRect.containsPoint(point)) home();
}
