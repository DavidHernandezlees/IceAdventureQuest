#pragma once
#include <array>
#include <initializer_list>
#include <vector>

namespace ice {
// Stable save IDs. The first four are the original chalet pieces.
enum FurnitureKind { Chair, Rug, Lamp, Art, Sofa, Bed, Fire, Books, Wardrobe,
            Dresser, Table, Desk, Stool, Plant, Clock, Mirror, SledBench, CrystalLamp, PenguinPlush, GiftChest,
            SkiRack, CocoaCart, SnowFir, CanvasTent, builtinFurnitureCount };
constexpr int luxeStyle=3, decorStyles=luxeStyle+1, themeCount=5, roomCapacity=24;
constexpr int roomSize=720, gildedSilk=5, wallpaperCount=gildedSilk+1;
struct Footprint { float width, depth, height; };
struct Furnishing {
    const char *name;
    int width, height, glacier, ember, art;
    const char *image;
    char placement;
    Footprint shape;
    int crop[5][4];
};
enum Wall { North, East, South, West };
struct FloorBand { float y0,y1,left0,right0,left1,right1; };
struct WallOpening { Wall wall; float at; };
struct Door { Wall wall; float at; bool exterior; };
struct Span { float low,high; };
struct PlanPoint {float x,y;};
struct HallSpec {const PlanPoint *path;int count;float width;int start,end;};
struct RoomSpec {
    const char *name;
    float width, depth;
    int theme;
    float x,y;
    const FloorBand *bands;
    int bandCount;
    const Door *doors;
    int doorCount;
    const WallOpening *windows;
    int windowCount;
    int clearLevel; // Campaign level to complete. Zero means available from the start.
};
#include "HouseCatalog.inc"
constexpr int decorSlots=sizeof(furnishings)/sizeof(*furnishings);
constexpr int houseRoomCount=sizeof(roomSpecs)/sizeof(*roomSpecs);
enum HomeRoom { Lounge, Bedroom, Kitchen, Study, RightLounge, Bathroom, Dining };
enum HomePiece { Cloud=24, Reading, Wool, Travertine, Brass, Olive, Linen, Nightstand, Closet,
    Sideboard, Media, Island, RangeHood, Sink, Fridge, Bath, Vanity, Toilet, OakTable,
    OakChair, Library, Work, Print, Hearth };
bool roomUnlocked(int roomId,int mapLevel);
int nextRoom(int current,int mapLevel);
int luxeIndex(int kind);
inline int finishCount(int kind) {return luxeIndex(kind)<0?luxeStyle:decorStyles;}
extern const int decorUnlocks[decorStyles];
int decorPrice(int kind,int style);
struct PlacedItem {
    int kind, style, x, y, scale;
    bool flipped;
    int turns=0; // Clockwise quarter-turns from the saved orientation.
    PlacedItem(int kind, int x, int y, int scale=100, int style=0, bool flipped=false);
    // Coordinates are the bottom center of the piece in the 720-square room.
    int width() const;
    int height() const;
    bool onWall() const;
    void constrain();
    bool valid() const;
    bool operator==(const PlacedItem &p) const;
};
struct RoomDesign {
    int theme=0, wallpaper=0;
    std::vector<PlacedItem> pieces;
    RoomDesign() = default;
    RoomDesign(int theme, std::initializer_list<PlacedItem> items)
        : theme(theme), pieces(items) {}
    bool operator==(const RoomDesign &other) const;
};
// World coordinates are in metres, relative to the room centre.
struct RoomPoint { float x, y, z; };
bool pegRail(const RoomSpec &room,Wall wall,float &center);
Span wallSpan(const RoomSpec &room,Wall wall);
Span floorSpan(const RoomSpec &room,float lowY,float highY);
bool insideFloor(const RoomSpec &room,float x,float y);
Wall wallSide(const PlacedItem &item);
bool oppositeWall(Wall wall);
void mount(PlacedItem &item,RoomPoint point,Wall side,int roomId);
void rotateItem(PlacedItem &item,int roomId);
Footprint footprint(const PlacedItem &item);
RoomPoint roomPosition(const PlacedItem &item,int roomId=0);
void setRoomPosition(PlacedItem &item, RoomPoint point, bool leftWall,int roomId=0);
bool canPlace(const RoomDesign &room, int index,int roomId=0);
RoomDesign chalet();
RoomDesign villageLounge();
const RoomDesign &planBackdrop();
RoomDesign furnished(int theme,int roomId=0);
}
