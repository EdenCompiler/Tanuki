#include "../Tanuki/room_contents.h"
#include "../Leaf/organic.h"
#include "../Leaf/topology.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
int main(void){
    unsigned rooms=0,apertures=0;
    const BuildingKind roles[]={HOME,SHOP,WORKSHOP,HALL,STOREHOUSE};
    for(int town=0;town<6;town++)for(int role=0;role<5;role++){
        Building b={.town=town,.role=roles[role],.width=8,.length=9,.seed=38,.hp=20,.built=true};
        RoomPlan plan=room_plan(&b);
        for(int floor=0;floor<=(int)plan.upper;floor++){
            RoomContents r=room_contents(&b,floor);assert(r.count>=4);
            assert(!room_furniture_blocks(&b,floor,V3(0,0,0),.22f));
            RoomSlot s;assert(room_service_slot(&b,floor,&s));
            assert(room_furniture_blocks(&b,floor,V3(s.x,0,s.z),.25f));
            Vec3 outside=V3(s.x+s.width*.5f+.5f,0,s.z);
            assert(room_furniture_crossed(&b,floor,outside,V3(s.x,0,s.z),.25f));
            rooms++;
            for(unsigned face=0;face<plan.sides;face++){
                float w=xzdist(room_corner(plan,floor,face),room_corner(plan,floor,(face+1)%plan.sides));
                float h=floor?plan.upper_height:plan.level;
                LeafOpening holes[2];size_t n=room_window_bays(&b,w,h,face,false,holes);assert(n);
                Mesh panel={0};assert(geo_wall_panel(&panel,w,h,.22f,holes,n,RGB(1,1,1)));
                MeshTopology topo;assert(mesh_topology(&panel,.00001f,&topo)&&topo.watertight);
                mesh_free(&panel);apertures+=(unsigned)n;
            }
        }
    }
    Mesh jar={0};const LathePoint profile[]={{0,0},{.5f,0},{1,.5f},{.6f,1},{.4f,1},{.55f,.6f},{.35f,.15f},{0,.15f}};
    assert(mesh_revolve_profile(&jar,profile,8,24,true,NULL,NULL));
    MeshTopology topo;assert(mesh_topology(&jar,.00001f,&topo)&&topo.watertight&&topo.signed_volume>0);
    mesh_free(&jar);
    printf("Shared furniture/service layouts: %u rooms, %u watertight apertures, closed hollow vessel.\n",rooms,apertures);
}
