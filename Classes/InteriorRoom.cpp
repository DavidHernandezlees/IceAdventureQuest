#include "InteriorRoom.h"
#include "InteriorView.h"
#include "InteriorShop.h"
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
#include "platform/android/jni/JniHelper.h"
#endif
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
void allowRotation(bool enabled) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
    JniHelper::callStaticVoidMethod("com/iceadventurequest/game/GameActivity","setPetHomeRotation",enabled);
#else
    (void)enabled;
#endif
}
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
void InteriorRoom::togglePlan() {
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
    room->setAnchorPoint(Vec2::ZERO);
    room->draft=room->saved();
    room->resize();
    room->listen();
    auto resize=EventListenerCustom::create(interior::surfaceChanged,[room](EventCustom *event) {
        event->stopPropagation();
        room->resize();
    });
    room->getEventDispatcher()->addEventListenerWithSceneGraphPriority(resize,room);
    allowRotation(true);
    return room;
}
void InteriorRoom::resize() {
    // Touch coordinates from a previous surface cannot complete a placement.
    // Preserve the active room, selection and unpurchased preview.
    if (dragging) {
        if (fromCatalog) {draft=saved();selected=-1;page=Catalog;}
        else draft.pieces[grabbed]=originalPiece;
    }
    finger=second=pressed=grabbed=touchedRoom=-1;
    gesture=dragging=fromCatalog=false;
    auto view=Director::getInstance()->getOpenGLView();
    const auto frame=view->getFrameSize();
    if (frame.width>frame.height)
        view->setDesignResolutionSize(1280,800,ResolutionPolicy::FIXED_HEIGHT);
    else
        view->setDesignResolutionSize(720,1280,frame.width*1280>frame.height*720?
                                      ResolutionPolicy::FIXED_HEIGHT:ResolutionPolicy::FIXED_WIDTH);
    const auto size=view->getDesignResolutionSize();
    safe=view->getSafeAreaRect();
    setPosition(Vec2::ZERO);
    setContentSize(size);
    display={0,0,size.width,size.height};
    render();
}
void InteriorRoom::onExit() {
    allowRotation(false);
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
    if (page==Ideas || page==Paper) {drawer=false;home();return true;}
    if (page==Catalog && drawer) {drawer=false;home();return true;}
    if (page==Catalog && !overview) { togglePlan(); return true; }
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
    if (findSpace && (!ice::canPlace(draft,selected,roomId) || !interior::inFront(p,roomId))) {
        auto &piece=draft.pieces.back();
        const auto &r=ice::roomSpecs[roomId];
        auto fitsHere=[&]{return interior::inFront(piece,roomId) && ice::canPlace(draft,selected,roomId);};
        bool fits=false;
        if (piece.onWall()) {
            for (auto wall:{ice::North,ice::West,ice::East}) {
                for (int col=0;col<=10 && !fits;++col) {
                    const float t=(col-5)*.1f;
                    ice::mount(piece,{t*r.width,t*r.depth,1.f+(col%4)*.25f},wall,roomId);
                    fits=fitsHere();
                }
                if (fits) break;
            }
        } else {
            for (int row=0;row<=10 && !fits;++row) for (int col=0;col<=10 && !fits;++col) {
                ice::setRoomPosition(piece,{(col-5)*r.width/10,(row-5)*r.depth/10,0},false,roomId);
                fits=fitsHere();
            }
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
    if (p.onWall() && ice::wallSide(p)==ice::South) ice::rotateItem(p,roomId);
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
    draft.wallpaper=saved().wallpaper;
    if (preset) for (auto &p:draft.pieces) p.style=collection;
    render();
}
void InteriorRoom::button(Rect box,const std::string &text,bool active,std::function<void()> action) {
    gameUI::panel(controls,box.origin.x,box.origin.y,box.size.width,box.size.height,
                  active?teal:seafoam,21);
    caption(controls,text,27,box.getMidX(),box.getMidY(),box.size.width-16,
            active?Color3B::WHITE:action?ink:muted);
    if (action) targets.push_back({box,action,-1});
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
    float best=1e20f;
    ice::RoomPoint at{};
    const int steps=10;
    for(int row=1-steps;row<steps;++row) for(int col=1-steps;col<steps;++col) {
        ice::setRoomPosition(probe,{col*room.width/(2*steps),row*room.depth/(2*steps),0},false,roomId);
        if(!ice::canPlace(occupied,index,roomId)) continue;
        auto q=ice::roomPosition(probe,roomId);
        auto projection=interior::frontProject(q,roomId);
        if (!projection.visible || projection.y<18) continue;
        const float unit=projection.unit*.72f;
        const Vec2 foot(projection.x,projection.y);
        const float dx=(foot.x-interior::frontWidth/2)/82.f,dy=(foot.y-92)/52.f;
        float distance=dx*dx+dy*dy;
        const Rect body(foot.x-.33f*unit,foot.y+.15f*unit,.66f*unit,.84f*unit);
        for(auto item:pieces) {
            if(item->getLocalZOrder()<=1) continue; // Rugs may sit under the penguin.
            auto model=item->getChildByName("model");
            if(!model) continue;
            auto bounds=model->getBoundingBox();
            bounds.origin+=item->getPosition();
            if(bounds.intersectsRect(body))
                distance+=item->getLocalZOrder()>1000-int(q.y*100)?40.f:.55f;
        }
        if(distance<best) {best=distance;at=q;}
    }
    if (best==1e20f) return;
    auto q=interior::frontProject(at,roomId);
    resident->setScale(q.unit*.72f);
    resident->setPosition(q.x,q.y);
    scene->addChild(resident.get(),1001-int(std::round(at.y*100)));
}
Vec2 InteriorRoom::scenePoint(Vec2 p) const {
    return (p-viewportRect.origin-scene->getPosition())/scene->getScale();
}
void InteriorRoom::releaseFrontRoom() {
    if (frontBackground<0) return;
    Director::getInstance()->getTextureCache()->removeTextureForKey(
        "interior/front/room"+std::to_string(frontBackground)+".webp");
    frontBackground=-1;
}
void InteriorRoom::drawFront() {
    interior::frontRoom(scene,roomId,draft.theme,draft.wallpaper);
    frontBackground=interior::backdropId(roomId);
    for (int i=0;i<int(draft.pieces.size());++i) {
        bool active=i==selected;
        pieces.push_back(interior::frontPiece(scene,draft.pieces[i],roomId,active,
                         !active || ice::canPlace(draft,i,roomId)));
    }
    showResident();
}
void InteriorRoom::drawPlan() {
    const float scale=scene->getScale();
    interior::garden(scene);
    for(int id=0;id<ice::houseRoomCount;++id) {
        bool open=ice::roomUnlocked(id,mapLevel);
        const auto &design=market::wallet().room(id);
        auto layer=Node::create();
        scene->addChild(layer,id==roomId?ice::houseRoomCount+1:id+1);
        interior::floorPlan(layer,id,design.theme);
        for (const auto &p:design.pieces) interior::planPiece(layer,p,id);
        auto labels=Node::create();layer->addChild(labels,100);
        if (!open) interior::shadeRoom(labels,id,.69f);
        // Size labels in display units at the fitted plan scale.
        auto rect=interior::planRoom(id);
        auto tag=Node::create();labels->addChild(tag);
        tag->setScale(1/scale);
        const float maxWidth=rect.size.width*scale-14;
        if (!open) {
            tag->setPosition(rect.getMidX(),rect.getMidY());
            padlock(tag,0,36);
            caption(tag,tr(ice::roomSpecs[id].name),23,0,0,maxWidth);
            caption(tag,clearLabel(id),20,0,-29,maxWidth,Color3B(255,221,166));
        } else {
            float w=std::min(162.f,maxWidth);
            tag->setPosition(rect.getMidX(),rect.getMinY()+31/scale);
            gameUI::panel(tag,-w/2,-17,w,34,id==roomId?teal:navy,16);
            caption(tag,tr(ice::roomSpecs[id].name),21,0,0,w-14);
        }
    }
}
void InteriorRoom::render() {
    if(resident) resident->removeFromParentAndCleanup(false);
    pieces.clear();targets.clear();scene=nullptr;removeAllChildren();
    // Release the previous panorama when leaving its room (7.5 MiB decoded).
    if(overview || frontBackground!=interior::backdropId(roomId)) releaseFrontRoom();
    gameUI::panel(this,0,0,display.size.width,display.size.height,paper,0);
    floorY=!expanded()?96:page==Catalog?558:page==Ideas?470:460;
    layout=interior::layout(safe.size.width,safe.size.height,floorY);
    top=layout.headerY;
    controls=Node::create();
    controls->setScale(layout.panelScale);
    controls->setPosition(safe.origin+Vec2(layout.panelX,0));
    addChild(controls,2);
    const float width=layout.roomWidth,height=layout.roomHeight;
    const auto frame=overview?interior::planFrame(width,height):interior::frontFrame(width,height);
    viewportRect={safe.origin.x,safe.origin.y+layout.roomY,width,height};
    if (!overview) {
        viewportRect.origin+=Vec2(frame.left(width),frame.bottom(height));
        viewportRect.size=Size(interior::frontWidth*frame.scale,interior::frontHeight*frame.scale);
    }
    auto viewport=ui::Layout::create();
    viewport->setContentSize(viewportRect.size);viewport->setPosition(viewportRect.origin);
    viewport->setClippingType(ui::Layout::ClippingType::SCISSOR);viewport->setClippingEnabled(true);
    addChild(viewport);
    scene=Node::create();viewport->addChild(scene);
    scene->setScale(frame.scale);
    if (overview) {
        scene->setPosition(frame.left(width),frame.bottom(height));
        drawPlan();
    } else drawFront();
    int openRooms=0;
    for(int id=0;id<ice::houseRoomCount;++id) if(ice::roomUnlocked(id,mapLevel)) ++openRooms;
    const float edge=layout.wide?safe.getMaxX()-layout.panelWidth:0;
    gameUI::panel(this,edge,safe.origin.y+top*layout.panelScale,display.size.width-edge,
                  display.size.height-safe.origin.y-top*layout.panelScale,navy,0);
    if (layout.wide) gameUI::panel(this,edge,0,3,display.size.height,seafoam,0);
    button({14,top+13,70,70},"",true,back);
    auto arrow=DrawNode::create();
    arrow->drawSegment({55,top+61},{42,top+48},4,white);
    arrow->drawSegment({42,top+48},{55,top+35},4,white);controls->addChild(arrow);
    const auto progress=std::to_string(openRooms)+" / "+std::to_string(ice::houseRoomCount);
    caption(controls,tr(overview?"roomPlan":ice::roomSpecs[roomId].name),32,233,top+63,275);
    caption(controls,overview?progress+"  ·  "+tr(ice::roomSpecs[roomId].name):tr(themes[draft.theme]),
            21,233,top+27,275,Color3B(232,212,174));
    if (!histories[roomId].empty() || !(draft==saved()))
        button({378,top+18,100,60},tr("roomUndo"),true,[this]{undo();});
    gameUI::panel(controls,510,top+21,189,54,Color4F(.064f,.117f,.109f,1),25);
    coin(controls,541,top+48,17);
    caption(controls,std::to_string(market::wallet().gold),27,638,top+48,110,Color3B(255,220,110));
    if (!layout.wide)
        gameUI::panel(this,0,safe.origin.y+(floorY-4)*layout.panelScale,display.size.width,4,
                      Color4F(.88f,.65f,.31f,1),0);
    if (!expanded()) {
        auto catalog=[this]{overview=false;shop(false);};
        auto more=[this] {
            collection=0;overview=false;previewRoom(draft.theme,false);
        };
        if (layout.wide) {
            float mid=top*.5f;
            caption(controls,tr(overview?"roomSelectHint":"roomTapHint"),27,360,mid+191,636,ink);
            button({66,mid+57,588,90},tr("roomShop"),true,catalog);
            button({66,mid-48,588,86},tr(overview?"roomView":"roomPlan"),false,[this]{togglePlan();});
            if(overview && openRooms>1)
                button({66,mid-151,588,86},tr("roomNextRoom"),false,[this]{roomId=ice::nextRoom(roomId,mapLevel);home();});
            else button({66,mid-151,588,86},tr("roomSettings"),false,more);
            if (!overview)
                button({66,mid-255,588,86},tr("roomWallpaper"),false,[this]{openPaper(saved().wallpaper);});
        } else {
            button({14,14,211,65},tr(overview?"roomView":"roomPlan"),false,[this]{togglePlan();});
            button({237,14,245,65},tr("roomShop"),true,catalog);
            if (overview && openRooms>1)
                button({494,14,212,65},tr("roomNextRoom"),false,[this]{roomId=ice::nextRoom(roomId,mapLevel);home();});
            else button({494,14,212,65},tr("roomSettings"),false,more);
            if(!overview && viewportRect.getMinY()-safe.getMinY()>225)
                caption(controls,tr("roomTapHint"),25,360,168,658,muted);
        }
    } else if (page==Catalog) showCatalog();
    else if (page==Ideas) showIdeas();
    else if (page==Paper) showPaper();
    else if (page==Editor) showEditor();
    else showRooms();
    if (!notice.empty()) {
        auto toast=Node::create();
        controls->addChild(toast,10);
        const float y=std::min(top-74,floorY+10);
        gameUI::panel(toast,22,y,676,64,navy,20);
        caption(toast,notice,25,360,y+32,644);
        toast->runAction(Sequence::create(DelayTime::create(2.4f),RemoveSelf::create(),nullptr));
        notice.clear();
    }
}
Vec2 InteriorRoom::controlPoint(Vec2 p) const {
    return (p-controls->getPosition())/layout.panelScale;
}
void InteriorRoom::shop(bool picks) {
    if (!picks) {related.clear();relatedPiece=-1;}
    if (picks && related.empty()) related=interior::suggestions(roomId,-1,false);
    recommended=picks;
    finish=0;shelf=0;drawer=true;
    home();
}
void InteriorRoom::suggest(Vec2 point,int hit) {
    draft=saved();
    page=Ideas;drawer=false;selected=-1;
    relatedPiece=hit;
    suggestionPoint=scenePoint(point);
    wall=interior::wallTap(suggestionPoint.x,suggestionPoint.y,roomId);
    int kind=hit<0?-1:draft.pieces[hit].kind;
    related=interior::suggestions(roomId,kind,wall);
    finish=0;
    render();
}
void InteriorRoom::choose(int kind,int style) {
    ice::PlacedItem p(kind,360,112,100,style);
    if (p.onWall()) {p.x=469;p.y=465;}
    if (page==Ideas) {
        // Start at the tapped spot where possible. add() handles collisions.
        if (p.onWall()==wall) interior::placeFront(p,suggestionPoint.x,suggestionPoint.y,roomId);
    }
    add(p);
}
void InteriorRoom::shopCard(int kind,int style,Rect box) {
    const auto &wallet=market::wallet();
    const bool owned=wallet.ownsDecor(kind,style);
    const bool locked=!owned && mapLevel<ice::decorUnlocks[style];
    card(controls,box,false);
    const float x=box.getMinX(),y=box.getMinY(),w=box.size.width;
    interior::thumbnail(controls,kind,style,{x+12,y+57,w-24,box.size.height-67});
    caption(controls,tr(ice::furnishings[kind].name),22,box.getMidX(),y+40,w-12,ink);
    auto price=owned?tr("owned"):locked?tr("level")+" "+std::to_string(ice::decorUnlocks[style]):
               std::to_string(ice::decorPrice(kind,style))+" "+tr("coins");
    caption(controls,price,19,box.getMidX(),y+18,w-14,owned?muted:Color3B(148,84,30));
    targets.push_back({box,[this,kind,style]{choose(kind,style);},kind});
}
void InteriorRoom::showCatalog() {
    const int total=recommended?int(related.size()):ice::decorSlots;
    const int pages=std::max(1,(total+shelfSize-1)/shelfSize);
    caption(controls,tr("roomShop"),32,167,513,310,ink);
    if (!pieces.empty())
        button({334,482,200,60},tr("roomPlaced")+" ("+std::to_string(pieces.size())+")",false,[this]{select(0);});
    button({546,482,160,60},tr("roomDone"),false,[this]{drawer=false;home();});
    button({14,409,213,59},tr("roomBrowse"),!recommended,[this]{shop(false);});
    button({239,409,226,59},tr("roomPicks"),recommended,[this]{shop(true);});
    button({477,409,229,59},tr("roomWallpaper"),false,[this]{openPaper(saved().wallpaper);});
    for (int i=0;i<shelfSize && shelf*shelfSize+i<total;++i) {
        const int n=shelf*shelfSize+i;
        shopCard(recommended?related[n]:ice::shelfOrder[n],finish,{14.f+(i%4)*175,257.f-(i/4)*144,166,137});
    }
    button({14,22,67,68},"<",false,pages>1?std::function<void()>([this,pages]{shelf=(shelf+pages-1)%pages;render();}):nullptr);
    for (int style=0;style<ice::decorStyles;++style)
        button({94.f+style*138,22,130,68},tr(styleKeys[style]),style==finish,[this,style]{finish=style;render();});
    caption(controls,std::to_string(shelf+1)+" / "+std::to_string(pages),24,569,56,109,ink);
    button({639,22,67,68},">",false,pages>1?std::function<void()>([this,pages]{shelf=(shelf+1)%pages;render();}):nullptr);
}
void InteriorRoom::showIdeas() {
    if (relatedPiece>=0) {
        const auto &p=draft.pieces[relatedPiece];
        button({14,389,333,65},tr("roomEdit")+" "+tr(ice::furnishings[p.kind].name),true,[this]{select(relatedPiece);});
    } else caption(controls,tr(wall?"roomWallIdeas":"roomFloorIdeas"),29,178,422,328,ink);
    button({360,389,214,65},tr("roomShop"),false,[this]{shop(true);});
    button({585,389,121,65},tr("roomDone"),false,[this]{home();});
    for (int i=0;i<4 && i<int(related.size());++i)
        shopCard(related[i],0,{14.f+i*175,226,166,148});
    caption(controls,tr("roomWallpaper"),28,360,195,645,ink);
    paperRow(12);
}
void InteriorRoom::openPaper(int pattern) {
    page=Paper;selected=-1;
    draft=saved();
    draft.wallpaper=pattern;
    render();
}
void InteriorRoom::paperRow(float y) {
    const char *names[]={"paperOriginal","paperSage","paperDune","paperBlue","paperRose"};
    for(int i=0;i<ice::wallpaperCount;++i) {
        const float x=14+140*i;
        Rect box(x,y,132,150);
        card(controls,box,draft.wallpaper==i);
        interior::wallpaperSample(controls,i,{x+10,y+44,112,95});
        caption(controls,tr(names[i]),22,x+66,y+23,116,ink);
        targets.push_back({box,[this,i]{openPaper(i);},-1});
    }
}
void InteriorRoom::showPaper() {
    button({14,371,145,67},tr("roomCancel"),false,[this]{home();});
    caption(controls,tr("roomWallpaper"),32,360,404,365,ink);
    button({561,371,145,67},tr("roomShop"),false,[this]{shop(false);});
    paperRow(177);
    caption(controls,tr("roomPaperHint"),24,360,132,650,muted);
    confirm({66,21,588,86},tr("roomApply"));
}
void InteriorRoom::showRooms() {
    button({15,371,142,68},tr("roomCancel"),false,[this]{home();});
    button({173,371,254,68},tr("roomKeep"),!preset,[this]{previewRoom(draft.theme,false);});
    button({438,371,267,68},tr("roomPreset"),preset,[this]{previewRoom(draft.theme,true);});
    for (int i=0;i<ice::themeCount;++i) {
        const float x=14+140*i;
        const Rect box(x,218,131,131);
        card(controls,box,i==draft.theme);
        interior::swatch(controls,i,{x+9,227,113,113});
        targets.push_back({box,[this,i]{previewRoom(i,preset);},-1});
    }
    if (preset) {
        for (int i=0;i<ice::decorStyles;++i) {
            button({17.f+i*232,130,221,67},tr(styleKeys[i]),collection==i,[this,i] {
                collection=i;
                previewRoom(draft.theme,true);
            });
        }
    } else caption(controls,tr(themes[draft.theme]),31,360,164,648,ink);
    confirm({66,22,588,86},tr(preset?"roomReplace":"roomApply"));
}
void InteriorRoom::showEditor() {
    const auto &p=draft.pieces[selected];
    const auto &wallet=market::wallet();
    bool fresh=selected>=int(saved().pieces.size());
    bool pending=!(draft==saved());
    caption(controls,tr(ice::furnishings[p.kind].name),31,360,413,364,ink);
    button({15,380,155,63},tr(pending?"roomCancel":"roomCatalog"),false,[this,pending]{
        if(!pending) drawer=true;
        home();
    });
    if (!pending && pieces.size()>1)
        button({550,380,155,63},tr("roomNext"),false,[this]{select((selected+1)%pieces.size());});
    button({12,298,55,66},"−",false,[this]{adjust(-10);});
    caption(controls,std::to_string(p.scale)+"%",23,107,330,68,ink);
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
    } else caption(controls,tr("roomPreview"),24,585,329,230,muted);
    for (int i=0;i<ice::decorStyles;++i) {
        const float x=17+232*i;
        const Rect box(x,105,221,177);
        card(controls,box,p.style==i);
        interior::thumbnail(controls,p.kind,i,{x+10,172,201,100});
        caption(controls,tr(styleKeys[i]),24,x+110,150,198,ink);
        std::string status;
        if (!fresh && saved().pieces[selected].style==i) status=tr("roomInUse");
        else if (wallet.ownsDecor(p.kind,i)) status=tr("owned");
        else if (mapLevel<ice::decorUnlocks[i]) status=tr("level")+" "+std::to_string(ice::decorUnlocks[i]);
        else status=std::to_string(ice::decorPrice(p.kind,i))+" "+tr("coins");
        caption(controls,status,20,x+110,124,198,muted);
        targets.push_back({box,[this,i]{draft.pieces[selected].style=i;render();},-1});
    }
    confirm({85,14,550,76},tr(fresh?"roomPlace":"roomUse"));
}

void InteriorRoom::confirm(Rect box,const std::string &label) {
    if (draft==saved()) {
        button(box,tr("roomDone"),true,[this]{drawer=false;home();});
        return;
    }
    if (page==Editor && (!ice::canPlace(draft,selected,roomId) ||
                        (selected>=int(saved().pieces.size()) && !interior::inFront(draft.pieces[selected],roomId)))) {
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
        if (save(price) && previewing()) {drawer=false;home();}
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
        } else if (!gesture && second<0 &&
                   viewportRect.containsPoint(primaryPoint) &&
                   viewportRect.containsPoint(point)) {
            if (dragging) end(primaryPoint,true);
            pressed=grabbed=touchedRoom=-1;dragging=false;
            // A second finger cancels the drag. Neither touch may place an
            // item or trigger a tap when the fingers lift.
            second=t->getID();gesture=true;
        }
        return true;
    };
    touches->onTouchMoved=[this](Touch *t,Event *) {
        if (gesture || t->getID()!=finger) return;
        primaryPoint=convertToNodeSpace(t->getLocation());
        move(primaryPoint);
    };
    touches->onTouchEnded=[this](Touch *t,Event *) {lift(t,false);};
    touches->onTouchCancelled=[this](Touch *t,Event *) {lift(t,true);};
    _eventDispatcher->addEventListenerWithSceneGraphPriority(touches,this);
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
    start=point;
    pressed=grabbed=touchedRoom=-1;
    dragging=fromCatalog=false;
    for (int i=0;i<int(targets.size());++i) {
        if (targets[i].box.containsPoint(controlPoint(point))) {pressed=i;return;}
    }
    if (previewing() || !viewportRect.containsPoint(point)) return;
    const Vec2 local=scenePoint(point);
    if (overview) {
        touchedRoom=interior::roomAt(local,roomId);
        return;
    }
    int best=-1;
    for (int i=0;i<int(pieces.size());++i) {
        auto node=pieces[i];
        auto sprite=node->getChildByName("model");
        if (!sprite) continue;
        auto box=sprite->getBoundingBox();
        const float pad=8/scene->getScale();
        Rect hit(box.origin.x-pad,box.origin.y-pad,box.size.width+2*pad,box.size.height+2*pad);
        // A selected rug stays behind furniture but can still be dragged.
        const int z=i==selected?10001:node->getLocalZOrder();
        if (hit.containsPoint(node->convertToNodeSpace(scene->convertToWorldSpace(local))) && z>=best) {
            best=z;grabbed=i;
        }
    }
}
void InteriorRoom::move(Vec2 point) {
    if (overview || previewing() || !expanded()) return;
    if (!dragging) {
        if (point.distance(start)<12) return;
        if (pressed>=0 && targets[pressed].kind>=0 && viewportRect.containsPoint(point)) {
            const int kind=targets[pressed].kind;
            pressed=-1;
            if (!add(ice::PlacedItem(kind,360,112,100,finish),false)) return;
            grabbed=selected;fromCatalog=true;
        } else if (grabbed>=0) {
            select(grabbed);
            origin=pieces[grabbed]->getPosition();
        } else return;
        originalPiece=draft.pieces[grabbed];
        dragging=true;
    }
    auto &p=draft.pieces[grabbed];
    const auto local=scenePoint(point);
    const auto anchor=fromCatalog?local:origin+local-scenePoint(start);
    interior::placeFront(p,anchor.x,anchor.y,roomId);
    const bool valid=viewportRect.containsPoint(point) && interior::inFront(p,roomId)
                     && ice::canPlace(draft,grabbed,roomId);
    // Size, depth order and even the facing of wall art can change as we drag.
    auto &node=pieces[grabbed];
    node->removeFromParent();
    node=interior::frontPiece(scene,p,roomId,true,valid);
}
void InteriorRoom::end(Vec2 point,bool cancelled) {
    if (!cancelled) move(point);
    if (dragging) {
        dragging=false;
        auto &p=draft.pieces[grabbed];
        const bool inside=viewportRect.containsPoint(point);
        const bool blocked=!interior::inFront(p,roomId) || !ice::canPlace(draft,grabbed,roomId);
        if (cancelled || !inside || blocked) {
            if (!cancelled && blocked && inside) notice=tr("roomBlocked");
            if (fromCatalog) { home();return; }
            p=originalPiece;
        } else if ((fromCatalog && market::wallet().ownsDecor(p.kind,p.style)) ||
                   (!fromCatalog && !pendingStyle())) {
            if (!save()) {home();return;}
            gameUI::effect("Click-Button");
        }
        render();
        return;
    }
    if (cancelled || point.distance(start)>22) return;
    if (pressed>=0 && targets[pressed].box.containsPoint(controlPoint(point))) {
        auto tap=targets[pressed].tap;
        gameUI::effect("Click-Button");tap();
    } else if (overview && touchedRoom>=0) {
        if (!ice::roomUnlocked(touchedRoom,mapLevel)) {
            notice=tr(ice::roomSpecs[touchedRoom].name)+"  ·  "+clearLabel(touchedRoom);
            render();
            return;
        }
        roomId=touchedRoom;overview=false;drawer=false;home();
    } else if (!overview && !previewing() && viewportRect.containsPoint(point)) {
        if (page==Editor && !(draft==saved())) return;
        suggest(point,grabbed);
    }
}
