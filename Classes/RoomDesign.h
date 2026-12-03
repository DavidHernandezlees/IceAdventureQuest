#pragma once
#include <array>
#include <vector>

namespace ice {
// Stable save IDs. The first four are the original chalet pieces.
enum FurnitureKind { Chair, Rug, Lamp, Art, Sofa, Bed, Fire, Books, Wardrobe,
            Dresser, Table, Desk, Stool, Plant, Clock, Mirror, SledBench, CrystalLamp, PenguinPlush, GiftChest,
            SkiRack, CocoaCart, SnowFir, IglooNook, decorSlots };
constexpr int decorStyles=3, themeCount=5, roomCapacity=24;
constexpr int roomSize=720;
struct Furnishing {
    const char *name;
    int width, height, glacier, ember;
};
extern const Furnishing furnishings[decorSlots];
extern const int decorUnlocks[decorStyles];
int decorPrice(int kind,int style);
struct PlacedItem {
    int kind, style, x, y, scale;
    bool flipped;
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
    int theme=0;
    std::vector<PlacedItem> pieces;
    bool operator==(const RoomDesign &other) const;
};
// World coordinates in metres. The cutaway has a 6 m square floor.
struct RoomPoint { float x, y, z; };
struct Footprint { float width, depth, height; };
Footprint footprint(const PlacedItem &item);
RoomPoint roomPosition(const PlacedItem &item);
void setRoomPosition(PlacedItem &item, RoomPoint point, bool leftWall);
bool canPlace(const RoomDesign &room, int index);
RoomDesign chalet();
RoomDesign villageLounge();
RoomDesign furnished(int theme);
}
