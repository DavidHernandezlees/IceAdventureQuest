#include "Rewards.h"
#include "RoomProjection.h"
#include "InteriorLayout.h"
#include "InteriorShop.h"
#include "Puzzle.h"
#include "OriginalLevel.h"
#include <cassert>
#include <algorithm>
#include <fstream>
#include <ctime>
#include <cmath>
#include <sstream>

static std::time_t midnight(int month,int day) {
    std::tm t{};
    t.tm_year=124; t.tm_mon=month-1; t.tm_mday=day; t.tm_isdst=-1;
    return std::mktime(&t);
}
static void dailyCountdown() {
    for (auto month:{3,11}) {
        // Spring and fall daylight-saving boundaries in North America.
        const int start=month==3 ? 10 : 3;
        ice::Rewards wallet;
        for(int i=0;i<7;++i) {
            const auto now=midnight(month,start+i);
            const auto next=midnight(month,start+i+1);
            const auto ready=wallet.dailyStatus(now);
            assert(ready.next==i && ready.claimed==i && ready.secondsLeft==0);
            for(int j=0;j<7;++j) assert(ready.revealed(j)==(j<=i));
            assert(wallet.claim(ice::localDay(now)));
            const auto saved=wallet.encode(3);
            ice::Rewards reopened;
            unsigned revision=0;
            assert(reopened.decode(saved,revision));
            const auto waiting=reopened.dailyStatus(now);
            assert(waiting.next==-1 && waiting.claimed==i+1);
            assert(waiting.secondsLeft==std::difftime(next,now));
            assert(reopened.dailyStatus(next-1).secondsLeft==1);
            assert(!reopened.claim(ice::localDay(next-1)) && reopened.encode(3)==saved);
            for(int j=0;j<7;++j) assert(waiting.revealed(j)==(j<=i));
            assert(reopened.dailyStatus(next).next==(i+1)%7);
            assert(reopened.dailyStatus(midnight(month,start+i+2)).next==0);
        }
    }
}

static void roomPerspective() {
    // Rotating and flipping must preserve the dimensions used for placement.
    for (int id=0;id<ice::houseRoomCount;++id) {
        for (int turn=0;turn<4;++turn) for (bool flip:{false,true}) {
            ice::PlacedItem rug(ice::Wool,360,100,120,ice::luxeStyle,flip);
            const auto shape=ice::furnishings[rug.kind].shape;
            rug.turns=turn;
            const auto facing=interior::pose(rug);
            const auto f=ice::footprint(rug);
            const ice::RoomPoint origin{.43f,.2f,0};
            const auto corner=interior::floorPoint(origin,facing,shape.width*.6f,shape.depth*.6f,f.height);
            assert(std::abs(std::abs(corner.x-origin.x)-f.width/2)<.0001f);
            assert(std::abs(std::abs(corner.y-origin.y)-f.depth/2)<.0001f);
            const float x=std::abs(corner.x-origin.x),y=std::abs(corner.y-origin.y);
            const auto left=interior::frontProject({origin.x-x,origin.y-y,corner.z},id);
            const auto right=interior::frontProject({origin.x+x,origin.y-y,corner.z},id);
            const auto farLeft=interior::frontProject({origin.x-x,origin.y+y,corner.z},id);
            const auto farRight=interior::frontProject({origin.x+x,origin.y+y,corner.z},id);
            assert(left.y==right.y && left.y<farLeft.y && farLeft.y==farRight.y);
            assert(left.x<farLeft.x && farRight.x<right.x);
            // Both long edges converge at the camera's vanishing point.
            const float ratio=(interior::horizon-farLeft.y)/(interior::horizon-left.y);
            const float mid=interior::frontWidth/2;
            assert(std::abs((left.x-mid)*ratio-(farLeft.x-mid))<.001f);
            assert(std::abs((right.x-mid)*ratio-(farRight.x-mid))<.001f);
        }
        for (auto wall:{ice::East,ice::West}) {
            const float sign=wall==ice::East?1.f:-1.f;
            ice::RoomPoint origin{sign*ice::roomSpecs[id].width/2,.7f,1.2f};
            auto project=[=](float u,float v) {
                return interior::frontProject(interior::wallPoint(origin,wall,u,v),id);
            };
            const auto a=project(sign*.6f,0),b=project(sign*.6f,.8f);
            const auto c=project(-sign*.6f,0),d=project(-sign*.6f,.8f);
            assert(a.x==b.x && c.x==d.x && b.y-a.y>d.y-c.y && a.y<c.y);
        }
    }
    // Recover points on the front, top and side from the baked camera.
    for (int turn=0;turn<4;++turn) {
        auto s=interior::furnitureSurface({1.2f,2.f,1.5f},turn,.86f);
        auto check=[=](float x,float y,float z) {
            const float u=x*s.cosine-y*s.sine;
            const float v=(x*s.sine+y*s.cosine)*.309016994f+z*.951056516f;
            const auto point=s.local(u,v);
            assert(std::abs(point.x-x)<.0001f && std::abs(point.y-y)<.0001f &&
                   std::abs(point.z-z)<.0001f);
        };
        check(.1f,-s.halfDepth,.38f);
        check(-.2f,.25f,s.top);
        if(s.sine!=0) check(s.sine>0?-s.halfWidth:s.halfWidth,0,.42f);
    }
}

