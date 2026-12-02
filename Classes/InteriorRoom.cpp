#include "InteriorRoom.h"
#include "Interface.h"
#include "RewardStore.h"
#include <algorithm>

USING_NS_CC;
namespace {
using gameUI::tr;
const char *slotKeys[] = {"roomChair","roomRug","roomLamp","roomArt"};
const char *styleKeys[] = {"roomPine","roomGlacier","roomEmber"};
const Rect frames[ice::decorSlots][ice::decorStyles] = {
    {{62,4,319,355},{472,3,310,355},{876,2,316,356}},
    {{19,385,387,205},{424,385,403,204},{840,387,393,205}},
    {{124,602,191,340},{526,598,201,346},{928,598,210,345}},
    {{41,968,347,265},{444,952,363,291},{849,957,374,285}}
};
// Bounds in chalet coordinates, ordered like the saved slots.
const Rect placements[] = {{170,614,267,304},{48,520,565,196},{479,662,175,313},{425,932,214,169}};
const int paintOrder[] = {3,1,2,0};
const Color4F navy(.055f,.19f,.28f,1), teal(.03f,.43f,.45f,1);
const Color4F paper(.97f,.97f,.93f,1), seafoam(.82f,.92f,.89f,1), white(1,1,1,1);
const Color3B ink(22,61,72), muted(65,99,105);
constexpr float tabX = 22, tabStep = 170, cardX = 22, cardStep = 228;
constexpr float cardY = 168, cardWidth = 220, cardHeight = 230;

Label *caption(Node *parent, const std::string &s,float size,float x,float y,float maxWidth,
               Color3B color = Color3B::WHITE) {
    auto text = gameUI::label(parent,s,size,x,y,color);
    text->setScale(std::min(1.f,maxWidth/std::max(1.f,text->getContentSize().width)));
    return text;
}
Sprite *furniture(Node *parent,int slot,int style,const Rect &bounds) {
    auto sprite = Sprite::create("interior/furniture.webp",frames[slot][style]);
    if (!sprite) return nullptr;
    const auto size = sprite->getContentSize();
    sprite->setScale(std::min(bounds.size.width/size.width,bounds.size.height/size.height));
    sprite->setPosition(bounds.getMidX(),bounds.getMidY());
    parent->addChild(sprite);
    return sprite;
}
ui::Layout *hit(const Size &size,const std::function<void()> &action) {
    auto area = ui::Layout::create();
    area->setContentSize(size);
    area->setTouchEnabled(true);
    area->addClickEventListener([action](Ref *) { action(); });
    return area;
}
void hotSpot(Node *parent,const Rect &r,const std::function<void()> &action) {
    auto area = hit(r.size,action);
    area->setPosition(r.origin);
    parent->addChild(area,5);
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
    furniture(item,0,0,{22,34,82,76});
    auto text=caption(item,tr("roomMap"),30,63,26,118);
    text->enableOutline(Color4B(73,44,31,255),3);
    return item;
}

InteriorRoom *InteriorRoom::create(int level,const std::function<void()> &back) {
    auto room=new (std::nothrow) InteriorRoom;
    if (!room || !room->init()) { CC_SAFE_DELETE(room); return nullptr; }
    room->autorelease();
    room->mapLevel=level;
    room->style=market::wallet().decorEquipped[0];
    room->build(back);
    room->render(false);
    return room;
}
void InteriorRoom::build(const std::function<void()> &back) {
    setContentSize({720,1280});setTouchEnabled(true);
    setBackGroundColorType(ui::Layout::BackGroundColorType::SOLID);
    setBackGroundColor(Color3B(16,56,72));
    auto chalet=Sprite::create("interior/chalet.jpg");
    if (chalet) {
        chalet->setScale(720.f/chalet->getContentSize().width);
        chalet->setPosition(360,865);addChild(chalet);
    }
    decor=Node::create();addChild(decor);
    for (int k:paintOrder) hotSpot(this,placements[k],[this,k]{selectSlot(k);});

    gameUI::panel(this,0,1178,720,102,navy,0);
    gameUI::panel(this,0,1175,720,3,Color4F(.82f,.66f,.37f,1),0);
    gameUI::panel(this,17,1197,67,64,teal,23);
    auto arrow=DrawNode::create();
    arrow->drawSegment({56,1242},{43,1229},4,white);
    arrow->drawSegment({43,1229},{56,1216},4,white);addChild(arrow);
    hotSpot(this,{8,1186,89,86},back);
    caption(this,tr("roomTitle"),39,323,1240,416);
    caption(this,tr("roomChalet"),23,323,1199,416,Color3B(165,215,212));
    gameUI::panel(this,536,1205,162,51,Color4F(.03f,.13f,.20f,1),25);
    coin(this,562,1231,17);
    balance=gameUI::label(this,"",27,635,1231,Color3B(255,220,110));

    gameUI::panel(this,0,0,720,508,paper,0);
    gameUI::panel(this,0,502,720,6,Color4F(.88f,.65f,.31f,1),0);
    controls=Node::create();addChild(controls);
    for (int i=0;i<ice::decorSlots;++i)
        hotSpot(this,{tabX+i*tabStep,414,162,72},[this,i]{selectSlot(i);});
    for (int i=0;i<ice::decorStyles;++i)
        hotSpot(this,{cardX+i*cardStep,cardY,cardWidth,cardHeight},[this,i]{preview(i);});
    hotSpot(this,{85,30,550,98},[this]{apply();});
}
void InteriorRoom::selectSlot(int next) {
    if (slot==next) return;
    gameUI::effect("Click-Button");
    slot=next; style=market::wallet().decorEquipped[slot]; saveFailed=false;
    render(false);
}
void InteriorRoom::preview(int next) {
    if (next==style) return;
    gameUI::effect("Click-Button");style=next;saveFailed=false;render(true);
}
void InteriorRoom::apply() {
    const auto &w=market::wallet();
    if (style==w.decorEquipped[slot]) return;
    if (!w.ownsDecor(slot,style) && (mapLevel<ice::decorUnlocks[style] || w.gold<ice::decorPrices[slot][style])) return;
    saveFailed=!market::change([this](ice::Rewards &r){return r.furnish(slot,style,mapLevel);});
    if (!saveFailed) gameUI::effect("Click-Button");
    render(!saveFailed);
}
void InteriorRoom::render(bool animate) {
    const auto &w=market::wallet();
    balance->setString(std::to_string(w.gold));
    balance->setScale(std::min(1.f,104.f/std::max(1.f,balance->getContentSize().width)));
    decor->removeAllChildren();controls->removeAllChildren();
    for (int k:paintOrder) {
        if (k==0) ellipse(decor,303,634,113,18,Color4F(.20f,.11f,.08f,.26f));
        if (k==2) ellipse(decor,568,675,52,10,Color4F(.20f,.11f,.08f,.24f));
        auto sprite=furniture(decor,k,k==slot?style:w.decorEquipped[k],placements[k]);
        if (sprite && k==slot && animate) {
            float target=sprite->getScale();
            sprite->setScale(target*.94f);
            sprite->runAction(EaseBackOut::create(ScaleTo::create(.23f,target)));
        }
    }
    for (int i=0;i<ice::decorSlots;++i) {
        const float x=tabX+i*tabStep;
        gameUI::panel(controls,x,421,162,62,i==slot?teal:seafoam,24);
        caption(controls,tr(slotKeys[i]),27,x+81,452,145,i==slot?Color3B::WHITE:ink);
    }
    for (int i=0;i<ice::decorStyles;++i) {
        const float x=cardX+i*cardStep;
        const bool selected=i==style, owned=w.ownsDecor(slot,i);
        gameUI::panel(controls,x,cardY-4,cardWidth,cardHeight,Color4F(.71f,.77f,.74f,1),23);
        gameUI::panel(controls,x,cardY,cardWidth,cardHeight,selected?teal:seafoam,23);
        gameUI::panel(controls,x+4,cardY+4,cardWidth-8,cardHeight-8,white,20);
        furniture(controls,slot,i,{x+12,cardY+82,cardWidth-24,135});
        caption(controls,tr(styleKeys[i]),28,x+cardWidth/2,cardY+56,cardWidth-16,ink);
        const std::string state=i==w.decorEquipped[slot]?tr("roomInUse"):owned?tr("owned"):
            mapLevel<ice::decorUnlocks[i]?tr("level")+" "+std::to_string(ice::decorUnlocks[i]):
            std::to_string(ice::decorPrices[slot][i])+" "+tr("coins");
        caption(controls,state,21,x+cardWidth/2,cardY+24,cardWidth-16,muted);
    }
    std::string action;
    bool enabled=false;
    const int price=ice::decorPrices[slot][style];
    if (style==w.decorEquipped[slot]) action=tr("roomInUse");
    else if (w.ownsDecor(slot,style)) {action=tr("roomUse");enabled=true;}
    else if (mapLevel<ice::decorUnlocks[style]) action=tr("unlockAt")+" "+std::to_string(ice::decorUnlocks[style]);
    else if (w.gold<price) action=tr("lowGold");
    else {action=tr("roomBuy")+"  ·  "+std::to_string(price)+" "+tr("coins");enabled=true;}
    gameUI::panel(controls,90,30,540,87,enabled?navy:seafoam,38);
    gameUI::panel(controls,90,36,540,87,enabled?teal:seafoam,38);
    caption(controls,action,32,360,80,496,enabled?Color3B::WHITE:muted);
    if (saveFailed) caption(controls,tr("roomSaveError"),20,360,144,660,Color3B(148,52,42));
}
