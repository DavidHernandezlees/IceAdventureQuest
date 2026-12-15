#pragma once
#include "RoomProjection.h"
#include "cocos2d.h"
namespace interior {
void frontRoom(cocos2d::Node *parent,int room,int theme);
cocos2d::Node *frontPiece(cocos2d::Node *parent,const ice::PlacedItem &p,int room);
int roomAt(cocos2d::Vec2 point,int foreground);
void positionAt(ice::PlacedItem &piece,cocos2d::Vec2 point,int room);
bool onFloor(cocos2d::Vec2 point,int room);
void thumbnail(cocos2d::Node *parent,int kind,int style,cocos2d::Rect frame);
void updateDrag(cocos2d::Node *node,const ice::PlacedItem &piece,int room,bool available);
cocos2d::Node *piece(cocos2d::Node *parent,const ice::PlacedItem &p,int room,bool selected);
}
