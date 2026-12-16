#pragma once
#include "RoomDesign.h"
#include <cstdint>
#include <set>
#include <string>

namespace ice {
struct Prize { int item, count; }; // IDs 4–7 are board boosters. ID 8 is gold.
extern const std::array<Prize, 7> dailyPrizes;
extern const std::array<int, 5> petUnlocks;
extern const std::array<const char *, 8> products;
extern const std::array<int, 8> productGold;
extern const std::array<int, 2> bundleBoosters;
constexpr int videoGold = 100;
constexpr int foodPrice = 25;
constexpr int washPrice = 15;
constexpr int boosterPrice = 100;
int localDay(std::int64_t seconds);
int smileGoal(int level);

// Zero-based claim index, or -1 while waiting. Revealed days include
// today's available prize, but only previously claimed days get a check.
struct DailyStatus {
    int next, claimed, secondsLeft;
    bool revealed(int index) const { return index<claimed || index==next; }
};

struct Rewards {
    int gold = 1000, day = -1, streak = 0;
    std::int64_t videoTime = 0;
    std::array<int, 4> boosters{{3, 1, 3, 1}};
    int food = 3, soap = 3, pet = 0, level = 1, smiles = 0;
    std::array<int, 5> hats{};
    int bundles = 0, starChests = 0;
    std::set<std::string> receipts;
    Rewards() {
        decorOwned.fill(1);
        // Catalog geometry is fixed for this build. Fit the starter sets just once.
        static const auto starter=[] {
            std::array<RoomDesign,houseRoomCount> rooms{};
            for(int id=0;id<houseRoomCount;++id) {
                if(id<=Dining) rooms[id]=furnished(roomSpecs[id].theme,id);
                rooms[id].theme=roomSpecs[id].theme;
            }
            return rooms;
        }();
        design=starter[0];
        for(int id=1;id<houseRoomCount;++id) otherRooms[id-1]=starter[id];
    }
    std::array<int, decorSlots> decorOwned;
    // Room zero keeps the original wallet layout. All other rooms
    // share its collection of purchased furniture styles.
    RoomDesign design;
    std::array<RoomDesign,houseRoomCount-1> otherRooms;
    const RoomDesign &room(int index) const { return index == 0 ? design : otherRooms.at(index-1); }
    bool ownsDecor(int slot, int style) const;
    int roomPrice(const RoomDesign &next, int mapLevel) const;
    bool applyRoom(const RoomDesign &next, int mapLevel, int approvedCoins=0, int roomIndex=0);
    int nextDay(int today) const;
    DailyStatus dailyStatus(std::int64_t now) const;
    bool claim(int today);
    bool claimStarChest(int stars, int firstBooster, int secondBooster);
    bool video(std::int64_t now);
    bool buy(int item); // 0 food, 1 soap, 2–5 board boosters
    bool care(int action, int stage);
    bool selectPet(int index, int stage);
    bool purchase(int product, const std::string &receipt, int quantity);
    bool spendBooster(int index);
    std::string encode(unsigned revision) const;
    bool decode(const std::string &json, unsigned &revision);
};
}
