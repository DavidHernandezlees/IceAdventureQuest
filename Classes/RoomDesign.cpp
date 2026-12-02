#include "RoomDesign.h"
#include <algorithm>

namespace ice {
const Furnishing furnishings[decorSlots] = {
    {"roomChair",267,304,100,180}, {"roomRug",565,196,60,100},
    {"roomLamp",175,313,80,140}, {"roomArt",214,169,50,90},
    {"roomSofa",375,255,140,240}, {"roomBed",350,300,150,260},
    {"roomFire",300,255,120,200}, {"roomBooks",235,316,100,180},
    {"roomWardrobe",247,324,120,210}, {"roomDresser",228,196,85,150},
    {"roomTable",226,146,70,125}, {"roomDesk",264,194,90,155},
    {"roomStool",138,116,45,80}, {"roomPlant",128,206,45,80},
    {"roomClock",116,116,45,80}, {"roomMirror",158,180,65,115}
};
const int decorUnlocks[decorStyles]={1,1,5};
int decorPrice(int kind,int style) {
    if (style==0) return 0;
    return style==1 ? furnishings[kind].glacier : furnishings[kind].ember;
}

PlacedItem::PlacedItem(int k,int x,int y,int scale,int style,bool flip)
    : kind(k),style(style),x(x),y(y),scale(scale),flipped(flip) {}
int PlacedItem::width() const { return furnishings[kind].width*scale/100; }
int PlacedItem::height() const { return furnishings[kind].height*scale/100; }
bool PlacedItem::onWall() const { return kind==Art || kind==Clock || kind==Mirror; }
void PlacedItem::constrain() {
    scale=std::max(50,std::min(120,scale));
    const int margin=(width()+1)/2+6;
    x=std::max(margin,std::min(roomSize-margin,x));
    const int bottom=onWall()?350:12;
    const int top=onWall()?roomSize-18-height():kind==Rug?330-height():310;
    y=std::max(bottom,std::min(top,y));
}
bool PlacedItem::operator==(const PlacedItem &p) const {
    return kind==p.kind && style==p.style && x==p.x && y==p.y &&
           scale==p.scale && flipped==p.flipped;
}
bool PlacedItem::valid() const {
    if (kind<0 || kind>=decorSlots || style<0 || style>=decorStyles) return false;
    auto bounded=*this;
    bounded.constrain();
    return bounded==*this;
}
bool RoomDesign::operator==(const RoomDesign &other) const {
    return theme==other.theme && pieces==other.pieces;
}
RoomDesign chalet() {
    RoomDesign d;
    d.pieces={{Chair,303,150},{Rug,330,56},{Lamp,568,198},{Art,532,468}};
    return d;
}
RoomDesign furnished(int theme) {
    RoomDesign d;
    d.theme=theme;
    switch (theme) {
    case 0:
        d.pieces={{Rug,306,35,100},{Sofa,218,196,90},{Table,280,83,80},
                  {Fire,534,272,88},{Art,534,505,85},{Plant,628,123,72}};
        break;
    case 1:
        d.pieces={{Rug,355,58,110},{Bed,286,138,105},{Wardrobe,558,268,87},
                  {Lamp,83,235,72},{Stool,460,72,86},{Clock,568,584,80}};
        break;
    case 2:
        d.pieces={{Books,540,266,92},{Desk,218,240,95},{Rug,282,37,95},
                  {Stool,210,151,90},{Chair,521,56,66},{Plant,74,112,84}};
        break;
    case 3:
        d.pieces={{Rug,358,55,105},{Chair,152,123,82},{Chair,565,123,82,0,true},
                  {Table,354,105,82},{Plant,370,280,92},{Art,539,456,100}};
        break;
    case 4:
        d.pieces={{Mirror,540,498,95},{Dresser,540,267,102},{Bed,234,163,102},
                  {Stool,493,134,89},{Plant,635,85,80},{Rug,318,37,108}};
        break;
    }
    return d;
}
}
