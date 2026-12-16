#include "Rewards.h"
#include "json/document.h"
#include "json/writer.h"
#include "json/stringbuffer.h"
#include <algorithm>
#include <ctime>
#include <limits>

namespace ice {
const std::array<Prize, 7> dailyPrizes{{{8,100},{4,1},{5,1},{8,300},{6,1},{7,1},{8,500}}};
const std::array<int, 5> petUnlocks{{6,31,61,91,121}};
const std::array<const char *, 8> products{{"pay_gems100000","pay_gems40000","pay_gems20000",
    "pay_gems6000","pay_gems2800","pay_gems500","pay_onetime_1","pay_onetime_2"}};
const std::array<int, 8> productGold{{100000,40000,20000,6000,2800,500,500,2800}};

const std::array<int, 2> bundleBoosters{{1,5}};

bool Rewards::ownsDecor(int slot, int style) const {
    return slot >= 0 && slot < decorSlots && style >= 0 && style < finishCount(slot) &&
           (decorOwned[slot] & (1 << style)) != 0;
}

// Charge once per distinct, unowned style even if a preset uses it twice.
int Rewards::roomPrice(const RoomDesign &next, int mapLevel) const {
    if (next.theme < 0 || next.theme >= themeCount || next.wallpaper<0 ||
        next.wallpaper>=wallpaperCount || next.pieces.size() > roomCapacity)
        return -1;
    int price = 0;
    auto included = decorOwned;
    for (const auto &p : next.pieces) {
        if (!p.valid()) return -1;
        const int bit = 1 << p.style;
        if (included[p.kind] & bit) continue;
        if (mapLevel < decorUnlocks[p.style]) return -1;
        included[p.kind] |= bit;
        price += decorPrice(p.kind,p.style);
    }
    return price;
}

bool Rewards::applyRoom(const RoomDesign &next, int mapLevel, int approvedCoins, int roomIndex) {
    if (!roomUnlocked(roomIndex,mapLevel)) return false;
    const int price = roomPrice(next,mapLevel);
    if (price < 0 || price != approvedCoins || price > gold) return false;
    (roomIndex == 0 ? design : otherRooms[roomIndex-1]) = next;
    for (const auto &p : next.pieces) decorOwned[p.kind] |= 1 << p.style;
    gold -= price;
    return true;
}

int localDay(std::int64_t seconds) {
    // Civil day number stays consecutive across daylight-saving transitions.
    std::time_t time = static_cast<std::time_t>(seconds);
    auto date = std::localtime(&time);
    if (!date) return -1;
    int month = date->tm_mon + 1;
    int year = date->tm_year + 1900 - (month <= 2);
    month += month > 2 ? -3 : 9;
    return year * 365 + year / 4 - year / 100 + year / 400 + (153 * month + 2) / 5 + date->tm_mday;
}
int smileGoal(int level) {
    static const int goals[] = {6,20,30,30,30,40,40,40,50,50,50,50,60,60,60,60,70,70,70,70,70,
        80,80,80,80,80,90,90,90,90,90,100,100,100,110,110,120,130,140,150,160,170,180,190,200,210,
        220,230,240,250,260,270,280,290,300,320,340,360,380,400,420,440,460,480,500,520,540,560,580,
        600,635,670,705,740,775,810,845,880,915,950,985,1020,1055,1090,1125,1160,1195,1230,1265,
        1300,1335,1370,1405,1440,1475,1510,1545,1580,1615,1650,1685,1720,1755,1790,1825,1860,
        1895,1930,1965,2000,2040,2080,2120,2160,2200};
    return goals[std::min(114,std::max(0,level-1))];
}
static int add(int a, std::int64_t b) {
    return static_cast<int>(std::min<std::int64_t>(std::numeric_limits<int>::max(), a+b));
}
int Rewards::nextDay(int today) const {
    if (today < 0 || today <= day) return -1;
    return static_cast<std::int64_t>(today) - day == 1 ? streak % 7 : 0;
}
DailyStatus Rewards::dailyStatus(std::int64_t now) const {
    const int today=localDay(now);
    const int next=nextDay(today);
    if (next>=0) return {next,next,0};

    // Use the same local calendar boundary as claim(), including 23/25-hour
    // days and a date change while traveling. Never advance the wallet here.
    DailyStatus waiting{-1,streak,0};
    const std::time_t time=static_cast<std::time_t>(now);
    const auto local=std::localtime(&time);
    const auto daysLeft=std::int64_t(day)-today+1;
    if (!local || today<0 || daysLeft>std::numeric_limits<int>::max()/86400) return waiting;
    std::tm reset=*local;
    reset.tm_mday+=static_cast<int>(daysLeft);
    reset.tm_hour=reset.tm_min=reset.tm_sec=0;
    reset.tm_isdst=-1;
    const std::time_t midnight=std::mktime(&reset);
    const double remaining=std::difftime(midnight,time);
    if (midnight!=std::time_t(-1) && remaining>0 && remaining<=std::numeric_limits<int>::max())
        waiting.secondsLeft=static_cast<int>(remaining);
    return waiting;
}
bool Rewards::claim(int today) {
    int index = nextDay(today);
    if (index < 0) return false;
    auto p = dailyPrizes[index];
    if (p.item == 8) gold = add(gold,p.count);
    else boosters[p.item-4] = add(boosters[p.item-4],p.count);
    day = today;
    streak = index+1;
    return true;
}
bool Rewards::claimStarChest(int stars, int firstBooster, int secondBooster) {
    if (starChests >= stars/20 || firstBooster < 0 || firstBooster >= 4 ||
        secondBooster < 0 || secondBooster >= 4) return false;
    boosters[firstBooster] = add(boosters[firstBooster],1);
    if (++starChests % 3 == 0) boosters[secondBooster] = add(boosters[secondBooster],1);
    return true;
}
bool Rewards::video(std::int64_t now) {
    if (now <= 0 || (videoTime && (now < videoTime || now-videoTime < 3600))) return false;
    gold = add(gold,videoGold);
    videoTime = now;
    return true;
}
bool Rewards::buy(int item) {
    if (item < 0 || item > 5) return false;
    int price = item == 0 ? foodPrice : item == 1 ? washPrice : boosterPrice;
    if (gold < price) return false;
    int &count = item == 0 ? food : item == 1 ? soap : boosters[item-2];
    if (count == std::numeric_limits<int>::max()) return false;
    gold -= price;
    ++count;
    return true;
}
bool Rewards::selectPet(int index, int stage) {
    if (index < 0 || index >= 5 || stage < petUnlocks[index]) return false;
    pet = index;
    return true;
}
bool Rewards::care(int action, int stage) {
    if (stage < petUnlocks[pet] || action < 0 || action > 2) return false;
    if (action == 2) {
        hats[pet] = (hats[pet]+1) % (1 + std::min(3,level));
        return true;
    }
    int &stock = action == 0 ? food : soap;
    if (!stock) return false;
    --stock;
    smiles += action == 0 ? 3 : 2;
    if (smiles >= smileGoal(level)) {
        smiles -= smileGoal(level);
        level = std::min(115,level+1);
    }
    return true;
}
bool Rewards::spendBooster(int index) {
    if (index < 0 || index >= 4 || !boosters[index]) return false;
    --boosters[index];
    return true;
}
bool Rewards::purchase(int product, const std::string &receipt, int quantity) {
    if (product < 0 || product >= 8 || receipt.empty() || quantity < 1 || quantity > 999) return false;
    if (!receipts.insert(receipt).second) return true;
    if (product >= 6) {
        int mask = 1 << (product-6);
        if (bundles & mask) return true;
        bundles |= mask;
        for (int i=0; i<3; ++i) boosters[i] = add(boosters[i],bundleBoosters[product-6]);
        quantity = 1;
    }
    gold = add(gold,static_cast<std::int64_t>(productGold[product])*quantity);
    return true;
}
std::string Rewards::encode(unsigned revision) const {
    rapidjson::StringBuffer buf;
    rapidjson::Writer<rapidjson::StringBuffer> w(buf);
    // Keep writing the original format until a wall covering is actually used.
    bool hasPaper=design.wallpaper!=0;
    for (const auto &other:otherRooms) hasPaper=hasPaper || other.wallpaper!=0;
    w.StartArray(); w.Int(hasPaper?9:8); w.Uint(revision);
    for (int n : {gold,day,streak}) w.Int(n);
    w.Int64(videoTime);
    for (int n : boosters) w.Int(n);
    for (int n : {food,soap,pet,level,smiles,bundles}) w.Int(n);
    for (int n : hats) w.Int(n);
    w.StartArray();
    for (const auto &id : receipts) w.String(id.c_str());
    w.EndArray(); w.Int(starChests);
    w.StartArray();
    for (int mask : decorOwned) w.Int(mask);
    w.EndArray();
    auto writeRoom = [&](const RoomDesign &design) {
        w.StartArray(); w.Int(design.theme);
        if (hasPaper) w.Int(design.wallpaper);
        for (const auto &p : design.pieces) {
            w.StartArray();
            for (int n : {p.kind, p.style, p.x, p.y, p.scale}) w.Int(n);
            w.Bool(p.flipped); w.Int(p.turns);
            w.EndArray();
        }
        w.EndArray();
    };
    writeRoom(design);
    w.StartArray();
    for (const auto &other : otherRooms) writeRoom(other);
    w.EndArray(); w.EndArray();
    return buf.GetString();
}
// Exact stock layouts shipped in 1.9.9. Only these untouched rooms get new
// furniture on upgrade. A moved piece, finish change or empty room is a user edit.
static bool previousStarter(int index,const RoomDesign &layout) {
    static const RoomDesign stock[]={
        {0,{{Chair,303,150},{Rug,330,56},{Lamp,568,198},{Art,467,468},
            {SledBench,194,275},{PenguinPlush,454,76},{SnowFir,383,306}}},
        {1,{{Rug,355,58,110},{Bed,286,138,105},{Wardrobe,323,290,87},
            {Lamp,83,235,72},{Stool,460,72,86},{Clock,467,584,80}}},
        {3,{{Rug,358,55,105},{Chair,152,123,82},{Chair,565,123,82,0,true},
            {Table,354,105,82},{Plant,370,280,92},{Art,459,456}}},
        {2,{{Books,333,294,92},{Desk,218,240,95},{Rug,282,37,95},
            {Stool,210,151,90},{Chair,521,56,66},{Plant,74,112,84}}}
    };
    return index>=0 && index<4 && layout==stock[index];
}
// Compare the saved coordinates from 1.10.0, before applying the taller floor plan.
// A changed style, pose, order or empty layout is a player edit.
static bool originalApartment(int index,const RoomDesign &layout) {
    struct Item { int kind,x,y,scale,turns; };
    struct Stock { int theme; std::vector<Item> pieces; };
    static const Stock stock[]={
        {0,{{26,298,175,120,0},{24,280,272,100,0},{27,291,188,100,0},
            {25,111,145,100,3},{28,80,253,100,0},{29,65,307,100,0},
            {47,581,280,100,1},{33,214,17,100,2},{46,448,446,100,0}}},
        {1,{{26,227,164,116,0},{30,243,301,100,0},{31,51,296,100,0},
            {31,449,296,100,0},{32,613,306,96,0},{33,263,13,100,2},
            {29,67,22,100,0},{46,430,489,100,0}}},
        {4,{{36,281,307,100,0},{38,82,303,100,0},{37,126,172,100,3},
            {35,347,145,100,0},{43,277,80,100,2},{43,413,80,100,2},
            {29,652,21,100,0},{33,602,289,100,1}}},
        {2,{{44,100,272,100,3},{45,449,282,100,0},{43,426,210,100,2},
            {26,473,204,83,0},{25,586,38,100,1},{28,374,24,100,0},
            {29,662,137,82,0},{46,422,436,100,3}}},
        {2,{{34,148,269,100,3},{26,317,227,116,1},{24,447,234,100,1},
            {27,306,218,100,1},{25,306,74,100,2},{28,653,168,100,0},
            {29,76,30,100,0},{44,609,308,100,0},{46,394,436,100,0}}},
        {3,{{39,324,304,100,0},{40,131,193,100,3},{41,643,185,100,1},
            {26,463,205,52,0},{29,602,23,85,0}}},
        {0,{{26,360,144,120,0},{42,360,161,100,0},{43,292,221,100,0},
            {43,292,101,100,2},{43,175,161,100,3},{43,428,221,100,0},
            {43,428,101,100,2},{43,545,161,100,1},{33,333,303,100,0},
            {46,475,467,100,0},{29,65,308,100,0},{28,650,27,100,0}}},
    };
    if(index<0 || index>=int(sizeof(stock)/sizeof(*stock))) return false;
    const auto &base=stock[index];
    if(layout.theme!=base.theme || layout.pieces.size()!=base.pieces.size()) return false;
    for(size_t i=0;i<base.pieces.size();++i) {
        const auto &a=base.pieces[i];
        const auto &b=layout.pieces[i];
        if(a.kind!=b.kind || a.x!=b.x || a.y!=b.y || a.scale!=b.scale ||
           a.turns!=b.turns || b.flipped || b.style!=0) return false;
    }
    return true;
}
bool Rewards::decode(const std::string &json, unsigned &revision) {
    rapidjson::Document d;
    d.Parse(json.c_str());
    if (!d.IsArray() || d.Size()<22 || d.Size()>26 || !d[0u].IsInt() ||
        (d[0u].GetInt()!=static_cast<int>(d.Size()-21) && !((d[0u].GetInt()>=6 && d[0u].GetInt()<=9) && d.Size()==26)) ||
        !d[1].IsUint() || !d[5].IsInt64() || d[5].GetInt64()<0 || !d[21].IsArray()) return false;
    for (unsigned i = 2; i <= 20; ++i)
        if (i != 5 && (!d[i].IsInt() || d[i].GetInt() < (i == 3 ? -1 : 0))) return false;
    if (d[4].GetInt()>7 || d[12].GetInt()>4 || d[13].GetInt()<1 || d[13].GetInt()>115 ||
        d[14].GetInt()>=smileGoal(d[13].GetInt()) || d[15].GetInt()>3) return false;
    Rewards r;
    if (d.Size()<25) r.design=chalet();
    if (d.Size()>=23) {
        if (!d[22].IsInt() || d[22].GetInt()<0 || d[22].GetInt()>std::numeric_limits<int>::max()/20) return false;
        r.starChests=d[22].GetInt();
    }
    if (d.Size()==24) {
        const auto &room = d[23];
        if (!room.IsArray() || room.Size()!=4) return false;
        for (unsigned slot=0; slot<4; ++slot) {
            const auto &item = room[slot];
            if (!item.IsArray() || item.Size()!=2 || !item[0u].IsUint() || !item[1].IsUint()) return false;
            const auto mask = item[0u].GetUint(), style = item[1].GetUint();
            if (!(mask & 1u) || mask >= (1u << finishCount(slot)) || style >= unsigned(finishCount(slot)) ||
                !(mask & (1u << style))) return false;
            r.decorOwned[slot] = static_cast<int>(mask);
            r.design.pieces[slot].style = static_cast<int>(style);
        }
    }
    if (d.Size()>=25) {
        const auto &masks = d[23];
        if (!masks.IsArray()) return false;
        const unsigned slots=d[0u].GetInt()>=7?masks.Size():d[0u].GetInt()==6?24:16;
        if (d[0u].GetInt()>=7 && (slots<24 || slots>decorSlots)) return false;
        if (masks.Size()!=slots) return false;
        for (unsigned slot=0; slot<slots; ++slot) {
            const auto &m = masks[slot];
            if (!m.IsUint() || !(m.GetUint() & 1u) || m.GetUint() >= (1u << finishCount(slot))) return false;
            r.decorOwned[slot]=static_cast<int>(m.GetUint());
        }
        auto readRoom = [&](const rapidjson::Value &layout, int index) {
            const bool paper=d[0u].GetInt()>=9;
            const unsigned first=paper?2u:1u;
            if (!layout.IsArray() || layout.Size()<first || layout.Size()>roomCapacity+first ||
                !layout[0u].IsInt() || (paper && !layout[1].IsInt())) return false;
            RoomDesign room;
            room.theme=layout[0u].GetInt();
            if (paper) room.wallpaper=layout[1].GetInt();
            for (unsigned i=first; i<layout.Size(); ++i) {
                const auto &p=layout[i];
                const bool hasRotation=d[0u].GetInt()>=8;
                if (!p.IsArray() || p.Size()!=(hasRotation?7u:6u) || !p[5].IsBool()) return false;
                if (hasRotation && (!p[6].IsInt() || p[6].GetInt()<0 || p[6].GetInt()>3)) return false;
                for (unsigned j=0; j<5; ++j) if (!p[j].IsInt()) return false;
                if (p[0u].GetInt()<0 || unsigned(p[0u].GetInt())>=slots) return false;
                room.pieces.emplace_back(p[0u].GetInt(),p[2].GetInt(),p[3].GetInt(),
                                         p[4].GetInt(),p[1].GetInt(),p[5].GetBool());
                auto &piece=room.pieces.back();
                if (hasRotation) piece.turns=p[6].GetInt();
                else if (piece.onWall()) piece.flipped=false; // Legacy wall facing was encoded by x.
            }
            // Restoring an existing layout must neither unlock it nor charge for it.
            // The campaign frontier belongs to the map, not to this wallet.
            if (r.roomPrice(room,1)!=0) return false;
            if (slots==24 && decorSlots>=48 && previousStarter(index,room)) return true;
            if (!paper && slots==48 && originalApartment(index,room)) return true;
            (index==0 ? r.design : r.otherRooms[index-1])=std::move(room);
            return true;
        };
        if (!readRoom(d[24],0)) return false;
        if (d.Size()==26) {
            const auto &rooms=d[25];
            if (!rooms.IsArray() || rooms.Size()<3 || rooms.Size()>r.otherRooms.size() || (d[0u].GetInt()<7 && rooms.Size()!=3)) return false;
            for (unsigned i=0; i<rooms.Size(); ++i)
                if (!readRoom(rooms[i],int(i)+1)) return false;
        }
    }
    r.gold=d[2].GetInt(); r.day=d[3].GetInt(); r.streak=d[4].GetInt(); r.videoTime=d[5].GetInt64();
    for (unsigned i=0;i<4;++i) r.boosters[i]=d[6+i].GetInt();
    r.food=d[10].GetInt(); r.soap=d[11].GetInt(); r.pet=d[12].GetInt(); r.level=d[13].GetInt();
    r.smiles=d[14].GetInt(); r.bundles=d[15].GetInt();
    for (unsigned i=0;i<5;++i) {
        if (d[16+i].GetInt()>3) return false;
        r.hats[i]=d[16+i].GetInt();
    }
    for (auto it=d[21].Begin();it!=d[21].End();++it) {
        if (!it->IsString()) return false;
        r.receipts.insert(it->GetString());
    }
    *this=std::move(r); revision=d[1].GetUint();
    return true;
}
}
