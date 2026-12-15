#pragma once
#include "RoomProjection.h"
#include "cocos2d.h"
namespace interior {
cocos2d::Rect planRoom(int room);
cocos2d::Vec2 planPoint(float x,float y,int room);
cocos2d::Sprite *surface(cocos2d::Node *parent,const char *name,cocos2d::Rect box,int z=0);
void garden(cocos2d::Node *parent);
void floorPlan(cocos2d::Node *parent,int room,int theme);
void swatch(cocos2d::Node *parent,int theme,cocos2d::Rect box);
void shadeRoom(cocos2d::Node *parent,int room,float opacity);
}
