#include "InteriorRoom.h"
#include "InteriorView.h"
#include "InteriorShop.h"
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
#include "platform/android/jni/JniHelper.h"
#endif
#include "HouseShell.h"
#include "Interface.h"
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
const char *styleKeys[] = {"roomPine","roomGlacier","roomEmber","roomLuxe"};
const Color4F navy(.124f,.195f,.176f,1), teal(.197f,.355f,.30f,1);
const Color4F paper(.965f,.949f,.910f,1), seafoam(.856f,.87f,.812f,1), white(1,.995f,.976f,1);
const Color3B ink(41,57,51), muted(70,86,75);
std::string clearLabel(int id) {
    return tr("roomClear")+" "+std::to_string(ice::roomSpecs[id].clearLevel);
}
// Draw at a fixed size inside the scaled globe so the lock and its level
// remain legible on neighboring rooms as well as on the selected room.
void padlock(Node *parent) {
    auto arch=DrawNode::create();
    parent->addChild(arch);
    const Color4F shadow(.44f,.21f,.10f,1), gold(1,.74f,.09f,1);
    for(int pass=0;pass<2;++pass) {
        Vec2 last(20,9);
        for(int i=0;i<=20;++i) {
            float angle=i*3.14159265f/20;
            Vec2 next(20*std::cos(angle),25+20*std::sin(angle));
            arch->drawSegment(last,next,pass?5:8,pass?white:shadow);
            last=next;
        }
        arch->drawSegment(last,{-20,9},pass?5:8,pass?white:shadow);
    }
    gameUI::panel(parent,-36,-28,72,49,shadow,11);
    gameUI::panel(parent,-33,-24,66,42,gold,9);
    gameUI::panel(parent,-30,6,60,10,Color4F(1,.91f,.45f,1),5);
    auto key=DrawNode::create();
    key->drawDot({0,0},7,shadow);
    key->drawSegment({0,0},{0,-13},4,shadow);
    parent->addChild(key);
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
    interior::thumbnail(item,ice::Cloud,0,{19,37,88,70});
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
    overview=!overview;focusRoom=roomId;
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
    gesture=dragging=fromCatalog=swiping=false;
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
    interior::releaseFurniturePages(true);
    ui::Layout::onExit();
    auto view=Director::getInstance()->getOpenGLView();
    view->setDesignResolutionSize(previousSize.width,previousSize.height,previousPolicy);
}
void InteriorRoom::home() {
    draft=saved();
    selected=-1;
    page=Room;
    render();
}
bool InteriorRoom::goBack() {
    if (gesture) {finger=second=-1;gesture=false;return true;}
    if (finger!=-1) {
        end(start,true);
        finger=-1;
        return true;
    }
    if (page!=Room) { home();return true; }
    if (overview) return false;
    togglePlan();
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
    if (page!=Editor || selected!=index) { draft=saved();arranging=false; }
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
    arranging=false;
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
Vec2 InteriorRoom::scenePoint(Vec2 p) const {
    return (p-viewportRect.origin-scene->getPosition())/scene->getScale();
}
void InteriorRoom::releaseFrontRoom() {
    if (frontBackground<0) return;
    Director::getInstance()->getTextureCache()->removeTextureForKey(
        "interior/front/room"+std::to_string(frontBackground)+".webp");
    frontBackground=-1;
}
void InteriorRoom::drawFront(int id,const ice::RoomDesign &design) {
    const float unit=scene->getScale()*interior::frontWidth/720;
    const Rect visible(-scene->getPositionX()/unit,-scene->getPositionY()/unit,
                       viewportRect.size.width/unit,viewportRect.size.height/unit);
    interior::frontRoom(scene,id,design.theme,design.wallpaper,visible);
    frontBackground=interior::backdropId(id);
    if (!overview && selected>=0) {
        // A rug remains below other furniture. Dim just the shell in that case.
        const bool rug=ice::furnishings[design.pieces[selected].kind].placement=='r';
        auto shade=DrawNode::create();
        scene->addChild(shade,rug?0:9000);
        shade->drawSolidRect(scenePoint(viewportRect.origin),
                             scenePoint({viewportRect.getMaxX(),viewportRect.getMaxY()}),
                             Color4F(.035f,.09f,.085f,.32f));
    }
    for (int i=0;i<int(design.pieces.size());++i) {
        bool active=!overview && i==selected;
        auto node=interior::frontPiece(scene,design.pieces[i],id,active,
                         !active || ice::canPlace(design,i,id));
        if (!overview) pieces.push_back(node);
    }
}
namespace {
std::array<int,ice::houseRoomCount> planOrder() {
    std::array<int,ice::houseRoomCount> order;
    for(int i=0;i<ice::houseRoomCount;++i) order[i]=i;
    std::stable_sort(order.begin(),order.end(),[](int a,int b) {
        return ice::roomSpecs[a].clearLevel<ice::roomSpecs[b].clearLevel;
    });
    return order;
}
int planNeighbor(int id,int step) {
    static const auto order=planOrder();
    int index=int(std::find(order.begin(),order.end(),id)-order.begin());
    return order[(index+ice::houseRoomCount*2+step)%ice::houseRoomCount];
}
const Color4B blueEdge(20,70,138,255);
void globeFrame(Node *item,float radius,bool active) {
    auto frame=DrawNode::create();
    item->addChild(frame);
    auto ring=[&](float y,float size,Color4F color) {
        frame->drawSolidCircle({0,y*radius},radius*size,0,112,color);
    };
    ring(-.055f,1.015f,{.035f,.13f,.35f,.23f});
    ring(-.022f,1,{.08f,.32f,.63f,1});
    ring(0,1,white);
    ring(-.009f,.976f,active?Color4F(.90f,.40f,.035f,1):Color4F(.10f,.57f,.89f,1));
    ring(.009f,.968f,active?Color4F(1,.79f,.13f,1):Color4F(.42f,.89f,1,1));
    ring(.028f,.945f,active?Color4F(1,.95f,.59f,1):Color4F(.83f,.99f,1,1));
    ring(0,.922f,{.11f,.30f,.51f,1});
    // Glass highlights on the lip, outside the furniture stencil.
    auto glints=DrawNode::create();
    item->addChild(glints,2);
    glints->setScale(radius);
    for(float a:{2.36f,.68f}) {
        Vec2 p(.956f*std::cos(a),.956f*std::sin(a));
        const float r=a>1?.086f:.056f;
        for(int i=0;i<4;++i) {
            Vec2 u(i%2?0:r,i%2?r:0),v(-u.y,u.x);
            if(i>=2) {u=-u;v=-v;}
            const Vec2 inner=p+(u+v)*.21f;
            glints->drawTriangle(p,p+u,inner,white);
            glints->drawTriangle(p,inner,p+v,white);
        }
    }
}
void chevron(Node *parent,float x,float y,int direction) {
    ellipse(parent,x,y-3,36,36,Color4F(.04f,.24f,.56f,.83f));
    ellipse(parent,x,y,36,36,white);
    ellipse(parent,x,y,32,32,Color4F(.04f,.49f,.86f,1));
    ellipse(parent,x,y+6,28,25,Color4F(.13f,.74f,.98f,1));
    auto icon=DrawNode::create();
    parent->addChild(icon,4);
    for(float dy:{-12.f,12.f})
        icon->drawSegment({x-6*direction,y+dy},{x+6*direction,y},4,white);
}
}

void InteriorRoom::movePlan(float offset) {
    for(int i=-2;i<=2;++i) {
        auto item=circles[i+2];
        float dx=i*spacing+offset;
        item->setPosition(safe.getMidX()+dx,rowY);
        // Taper the outer previews away as the next neighbor slides in.
        const float distance=std::abs(dx)/spacing;
        item->setVisible(distance<2);
        const float scale=distance<=1 ? 1-.34f*distance : .66f*(2-distance);
        item->setScale(std::max(.001f,scale));
    }
}
void InteriorRoom::stepPlan(int step) {
    // Slide from the current drag position. Keep the layout in sync
    // with the focused room even if rotation interrupts the transition.
    const float offset=circles[2]->getPositionX()-safe.getMidX();
    if (step!=0) {
        focusRoom=planNeighbor(focusRoom,step);
        render();
    } else if (offset==0) {
        return;
    }
    const float from=offset+step*spacing;
    movePlan(from);
    controls->runAction(EaseSineOut::create(ActionFloat::create(.18f,from,0,
        [this](float x){movePlan(x);})));
}
void InteriorRoom::enterPlan(bool openShop) {
    if (!ice::roomUnlocked(focusRoom,mapLevel)) {
        movePlan(0);
        auto c=circles[2];
        c->runAction(Sequence::create(MoveBy::create(.055f,{7,0}),MoveBy::create(.11f,{-14,0}),
                                      MoveBy::create(.055f,{7,0}),nullptr));
        return;
    }
    roomId=focusRoom;
    overview=false;
    if (openShop) shop(false);
    else home();
}
void InteriorRoom::drawPlan() {
    const auto size=safe.size;
    const float scale=std::min(1.22f,std::min(size.width/720,size.height/800));
    controls->setScale(scale);
    controls->setPosition(safe.getMidX()-360*scale,safe.getMinY());
    top=size.height/scale-96;
    viewportRect=safe;
    const bool compact=top<1100;
    // On wide phones flank the previews with the two actions so that the
    // central furniture stays above the controls. In portrait stack them.
    const float width=size.width/scale;
    const bool flank=width>=1280 && compact;
    // In portrait reserve the space up to the front edge of the starter rug
    // for the controls, including the room name above the selected preview.
    const float floorY=(scene->getPositionY()+210*scene->getScale()-safe.getMinY())/scale;
    const float r=compact?(top+96)*.134f:
        std::max(130.f,std::min(width*.286f,(floorY-370)*.5f));
    radius=r*scale;
    spacing=std::max(radius*(flank?2.51f:compact?2.34f:2.11f),radius*1.66f+88*scale);
    const float center=r+(flank?108:compact?194:285);
    rowY=safe.getMinY()+center*scale;

    // Preserve the fabric and wallpaper colours above the navigation.
    auto shade=LayerGradient::create(Color4B(13,26,38,0),Color4B(13,26,38,65));
    shade->setContentSize(display.size);
    addChild(shade);

    auto order=planOrder();
    header(compact);
    for(int i=-2;i<=2;++i) {
        int id=planNeighbor(focusRoom,i);
        auto item=Node::create();circles[i+2]=item;
        addChild(item,1);
        const bool open=ice::roomUnlocked(id,mapLevel);
        globeFrame(item,radius,i==0);
        auto mask=DrawNode::create();
        mask->drawSolidCircle(Vec2::ZERO,radius*.904f,0,112,white);
        auto disc=ClippingNode::create(mask);item->addChild(disc);
        ellipse(disc,0,0,radius,radius,Color4F(.80f,.91f,.98f,1));
        auto layer=Node::create();disc->addChild(layer,1);
        auto rect=interior::planRoom(id);
        // Cover the circular window without stretching the room or its contents.
        const float k=1.85f*radius/std::min(rect.size.width,rect.size.height);
        layer->setPosition(-rect.getMidX()*k,-rect.getMidY()*k);
        layer->setScale(k);
        const auto &design=market::wallet().room(id);
        interior::floorPlan(layer,id,design.theme);
        for(const auto &p:design.pieces) interior::planPiece(layer,p,id);
        if (!open) {
            auto tint=Node::create();disc->addChild(tint,3);
            ellipse(tint,0,0,radius,radius,Color4F(.045f,.13f,.30f,.49f));
            auto lock=Node::create();tint->addChild(lock);
            lock->setScale(radius/162.f);
            padlock(lock);
            // Portrait leaves just the edge of each adjacent preview visible.
            if (i==0 || spacing+.46f*radius<=size.width*.5f)
                caption(lock,flank && i==0?clearLabel(id):tr("level")+" "+std::to_string(ice::roomSpecs[id].clearLevel),
                        31,0,-55,209)->enableOutline(blueEdge,3);
        }
    }
    movePlan(0);
    const float dots=center-r-(compact?56:60);
    gameUI::panel(controls,227,dots-19,266,38,Color4F(.04f,.22f,.50f,.60f),19);
    for(int j=0;j<ice::houseRoomCount;++j) {
        const bool active=order[j]==focusRoom;
        float x=360+(j-(ice::houseRoomCount-1)*.5f)*35;
        if(active) gameUI::panel(controls,x-13,dots-7,26,14,Color4F(1,.84f,.19f,1),7);
        else ellipse(controls,x,dots,6,6,white);
    }
    const float title=compact?center-r-4:center+r+52;
    caption(controls,tr(ice::roomSpecs[focusRoom].name),compact?44:55,360,title,552)
        ->enableOutline(blueEdge,4);
    if (!compact) caption(controls,tr("roomSwipe"),28,360,dots-60,630)->enableOutline(blueEdge,3);
    for(int sign:{-1,1}) {
        const float x=360+sign*(r+48);
        chevron(controls,x,center,sign);
        targets.push_back({{x-43,center-46,86,92},[this,sign]{stepPlan(sign);},-1});
    }
    const float y=flank?88:compact?65:79;
    if (ice::roomUnlocked(focusRoom,mapLevel)) {
        for(bool shop:{false,true}) {
            const float w=flank?std::min(324.f,width*.5f-368):324;
            const float offset=flank?std::min(width*.5f-w*.5f-28,548.f):170.f;
            const float x=360+(shop?offset:-offset);
            gameUI::picture(controls,shop?"btn_6.png":"btn_8.png",x,y,w+30,113);
            caption(controls,tr(shop?"roomShop":"roomEnter"),34,x,y+5,w-44)
                ->enableOutline(shop?blueEdge:Color4B(28,112,5,255),3);
            targets.push_back({{x-w*.5f,y-49,w,98},[this,shop]{enterPlan(shop);},-1});
        }
    } else if (!flank) {
        gameUI::picture(controls,"btn_8_gray.png",360,y,402,113);
        caption(controls,clearLabel(focusRoom),34,360,y+5,322)->enableOutline(Color4B(46,68,93,255),3);
    }
}
void InteriorRoom::header(bool compact) {
    const float inset=std::max(0.f,safe.size.width/(2*controls->getScale())-376);
    if (overview) {
        auto cache=SpriteFrameCache::getInstance();
        cache->addSpriteFramesWithFile("images/img_new.plist");
        auto ribbon=Sprite::createWithSpriteFrameName("images/new/daily_Text.png");
        ribbon->setScale(compact?.51f:.76f);
        const float y=compact?top+38:top-60;
        ribbon->setPosition(360,y);
        controls->addChild(ribbon);
        caption(controls,tr("roomPlan"),compact?38:52,360,y+(compact?10:16),compact?219:324)
            ->enableOutline(Color4B(196,25,47,255),3);
        chevron(controls,52-inset,top+44,-1);
        targets.push_back({{10-inset,top+3,84,83},back,-1});
    } else {
        gameUI::panel(controls,-inset,top+3,365,90,navy,30);
        button({14-inset,top+13,70,70},"",true,back);
        auto arrow=DrawNode::create();
        arrow->setPositionX(-inset);
        arrow->drawSegment({55,top+61},{42,top+48},4,white);
        arrow->drawSegment({42,top+48},{55,top+35},4,white);controls->addChild(arrow);
        caption(controls,tr(ice::roomSpecs[roomId].name),32,223-inset,top+63,275);
        caption(controls,tr(themes[draft.theme]),21,223-inset,top+27,275,Color3B(232,212,174));
    }
    if (!overview && !histories[roomId].empty())
        button({389+inset,top+18,100,60},tr("roomUndo"),true,[this]{undo();});
    gameUI::panel(controls,510+inset,top+21,189,54,
                  overview?Color4F(.035f,.19f,.45f,.84f):Color4F(.064f,.117f,.109f,1),25);
    coin(controls,541+inset,top+48,17);
    caption(controls,std::to_string(market::wallet().gold),27,638+inset,top+48,110,Color3B(255,220,110));
}
void InteriorRoom::roomControls() {
    const float scale=std::min(.95f,std::min(safe.size.width/752,safe.size.height/900));
    controls->setScale(scale);
    controls->setPosition(safe.getMidX()-360*scale,safe.getMinY()+16*scale);
    top=safe.size.height/scale-128;
    header();
    gameUI::panel(controls,0,-5,720,94,Color4F(.08f,.14f,.12f,.21f),32);
    gameUI::panel(controls,0,0,720,94,paper,32);
    button({14,14,211,66},tr("roomPlan"),false,[this]{togglePlan();});
    button({237,14,245,66},tr("roomShop"),true,[this]{shop(false);});
    button({494,14,212,66},tr("roomSettings"),false,[this]{collection=0;previewRoom(draft.theme,false);});
}
void InteriorRoom::popup(float w,float h) {
    interior::Focus focus{};
    auto model=selected<0?nullptr:pieces[selected]->getChildByName("model");
    if (model) {
        const auto box=model->getBoundingBox();
        const float scale=scene->getScale();
        const auto pos=viewportRect.origin+scene->getPosition()-safe.origin+
                       (pieces[selected]->getPosition()+box.origin)*scale;
        focus={pos.x,pos.y,pos.x+box.size.width*scale,pos.y+box.size.height*scale};
    }
    const auto card=interior::popup(safe.size.width,safe.size.height,w,h,model?&focus:nullptr);
    popupRect={safe.getMinX()+card.x,safe.getMinY()+card.y,w*card.scale,h*card.scale};
    controls->setPosition(popupRect.origin);
    controls->setScale(card.scale);
    for (int n=3;n>=1;--n)
        gameUI::panel(controls,-n*2.f,-n*5.f,w+4*n,h+4*n,Color4F(.05f,.10f,.09f,.085f),30+2*n);
    gameUI::panel(controls,0,0,w,h,paper,30);
    using interior::Side;
    if (card.side!=Side::None) {
        const auto mid=controlPoint(safe.origin+Vec2(focus.left+focus.right,focus.bottom+focus.top)*.5f);
        const bool vertical=card.side==Side::Above || card.side==Side::Below;
        const float x=vertical?std::min(w-44,std::max(44.f,mid.x)):(card.side==Side::Left?w:0);
        const float y=vertical?(card.side==Side::Below?h:0):std::min(h-44,std::max(44.f,mid.y));
        const Vec2 base(x,y),along=vertical?Vec2(16,0):Vec2(0,16);
        const Vec2 normal=vertical?Vec2(0,y?1:-1):Vec2(x?1:-1,0);
        auto tip=DrawNode::create();
        tip->drawTriangle(base-along-normal,base+along-normal,base+normal*14,paper);
        controls->addChild(tip);
    }
    // Keep the balance visible for purchases, away from the editor.
    const float x=safe.getMaxX()-186,y=safe.getMaxY()-70;
    if (page!=Paper && notice.empty() && !popupRect.intersectsRect({x-16,y-16,205,88})) {
        auto balance=Node::create();
        addChild(balance,2);
        gameUI::panel(balance,x,y,170,54,navy,27);
        coin(balance,x+28,y+27,16);
        caption(balance,std::to_string(market::wallet().gold),26,x+107,y+27,105,Color3B(255,220,110));
    }
}
void InteriorRoom::closeButton(float x,float y) {
    ellipse(controls,x,y,23,23,seafoam);
    auto cross=DrawNode::create();
    for (int d:{-1,1}) cross->drawSegment({x-8,y-8*d},{x+8,y+8*d},2.7f,navy);
    controls->addChild(cross);
    targets.push_back({{x-33,y-33,66,66},[this]{home();},-1});
}
void InteriorRoom::showNotice() {
    if (notice.empty()) return;
    auto toast=Node::create();
    addChild(toast,10);
    const float scale=std::min(1.f,safe.size.width/720);
    toast->setScale(scale);
    const bool below=page!=Room && popupRect.getMaxY()>safe.getMaxY()-100;
    toast->setPosition(safe.getMidX(),below?safe.getMinY()+60:safe.getMaxY()-(page==Room?160:62));
    gameUI::panel(toast,-338,-32,676,64,navy,20);
    caption(toast,notice,25,0,0,644);
    toast->runAction(Sequence::create(DelayTime::create(2.4f),RemoveSelf::create(),nullptr));
    notice.clear();
}
void InteriorRoom::render() {
    pieces.clear();targets.clear();scene=nullptr;removeAllChildren();
    scheduleOnce([](float){interior::releaseFurniturePages(false);},.18f,"trimFurniturePages");
    if (frontBackground!=interior::backdropId(overview?int(ice::Lounge):roomId)) releaseFrontRoom();
    popupRect=Rect::ZERO;
    controls=Node::create();
    addChild(controls,3);

    // The room always fills the same viewport. The safe area constrains
    // controls only, so opening an editor never moves a piece under a finger.
    viewportRect=display;
    auto frame=interior::frontFrame(display.size.width,display.size.height);
    if (overview) {
        // Put the seating above the carousel, within the existing shell.
        const float half=display.size.height/(2*frame.scale);
        const float extra=std::max(0.f,half-1040.f);
        frame.cy=std::max(interior::shellCenterY-interior::shellHeight*.5f+half,
                          625.f-.235f*half-.32f*extra);
    }
    scene=Node::create();addChild(scene);
    scene->setScale(frame.scale);
    scene->setPosition(frame.left(display.size.width),frame.bottom(display.size.height));
    if (overview) {
        static const auto lounge=ice::planBackdrop();
        drawFront(ice::Lounge,lounge);
        drawPlan();
        return;
    }
    drawFront(roomId,draft);
    switch (page) {
        case Room: roomControls(); break;
        case Catalog: popup(720,558); showCatalog(); break;
        case Ideas: popup(720,470); showIdeas(); break;
        case Paper: popup(620,276); showPaper(); break;
        case Editor: popup(interior::itemWidth,interior::itemHeight); showEditor(); break;
        case Rooms: popup(620,preset?316:252); showRooms(); break;
    }
    showNotice();
}
Vec2 InteriorRoom::controlPoint(Vec2 p) const {
    return (p-controls->getPosition())/controls->getScale();
}
bool InteriorRoom::overControls(Vec2 point) const {
    if (page!=Room) return popupRect.containsPoint(point);
    const auto at=controlPoint(point);
    return Rect(0,0,720,94).containsPoint(at) || at.y>top;
}
void InteriorRoom::shop(bool picks) {
    if (!picks) {related.clear();relatedPiece=-1;}
    if (picks && related.empty()) related=interior::suggestions(roomId,-1,false);
    recommended=picks;
    finish=0;shelf=0;page=Catalog;selected=-1;
    draft=saved();
    render();
}
void InteriorRoom::suggest(Vec2 point,int hit) {
    draft=saved();
    page=Ideas;selected=-1;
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
    std::vector<int> items;
    if (recommended) items=related;
    else items.assign(ice::shelfOrder,ice::shelfOrder+ice::decorSlots);
    if (finish==ice::luxeStyle)
        items.erase(std::remove_if(items.begin(),items.end(),[](int k){return ice::luxeIndex(k)<0;}),items.end());
    const int total=int(items.size());
    const int pages=std::max(1,(total+shelfSize-1)/shelfSize);
    caption(controls,tr("roomShop"),32,167,513,310,ink);
    if (!pieces.empty())
        button({334,482,200,60},tr("roomPlaced")+" ("+std::to_string(pieces.size())+")",false,[this]{select(0);});
    button({546,482,160,60},tr("roomDone"),false,[this]{home();});
    button({14,409,213,59},tr("roomBrowse"),!recommended,[this]{shop(false);});
    button({239,409,226,59},tr("roomPicks"),recommended,[this]{shop(true);});
    button({477,409,229,59},tr("roomWallpaper"),false,[this]{openPaper(saved().wallpaper);});
    for (int i=0;i<shelfSize && shelf*shelfSize+i<total;++i) {
        const int n=shelf*shelfSize+i;
        shopCard(items[n],finish,{14.f+(i%4)*175,257.f-(i/4)*144,166,137});
    }
    button({14,22,67,68},"<",false,pages>1?std::function<void()>([this,pages]{shelf=(shelf+pages-1)%pages;render();}):nullptr);
    const int finishes=std::any_of(items.begin(),items.end(),[](int k){return ice::luxeIndex(k)>=0;})?
        ice::decorStyles:ice::luxeStyle;
    for (int style=0;style<finishes;++style)
        button({94.f+style*106,22,100,68},tr(styleKeys[style]),style==finish,[this,style] {
            if (style==ice::luxeStyle || finish==ice::luxeStyle) shelf=0;
            finish=style;render();
        });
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
    const char *names[]={"paperOriginal","paperSage","paperDune","paperBlue","paperRose","paperSilk"};
    const bool compact=page==Paper;
    for(int i=0;i<ice::wallpaperCount;++i) {
        const float x=compact?20+98*i:14+116*i;
        const float w=compact?90:110,h=compact?112:150;
        Rect box(x,y,w,h);
        card(controls,box,draft.wallpaper==i);
        interior::wallpaperSample(controls,i,{x+9,y+39,w-18,h-49});
        caption(controls,tr(names[i]),22,x+w*.5f,y+21,w-12,ink);
        targets.push_back({box,[this,i]{openPaper(i);},-1});
    }
}
void InteriorRoom::showPaper() {
    caption(controls,tr("roomWallpaper"),29,310,239,442,ink);
    closeButton(580,239);
    paperRow(92);
    confirm({20,16,580,61},tr("roomApply"));
}
void InteriorRoom::showRooms() {
    const float row=preset?64:0;
    button({20,row+178,247,58},tr("roomKeep"),!preset,[this]{previewRoom(draft.theme,false);});
    button({279,row+178,262,58},tr("roomPreset"),preset,[this]{previewRoom(draft.theme,true);});
    closeButton(580,row+207);
    for (int i=0;i<ice::themeCount;++i) {
        const float x=20+118*i;
        const Rect box(x,row+88,108,78);
        card(controls,box,i==draft.theme);
        interior::swatch(controls,i,{x+9,row+96,90,62});
        targets.push_back({box,[this,i]{previewRoom(i,preset);},-1});
    }
    if (preset) {
        for (int i=0;i<ice::luxeStyle;++i) {
            button({20.f+i*197,88,186,53},tr(styleKeys[i]),collection==i,[this,i] {
                collection=i;
                previewRoom(draft.theme,true);
            });
        }
    }
    caption(controls,tr(themes[draft.theme]),26,121,47,201,ink);
    confirm({230,16,370,61},tr(preset?"roomReplace":"roomApply"));
}
void InteriorRoom::showEditor() {
    const auto &p=draft.pieces[selected];
    const auto &wallet=market::wallet();
    const bool fresh=selected>=int(saved().pieces.size());
    const bool pending=!(draft==saved());
    auto title=caption(controls,tr(ice::furnishings[p.kind].name),31,24,254,279,ink);
    title->setAnchorPoint({0,.5f});
    if (!pending && pieces.size()>1) {
        button({312,229,104,50},tr("roomNext"),false,[this]{select((selected+1)%pieces.size());});
    } else if (pending) caption(controls,tr("roomPreview"),21,363,254,110,muted);
    closeButton(460,254);
    if (arranging) {
        button({18,160,62,57},"-",false,[this]{adjust(-10);});
        caption(controls,std::to_string(p.scale)+"%",24,123,188,79,ink);
        button({165,160,62,57},"+",false,[this]{adjust(10);});
        button({238,160,89,57},tr("roomFlip"),p.flipped,[this]{adjust(0);});
        button({338,160,144,57},tr("roomRotate")+" "+std::to_string(p.turns*90)+"\xC2\xB0",
               false,[this]{rotateSelected();});
        if (!pending) {
            button({18,90,105,58},tr("roomCopy"),false,[this] {
                auto copy=draft.pieces[selected];
                copy.x+=copy.x>360?-78:78;
                copy.y-=30;
                add(copy);
            });
            button({134,90,139,58},tr("roomStore"),false,[this] {
                draft.pieces.erase(draft.pieces.begin()+selected);
                save();home();
            });
            button({284,90,198,58},tr("roomPicks"),false,[this] {
                suggest(viewportRect.origin+scene->getPosition()+
                        pieces[selected]->getPosition()*scene->getScale(),selected);
            });
        } else caption(controls,tr("roomDrag"),23,250,119,453,muted);
    } else {
        const int count=ice::finishCount(p.kind);
        const float step=474.f/count;
        for (int i=0;i<count;++i) {
            const float x=18+step*i;
            const Rect box(x,90,step-10,128);
            card(controls,box,p.style==i);
            interior::thumbnail(controls,p.kind,i,{x+9,143,step-28,66});
            caption(controls,tr(styleKeys[i]),23,box.getMidX(),131,step-22,ink);
            std::string status;
            if (!fresh && saved().pieces[selected].style==i) status=tr("roomInUse");
            else if (wallet.ownsDecor(p.kind,i)) status=tr("owned");
            else if (mapLevel<ice::decorUnlocks[i]) status=tr("level")+" "+std::to_string(ice::decorUnlocks[i]);
            else status=std::to_string(ice::decorPrice(p.kind,i))+" "+tr("coins");
            caption(controls,status,19,box.getMidX(),108,step-22,muted);
            targets.push_back({box,[this,i]{draft.pieces[selected].style=i;render();},-1});
        }
    }
    button({18,17,170,60},tr(arranging?"roomFinishes":"roomArrange"),false,[this] {
        arranging=!arranging;render();
    });
    confirm({200,17,282,60},tr(fresh?"roomPlace":"roomUse"));
}

void InteriorRoom::confirm(Rect box,const std::string &label) {
    if (draft==saved()) {
        button(box,tr("roomDone"),true,[this]{home();});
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
        if (save(price) && previewing()) home();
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
            if (dragging || swiping) end(primaryPoint,true);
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
    if (!overview && overControls(point)) return;
    if (overview) {
        controls->stopAllActions();
        for(auto item:circles) item->stopAllActions();
        movePlan(0);
        swiping=true;
        const float dx=point.x-safe.getMidX(),dy=point.y-rowY;
        if (dx*dx+dy*dy<=radius*radius) touchedRoom=focusRoom;
        return;
    }
    const Vec2 local=scenePoint(point);
    int best=-1;
    for (int i=0;i<int(pieces.size());++i) {
        auto node=pieces[i];
        auto sprite=node->getChildByName("model");
        if (!sprite) continue;
        auto box=sprite->getBoundingBox();
        const float pad=8/scene->getScale();
        Rect hit(box.origin.x-pad,box.origin.y-pad,box.size.width+2*pad,box.size.height+2*pad);
        // Use visible depth so a rug never steals a tap on furniture above it.
        const int z=node->getLocalZOrder();
        if (hit.containsPoint(node->convertToNodeSpace(scene->convertToWorldSpace(local))) && z>=best) {
            best=z;grabbed=i;
        }
    }
}
void InteriorRoom::move(Vec2 point) {
    if (overview) {
        if (swiping && std::abs(point.x-start.x)>std::abs(point.y-start.y))
            movePlan(std::max(-spacing,std::min(spacing,point.x-start.x)));
        return;
    }
    if (previewing()) return;
    if (!dragging) {
        if (point.distance(start)<12) return;
        if (pressed>=0 && targets[pressed].kind>=0 &&
            viewportRect.containsPoint(point) && !popupRect.containsPoint(point)) {
            const int kind=targets[pressed].kind;
            pressed=-1;
            if (!add(ice::PlacedItem(kind,360,112,100,finish),false)) return;
            grabbed=selected;fromCatalog=true;
        } else if (grabbed>=0 && (page==Room || page==Editor)) {
            if (grabbed!=selected && !(draft==saved())) return;
            select(grabbed);
            origin=pieces[grabbed]->getPosition();
        } else return;
        controls->setVisible(false);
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
    if (overview && swiping) {
        swiping=false;
        const auto delta=point-start;
        int step=cancelled?0:interior::swipeStep(delta.x,delta.y,spacing);
        if (!cancelled && delta.length()<22) {
            if (touchedRoom>=0) {enterPlan(false);return;}
            for(int sign:{-1,1}) {
                const auto side=circles[2+sign];
                if (start.distance(side->getPosition())<=radius*side->getScale()) step=sign;
            }
        }
        stepPlan(step);
        return;
    }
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
    if (pressed>=0) {
        if (targets[pressed].box.containsPoint(controlPoint(point))) {
            auto tap=targets[pressed].tap;
            gameUI::effect("Click-Button");tap();
        }
        return;
    }
    if (overview || !viewportRect.containsPoint(point) || !viewportRect.containsPoint(start)) return;
    // Taps on a gap between controls must not pass through to furniture.
    if (overControls(start) || overControls(point)) return;
    if (grabbed>=0) {
        if (selected!=grabbed) select(grabbed);
    } else if (page!=Room) home();
    else suggest(point,-1);
}
