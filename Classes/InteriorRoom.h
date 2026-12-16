#pragma once
#include "RoomProjection.h"
#include "base/CCRefPtr.h"
#include "platform/CCGLView.h"
#include "ui/UILayout.h"
#include <functional>

class InteriorRoom : public cocos2d::ui::Layout {
public:
    static InteriorRoom *create(int mapLevel, const std::function<void()> &back);
    static cocos2d::ui::Widget *mapButton(const std::function<void()> &open);
    bool goBack();
    void onExit() override;
private:
    enum Page { Catalog, Editor, Rooms, Inventory };
    struct Target {
        cocos2d::Rect box;
        std::function<void()> tap;
        int kind; // Only catalog tiles can be dragged into the scene.
    };
    void render();
    const ice::RoomDesign &saved() const;
    void showResident();
    void togglePlan();
    void showCatalog();
    void catalogTile(int index,cocos2d::Rect bounds,bool full);
    void showInventory();
    bool expanded() const {return drawer || page!=Catalog;}
    void drawPlan();
    void drawFront();
    void releaseFrontRoom();
    cocos2d::Vec2 scenePoint(cocos2d::Vec2 point) const;
    void lift(cocos2d::Touch *touch,bool cancelled);
    void showEditor();
    void showRooms();
    void button(cocos2d::Rect box,const std::string &text,bool active,std::function<void()> action);
    void home();
    void select(int index);
    bool add(ice::PlacedItem p, bool findSpace=true);
    void previewRoom(int theme,bool furnished);
    void adjust(int delta);
    void rotateSelected();
    bool save(int approvedCoins=0);
    void confirm(cocos2d::Rect box,const std::string &label);
    void undo();
    void listen();
    void begin(cocos2d::Vec2 point);
    void move(cocos2d::Vec2 point);
    void end(cocos2d::Vec2 point,bool cancelled);
    bool pendingStyle() const;

    int mapLevel=1, shelf=0, inventoryPage=0, selected=-1;
    Page page=Catalog;
    bool preset=false;
    int collection=0;
    std::function<void()> back;
    ice::RoomDesign draft;
    std::array<std::vector<ice::RoomDesign>,ice::houseRoomCount> histories;
    int roomId=0, touchedRoom=-1;
    bool overview=true, drawer=false;
    float floorY=0,top=0;
    cocos2d::Rect viewportRect,display;
    cocos2d::Size previousSize;
    ResolutionPolicy previousPolicy=ResolutionPolicy::SHOW_ALL;

    ice::PlacedItem originalPiece{ice::Chair,360,112};
    std::string notice;
    cocos2d::Node *scene=nullptr;
    cocos2d::RefPtr<cocos2d::Node> resident;
    std::vector<cocos2d::Node *> pieces;
    std::vector<Target> targets;
    int frontBackground=-1;
    int finger=-1, second=-1, pressed=-1, grabbed=-1;
    bool gesture=false;
    cocos2d::Vec2 primaryPoint;
    bool dragging=false, fromCatalog=false;
    cocos2d::Vec2 start, origin;
};
