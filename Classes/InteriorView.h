#pragma once

#include "RoomProjection.h"
#include "cocos2d.h"

namespace interior {
cocos2d::Rect planRoom(int room);
int floorDepth(ice::RoomPoint point,View view);
int roomAt(cocos2d::Vec2 point,int foreground);
cocos2d::Vec2 position(const ice::PlacedItem &piece, View view, int room);
void positionAt(ice::PlacedItem &piece, cocos2d::Vec2 point, View view, int room);
bool onWall(cocos2d::Vec2 point,View view,int room);
bool onFloor(cocos2d::Vec2 point, View view, int room);
void shell(cocos2d::Node *parent,int theme,cocos2d::Rect frame,int room=0,View view=View::Corner);
void floorPlan(cocos2d::Node *parent, int room, int theme);
void thumbnail(cocos2d::Node *parent,int kind,int style,cocos2d::Rect frame);
void updateDrag(cocos2d::Node *node,const ice::PlacedItem &piece,View view,int room,bool available);
cocos2d::Node *piece(cocos2d::Node *parent,const ice::PlacedItem &p,View view,int room,bool selected);
}
