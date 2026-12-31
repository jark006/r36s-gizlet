
#include "navigation.hpp"
#include <chrono>
#include <cstdio>
#include <stdexcept>
using namespace energy_island;
int main()
{
    std::array<ModelGeometry,5> models;
    std::array<const ModelGeometry*,5> refs{};
    const std::array<const char*,5> names{"workshop","sun-garden","windmill","tide-gate","island-core"};
    for (std::size_t i=0;i<models.size();++i)
    {
        if(!models[i].load(std::string("assets/models/")+names[i]+".eim"))throw std::runtime_error("model");
        refs[i]=&models[i];
    }
    const auto now=[](){return std::chrono::steady_clock::now();};
    const auto micros=[&](auto start){return std::chrono::duration<double,std::micro>(now()-start).count();};
    for(int trial=0;trial<5;++trial)
    {
        Game game;
        game.new_game();
        game.state.shelter=game.state.press=true;
        for(auto& place:game.state.places)place.discovered=true;
        for(int i=2;i<6;++i)game.state.places[i].repaired=true;
        const auto begin=now();
        WorldGeometry world;
        if(!world.build(game))throw std::runtime_error("build");
        const auto build_us=micros(begin);
        const auto attach_start=now();
        if(!world.attach_models(game,refs))throw std::runtime_error("attach");
        const auto attach_us=micros(attach_start);
        game.set_world_geometry(&world);
        game.set_character_geometry(&world.character_geometry());
        gizlet::Vec3 from{},to{};
        if(!game.find_safe_position(0,from)||!game.find_safe_position(5,to))throw std::runtime_error("landing");
        CapsuleSweepStats stats{};
        const auto safe_start=now();
        int safe_count=0;
        for(int n=0;n<3000;++n)safe_count+=world.safe_character(game,from,stats);
        const auto safe_us=micros(safe_start);
        std::vector<gizlet::Vec3> route;
        const auto nav_start=now();
        const bool found=find_walking_route(game,world,from,to,route);
        const auto nav_us=micros(nav_start);
        if(!found||safe_count!=3000)throw std::runtime_error("query");
        std::printf("{\"trial\":%d,\"build_us\":%.3f,\"attach_us\":%.3f,\"safe3000_us\":%.3f,\"navigation_us\":%.3f,\"waypoints\":%zu,\"safe_count\":%d}\n",trial,build_us,attach_us,safe_us,nav_us,route.size(),safe_count);
    }
}
