#pragma once
#include "Puzzle.h"
#include "cocos2d.h"
#include <functional>
#include <memory>
#include <map>
class GameScene : public cocos2d::Scene {
  public:
    static GameScene *createStage(int stage);

  private:
    bool start(int stage);
    void playBoardEntrance();
    void refresh();
    void refreshHint();
    void initScoreMeter();
    void updateScoreMeter(int score);
    void chooseBooster(int index);
    void showBoosterRefill(int index);
    cocos2d::DrawNode *scoreMask = nullptr;
    cocos2d::Label *boosterHint = nullptr;
    int visibleStars = -1, meterScore = -1;
    void drawPieces();
    cocos2d::Node *drawPiece(int index);
    void swapTiles(int a, int b);
    void cascade(int depth);
    void animateWave(const ice::Wave &wave, const std::function<void()> &next);
    void playBoardEffect(const std::string &file, int cellIndex, int z);
    void advanceVictory(const std::function<void()> &finish);
    bool skipVictory = false;
    void playCrushEffect(const ice::Crush &crush);
    void animateCollections(const ice::Wave &wave);
    void done();
    std::vector<icequest::Target> displayedGoals;
    int flying = 0;
    bool waitingForGoals = false;
    void dialog(bool finished);
    void playVictoryRide(cocos2d::Node *results, int stars, int before, int bonus);
    void hint();
    void showTutorial();
    int cellAt(const cocos2d::Vec2 &world) const;
    cocos2d::Vec2 center(int index) const;
    void select(int index);
    std::unique_ptr<ice::Puzzle> game;
    int booster = -1;
    int stage = 1, selected = -1, touched = -1;
    void update(float dt) override;
    float elapsed = 0, idle = 0;
    float cell = 0;
    int firstColumn = 0, lastRow = 0, visibleColumns = 0, visibleRows = 0;
    bool entering = true, busy = false, finishedDialog = false;
    cocos2d::Vec2 touchStart;
    cocos2d::Node *effects = nullptr;
    std::map<std::string, cocos2d::Data> effectFiles;
    cocos2d::Node *board = nullptr, *floor = nullptr, *gems = nullptr, *hud = nullptr,
                  *controls = nullptr, *modal = nullptr;
    cocos2d::Node *guide = nullptr;
    std::vector<cocos2d::Node *> sprites;
};
