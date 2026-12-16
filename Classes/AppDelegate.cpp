#include "AppDelegate.h"
#include "InteriorLayout.h"
#include "MainMenuScene.h"
#include "RewardStore.h"
#include "LoadingScene.h"
#include "audio/include/AudioEngine.h"
USING_NS_CC;
using Audio = cocos2d::experimental::AudioEngine;
AppDelegate::AppDelegate() {}
AppDelegate::~AppDelegate() {
    Audio::end();
}
void AppDelegate::initGLContextAttrs() {
    GLContextAttrs attrs = {8, 8, 8, 8, 24, 8};
    GLView::setGLContextAttrs(attrs);
}
bool AppDelegate::applicationDidFinishLaunching() {
    auto d = Director::getInstance();
    auto view = d->getOpenGLView();
    if (!view) {
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
        view = GLViewImpl::createWithRect("Ice Adventure Quest", Rect(0, 0, 396, 704));
#else
        view = GLViewImpl::create("Ice Adventure Quest");
#endif
        d->setOpenGLView(view);
    }
    view->setDesignResolutionSize(720, 1280, ResolutionPolicy::SHOW_ALL);
    d->setAnimationInterval(1.0 / 60.0);
    d->setDisplayStats(false);
    Scene* first = LoadingScene::create();
    if (!first) first = MainMenuScene::create();
    d->runWithScene(first);
    market::refreshStore();
    return true;
}
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
// Cocos2dxRenderer delivers surface sizes on the GL thread. A rotation need
// not create a new GL context, so nativeInit alone misses these changes.
void AppDelegate::applicationScreenSizeChanged(int width,int height) {
    auto director=Director::getInstance();
    auto view=director->getOpenGLView();
    if (!view || width<=0 || height<=0) return;
    view->setFrameSize(width,height);
    EventCustom resize(interior::surfaceChanged);
    director->getEventDispatcher()->dispatchEvent(&resize);
    if (!resize.isStopped()) view->setDesignResolutionSize(720,1280,ResolutionPolicy::SHOW_ALL);
}
#endif
void AppDelegate::applicationDidEnterBackground() {
    Director::getInstance()->stopAnimation();
    Audio::pauseAll();
}
void AppDelegate::applicationWillEnterForeground() {
    Director::getInstance()->startAnimation();
    Audio::resumeAll();
}
