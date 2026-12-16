#pragma once
#include "cocos2d.h"
class AppDelegate : private cocos2d::Application {
  public:
    AppDelegate();
    virtual ~AppDelegate();
    virtual void initGLContextAttrs();
    virtual bool applicationDidFinishLaunching();
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
    void applicationScreenSizeChanged(int width,int height) override;
#endif
    virtual void applicationDidEnterBackground();
    virtual void applicationWillEnterForeground();
};