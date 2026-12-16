#pragma once
#include "RoomProjection.h"
#include "cocos2d.h"
namespace interior {
int backdropId(int room);
void releaseFurniturePages(bool all);
void frontRoom(cocos2d::Node *parent,int room,int theme,int wallpaper,const cocos2d::Rect &visible);
// Render the detached Lounge once. The carousel and controls stay in full colour.
cocos2d::Node *planBackground(cocos2d::Node *lounge,cocos2d::Size size);
void wallpaperSample(cocos2d::Node *parent,int pattern,cocos2d::Rect box);
cocos2d::Node *frontPiece(cocos2d::Node *parent,const ice::PlacedItem &p,int room,bool selected=false,bool valid=true);
bool frontHit(cocos2d::Node *node,cocos2d::Vec2 world,float pad);
int roomAt(cocos2d::Vec2 point,int foreground);
void thumbnail(cocos2d::Node *parent,int kind,int style,cocos2d::Rect frame);
void planPiece(cocos2d::Node *parent,const ice::PlacedItem &p,int room);
}
