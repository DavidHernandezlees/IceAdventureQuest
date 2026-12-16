#include "GameScene.h"
#include "RewardStore.h"
#include "Interface.h"
#include "MainMenuScene.h"
#include "editor-support/cocostudio/ActionTimeline/CSLoader.h"
#include "editor-support/cocostudio/ActionTimeline/CCActionTimeline.h"
#include "ui/CocosGUI.h"
#include "editor-support/spine/SkeletonAnimation.h"
#include <limits>
#include <algorithm>
#include <chrono>
#include <cmath>
USING_NS_CC;
using ice::Power;
namespace {
constexpr float meterStarScale = .68f;

ParticleSystemQuad *starParticles(Node *parent, const char *file, Vec2 position) {
    auto particles = ParticleSystemQuad::create(file);
    if (!particles) return nullptr;
    particles->setPosition(position);
    particles->setPositionType(ParticleSystem::PositionType::FREE);
    // The flying emitter lives with its carrier, including gaps between sparks.
    particles->setAutoRemoveOnFinish(particles->getDuration() != ParticleSystem::DURATION_INFINITY);
    parent->addChild(particles);
    return particles;
}

void launchStar(Node *parent, Vec2 start, Vec2 end, float width, const std::function<void()> &land) {
    auto carrier = Node::create();
    carrier->setPosition(start);
    parent->addChild(carrier, 20);
    auto trail = starParticles(carrier, "effect/particle/bonus_flying.plist", Vec2::ZERO);
    auto star = gameUI::picture(carrier, "Icon_star_gold2.png", 0, 0, width);
    if (star) {
        star->setLocalZOrder(1);
        float scale = star->getScaleX();
        star->setScale(scale * .36f);
        star->runAction(Sequence::create(EaseBackOut::create(ScaleTo::create(.17f, scale)),
            ScaleTo::create(.45f, scale * .78f), nullptr));
    }
    ccBezierConfig path;
    float bow = end.x < start.x ? -62.f : 62.f;
    path.controlPoint_1 = start + Vec2(bow, -90);
    path.controlPoint_2 = end + Vec2(-bow * .45f, 82);
    path.endPosition = end;
    carrier->runAction(Sequence::create(DelayTime::create(.17f),
        EaseSineInOut::create(BezierTo::create(.45f, path)),
        CallFunc::create([carrier, trail, star, land] {
            if (star) star->setVisible(false);
            if (trail) trail->stopSystem();
            starParticles(carrier, "effect/particle/bonus_convert.plist", Vec2::ZERO);
            land();
        }), DelayTime::create(.8f), RemoveSelf::create(), nullptr));
}

std::string crushFile(const ice::Piece &piece) {
    if (piece.power == Power::Bomb) return "effect/explode_bomb_new.csb";
    if (piece.power == Power::Rainbow) return "effect/explode_rainbow.csb";
    if (piece.blocker() || piece.color < 1 || piece.color > 6) return "effect/explode_simple.csb";
    const char *pattern = "effect/explode_simple_%d.csb";
    if (piece.power == Power::Plane) pattern = "effect/explode_plane_%d.csb";
    if (piece.power == Power::Row) pattern = "effect/explode_hori_new_%d.csb";
    if (piece.power == Power::Column) pattern = "effect/explode_vert_new_%d.csb";
    return StringUtils::format(pattern, piece.color - 1);
}
} // namespace
GameScene *GameScene::createStage(int n) {
    auto s = new (std::nothrow) GameScene;
    if (s && s->start(n)) {
        s->autorelease();
        return s;
    }
    CC_SAFE_DELETE(s);
    return nullptr;
}
bool GameScene::start(int n) {
    if (!Scene::init())
        return false;
    stage = n;
    auto seed = unsigned(std::chrono::steady_clock::now().time_since_epoch().count());
    game.reset(new ice::Puzzle(gameUI::levelAt(n), seed));
    gameUI::music(false);
    auto layout = CSLoader::createNode("dialog/GameScene.csb");
    addChild(layout);
    auto background = static_cast<Sprite *>(layout->getChildByName("bg"));
    background->setTexture(gameUI::boardBackground(n));
    layout->getChildByName("btn_skip")->setVisible(false);
    layout->getChildByName("lbl_coin")->setVisible(false);
    hud = layout->getChildByName("top_bar");
    initScoreMeter();
    displayedGoals = game->objectives;
    // The CSB reserves two rows even for a single objective. Center the
    // icon/count pairs together in the left panel, clear of the moves dial.
    auto targets = hud->getChildByName("TargetNodeBox");
    int count = static_cast<int>(displayedGoals.size());
    targets->setPosition(118, 1205);
    targets->setScale(count == 4 ? .64f : count == 3 ? .86f : 1.04f);
    for (int i = 0; i < count; ++i) {
        auto slot = targets->getChildByName(StringUtils::format("Target%d", i + 1));
        slot->setScale(1);
        if (count == 4) slot->setPosition(i%2 ? 76 : -76, i<2 ? 70 : -32);
        else slot->setPosition((i - (count-1)*.5f) * (count == 3 ? 84 : 98), 19);
    }
    controls = layout->getChildByName("bottom_bar");
    controls->setPositionY(22);
    const auto &wallet = market::wallet();
    auto pet = gameUI::makePenguin(wallet.pet);
    gameUI::setPenguinHat(pet, wallet.hats[wallet.pet]);
    pet->setScale(.39f);
    controls->getChildByName("pet_pos")->addChild(pet);
    pet->setAnimation(0, "idle1", true);
    const char *icons[]={"Item_1.png","Item_2.png","Item_line.png","Item_3.png"};
    for (int i=0; i<4; ++i) {
        auto node=controls->getChildByName(StringUtils::format("booster%d",i+1));
        auto button=static_cast<ui::Button *>(node->getChildByName("btn"));
        static_cast<Sprite *>(button->getChildByName("icon"))->setSpriteFrame(
            std::string("images/plist/img_atlas2/")+icons[i]);
        button->getChildByName("Image_1")->setVisible(false);
        auto count = button->getChildByName("lbl_count");
        auto badge = button->getChildByName("count_bg");
        badge->setPosition(count->getPosition());
        badge->setVisible(true);
        button->addClickEventListener([this,i](Ref *) { chooseBooster(i); });
    }
    // Keep hints above the booster slots, clear of the pet on the left.
    boosterHint = gameUI::label(controls, "", 25, 450, 190);
    boosterHint->enableOutline(Color4B(20, 41, 83, 255), 3);
    auto pause = static_cast<ui::Button *>(controls->getChildByName("btn_setting"));
    pause->addClickEventListener([this](Ref *) { if (!busy && !modal) dialog(false); });

    firstColumn = game->width;
    int right = 0, top = game->height;
    for (int i = 0; i < int(game->pieces.size()); ++i) {
        if (!game->playable(i)) continue;
        firstColumn = std::min(firstColumn, i % game->width);
        right = std::max(right, i % game->width);
        top = std::min(top, i / game->width);
        lastRow = std::max(lastRow, i / game->width);
    }
    visibleColumns = right - firstColumn + 1;
    visibleRows = lastRow - top + 1;
    // MatchGameLayer scales its 75-pixel cells by the larger active dimension.
    const float scale[] = {0, 1.5f, 1.5f, 1.5f, 1.4f, 1.4f, 1.25f, 1.1f, 1.05f, 1.03f, 1.01f};
    cell = 75 * scale[std::max(visibleColumns, visibleRows)];
    board = Node::create();
    board->setPosition(360 - cell * visibleColumns / 2, 646 - cell * visibleRows / 2);
    addChild(board);
    floor = Node::create();
    board->addChild(floor);
    gems = Node::create();
    board->addChild(gems);
    effects = Node::create();
    board->addChild(effects, 1);
    drawPieces();
    refresh();
    auto touch = EventListenerTouchOneByOne::create();
    touch->onTouchBegan = [this](Touch *t, Event *) {
        if (busy || modal)
            return false;
        idle = 0;
        touchStart = t->getLocation();
        if (guide && game->tutorial() && !game->tutorial()->guided) {
            game->dismissTutorial();
            refresh();
            showTutorial();
            return false;
        }
        touched = cellAt(touchStart);
        if (booster >= 0) return game->canTargetBooster(booster, touched);
        return game->playable(touched) && !game->locked(touched) && !game->pieces[touched].fixed();
    };
    touch->onTouchEnded = [this](Touch *t, Event *) {
        if (busy || modal || touched < 0)
            return;
        if (booster>=0) {
            const int item=booster, index=touched;
            touched=-1;
            if (cellAt(t->getLocation())!=index || !game->canTargetBooster(item,index)) return;
            if (market::change([item](ice::Rewards &r){return r.spendBooster(item);}) &&
                game->targetBooster(item,index)) {
                gameUI::effect("Change-Item");
                playBoardEffect("effect/use_booster.csb", index, 2);
                if (item == 1) playBoardEffect(StringUtils::format("effect/explode_vert_new_%d.csb",
                    game->pieces[index].color - 1), index, 1);
                booster=-1;
                busy=true;
                cascade(0);
            }
            refresh();
            return;
        }
        auto d = t->getLocation() - touchStart;
        if (std::max(std::abs(d.x), std::abs(d.y)) > cell * .28f) {
            int offset = std::abs(d.x) > std::abs(d.y) ? (d.x > 0 ? 1 : -1)
                                                       : (d.y > 0 ? -game->width : game->width);
            int dest = touched + offset;
            if (game->adjacent(touched, dest))
                swapTiles(touched, dest);
            else
                select(-1);
        } else if (cellAt(t->getLocation()) == touched) {
            if (selected >= 0 && game->adjacent(selected, touched))
                swapTiles(selected, touched);
            else
                select(selected == touched ? -1 : touched);
        }
        touched = -1;
    };
    touch->onTouchCancelled = [this](Touch *, Event *) { touched = -1; };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(touch, this);
    auto key = EventListenerKeyboard::create();
    key->onKeyReleased = [this](EventKeyboard::KeyCode k, Event *) {
        if (getChildByName("costumeUnlock")) return;
        if (k != EventKeyboard::KeyCode::KEY_ESCAPE && k != EventKeyboard::KeyCode::KEY_BACK)
            return;
        if (!busy && !modal)
            dialog(false);
        else if (modal && !finishedDialog) {
            modal->removeFromParent();
            modal = nullptr;
            controls->setVisible(true);
            if (guide) guide->setVisible(true);
        }
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(key, this);
    if (n >= 2 && n <= 7) {
        auto textures = Director::getInstance()->getTextureCache();
        textures->addImageAsync("spine/loading.webp", [](Texture2D *) {});
        textures->addImageAsync("spine/Level8OpenDlg.webp", [](Texture2D *) {});
    }
    scheduleUpdate();
    busy = true;
    playBoardEntrance();
    return true;
}

void GameScene::playBoardEntrance() {
    auto slideIn = [](Node *panel, float offset) {
        Vec2 rest = panel->getPosition();
        panel->setPosition(rest + Vec2(0, offset));
        panel->runAction(EaseBackOut::create(MoveTo::create(.48f, rest)));
    };
    slideIn(hud, 190.f);
    slideIn(controls, -210.f);
    floor->setCascadeOpacityEnabled(true);
    floor->setOpacity(0);
    floor->runAction(Sequence::create(DelayTime::create(.12f), FadeIn::create(.30f), nullptr));

    auto frames = SpriteFrameCache::getInstance();
    frames->addSpriteFramesWithFile("images/plist/img_effect.plist");
    auto spark = frames->getSpriteFrameByName("images/plist/img_effect/Spark.png");
    float lastLanding = 0;
    for (int i = 0; i < int(sprites.size()); ++i) {
        auto tile = sprites[i];
        if (!tile) continue;
        int column = i % game->width - firstColumn;
        int row = i / game->width - (lastRow - visibleRows + 1);
        float delay = .18f + .042f * row + .022f * column;
        Vec2 rest = center(i);
        tile->setVisible(false);
        tile->setScale(.54f);
        tile->setPosition(rest + Vec2(0, cell * .8f));
        tile->runAction(Sequence::create(DelayTime::create(delay), Show::create(),
            Spawn::create(EaseSineIn::create(MoveTo::create(.20f, rest)),
                          ScaleTo::create(.20f, 1.04f, .94f), nullptr),
            EaseBackOut::create(ScaleTo::create(.14f, 1)), nullptr));
        lastLanding = std::max(lastLanding, delay + .34f);
        if (spark && (column + row * 2) % 5 == 0) {
            auto glint = Sprite::createWithSpriteFrame(spark);
            glint->setPosition(cell * .18f, cell * .22f);
            glint->setBlendFunc(BlendFunc::ADDITIVE);
            glint->setOpacity(0);
            glint->setScale(.25f);
            tile->addChild(glint, 1);
            glint->runAction(Sequence::create(DelayTime::create(delay + .18f),
                Spawn::create(FadeIn::create(.08f), ScaleTo::create(.08f, .65f), nullptr),
                FadeOut::create(.18f), RemoveSelf::create(), nullptr));
        }
    }
    runAction(Sequence::create(DelayTime::create(std::max(.48f, lastLanding) + .02f),
        CallFunc::create([this] { entering = false; cascade(0); }), nullptr));
}

void GameScene::update(float dt) {
    if (entering || modal || waitingForGoals || game->moves == 0) return;
    if (!busy && !guide && selected < 0 && booster < 0) {
        idle += dt;
        if (idle >= 5.f) { idle = 0; hint(); }
    }
    if (!game->timed() || guide) return;
    elapsed += dt;
    int seconds=static_cast<int>(elapsed);
    if (seconds==0) return;
    elapsed-=seconds;
    game->tick(seconds);
    refresh();
    if (!busy && game->moves == 0) done();
}
Vec2 GameScene::center(int i) const {
    return {(i % game->width - firstColumn + .5f) * cell, (lastRow - i / game->width + .5f) * cell};
}
int GameScene::cellAt(const Vec2 &world) const {
    Vec2 p = board->convertToNodeSpace(world);
    if (p.x < 0 || p.y < 0 || p.x >= visibleColumns * cell || p.y >= visibleRows * cell)
        return -1;
    return (lastRow - int(p.y / cell)) * game->width + firstColumn + int(p.x / cell);
}
Node *GameScene::drawPiece(int i) {
    auto p = game->pieces[i];
    auto n = Node::create();
    n->setPosition(center(i));
    gems->addChild(n);
    std::string file;
    switch (p.power) {
    case Power::ColorBox: file=StringUtils::format("box_1-color_%d.png",p.color-1); break;
    case Power::Compass: file="nachimpan.png"; break;
    case Power::Stone: file="mbox_4.png"; break;
    case Power::Box: file=StringUtils::format("box_%d.png",p.strength); break;
    case Power::Bear: file=StringUtils::format("bear_%d.png",p.strength); break;
    case Power::Drop: file=StringUtils::format("drop_%d.png",p.strength); break;
    case Power::Jar: file=p.color ? StringUtils::format("pot-%d.png",p.color-1) : "pot-normal.png"; break;
    case Power::Rainbow: file="rainbow_big.png"; break;
    case Power::Row:
    case Power::Column:
        // The atlas, match color and explosion must describe the same gem.
        file=StringUtils::format("Rocket1_%c_%02d.png",p.power==Power::Row?'H':'V',p.color-1);
        break;
    case Power::Bomb: file=StringUtils::format("block_bomb_%d.png",p.color-1); break;
    case Power::Plane: file=StringUtils::format("plane%d.png",p.color); break;
    default: file=StringUtils::format("block_%d.png",p.color-1); break;
    }
    gameUI::picture(n, file, 0, 0, cell * .97f);
    if (game->locked(i)) {
        std::string cover=game->cage[i] ? StringUtils::format("prison_%d.png",std::min(2,game->cage[i]))
                                        : StringUtils::format("ice_%d.png",game->frost[i]);
        gameUI::picture(n,cover,0,0,cell*.9f);
    }
    return n;
}
void GameScene::drawPieces() {
    floor->removeAllChildren();
    gems->removeAllChildren();
    sprites.assign(game->pieces.size(), nullptr);
    const auto &level = gameUI::levelAt(stage);
    for (int i = 0; i < int(sprites.size()); ++i) {
        if (!game->playable(i))
            continue;
        auto pos = center(i);
        bool alternate = (i / game->width + i % game->width) % 2 != 0;
        gameUI::picture(floor, alternate ? "images/plist/tex_map/map_cell_1.png"
                                         : "images/plist/tex_map/map_cell_2.png",
                        pos.x, pos.y, cell, cell);
        if (game->ice[i])
            gameUI::picture(floor, StringUtils::format("ice_%d.png", game->ice[i]), pos.x, pos.y,
                            cell * .96f, cell * .96f);
        if (!game->bottom.empty()) {
            int type=game->bottom[i];
            if (game->hidden[i])
                gameUI::picture(floor,"ground_1.png",pos.x,pos.y,cell*.9f,cell*.9f);
            if (type) {
                std::string file=type==1 ? "mbox_3.png" : type<=4 ? StringUtils::format("jelly_%d.png",type-1)
                                                               : StringUtils::format("ice_cookie_%d.png",type-4);
                gameUI::picture(floor,file,pos.x,pos.y,cell*.95f,cell*.95f);
            }
            const auto &cellInfo=level.originalCells[i];
            if (cellInfo.portalIn || cellInfo.portalOut)
                gameUI::picture(floor,cellInfo.portalIn ? "tile_warp_1.png" : "tile_warp_2.png",
                                pos.x,pos.y,cell*.93f,cell*.93f);
            if (cellInfo.exit)
                gameUI::picture(floor,"map_exit.png",pos.x,pos.y-cell*.37f,cell*.80f,cell*.32f);
        }
        sprites[i] = drawPiece(i);
    }
}
namespace {
void caption(Node *parent, const std::string &name, const std::string &value) {
    auto widget = parent->getChildByName(name);
    if (auto text = dynamic_cast<ui::Text *>(widget)) {
        if (gameUI::lang() != "en" && text->getFontName() != gameUI::font()) text->setFontName(gameUI::font());
        text->setString(value);
    }
    else if (auto number = dynamic_cast<ui::TextBMFont *>(widget)) number->setString(value);
}

void fitValue(Node *text, float width) {
    const float actual = text->getContentSize().width * text->getScaleX();
    if (actual > width) {
        text->setScaleX(text->getScaleX() * width / actual);
        text->setScaleY(text->getScaleY() * width / actual);
    }
}

void celebrate(Node *layout, Node *hud, int stars) {
    auto ribbons = spine::SkeletonAnimation::createWithJsonFile(
        "spine/GameWinDlg.json", "spine/GameWinDlg.atlas");
    layout->getChildByName("Node_1")->addChild(ribbons);
    ribbons->setAnimation(0, "idle", true);

    const auto &wallet = market::wallet();
    auto mascot = gameUI::makePenguin(wallet.pet);
    gameUI::setPenguinHat(mascot, wallet.hats[wallet.pet]);
    mascot->setScale(.62f);
    layout->getChildByName("Node_2")->addChild(mascot);
    mascot->setAnimation(0, "win", true);

    Vec2 rest = layout->getPosition();
    layout->setPosition(rest + Vec2(0, -74));
    layout->runAction(EaseBackOut::create(MoveTo::create(.34f, rest)));
    for (int i = 1; i <= 3; ++i) {
        auto star = layout->getChildByName(StringUtils::format("star%d", i));
        star->setVisible(false);
        if (i > stars) continue;
        const float scale = star->getScale();
        auto marker = hud->getChildByName(StringUtils::format("star_done%d", i));
        layout->runAction(Sequence::create(DelayTime::create(.35f + .24f * (i - 1)),
            CallFunc::create([layout, hud, marker, star, scale, i] {
                Vec2 start = layout->convertToNodeSpace(hud->convertToWorldSpace(marker->getPosition()));
                launchStar(layout, start, star->getPosition(), 108.f, [star, scale, i] {
                    star->setVisible(true);
                    star->setScale(scale * .74f);
                    star->runAction(EaseBackOut::create(ScaleTo::create(.32f, scale)));
                    gameUI::effect("Star-Rating" + std::to_string(i));
                });
            }), nullptr));
    }
    layout->runAction(Sequence::create(DelayTime::create(.54f + .24f * std::max(0, stars - 1)),
        CallFunc::create([hud] { hud->setVisible(false); }), nullptr));
}

bool creditWinCoins(int amount) {
    if (amount == 0) return true;
    return market::change([amount](ice::Rewards &wallet) {
        wallet.gold += std::min(amount, std::numeric_limits<int>::max() - wallet.gold);
        return true;
    });
}

void showWinCoins(Node *layout, int before, int bonus) {
    auto bar = layout->getChildByName("coin_bar");
    auto button = static_cast<ui::Button *>(bar->getChildByName("button"));
    button->setTouchEnabled(false);
    auto setBalance = [bar](int amount) {
        caption(bar, "lbl_coin", std::to_string(amount));
        fitValue(bar->getChildByName("lbl_coin"), 122);
    };
    setBalance(before);
    auto reward = layout->getChildByName("coinNode");
    reward->setPositionX(360);
    caption(reward, "lbl_bonus", std::to_string(bonus));
    fitValue(reward->getChildByName("lbl_bonus"), 119);

    // The wallet is already saved. Skipping the animation cannot skip a payment.
    const Vec2 from = reward->getPosition()+reward->getChildByName("img_coin")->getPosition();
    const Vec2 to = layout->convertToNodeSpace(button->convertToWorldSpace(
        button->getChildByName("img_coin")->getPosition()));
    for (int i = 0; i < 10; ++i) {
        auto coin = layout->getChildByName("coin"+std::to_string(i));
        coin->setVisible(false);
        if (i >= std::min(bonus, 5)) continue;
        coin->setPosition(from);
        coin->setScale(.65f);
        ccBezierConfig arc;
        arc.controlPoint_1 = Vec2(30, 470);
        arc.controlPoint_2 = Vec2(28, 1090);
        arc.endPosition = to;
        coin->runAction(Sequence::create(DelayTime::create(.8f + .07f*i), Show::create(),
            BezierTo::create(.55f, arc), Hide::create(), nullptr));
    }
    if (bonus > 0) bar->runAction(Sequence::create(DelayTime::create(1.55f),
        CallFunc::create([setBalance]{ setBalance(market::wallet().gold); }), nullptr));
}

void drawTargets(Node *box, const std::vector<icequest::Target> &goals) {
    static const std::map<int, std::string> icons = {
        {7,"Mission_Line.png"},{8,"Mission_Bomb.png"},{9,"rainbow_big.png"},
        {10,"pot-normal.png"},{11,"drop_1.png"},{12,"drop_2.png"},{13,"box_1.png"},
        {14,"box_1-color_0.png"},{17,"nachimpan.png"},{23,"bear_1.png"},
        {30,"ground_1.png"},{31,"mbox_3.png"},{32,"jelly_1.png"},{33,"prison_1.png"},{34,"ice_1.png"}
    };
    for (int i = 0; i < 4; ++i) {
        auto slot = box->getChildByName(StringUtils::format("Target%d", i + 1));
        slot->setVisible(i < static_cast<int>(goals.size()));
        if (!slot->isVisible()) continue;
        const auto &g = goals[i];
        auto placeholder = slot->getChildByName("centerCandy");
        placeholder->setVisible(false);
        if (!slot->getChildByName("goalIcon")) {
            auto file = g.id <= 6 ? StringUtils::format("mission-block_%d.png",g.id-1) : icons.at(g.id);
            auto pos = placeholder->getPosition();
            if (auto image = gameUI::picture(slot, file, pos.x, pos.y, 58)) image->setName("goalIcon");
        }
        caption(slot, "lbl_count", std::to_string(g.remaining));
        slot->getChildByName("lbl_count")->setVisible(g.remaining > 0);
        slot->getChildByName("mark_done")->setVisible(g.remaining == 0);
        slot->getChildByName("mark_fail")->setVisible(false);
    }
}
}
void GameScene::initScoreMeter() {
    auto bar = hud->getChildByName("score_bar");
    auto fill = bar->getChildByName("sprite");
    scoreMask = DrawNode::create();
    auto clip = ClippingNode::create(scoreMask);
    bar->addChild(clip, fill->getLocalZOrder());
    fill->retain();
    fill->removeFromParent();
    clip->addChild(fill);
    fill->release();
    for (int i = 1; i <= 3; ++i) {
        auto gray = hud->getChildByName("star_undone" + std::to_string(i));
        auto gold = hud->getChildByName("star_done" + std::to_string(i));
        gold->setPosition(gray->getPosition());
        gray->setScale(.63f);
        gold->setScale(meterStarScale);
    }
}

void GameScene::updateScoreMeter(int score) {
    if (score == meterScore) return;
    meterScore = score;
    const auto &thresholds = gameUI::levelAt(stage).originalStars;
    int earned = icequest::starsForScore(score, thresholds);
    // Angles on the original arc, starting at its upper-left tip and passing
    // each of the three star sockets in the authored HUD.
    const float angle[] = {132.f, 185.f, 233.f, 315.f};
    float stop = angle[earned];
    if (earned < 3) {
        int previous = earned ? thresholds[earned - 1] : 0;
        float part = std::max(0.f, float(score - previous) / std::max(1, thresholds[earned] - previous));
        stop += (angle[earned + 1] - stop) * part;
    }
    scoreMask->clear();
    if (earned == 3) scoreMask->drawSolidRect(Vec2(-120,-120), Vec2(120,120), Color4F::WHITE);
    else for (float from = angle[0]; from < stop; from += 7.f) {
        float to = std::min(from + 7.f, stop);
        scoreMask->drawTriangle(Vec2::ZERO, Vec2::forAngle(CC_DEGREES_TO_RADIANS(from)) * 120.f,
            Vec2::forAngle(CC_DEGREES_TO_RADIANS(to)) * 120.f, Color4F::WHITE);
    }
    for (int i = 1; i <= 3; ++i) {
        auto gold = hud->getChildByName("star_done" + std::to_string(i));
        gold->setVisible(i <= earned);
        if (visibleStars >= 0 && i > visibleStars && i <= earned) {
            gold->stopAllActions();
            gold->setScale(meterStarScale * .55f);
            gold->runAction(Sequence::create(EaseBackOut::create(ScaleTo::create(.20f, .94f)),
                                             ScaleTo::create(.18f, meterStarScale), nullptr));
            starParticles(hud, "effect/particle/chameleon_show_yellow.plist", gold->getPosition());
        }
    }
    if (visibleStars >= 0 && earned > visibleStars) gameUI::effect("Show-Star");
    visibleStars = earned;
}

void GameScene::chooseBooster(int item) {
    if (busy || modal || game->tutorial()) return;
    idle = 0;
    select(-1);
    if (market::wallet().boosters[item] == 0) {
        booster = -1;
        refresh();
        showBoosterRefill(item);
        return;
    }
    booster = booster == item ? -1 : item;
    gameUI::effect("Click-Button");
    refresh();
}

void GameScene::showBoosterRefill(int item) {
    const char *names[] = {"hammer", "stripe", "bomb", "rainbow"};
    const char *tips[] = {"hammerHint", "stripeHint", "bombHint", "rainbowHint"};
    const char *icons[] = {"Item_1_1.png", "Item_2_1.png", "Item_4_1.png", "Item_3_1.png"};
    finishedDialog = false;
    modal = LayerColor::create(Color4B(7,22,46,180), 720, 1280);
    addChild(modal, 10);
    auto panel = CSLoader::createNode("dialog/BoosterBuyDlg.csb");
    modal->addChild(panel);
    caption(panel, "Text_10", gameUI::tr(names[item]));
    auto example = static_cast<Sprite *>(panel->getChildByName("pic_explain"));
    example->setSpriteFrame(std::string("images/plist/img_atlas2/") + icons[item]);
    auto buy = static_cast<ui::Button *>(panel->getChildByName("btn_buy"));
    caption(buy, "lbl_price", std::to_string(ice::boosterPrice));
    caption(panel, "lbl_totalGold", std::to_string(market::wallet().gold));
    bool affordable = market::wallet().gold >= ice::boosterPrice;
    caption(panel, "lbl_explain", gameUI::tr(affordable ? tips[item] : "lowGold"));
    buy->setEnabled(affordable);
    auto close = [this] {
        modal->removeFromParent();
        modal = nullptr;
        refresh();
    };
    static_cast<ui::Button *>(panel->getChildByName("btn_close"))->addClickEventListener([close](Ref *) { close(); });
    buy->addClickEventListener([this, item, close, panel](Ref *) {
        if (!market::change([item](ice::Rewards &r) { return r.buy(item + 2); })) {
            caption(panel, "lbl_explain", gameUI::tr("saveError"));
            return;
        }
        booster = item;
        close();
    });
}

void GameScene::refresh() {
    for(int i=0;i<4;++i) {
        auto slot=controls->getChildByName(StringUtils::format("booster%d",i+1));
        int count=market::wallet().boosters[i];
        slot->setVisible(true);
        auto b=slot->getChildByName("btn");
        b->getChildByName("selected")->setVisible(booster==i);
        b->getChildByName("icon")->setOpacity(game->tutorial() ? 154 : 255);
        static_cast<ui::TextBMFont *>(b->getChildByName("lbl_count"))->setString(std::to_string(count));
    }
    caption(hud, "lbl_move", std::to_string(game->moves));
    caption(hud, "lbl_score", std::to_string(game->score));
    caption(hud, "lbl_level", gameUI::tr("level") + " " + gameUI::stageLabel(stage));
    caption(hud, "Text_3", gameUI::tr("score"));
    refreshHint();
    updateScoreMeter(game->score);
    drawTargets(hud->getChildByName("TargetNodeBox"), displayedGoals);
}
void GameScene::refreshHint() {
    const char *tips[] = {"hammerHint", "stripeHint", "bombHint", "rainbowHint"};
    const auto power=selected>=0 ? game->pieces[selected].power : Power::Plain;
    const char *tip=booster>=0 ? tips[booster] : power==Power::Row ? "rowHint" :
                    power==Power::Column ? "columnHint" : nullptr;
    boosterHint->setString(tip ? gameUI::tr(tip) : "");
    const float width=boosterHint->getContentSize().width;
    boosterHint->setScale(width>470 ? 470/width : 1.f);
}
void GameScene::showTutorial() {
    if (guide) { guide->removeFromParent(); guide = nullptr; }
    const auto *step = game->tutorial();
    if (!step) return;
    guide = CSLoader::createNode("dialog/TutorialDlg.csb");
    addChild(guide, 3);
    auto panel = guide->getChildByName("label_bg");
    auto skip = static_cast<ui::Button *>(panel->getChildByName("btn_skip"));
    skip->addClickEventListener([this](Ref *) { game->dismissTutorial(); refresh(); showTutorial(); });
    panel->getChildByName("tutor_icon_1")->setVisible(true);
    caption(panel, "label", gameUI::tr(step->text));
    caption(skip, "Text_3", gameUI::tr("skip"));
    auto hand = step->hand;
    if (!game->legal(hand.first, hand.second)) return;
    Vec2 point = board->convertToWorldSpace(center(hand.first));
    if (point.y > 640) panel->setPosition(guide->getChildByName("anchor_bottom")->getPosition());
    auto pointer = CSLoader::createNode("dialog/TutorialHand.csb");
    guide->addChild(pointer);
    pointer->setPosition(guide->convertToNodeSpace(point));
    auto motion = CSLoader::createTimeline("dialog/TutorialHand.csb");
    pointer->runAction(motion);
    int delta = hand.second - hand.first;
    motion->play(delta == -1 ? "left" : delta == 1 ? "right" : delta > 0 ? "down" : "up", true);
}
void GameScene::select(int i) {
    if (selected >= 0 && sprites[selected])
        sprites[selected]->setScale(1);
    selected = i;
    refreshHint();
    if (i >= 0) {
        sprites[i]->stopAllActions();
        sprites[i]->setScale(1.16f);
    }
}
void GameScene::swapTiles(int a, int b) {
    select(-1);
    if (game->locked(b) || game->pieces[b].fixed()) return;
    busy = true;
    gameUI::effect("Swap-Block");
    bool valid = game->playerSwap(a, b);
    if (valid && guide) { guide->removeFromParent(); guide = nullptr; }
    for (auto pair : {std::make_pair(a, b), std::make_pair(b, a)}) {
        auto n = sprites[pair.first];
        n->stopAllActions();
        n->setScale(1);
        auto move = MoveTo::create(.13f, center(pair.second));
        if (valid)
            n->runAction(move);
        else
            n->runAction(Sequence::create(move, MoveTo::create(.13f, center(pair.first)), nullptr));
    }
    runAction(Sequence::create(DelayTime::create(valid ? .14f : .28f), CallFunc::create([this, valid] {
                                   if (valid) {
                                       drawPieces();
                                       refresh();
                                       cascade(0);
                                   } else {
                                       busy = false;
                                       if (game->moves == 0) done();
                                   }
                               }),
                               nullptr));
}
void GameScene::playCrushEffect(const ice::Crush &crush) {
    playBoardEffect(crushFile(crush.piece), crush.cell, crush.piece.special() ? 1 : 0);
}
void GameScene::playBoardEffect(const std::string &file, int cellIndex, int z) {
    auto it = effectFiles.find(file);
    if (it == effectFiles.end())
        it = effectFiles.emplace(file, FileUtils::getInstance()->getDataFromFile(file)).first;
    const auto &data = it->second;
    if (data.isNull()) return;
    auto clip = CSLoader::createNode(data);
    auto timeline = CSLoader::createTimeline(data, file);
    if (!clip || !timeline) return;

    // The CSB animates its own child coordinates. Keep board placement independent.
    auto anchor = Node::create();
    anchor->setPosition(center(cellIndex));
    anchor->setScale(cell * .97f / 70.f); // Original gem sprites are 70 design pixels.
    effects->addChild(anchor, z);
    anchor->addChild(clip);
    clip->runAction(timeline);
    timeline->gotoFrameAndPlay(0, false);
    // Defer removal until the timeline has returned from its last-frame callback.
    timeline->setLastFrameCallFunc([anchor] { anchor->runAction(RemoveSelf::create()); });
}

void GameScene::animateCollections(const ice::Wave &wave) {
    auto box = hud->getChildByName("TargetNodeBox");
    int order = 0;
    for (const auto &event : wave.collections) {
        int index = event.slot;
        auto slot = box->getChildByName(StringUtils::format("Target%d", index + 1));
        auto icon = static_cast<Sprite *>(slot->getChildByName("goalIcon"));
        if (!icon) {
            --displayedGoals[index].remaining;
            continue;
        }

        // Keep the tile in scene space while gravity replaces the board nodes.
        Vec2 src = convertToNodeSpace(board->convertToWorldSpace(center(event.cell)));
        Vec2 dst = convertToNodeSpace(slot->convertToWorldSpace(icon->getPosition()));
        int id = displayedGoals[index].id;
        Sprite *tile = id <= 6 ? gameUI::picture(this, StringUtils::format("block_%d.png", id-1),
                                                  src.x, src.y, cell*.97f) : nullptr;
        if (!tile) {
            tile = Sprite::createWithSpriteFrame(icon->getSpriteFrame());
            tile->setPosition(src);
            tile->setScale(cell*.92f / tile->getContentSize().width);
            addChild(tile);
        }
        tile->setLocalZOrder(4);
        float scale = tile->getScale();
        float endScale = 58.f * box->getScale() / tile->getContentSize().width;
        ccBezierConfig path;
        path.controlPoint_1 = Vec2(src.x + (src.x < 360 ? 92 : -92), src.y + 125);
        path.controlPoint_2 = Vec2(dst.x + 65, dst.y - 110);
        path.endPosition = dst;
        // Spread even large blasts over a short interval without delaying input.
        float delay = order++ * std::min(.065f, .24f / wave.collections.size());
        ++flying;
        tile->runAction(Sequence::create(
            ScaleTo::create(.09f, scale*1.12f), DelayTime::create(delay),
            EaseSineInOut::create(Spawn::create(BezierTo::create(.55f, path),
                                                 ScaleTo::create(.55f, endScale), nullptr)),
            CallFunc::create([this, box, slot, icon, index] {
                // The puzzle already credited this tile. Only the HUD waits.
                bool complete = --displayedGoals[index].remaining == 0;
                drawTargets(box, displayedGoals);
                float normal = 58.f / icon->getContentSize().width;
                icon->stopAllActions();
                icon->runAction(Sequence::create(ScaleTo::create(.07f, normal*1.18f),
                                                  ScaleTo::create(.14f, normal), nullptr));
                if (complete) {
                    auto check = slot->getChildByName("mark_done");
                    check->setLocalZOrder(1);
                    float size = check->getScale();
                    check->setScale(.1f * size);
                    check->runAction(EaseBackOut::create(ScaleTo::create(.23f, size)));
                }
                if (--flying == 0 && waitingForGoals)
                    runAction(Sequence::create(DelayTime::create(.28f),
                        CallFunc::create([this] { dialog(true); }), nullptr));
            }), RemoveSelf::create(), nullptr));
    }
}
void GameScene::cascade(int depth) {
    auto wave = game->resolve(depth);
    if (wave.hit.empty()) {
        done();
        return;
    }
    animateWave(wave, [this, depth] { cascade(depth + 1); });
}
void GameScene::animateWave(const ice::Wave &wave, const std::function<void()> &next) {
    gameUI::effect(wave.fired ? "Break-Bomb" : wave.cracked ? "Break-Ice" : "Break-Block");
    animateCollections(wave);
    for (const auto &crush : wave.crushed)
        playCrushEffect(crush);
    for (const auto &flight : wave.flights) {
        auto src = center(flight.first);
        auto crushed = std::find_if(wave.crushed.begin(), wave.crushed.end(),
            [&](const ice::Crush &c) { return c.cell == flight.first; });
        if (crushed == wave.crushed.end()) continue;
        auto plane = gameUI::picture(effects, StringUtils::format("plane%d.png", crushed->piece.color),
                                     src.x, src.y, cell * .9f);
        if (plane) plane->runAction(Sequence::create(MoveTo::create(.28f, center(flight.second)),
                                                    RemoveSelf::create(), nullptr));
    }
    for (int i : wave.hit)
        sprites[i]->runAction(
            Sequence::create(ScaleTo::create(.065f, 1.15f), ScaleTo::create(.11f, .05f), nullptr));
    runAction(Sequence::create(DelayTime::create(.18f), CallFunc::create([this, wave, next] {
                                   drawPieces();
                                   refresh();
                                   for (auto fall : wave.falls) {
                                       auto n = sprites[fall.second];
                                       auto dest = center(fall.second);
                                       if (fall.first >= 0)
                                           n->setPosition(center(fall.first));
                                       else {
                                           n->setPosition(dest + Vec2(0, cell * .5f));
                                           n->setScale(.2f);
                                           n->runAction(ScaleTo::create(.16f, 1));
                                       }
                                       n->runAction(EaseSineOut::create(MoveTo::create(.20f, dest)));
                                   }
                                   runAction(Sequence::create(
                                       DelayTime::create(.22f),
                                       CallFunc::create(next),
                                       nullptr));
                               }),
                               nullptr));
}
void GameScene::done() {
    if (game->outcome() != icequest::Outcome::Playing) {
        busy = false;
        dialog(true);
        return;
    }
    if (game->ensureMove()) {
        drawPieces();
        if (game->choices().empty()) {
            busy=false;
            dialog(true);
            return;
        }
        gameUI::effect("Pop-Shuffling");
    }
    busy = false;
    idle = 0;
    showTutorial();
}
void GameScene::hint() {
    auto p = game->hint();
    if (p.first < 0)
        return;
    select(-1);
    for (int i : {p.first, p.second}) {
        auto n = sprites[i];
        n->stopAllActions();
        n->setScale(1);
        n->runAction(Repeat::create(
            Sequence::create(ScaleTo::create(.17f, .72f), ScaleTo::create(.17f, 1), nullptr), 3));
    }
}
void GameScene::dialog(bool finished) {
    if (modal) return;
    if (finished && flying > 0) {
        busy = waitingForGoals = true;
        return;
    }
    const bool win = finished && game->won();
    finishedDialog = finished;
    if (guide) guide->setVisible(false);
    modal = LayerColor::create(win ? Color4B(0, 0, 0, 0) : Color4B(7, 22, 46, 180), 720, 1280);
    addChild(modal, 10);
    const std::string file = !finished ? "PauseDlg" : win ? "GameWinDlg" : "GameLoseDlg";
    auto layout = CSLoader::createNode("dialog/" + file + ".csb");
    modal->addChild(layout);
    auto bind = [layout](const char *name, const std::function<void()> &action) {
        auto button = static_cast<ui::Button *>(layout->getChildByName(name));
        button->addClickEventListener([action, button](Ref *) {
            button->setTouchEnabled(false);
            gameUI::effect("Click-Button");
            action();
        });
    };
    const bool advancing = win && stage == gameUI::unlocked() && stage < gameUI::levelCount();
    auto map = [this, advancing] {
        if (MainMenuScene::playCostumeUnlock(this)) return;
        gameUI::go(advancing ? MainMenuScene::world(stage+1,stage) : MainMenuScene::world(stage));
    };
    if (!finished) {
        auto resume = [this] {
            modal->removeFromParent();
            modal = nullptr;
            controls->setVisible(true);
            if (guide) guide->setVisible(true);
        };
        bind("btnContinue", resume);
        bind("btn_close", resume);
        bind("btnReturn", map);
        caption(layout, "Text_21", gameUI::tr("paused"));
        caption(layout->getChildByName("btnReturn"), "Text_1", gameUI::tr("map"));
        caption(layout->getChildByName("btnContinue"), "Text_1_0", gameUI::tr("resume"));
        auto music = static_cast<ui::CheckBox *>(layout->getChildByName("chk_music"));
        auto effects = static_cast<ui::CheckBox *>(layout->getChildByName("chk_effect"));
        music->setSelected(gameUI::musicEnabled());
        effects->setSelected(gameUI::effectsEnabled());
        auto updateAudio = [music, effects](Ref *, ui::CheckBox::EventType) {
            gameUI::setAudio(music->isSelected(), effects->isSelected());
        };
        music->addEventListener(updateAudio);
        effects->addEventListener(updateAudio);
        return;
    }
    if (!win) gameUI::effect("Pop-Failed");
    bind("btn_close", map);
    caption(layout, "lbl_level", gameUI::tr("level") + " " + gameUI::stageLabel(stage));
    if (!win) {
        bind("btnReplay", [this] { gameUI::go(createStage(stage)); });
        caption(layout->getChildByName("btnReplay"), "Text_2", gameUI::tr("retry"));
        drawTargets(layout->getChildByName("TargetNodeBox"), game->objectives);
        return;
    }
    // Settle a copy with the same board and RNG so closing or skipping the
    // interlude awards exactly the result that playing every wave would show.
    ice::Puzzle settled = *game;
    while (settled.advanceVictory().kind != ice::VictoryStep::Kind::Done) {}
    const int score = settled.finishScore();
    const int stars = settled.stars();
    const bool firstClear = stage == gameUI::unlocked() && gameUI::best(stage, "score") == 0;
    const int bonus = game->finishCoins(firstClear);
    const int before = market::wallet().gold;
    const bool paid = creditWinCoins(bonus);
    gameUI::saveWin(stage, stars, score);
    layout->getChildByName("btnDouble")->setVisible(false);
    layout->getChildByName("puzzleNode")->setVisible(false);
    caption(layout, "lbl_score", std::to_string(score));
    fitValue(layout->getChildByName("lbl_score"), 118);
    if (gameUI::lang() != "en") caption(layout, "Text_3", gameUI::tr("score"));
    // Commit the win before playing the interlude, even if the app is closed.
    layout->setVisible(false);
    playVictoryRide(layout, stars, before, market::wallet().gold - before);
    auto next = static_cast<ui::Button *>(layout->getChildByName("btn_continue"));
    caption(next, "Text_2", gameUI::tr(paid ? "continue" : "retry"));
    if (!paid) gameUI::label(layout, gameUI::tr("saveError"), 25, 360, 118);
    bind("btn_continue", [this, paid, bonus, next] {
        if (!paid && !creditWinCoins(bonus)) {
            next->setTouchEnabled(true);
            return;
        }
        if (MainMenuScene::playCostumeUnlock(this)) return;
        if (stage == gameUI::levelCount()) gameUI::go(MainMenuScene::world(stage));
        else gameUI::go(createStage(stage + 1));
    });
}

void GameScene::playVictoryRide(Node *results, int stars, int before, int bonus) {
    // GameScene.csb places the bonus actor at Node_1. Its Spine clips already
    // animate the wheel, the turn into profile, and the entire entrance/exit.
    auto layout = hud->getParent();
    auto anchor = layout->getChildByName("Node_1");
    const auto &wallet = market::wallet();
    auto rider = gameUI::makePenguin(wallet.pet);
    gameUI::setPenguinHat(rider, wallet.hats[wallet.pet]);
    rider->setPosition(convertToNodeSpace(layout->convertToWorldSpace(anchor->getPosition())));
    rider->setScale(.37f);
    addChild(rider, modal->getLocalZOrder() + 1);
    controls->setVisible(false);
    gameUI::effect("Pop-BonusTime");

    rider->setAnimation(0, "collect_show", false);
    auto idle = rider->addAnimation(0, "collect_idle", true);
    auto tally = static_cast<ui::Text *>(layout->getChildByName("lbl_coin"));
    Vec2 tallyPosition = convertToNodeSpace(layout->convertToWorldSpace(tally->getPosition()));
    tally->retain();
    tally->removeFromParent();
    addChild(tally, rider->getLocalZOrder() + 1);
    tally->release();
    tally->setPosition(tallyPosition);
    auto skip = static_cast<ui::Button *>(layout->getChildByName("btn_skip"));
    Vec2 skipPosition = modal->convertToNodeSpace(layout->convertToWorldSpace(skip->getPosition()));
    skip->retain();
    skip->removeFromParent();
    modal->addChild(skip);
    skip->release();
    skip->setPosition(skipPosition);
    skip->setVisible(true);
    skip->addClickEventListener([this, skip](Ref *) {
        skipVictory = true;
        skip->setVisible(false);
    });

    auto finish = [this, rider, results, stars, before, bonus, skip, tally] {
        skip->setVisible(false);
        tally->setVisible(false);
        auto exit = rider->setAnimation(0, "collect_out", false);
        rider->setTrackCompleteListener(exit, [this, rider, results, stars, before, bonus](spTrackEntry *) {
            // Remove the actor after Spine finishes dispatching the event.
            rider->runAction(Sequence::create(CallFunc::create([this, results, stars, before, bonus] {
                board->setVisible(false);
                modal->setOpacity(180);
                results->setVisible(true);
                gameUI::effect("Pop-Complete");
                celebrate(results, hud, stars);
                showWinCoins(results, before, bonus);
            }), RemoveSelf::create(), nullptr));
        });
    };
    rider->setTrackStartListener(idle, [this, tally, bonus, finish](spTrackEntry *) {
        tally->setString(std::to_string(bonus));
        tally->setVisible(true);
        runAction(Sequence::create(DelayTime::create(.35f),
            CallFunc::create([this, finish] { advanceVictory(finish); }), nullptr));
    });
}

void GameScene::advanceVictory(const std::function<void()> &finish) {
    if (skipVictory) { finish(); return; }
    auto step = game->advanceVictory();
    if (step.kind == ice::VictoryStep::Kind::Done) { finish(); return; }

    auto next = [this, finish] { advanceVictory(finish); };
    if (step.kind == ice::VictoryStep::Kind::Blast) {
        if (step.cell >= 0 && !step.wave.fired)
            playBoardEffect("effect/explode_bomb_new.csb", step.cell, 1);
        animateWave(step.wave, next);
        return;
    }

    // The last lit socket is the launch point. A win below the first score
    // threshold uses the first gray socket without awarding a rating star.
    auto marker = hud->getChildByName("star_undone" + std::to_string(std::max(1, visibleStars)));
    Vec2 src = effects->convertToNodeSpace(hud->convertToWorldSpace(marker->getPosition()));
    caption(hud, "lbl_move", std::to_string(game->moves));
    int target = step.cell;
    launchStar(effects, src, center(target), cell * 1.12f, [this, target, next] {
        sprites[target]->removeFromParent();
        sprites[target] = drawPiece(target);
        playBoardEffect("effect/convert_special.csb", target, 1);
        runAction(Sequence::create(DelayTime::create(.05f), CallFunc::create(next), nullptr));
    });
}
