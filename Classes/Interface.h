#pragma once
#include "Campaign.h"
#include "cocos2d.h"
namespace spine { class SkeletonAnimation; }
namespace gameUI {
spine::SkeletonAnimation *makePenguin(int pet);
cocos2d::Texture2D *setPenguinHat(spine::SkeletonAnimation *penguin, int hat,
                                  cocos2d::Texture2D *baseHat = nullptr);
int levelCount();
const ice::Level &levelAt(int stage);
std::string stageLabel(int stage);
int mapSlot(int stage);
std::string boardBackground(int stage);
std::string tr(const std::string &key);
std::string lang();
const char *font();
void language(const std::string &id);
cocos2d::Label *label(cocos2d::Node *parent, const std::string &value, float size, float x, float y,
                      cocos2d::Color3B color = cocos2d::Color3B::WHITE);
cocos2d::Sprite *picture(cocos2d::Node *parent, const std::string &file, float x, float y, float w,
                         float h = 0);
cocos2d::DrawNode *panel(cocos2d::Node *parent, float x, float y, float w, float h,
                         cocos2d::Color4F fill, float radius = 24);
cocos2d::MenuItem *button(cocos2d::Node *parent, const std::string &text, float x, float y, float w,
                          float h, const std::function<void()> &action, bool primary = false);
void music(bool map);
void effect(const std::string &file);
bool musicEnabled();
bool effectsEnabled();
void setAudio(bool musicOn, bool effectsOn);
bool sound();
void toggleSound();
int unlocked();
int best(int stage, const char *field);
void saveWin(int stage, int stars, int score);
void go(cocos2d::Scene *scene);
} // namespace gameUI