int main() {
    roomPerspective();
    dailyCountdown();
    // Check successive local calendar dates, including the US daylight-saving transition.
    std::tm t{};
    t.tm_year=124; t.tm_mon=2; t.tm_mday=9; t.tm_hour=12; t.tm_isdst=-1;
    int march9=ice::localDay(std::mktime(&t));
    t.tm_mday=10; t.tm_isdst=-1;
    assert(ice::localDay(std::mktime(&t))==march9+1);
    ice::Rewards r;
    assert((r.boosters == std::array<int,4>{{3,1,3,1}}));
    assert(r.spendBooster(1) && !r.spendBooster(1));
    unsigned depletedRevision = 0;
    ice::Rewards depleted;
    assert(depleted.decode(r.encode(1), depletedRevision) && depleted.boosters[1] == 0);
    r.boosters.fill(0); // Start the following reward transactions with empty inventory.
    for (int i=0; i<7; ++i) {
        assert(r.nextDay(10+i)==i);
        assert(r.claim(10+i));
        assert(!r.claim(10+i) && !r.claim(9+i));
        unsigned revision=0;
        ice::Rewards reload;
        assert(reload.decode(r.encode(12),revision) && revision==12);
        r=reload;
    }
    assert(r.gold==1900 && (r.boosters==std::array<int,4>{{1,1,1,1}}));
    assert(r.claim(17) && r.streak==1);
    assert(r.claim(19) && r.streak==1);
    assert(r.video(100000) && !r.video(99999) && !r.video(103599) && r.video(103600));
    assert(!r.selectPet(0,5) && r.selectPet(0,6));
    assert(!r.selectPet(1,30) && r.selectPet(1,31));
    assert(!r.care(0,5) && r.care(0,31) && r.care(0,31));
    assert(r.level==2 && r.smiles==0 && r.food==1);
    assert(r.care(1,31) && r.soap==2 && r.smiles==2);
    assert(r.care(2,31) && r.hats[1]==1 && r.hats[0]==0);
    int before=r.gold;
    assert(r.buy(0) && r.food==2 && r.gold==before-ice::foodPrice);
    assert(r.buy(2) && r.boosters[0]==2 && r.spendBooster(0));
    r.gold=0;
    assert(!r.buy(5) && r.boosters[3]==1);
    assert(!r.purchase(8,"id",1) && !r.purchase(0,"",1));
    assert(r.purchase(5,"coin-order",2) && r.gold==1000);
    assert(r.purchase(6,"bundle-order",1) && r.gold==1500 && r.boosters[0]==2);
    unsigned revision=0;
    ice::Rewards saved;
    assert(saved.decode(r.encode(8),revision) && saved.hats[1]==1 && saved.level==2);
    assert(saved.purchase(5,"coin-order",2) && saved.gold==1500);
    assert(saved.purchase(6,"bundle-restore",1) && saved.gold==1500);
    assert(saved.purchase(7,"second-bundle",1));
    assert(saved.gold==4300 && saved.boosters[0]==7 && saved.boosters[3]==1);
    assert(!saved.decode("[1,9",revision));
    assert(!saved.decode("{}",revision));
    ice::Rewards chests;
    assert(chests.decode("[1,12,300,-1,0,0,0,0,0,0,3,3,0,1,0,0,0,0,0,0,0,[]]",revision));
    assert(chests.gold==300 && chests.starChests==0 && revision==12);
    assert(!chests.claimStarChest(19,0,0) && chests.claimStarChest(20,0,1));
    assert(!chests.claimStarChest(20,0,1) && chests.claimStarChest(60,1,2));
    assert(chests.claimStarChest(60,2,3) && !chests.claimStarChest(60,2,3));
    assert((chests.boosters==std::array<int,4>{{1,1,1,1}}));
    assert(chests.decode(chests.encode(13),revision) && chests.starChests==3);
    assert(chests.claimStarChest(80,2,3) && chests.boosters[2]==2);
    ice::Rewards room;
    assert(room.decode("[2,7,300,-1,0,0,0,0,0,0,3,3,0,1,0,0,0,0,0,0,0,[],2]",revision));
    assert(room.starChests==2 && room.ownsDecor(0,0) && !room.ownsDecor(0,1));
    assert(room.decode("[3,7,300,-1,0,0,0,0,0,0,3,3,0,1,0,0,0,0,0,0,0,[],2,[[3,1],[1,0],[1,0],[1,0]]]",revision));
    assert(room.design.pieces[0].style==1 && room.ownsDecor(ice::Chair,1));
    const auto oldRoom=room.design;
    for (int i=0;i<ice::themeCount;++i) assert(room.applyRoom(ice::furnished(i),1));
    assert(room.applyRoom(oldRoom,1) && room.gold==300);
    // Saved IDs are independent of the unlock order. The map points at the
    // next playable stage, so a player on the milestone has not yet cleared it.
    ice::Rewards home;
    assert(ice::houseRoomCount>=7 && ice::decorSlots>=48);
    assert(!ice::roomUnlocked(-1,100) && !ice::roomUnlocked(ice::houseRoomCount,100));
    assert(ice::roomUnlocked(ice::Lounge,1));
    assert(ice::nextRoom(ice::Lounge,1)==ice::Lounge);
    const int order[]={ice::Lounge,ice::Bedroom,ice::RightLounge,ice::Kitchen,
                       ice::Bathroom,ice::Dining,ice::Study};
    for(int i=1;i<7;++i) {
        int id=order[i],level=ice::roomSpecs[id].clearLevel;
        assert(level==i*10);
        assert(!ice::roomUnlocked(id,1) && !ice::roomUnlocked(id,level));
        assert(ice::roomUnlocked(id,level+1));
        assert(ice::nextRoom(order[i-1],level)==ice::Lounge);
        assert(ice::nextRoom(order[i-1],level+1)==id);
        assert(ice::nextRoom(id,level+1)==ice::Lounge);
        auto initial=home.encode(1);
        auto change=home.room(id);
        change.pieces.clear();
        assert(!home.applyRoom(change,level,0,id));
        change.pieces.emplace_back(ice::Sofa,270,205,80,1);
        assert(!home.applyRoom(change,level,140,id));
        assert(home.encode(1)==initial);
        assert(home.applyRoom(change,level+1,140,id));
        ice::Rewards copy;
        assert(copy.decode(home.encode(2),revision) && copy.room(id)==change);
        assert(!copy.applyRoom(home.room(id),1,0,id));
        assert(home.decode(initial,revision));
    }
    for(int id=0;id<7;++id) {
        const auto &layout=home.room(id);
        assert(layout.pieces.size()>=5);
        for(int j=0;j<int(layout.pieces.size());++j) {
            assert(layout.pieces[j].valid() && ice::canPlace(layout,j,id));
            assert(layout.pieces[j].kind>=ice::Cloud);
        }
    }
    ice::Rewards villa;
    ice::RoomDesign set;
    set.pieces={{ice::Rug,358,55,105},{ice::Chair,152,123,82},{ice::Chair,565,123,82,0,true},
                {ice::Table,354,105,82},{ice::Plant,370,280,92},{ice::Art,459,456,100}};
    for (auto &item:set.pieces) item.style=1;
    // Two chairs, one purchase. Stale quotes and partial payment make no changes.
    const int total=60+100+70+45+50;
    assert(villa.roomPrice(set,1)==total && !villa.applyRoom(set,1,total-1));
    assert(villa.applyRoom(set,1,total) && villa.gold==1000-total);
    assert(villa.roomPrice(set,1)==0 && !villa.applyRoom(set,1,total));
    auto layout=oldRoom;
    layout.theme=1;
    layout.pieces.emplace_back(ice::Sofa,270,205,80,2,true);
    assert(!room.applyRoom(layout,5)); // No implicit purchase on drag or undo.
    assert(!room.applyRoom(layout,4,240));
    assert(room.applyRoom(layout,5,240) && room.gold==60);
    assert(room.applyRoom(oldRoom,5) && room.ownsDecor(ice::Sofa,2));
    assert(room.applyRoom(layout,5) && room.gold==60);
    layout.pieces.push_back(layout.pieces[4]);
    layout.pieces.back().x=600;
    layout.pieces.back().constrain();
    assert(room.applyRoom(layout,5) && room.gold==60);
    layout.pieces.back().style=1;
    assert(!room.applyRoom(layout,5,140) && room.gold==60);
    ice::Rewards restored;
    assert(restored.decode(room.encode(8),revision) && revision==8);
    assert(restored.decorOwned==room.decorOwned && restored.design==room.design);
    auto malformed=room.encode(9);
    malformed.replace(malformed.find("270,205"),7,"900,205");
    assert(!restored.decode(malformed,revision) && restored.design==room.design && revision==8);
    layout.pieces.clear();
    assert(room.applyRoom(layout,1));
    assert(restored.decode(room.encode(9),revision) && restored.design.pieces.empty());
    for (int i=0;i<=ice::roomCapacity;++i) layout.pieces.emplace_back(ice::Chair,320,110);
    assert(!room.applyRoom(layout,1));
    layout.pieces.pop_back();
    assert(room.applyRoom(layout,1));
    for (int i=0;i<ice::decorSlots;++i) {
        ice::PlacedItem piece(i,-48,790,200);
        assert(!piece.valid());
        piece.constrain();
        assert(piece.valid() && piece.x>0 && piece.scale==120);
    }
    // A real v4 layout may have an empty room or an owned premium finish.
    const std::string v4="[4,23,285,-1,0,0,0,0,0,0,3,3,0,1,0,0,0,0,0,0,0,[],2,"
        "[3,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1],[4,[0,1,303,150,100,false]]]";
    ice::Rewards house;
    assert(house.decode(v4,revision) && house.room(0).theme==4 && revision==23);
    auto lounge=house.design;
    auto study=house.room(3);
    auto bedroom=house.room(1);
    auto dining=house.room(2);
    assert(house.gold==285 && house.starChests==2 && house.ownsDecor(ice::Chair,1));
    assert(lounge.pieces.size()==1 && lounge.pieces[0]==ice::PlacedItem(ice::Chair,303,150,100,1));
    bedroom.pieces.clear();
    assert(house.applyRoom(bedroom,61,0,1));
    dining.pieces.emplace_back(ice::Sofa,270,205,80,1);
    assert(!house.applyRoom(dining,61,0,2) && house.gold==285);
    assert(house.applyRoom(dining,61,140,2) && house.gold==145);
    assert(house.design==lounge && house.room(3)==study && house.room(1)==bedroom);
    assert(house.applyRoom(dining,61,0,3) && house.gold==145);
    assert(!house.applyRoom(dining,61,0,ice::houseRoomCount));
    const auto encoded=house.encode(24);
    assert(restored.decode(encoded,revision) && revision==24);
    for (int i=0;i<ice::houseRoomCount;++i) assert(restored.room(i)==house.room(i));
    auto broken=encoded;
    auto token=broken.rfind("270,205");
    broken.replace(token,7,"900,205");
    assert(!restored.decode(broken,revision) && restored.encode(24)==encoded);
    broken=encoded;
    token=broken.rfind("4,1,270,205");
    broken[token+2]='2';
    assert(!restored.decode(broken,revision) && restored.encode(24)==encoded);

    ice::RoomDesign floor;
    floor.pieces={{ice::Sofa,300,130},{ice::Table,200,80},{ice::Rug,305,70}};
    auto &sofa=floor.pieces[0];
    auto &table=floor.pieces[1];
    ice::setRoomPosition(sofa,{.74f,-.72f,0},false);
    auto point=ice::roomPosition(sofa);
    assert(std::abs(point.x-.74f)<.02f && std::abs(point.y+.72f)<.02f);
    ice::setRoomPosition(table,point,false);
    assert(!ice::canPlace(floor,1) && ice::canPlace(floor,2));
    ice::setRoomPosition(table,{-2.5f,1,0},false);
    assert(ice::canPlace(floor,1));
    auto bounds=ice::footprint(sofa);
    sofa.flipped=true;
    assert(ice::footprint(sofa).depth==bounds.width);
    ice::setRoomPosition(sofa,{30,-30,0},false);
    point=ice::roomPosition(sofa);
    const auto &den = ice::roomSpecs[0];
    assert(std::abs(point.x + ice::footprint(sofa).width/2 - (den.width/2 - .06f)) < .001f);
    assert(std::abs(point.y - ice::footprint(sofa).depth/2 + (den.depth/2 - .06f)) < .001f);
    ice::setRoomPosition(table,{den.doors[0].at,den.depth/2-.4f,0},false);
    assert(!ice::canPlace(floor,1)); // Door clearance.
    floor.pieces.emplace_back(ice::Art,510,430);
    auto &picture=floor.pieces.back();
    ice::setRoomPosition(picture,{0,-.5f,1.3f},true);
    assert(!ice::canPlace(floor,3)); // Window.
    ice::setRoomPosition(picture,{0,2.f,1.3f},true);
    point=ice::roomPosition(picture);
    assert(point.x< -2.8f && std::abs(point.y-2.f)<.04f && ice::canPlace(floor,3));
    ice::setRoomPosition(picture,{-.9f,0,1.3f},false);
    point=ice::roomPosition(picture);
    assert(point.y>2.8f && std::abs(point.x+.9f)<.04f && ice::canPlace(floor,3));
    for (int theme=0;theme<ice::themeCount;++theme) {
        const auto preset=ice::furnished(theme);
        for (int i=0;i<int(preset.pieces.size());++i) assert(ice::canPlace(preset,i));
    }
    // Openings must connect to the identical opening in the neighboring room.
    for (int id=0;id<ice::houseRoomCount;++id) {
        const auto &spec=ice::roomSpecs[id];
        auto doorPoint=[](const ice::RoomSpec &r,const ice::Door &d) {
            bool vertical=d.wall==ice::East || d.wall==ice::West;
            return ice::RoomPoint{r.x+(vertical?(d.wall==ice::East?1:-1)*r.width/2:d.at),
                                  r.y+(vertical?d.at:(d.wall==ice::North?1:-1)*r.depth/2),0};
        };
        for(int i=0;i<spec.doorCount;++i) {
            auto d=spec.doors[i];auto point=doorPoint(spec,d);
            if(d.exterior) continue;
            bool matched=false;
            for(const auto &other:ice::roomSpecs) for(int j=0;j<other.doorCount;++j) {
                auto candidate=other.doors[j]; auto q=doorPoint(other,candidate);
                if(candidate.wall==(d.wall+2)%4 && std::abs(q.x-point.x)<.001f &&
                   std::abs(q.y-point.y)<.001f) matched=true;
            }
            for(int j=0;j<ice::hallwayCount;++j) {
                const auto &h=ice::hallways[j];
                if(id!=h.start && id!=h.end) continue;
                auto q=h.path[id==h.start?0:h.count-1];
                if(std::abs(q.x-point.x)<.001f && std::abs(q.y-point.y)<.001f) matched=true;
            }
            assert(matched);
        }
        for(int theme=0;theme<ice::themeCount;++theme) {
            auto layout=ice::furnished(theme,id);
            for(int i=0;i<int(layout.pieces.size());++i) assert(ice::canPlace(layout,i,id));
        }
        for(int kind=0;kind<ice::decorSlots;++kind) {
            ice::PlacedItem item(kind,360,112,120);
            if(item.onWall()) continue;
            for(int turn=0;turn<4;++turn) for(int y=-5;y<=5;++y) for(int x=-5;x<=5;++x) {
                item.turns=turn;
                ice::setRoomPosition(item,{x*spec.width/10,y*spec.depth/10,0},false,id);
                auto anchor=ice::roomPosition(item,id);auto size=ice::footprint(item);
                for(int dx:{-1,1}) for(int dy:{-1,1})
                    assert(ice::insideFloor(spec,anchor.x+dx*size.width/2,anchor.y+dy*size.depth/2));
            }
        }
    }
    for (const auto &room : ice::roomSpecs) {
        for (int signX : {-1, 1}) for (int signY : {-1, 1}) {
            assert(ice::insideFloor(room, signX * room.width * .499f, signY * room.depth * .499f));
            assert(!ice::insideFloor(room, signX * room.width * .51f, signY * room.depth * .499f));
        }
    }
    // The old 16-slot v5 house gains the eight free Pine finishes on load.
    auto v5=v4;
    v5[1]='5';v5.pop_back();v5+=",[[1],[2],[3]]]";
    ice::Rewards village;
    assert(village.decode(v5,revision) && village.room(0)==lounge);
    for (int k=ice::SledBench;k<ice::decorSlots;++k) {
        assert(village.ownsDecor(k,0) && !village.ownsDecor(k,1));
        ice::RoomDesign testRoom;
        testRoom.pieces.emplace_back(k,360,112);
        testRoom.pieces.back().constrain();
        if(testRoom.pieces.back().onWall())
            ice::mount(testRoom.pieces.back(),{-.65f,0,1.21f},ice::North,0);
        assert(ice::canPlace(testRoom,0) && village.applyRoom(testRoom,61,0,2));
        ice::Rewards loaded;
        assert(loaded.decode(village.encode(29),revision) && loaded.room(2)==testRoom);
    }
    const auto starter=ice::villageLounge();
    for (int i=0;i<int(starter.pieces.size());++i) assert(ice::canPlace(starter,i));
    for (float height:{720.f,1080.f,1400.f}) {
        auto plan=interior::planFrame(720,height);
        for (int i=0;i<ice::houseRoomCount;++i) {
            const auto &r=ice::roomSpecs[i];
            for(int sign:{-1,1}) {
                assert(std::abs((r.x+sign*r.width/2)*interior::metre-plan.cx)*plan.scale<360);
                assert(std::abs((r.y+sign*r.depth/2)*interior::metre-plan.cy)*plan.scale<height/2);
            }
        }
    }
    // The front camera looks straight down the centreline. Perspective
    // changes apparent size and screen height, with no diagonal shear.
    for(int id=0;id<ice::houseRoomCount;++id) {
        const float d=ice::roomSpecs[id].depth;
        auto near=interior::frontProject({0,0,0},id);
        auto far=interior::frontProject({0,d/2,0},id);
        auto top=interior::frontProject({0,d/2,2},id);
        assert(near.visible && far.visible && near.unit>far.unit);
        assert(near.x==far.x && far.x==top.x && near.y<far.y && far.y<top.y);
        assert(std::abs(far.unit-.143f*interior::frontHeight)<.001f);
        assert(!interior::frontProject({0,-d/2,0},id).visible);
    }
    // The camera gate retains its width and physical scale. Check that
    // the new backdrop extends all the way to each viewport edge.
    auto fillsScreen=[](float width,float height) {
        auto view=interior::frontFrame(width,height);
        float x=view.left(width)+(interior::frontWidth-interior::shellWidth)*.5f*view.scale;
        float y=view.bottom(height)+(interior::shellCenterY-interior::shellHeight*.5f)*view.scale;
        assert(x<=.001f && y<=.001f);
        assert(x+interior::shellWidth*view.scale>=width-.001f);
        assert(y+interior::shellHeight*view.scale>=height-.001f);
        if(width/height<=2.4f && height/width<=2.6f) {
            assert(view.left(width)>=-.001f && view.bottom(height)>=-.001f);
            assert(view.bottom(height)+interior::frontHeight*view.scale<=height+.001f);
            assert(std::abs(view.scale-std::min(width/1536,height/1280))<.00001f);
        }
    };
    for(float w:{720.f,1024.f,1440.f,2048.f}) for(float h:{570.f,724.f,1088.f,1248.f,1408.f,1920.f})
        fillsScreen(w,h);
    // An asymmetric safe area still leaves the selected room on the
    // display centre and both arrows clear of the neighboring previews.
    for (auto dimensions:{std::array<float,2>{720,1440},{1440,800},{1024,1024},{960,1280}}) {
        const float w=dimensions[0],h=dimensions[1];
        for (auto safe:{interior::Focus{0,0,w,h},{72,20,w,h-10},{0,0,w-12,h-64}}) {
            const auto layout=interior::planLayout(w,h,safe);
            assert(layout.x==w/2 && layout.y==h/2);
            const float edge=layout.radius+92*layout.scale;
            assert(layout.x-edge>=safe.left && layout.x+edge<=safe.right);
            assert(layout.y-layout.radius>safe.bottom && layout.y+layout.radius<safe.top);
            assert(layout.spacing-interior::neighborScale*layout.radius>edge);
        }
    }
    assert(interior::swipeStep(-102,6,430)==1);
    assert(interior::swipeStep(92,14,430)==-1);
    assert(interior::swipeStep(15,2,430)==0);
    assert(interior::swipeStep(90,113,430)==0);
    // Picking a projected anchor must preserve its saved position and depth.
    for(int id=0;id<ice::houseRoomCount;++id) {
        for (auto item:ice::furnished(0,id).pieces) {
            if (!interior::inFront(item,id)) continue;
            auto world=ice::roomPosition(item,id);
            auto a=interior::frontProject(world,id);
            auto copy=item;
            interior::placeFront(copy,a.x,a.y,id);
            assert(copy==item);
        }
        for(auto wall:{ice::North,ice::East,ice::West}) {
            ice::PlacedItem art(ice::Print,470,450);
            ice::mount(art,{.12f,1.6f,1.5f},wall,id);
            auto a=interior::frontProject(ice::roomPosition(art,id),id);
            auto moved=art;
            interior::placeFront(moved,a.x,a.y,id);
            assert(moved==art);
        }
        ice::PlacedItem chair(ice::Chair,360,112);
        interior::placeFront(chair,600,160,id);
        auto near=ice::roomPosition(chair,id);
        interior::placeFront(chair,870,interior::horizon,id);
        auto far=ice::roomPosition(chair,id);
        assert(near.x<0 && far.x>0 && near.y<far.y && chair.valid());
    }
    // Phone and tablet rotations leave an unobstructed, aspect-correct room
    // and the complete control surface inside the safe area.
    for (auto size:{ice::PlanPoint{720,1440},ice::PlanPoint{720,1180},
                   ice::PlanPoint{1600,800},ice::PlanPoint{1066,800},ice::PlanPoint{1720,755}}) {
        fillsScreen(size.x,size.y);
        for (auto box:{ice::PlanPoint{720,558},ice::PlanPoint{720,470},
                       ice::PlanPoint{620,276},ice::PlanPoint{620,316}}) {
            auto a=interior::popup(size.x,size.y,box.x,box.y);
            assert(a.x>0 && a.y>0 && a.scale>0 && a.side==interior::Side::None);
            assert(a.x+box.x*a.scale<size.x && a.y+box.y*a.scale<size.y);
        }
        for(float x:{0.f,.15f,.50f,.85f,1.f}) for(float y:{0.f,.25f,.5f,.75f,1.f}) {
            const interior::Focus f{x*size.x-140,y*size.y-70,x*size.x+140,y*size.y+70};
            auto a=interior::popup(size.x,size.y,interior::itemWidth,interior::itemHeight,&f);
            const float endX=a.x+interior::itemWidth*a.scale,endY=a.y+interior::itemHeight*a.scale;
            assert(a.x>0 && a.y>0 && endX<size.x && endY<size.y);
            if (a.side!=interior::Side::None) {
                assert(endX<=f.left || endY<=f.bottom || a.x>=f.right || a.y>=f.top);
            }
            if (size.y>size.x || size.x>=1600) {
                assert(a.side!=interior::Side::None);
                if (x==.5f && y==.5f)
                    assert(a.side==(size.y>size.x?interior::Side::Below:interior::Side::Right));
            }
        }
        const interior::Focus huge{-10,-20,size.x+50,size.y+80};
        auto a=interior::popup(size.x,size.y,interior::itemWidth,interior::itemHeight,&huge);
        assert(a.side==interior::Side::None && a.x>0 && a.y>0 && a.scale>=.8f);
    }
    assert(interior::suggestions(ice::Kitchen,-1,false)[0]==ice::Island);
    assert(interior::suggestions(ice::Study,-1,false)[0]==ice::Work);
    assert(interior::suggestions(ice::Lounge,ice::Cloud,false)[0]==ice::Travertine);
    for(int id=0;id<ice::houseRoomCount;++id) {
        assert(interior::wallTap(768,830,id) && !interior::wallTap(768,120,id));
        assert(interior::suggestions(id,-1,true)[0]==ice::Print);
        for(int kind=-1;kind<ice::decorSlots;++kind) {
            auto picks=interior::suggestions(id,kind,false);
            assert(picks.size()>=4);
            std::set<int> unique;
            for(int k:picks) assert(k!=kind && k>=0 && k<ice::decorSlots && unique.insert(k).second);
        }
    }
    {
        // The preview stays on the starter Lounge even after the player upgrades it.
        ice::Rewards player;
        const auto initial=player.encode(1);
        auto layout=player.room(ice::Lounge);
        assert(player.encode(1)==initial && layout==ice::villageLounge());
        assert(ice::planBackdrop()==layout && layout.wallpaper==0);
        for (const auto &piece:layout.pieces) assert(piece.style==0);
        auto lounge=layout;
        lounge.wallpaper=ice::gildedSilk;
        for (auto &piece:lounge.pieces)
            if (ice::luxeIndex(piece.kind)>=0) piece.style=ice::luxeStyle;
        const int total=player.roomPrice(lounge,1);
        assert(total==1280 && !player.applyRoom(lounge,1,total,ice::Lounge));
        assert(player.encode(1)==initial);
        for (int day=1;day<=4;++day) assert(player.claim(day));
        const int coins=player.gold;
        layout.wallpaper=lounge.wallpaper;
        assert(player.applyRoom(layout,1,0,ice::Lounge));
        std::set<int> paid;
        for (int i=0;i<int(layout.pieces.size());++i) {
            auto &piece=layout.pieces[i];
            assert(ice::canPlace(lounge,i,ice::Lounge));
            if (ice::luxeIndex(piece.kind)<0) continue;
            piece.style=ice::luxeStyle;
            const bool first=paid.insert(piece.kind).second;
            assert(player.applyRoom(layout,1,first?160:0,ice::Lounge));
            assert(player.ownsDecor(piece.kind,ice::luxeStyle));
        }
        assert(paid.size()==8 && player.gold==coins-total);
        assert(layout==lounge && player.roomPrice(lounge,1)==0);
        ice::Rewards reload;
        assert(reload.decode(player.encode(2),revision) && reload.room(ice::Lounge)==lounge);
        assert(ice::planBackdrop()==ice::villageLounge() && !(ice::planBackdrop()==lounge));
        assert(reload.room(ice::Bedroom)==ice::Rewards().room(ice::Bedroom));
        auto invalid=ice::chalet();
        invalid.pieces[0].style=ice::luxeStyle;
        assert(!invalid.pieces[0].valid() && player.roomPrice(invalid,1)<0);
    }
    {
        ice::Rewards shop;
        auto initial=shop.encode(1);
        assert(initial.find("[8,")==0);
        auto design=shop.room(ice::Bedroom);
        design.wallpaper=3;
        int coins=shop.gold;
        assert(!shop.applyRoom(design,10,0,ice::Bedroom));
        assert(shop.applyRoom(design,11,0,ice::Bedroom));
        assert(shop.gold==coins && shop.room(ice::Lounge).wallpaper==0);
        auto updated=shop.encode(2);
        assert(updated.find("[9,")==0);
        ice::Rewards reload;
        assert(reload.decode(updated,revision) && reload.room(ice::Bedroom)==design);
        assert(reload.decode(initial,revision) && reload.room(ice::Bedroom).wallpaper==0);
        design.wallpaper=ice::wallpaperCount;
        assert(!shop.applyRoom(design,11,0,ice::Bedroom));
        auto bad=updated;
        auto start=bad.find("[1,3,[");
        assert(start!=std::string::npos);
        bad[start+3]='9';
        assert(!reload.decode(bad,revision) && reload.encode(1)==initial);
        for (int kind=0;kind<ice::decorSlots;++kind) {
            ice::Rewards buyer;
            ice::RoomDesign order;
            order.pieces.emplace_back(kind,360,112,100,1);
            order.pieces.back().constrain();
            int price=ice::decorPrice(kind,1);
            int before=buyer.gold;
            assert(!buyer.applyRoom(order,1,price+1));
            assert(buyer.gold==before && !buyer.ownsDecor(kind,1));
            if (price>before) continue;
            assert(buyer.applyRoom(order,1,price));
            assert(buyer.ownsDecor(kind,1) && buyer.gold==before-price);
            assert(!buyer.applyRoom(order,1,price) || price==0);
            assert(buyer.applyRoom(order,1,0) && buyer.gold==before-price);
        }
    }
    // The 1.10.0 starter is refreshed independently in each room.
    std::ifstream previous("tests/fixtures/stock-1.10.0.json");
    std::string oldHome;
    std::getline(previous,oldHome);
    assert(restored.decode(oldHome,revision));
    for(int i=0;i<ice::houseRoomCount;++i) assert(restored.room(i)==home.room(i));
    auto moved=oldHome.find("[26,0,298,");
    assert(moved!=std::string::npos);
    oldHome.replace(moved+6,3,"299");
    assert(restored.decode(oldHome,revision));
    assert(restored.room(0).pieces.front().x==299 && restored.room(1)==home.room(1));
    // An older 24-piece wallet opens after the developer appends rooms and toys.
    const std::string v6="[6,25,500,-1,0,0,0,0,0,0,3,3,0,1,0,0,0,0,0,0,0,[],0,"
        "[1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,3],[0,[23,1,360,112,100,false]],[[1],[3],[2]]]";
    assert(village.decode(v6,revision) && village.gold==500 && village.room(0).pieces[0].kind==ice::CanvasTent);
    assert(village.ownsDecor(ice::CanvasTent,1));
    for (int i=24;i<ice::decorSlots;++i) assert(village.ownsDecor(i,0) && !village.ownsDecor(i,1));
    if (ice::houseRoomCount>4 && ice::decorSlots>24) {
        auto newRoom=village.room(4);
        newRoom.pieces.emplace_back(24,360,112);
        newRoom.pieces.back().constrain();
        assert(village.applyRoom(newRoom,61,0,4));
        assert(restored.decode(village.encode(26),revision) && restored.room(4)==newRoom);
    }
    // Four physical facings, independently mirrored, share one save across all views.
    for (int kind=0;kind<ice::decorSlots;++kind) for (bool flip:{false,true}) {
        ice::RoomDesign room;
        room.pieces.emplace_back(kind,420,420,80,0,flip);
        auto &item=room.pieces.front();item.constrain();
        if (item.onWall()) ice::mount(item,{.34f,0,1.44f},ice::North,0);
        else ice::setRoomPosition(item,{.34f,-.48f,0},false);
        auto anchor=ice::roomPosition(item);
        auto originalSize=ice::footprint(item);
        std::set<int> angles;
        for (int r=0;r<4;++r) {
            const auto pose=interior::pose(item);
            angles.insert(pose.rotation());
            assert(item.turns==r && item.flipped==flip);
            if (item.onWall()) {
                assert(ice::wallSide(item)==static_cast<ice::Wall>(r));
                auto world=ice::roomPosition(item);
                assert(interior::nearestWall(world.x,world.y,ice::roomSpecs[0])==ice::wallSide(item));
                assert(pose.rotation()==int(ice::wallSide(item)));
            } else {
                auto q=ice::roomPosition(item);auto size=ice::footprint(item);
                assert(std::abs(q.x-anchor.x)<.035f && std::abs(q.y-anchor.y)<.035f);
                assert(size.width==(r%2?originalSize.depth:originalSize.width));
            }
            assert(village.applyRoom(room,61,0,1));
            assert(restored.decode(village.encode(34),revision) && restored.room(1)==room);
            ice::rotateItem(item,0);
        }
        assert(angles.size()==4 && item.turns==0);
    }
    std::string original=v6;
    original[1]='8';
    original.replace(original.find("[0,[23"),std::string::npos,
        "[0,[0,0,303,150,100,false,0],[1,0,330,56,100,false,0],[2,0,568,198,100,false,0],"
        "[3,0,467,468,100,false,0],[16,0,194,275,100,false,0],[18,0,454,76,100,false,0],"
        "[22,0,383,306,100,false,0]],[[1],[3],[2]]]");
    assert(restored.decode(original,revision) && restored.design==home.design);
    assert(restored.room(1).pieces.empty() && restored.ownsDecor(ice::CanvasTent,1));
    original.replace(original.find("303,150"),3,"305");
    assert(restored.decode(original,revision) && restored.design.pieces[0].x==305);
    auto v7=v6;v7[1]='7';
    assert(restored.decode(v7,revision) && restored.room(0).pieces[0].turns==0);
    auto badTurns=restored.encode(35);
    auto where=badTurns.find("false,0]");
    assert(where!=std::string::npos);
    badTurns[where+6]='4';
    assert(!restored.decode(badTurns,revision) && restored.room(0).pieces[0].turns==0);
    std::ifstream source("Resources/level/1.txt");
    std::ostringstream json;json<<source.rdbuf();
    for(int item=0;item<4;++item) {
        auto level=ice::loadOriginalLevel(json.str());
        level.tutorials.clear();
        ice::Puzzle board(level,42);
        int target=-1;
        for(int i=0;i<int(board.pieces.size());++i)
            if(board.playable(i) && board.pieces[i].color>0 && !board.locked(i)) {target=i;break;}
        if (item == 0) {
            board.cage[target] = 1;
            assert(!board.canTargetBooster(1,target) && board.canTargetBooster(0,target));
        }
        auto beforePieces = board.pieces;
        int moves=board.moves;
        assert(!board.targetBooster(item,-1) && board.targetBooster(item,target));
        auto wave=board.resolve(0);
        assert(!wave.hit.empty() && board.moves==moves);
        if (item == 0) assert(board.cage[target] == 0);
        if (item) assert(wave.fired && wave.hit.size()>1);
        for (int cell = 0; cell < int(beforePieces.size()); ++cell) {
            if (!board.playable(cell)) continue;
            bool hit = std::find(wave.hit.begin(), wave.hit.end(), cell) != wave.hit.end();
            if (item == 1 && (cell % board.width == target % board.width ||
                              cell / board.width == target / board.width)) assert(hit);
            if (item == 2 && std::abs(cell % board.width - target % board.width) <= 1 &&
                             std::abs(cell / board.width - target / board.width) <= 1) assert(hit);
            if (item == 3 && beforePieces[cell].color == beforePieces[target].color) assert(hit);
        }
    }
}
