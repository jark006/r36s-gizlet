#include "game.hpp"
#include <cmath>
#include <cstdio>
using namespace energy_island;
int main()
{
    Game game;game.new_game();game.state.shelter=true;
    struct Sample {const char *name;int place;gizlet::Vec3 offset;float yaw,pitch,distance;};
    const Sample samples[]={
        {"workshop-roof",0,{3.3f,0,-5.6f},0,.315f,4},
        {"workshop-crossing",0,{1,0,0},2.426f,.315f,7},
        {"shelter-diagonal",0,{4.9f,0,3.5f},.885f,.38f,7},
        {"shelter-lookdown",0,{4.9f,0,3.5f},0,.96f,7},
        {"core-crossing",5,{0,0,-4},0,.38f,7}
    };
    for(const auto &sample:samples)
    {
        auto root=places()[sample.place].position;root.y=game.ground_height(root.x,root.z);
        auto player=places()[sample.place].position+sample.offset;
        player.y=game.ground_height(player.x,player.z);
        game.state.player=player;game.state.camera_yaw=sample.yaw;game.state.camera_pitch=sample.pitch;game.state.camera_distance=sample.distance;
        const bool legal=game.valid_state(game.state);
        auto shoulder=player+gizlet::Vec3{0,1.1f,0};
        auto eye=shoulder+gizlet::Vec3{std::sin(sample.yaw)*std::cos(sample.pitch)*sample.distance,
            std::sin(sample.pitch)*sample.distance,std::cos(sample.yaw)*std::cos(sample.pitch)*sample.distance};
        std::printf("{\"name\":\"%s\",\"root\":[%.6f,%.6f,%.6f],\"player\":[%.6f,%.6f,%.6f],\"shoulder\":[%.6f,%.6f,%.6f],\"eye\":[%.6f,%.6f,%.6f],\"ground_clearance\":%.6f,\"valid_state\":%s}\n",sample.name,root.x,root.y,root.z,player.x,player.y,player.z,shoulder.x,shoulder.y,shoulder.z,eye.x,eye.y,eye.z,eye.y-game.ground_height(eye.x,eye.z),legal ? "true" : "false");
    }
}
