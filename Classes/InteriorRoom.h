#pragma once
#include "RoomDesign.h"
#include "ui/UILayout.h"
#include <functional>

class InteriorRoom : public cocos2d::ui::Layout {
public:
    static InteriorRoom *create(int mapLevel, const std::function<void()> &back);
    static cocos2d::ui::Widget *mapButton(const std::function<void()> &open);
    bool goBack();
private:
    enum Page { Catalog, Editor, Rooms };
    struct Target {
        cocos2d::Rect box;
        std::function<void()> tap;
        int kind; // Only catalog tiles can be dragged into the scene.
    };
    void render();
    const ice::RoomDesign &saved() const;
    void drawPiece(int index);
    void switchView();
    void showCatalog();
    void showEditor();
    void showRooms();
    void button(cocos2d::Rect box,const std::string &text,bool active,std::function<void()> action);
    void home();
    void select(int index);
    bool add(ice::PlacedItem p, bool findSpace=true);
    void previewRoom(int theme,bool furnished);
    void adjust(int delta);
    bool save(int approvedCoins=0);
    void confirm(cocos2d::Rect box,const std::string &label);
    void undo();
    void listen();
    void begin(cocos2d::Vec2 point);
    void move(cocos2d::Vec2 point);
    void end(cocos2d::Vec2 point,bool cancelled);
    bool pendingStyle() const;

    int mapLevel=1, group=0, selected=-1;
    Page page=Catalog;
    bool preset=false;
    int collection=0;
    std::function<void()> back;
    ice::RoomDesign draft;
    std::array<std::vector<ice::RoomDesign>,4> histories;
    int roomId=0, touchedRoom=-1;
    bool overview=false;
    ice::PlacedItem originalPiece{ice::Chair,360,112};
    std::string notice;
    cocos2d::Node *scene=nullptr;
    std::vector<cocos2d::Node *> pieces;
    std::vector<Target> targets;

    int finger=-1, pressed=-1, grabbed=-1;
    bool dragging=false, fromCatalog=false;
    cocos2d::Vec2 start, origin;
};
