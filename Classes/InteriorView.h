#pragma once
#include "RoomProjection.h"
#include "cocos2d.h"
namespace interior {
int backdropId(int room);
void frontRoom(cocos2d::Node *parent,int room,int theme,int wallpaper);
void wallpaperSample(cocos2d::Node *parent,int pattern,cocos2d::Rect box);
cocos2d::Node *frontPiece(cocos2d::Node *parent,const ice::PlacedItem &p,int room,bool selected=false,bool valid=true);
int roomAt(cocos2d::Vec2 point,int foreground);
void thumbnail(cocos2d::Node *parent,int kind,int style,cocos2d::Rect frame);
void planPiece(cocos2d::Node *parent,const ice::PlacedItem &p,int room);
}
