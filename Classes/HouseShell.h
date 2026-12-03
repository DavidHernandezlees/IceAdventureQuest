#pragma once
#include "RoomProjection.h"
#include "cocos2d.h"

namespace interior {
float planScale();
cocos2d::Vec2 project(float x,float y,float z,int room,View view);
cocos2d::Vec2 planPoint(float x,float y,int room);
void winterScenery(cocos2d::Node *viewport,bool overhead);
void garden(cocos2d::Node *parent,bool plan);
}
