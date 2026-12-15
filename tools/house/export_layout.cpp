// Export the fitted positions the player actually sees to the optional Blender scene.
#include "RoomProjection.h"
#include <fstream>

int main(int argc,char **argv) {
    if (argc!=2) return 1;
    std::ofstream out(argv[1]);
    out << "room,kind,x,y,z,scale,rotation\n";
    for (int id=0;id<ice::houseRoomCount;++id) {
        const auto &spec=ice::roomSpecs[id];
        const auto room=ice::furnished(spec.theme,id);
        for (const auto &p:room.pieces) {
            auto q=ice::roomPosition(p,id);
            out<<id<<','<<p.kind<<','<<q.x<<','<<q.y<<','<<q.z<<','
               <<p.scale/100.f<<','<<interior::pose(p).rotation()<<'\n';
        }
    }
    out.close();
    return out?0:1;
}
