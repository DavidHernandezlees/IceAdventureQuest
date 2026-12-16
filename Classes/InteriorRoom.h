#pragma once
#include "RoomProjection.h"
#include "InteriorLayout.h"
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
    enum Page { Room, Catalog, Editor, Rooms, Ideas, Paper };
    struct Target {
        cocos2d::Rect box;
        std::function<void()> tap;
        int kind; // Only catalog tiles can be dragged into the scene.
    };
    void resize();
    void render();
    void shop(bool recommended);
    void suggest(cocos2d::Vec2 point,int hit);
    void showIdeas();
    void showPaper();
    void paperRow(float y);
    void openPaper(int pattern);
    void shopCard(int kind,int style,cocos2d::Rect box);
    void choose(int kind,int style);
    bool previewing() const {return page==Paper || page==Rooms;}
    bool overControls(cocos2d::Vec2 point) const;
    cocos2d::Vec2 controlPoint(cocos2d::Vec2 point) const;
    const ice::RoomDesign &saved() const;
    void togglePlan();
    void showCatalog();
    void drawPlan();
    void movePlan(float offset);
    void stepPlan(int step);
    void enterPlan(bool openShop);
    void header(bool compact=false);
    void roomControls();
    void popup(float w,float h);
    void closeButton(float x,float y);
    void showNotice();
    void drawFront(int id,const ice::RoomDesign &design);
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

    int mapLevel=1, shelf=0, selected=-1, finish=0;
    int relatedPiece=-1;
    bool recommended=false,wall=false;
    cocos2d::Vec2 suggestionPoint;
    std::vector<int> related;
    cocos2d::Node *controls=nullptr;
    Page page=Room;
    bool arranging=false;
    bool preset=false;
    int collection=0;
    std::function<void()> back;
    ice::RoomDesign draft;
    std::array<std::vector<ice::RoomDesign>,ice::houseRoomCount> histories;
    int roomId=0, touchedRoom=-1;
    bool overview=true;
    int focusRoom=0;
    bool swiping=false;
    interior::PlanLayout carousel{};
    std::array<cocos2d::Node *,5> circles{};
    float top=0;
    cocos2d::Rect viewportRect,display,safe,popupRect;
    cocos2d::Size previousSize;
    ResolutionPolicy previousPolicy=ResolutionPolicy::SHOW_ALL;

    ice::PlacedItem originalPiece{ice::Chair,360,112};
    std::string notice;
    cocos2d::Node *scene=nullptr;
    std::vector<cocos2d::Node *> pieces;
    std::vector<Target> targets;
    cocos2d::RefPtr<cocos2d::Node> planImage;
    int frontBackground=-1;
    int finger=-1, second=-1, pressed=-1, grabbed=-1;
    bool gesture=false;
    cocos2d::Vec2 primaryPoint;
    bool dragging=false, fromCatalog=false;
    cocos2d::Vec2 start, origin;
};
