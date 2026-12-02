#pragma once
#include "ui/UILayout.h"
#include <functional>

namespace cocos2d { class Label; }

class InteriorRoom : public cocos2d::ui::Layout {
public:
    static InteriorRoom *create(int mapLevel, const std::function<void()> &back);
    static cocos2d::ui::Widget *mapButton(const std::function<void()> &open);

private:
    void build(const std::function<void()> &back);
    void selectSlot(int slot);
    void preview(int style);
    void apply();
    void render(bool animate);
    int mapLevel = 1, slot = 0, style = 0;
    bool saveFailed = false;
    cocos2d::Node *decor = nullptr, *controls = nullptr;
    cocos2d::Label *balance = nullptr;
};
