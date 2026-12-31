
#include "world_geometry.hpp"
#include <cstdio>
#include <stdexcept>
#include <numbers>
using namespace energy_island;
int main()
{
    std::array<ModelGeometry,5> models;
    std::array<const ModelGeometry*,5> refs{};
    const std::array<const char*,5> names{"workshop","sun-garden","windmill","tide-gate","island-core"};
    for(std::size_t i=0;i<models.size();++i)
    {
        if(!models[i].load(std::string("assets/models/")+names[i]+".eim"))throw std::runtime_error("model");
        refs[i]=&models[i];
    }
    std::uint64_t digest=1469598103934665603ull;
    std::size_t queries{},safe_count{},clear_count{};
    const auto fold=[&](bool value){++queries;digest^=value;digest*=1099511628211ull;};
    for(int upgrades=0;upgrades<4;++upgrades)
    for(int repairs=0;repairs<9;++repairs)
    {
        Game game;
        game.new_game();
        game.state.shelter=(upgrades&1)!=0;
        game.state.press=(upgrades&2)!=0;
        for(auto& place:game.state.places)place.discovered=true;
        for(int p=2;p<5;++p)game.state.places[p].repaired=(std::min(repairs,7)&(1<<(p-2)))!=0;
        game.state.places[5].repaired=repairs==8;
        WorldGeometry world;
        if(!world.build(game)||!world.attach_models(game,refs))throw std::runtime_error("world");
        game.set_world_geometry(&world);
        game.set_character_geometry(&world.character_geometry());
        for(int place=0;place<kPlaceCount;++place)
        for(float radius:{0.25f,0.75f,1.5f,3.0f,5.0f})
        for(int angle=0;angle<12;++angle)
        for(float height:{0.0f,1.2f,4.4f})
        {
            const float turn=2*std::numbers::pi_v<float>*angle/12;
            auto point=places()[place].position+gizlet::Vec3{radius*std::cos(turn),0,radius*std::sin(turn)};
            point.y=game.ground_height(point.x,point.z)+height;
            CapsuleSweepStats stats{};
            const bool safe=world.safe_character(game,point,stats);
            safe_count+=safe;
            fold(safe);
            for(float time:{0.0f,10.0f,23.0f})
            {
                auto phase=facility_phase(game);
                phase.seconds=time;
                const bool clear=world.clear_character(game,point,phase,stats);
                clear_count+=clear;
                fold(clear);
            }
        }
    }
    std::printf("{\"worlds\":36,\"queries\":%zu,\"safe_count\":%zu,\"clear_count\":%zu,\"digest\":\"%016llx\"}\n",queries,safe_count,clear_count,static_cast<unsigned long long>(digest));
}
