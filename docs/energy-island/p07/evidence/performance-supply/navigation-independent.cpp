
#include "replay.hpp"
#include <cstdio>
#include <stdexcept>
#include <limits>
using namespace energy_island;
int checks{};
void expect(bool v,const char *m){++checks;if(!v)throw std::runtime_error(m);}
int main(){try{
std::array<ModelGeometry,5> models;
std::array<const ModelGeometry*,5> refs{};
const std::array<const char*,5> names{"workshop","sun-garden","windmill","tide-gate","island-core"};
for(std::size_t i=0;i<5;++i){expect(models[i].load(std::string("assets/models/")+names[i]+".eim"),"load models");refs[i]=&models[i];}
Game game;
for(int p=2;p<6;++p){game.state.places[p].discovered=true;game.state.places[p].repaired=true;game.state.places[p].export_enabled=p!=5;}
WorldGeometry world;
expect(world.build(game)&&world.attach_models(game,refs),"build world");
game.set_world_geometry(&world);game.set_character_geometry(&world.character_geometry());game.reconcile_player_position();
gizlet::Vec3 from;
expect(game.find_safe_position(0,from),"safe start");game.state.player=from;
std::vector<gizlet::Vec3> baseline;
for(std::size_t limit:{1u,4u,64u}){
WalkingRouteSearch search;search.begin(game,world,from,Target{TargetKind::Place,5});
expect(search.route().empty()&&search.expansions()==0,"begin no geometry/no partial route");
expect(search.advance(game,world,0)==WalkingRouteStatus::Searching&&search.checks_last_step()==0,"zero budget");
expect(search.advance(game,world,4,std::chrono::microseconds{0})==WalkingRouteStatus::Searching&&search.checks_last_step()==0,"zero time budget");
int steps=0;
while(search.status()==WalkingRouteStatus::Searching&&steps++<50000){
search.advance(game,world,limit,std::chrono::microseconds::max());
expect(search.checks_last_step()<=limit,"check budget");
expect(search.expansions()<=5000,"expansion budget");
if(search.status()==WalkingRouteStatus::Searching)expect(search.route().empty(),"no partial route");}
expect(search.status()==WalkingRouteStatus::Found,"long route terminates");
CapsuleSweepStats stats{};auto point=from;
for(const auto endpoint:search.route()){
auto checked=endpoint;expect(world.walk_segment(game,point,checked,stats),"every returned edge valid");expect(gizlet::length(checked-endpoint)<0.001f,"endpoint support consistent");point=endpoint;}
expect(game.can_interact({TargetKind::Place,5},point),"actual endpoint visible");
if(baseline.empty())baseline=search.route();else{
expect(baseline.size()==search.route().size(),"same route size across slices");
for(std::size_t i=0;i<baseline.size();++i)expect(gizlet::length(baseline[i]-search.route()[i])<0.00001f,"same route across slices");}
std::printf("limit=%zu steps=%d expansions=%d route=%zu\n",limit,steps,search.expansions(),search.route().size());
}
std::vector<gizlet::Vec3> sync_route;
gizlet::Vec3 destination;expect(game.find_safe_position(5,destination),"safe destination");
expect(find_walking_route(game,world,from,destination,sync_route)&&!sync_route.empty(),"synchronous wrapper no overflow");
WalkingRouteSearch search;
const std::vector<gizlet::Vec3> excessive(34,destination);
search.begin(game,world,from,excessive);expect(search.status()==WalkingRouteStatus::Failed&&search.route().empty(),"34 candidates rejected");
search.begin(game,world,from,std::span<const gizlet::Vec3>{});expect(search.status()==WalkingRouteStatus::Failed&&search.route().empty(),"empty candidates rejected");
search.begin(game,world,from,Target{TargetKind::Place,5});search.advance(game,world,1);game.state.player.x+=0.1f;
expect(search.advance(game,world)==WalkingRouteStatus::Failed&&search.route().empty(),"moved owner cancels search");game.state.player=from;
search.begin(game,world,from,Target{TargetKind::Place,5});search.advance(game,world,1);
const auto snapshot=game.encode_snapshot();expect(game.restore_snapshot(snapshot)==LoadStatus::Ok,"restore same snapshot");expect(search.advance(game,world)==WalkingRouteStatus::Failed&&search.route().empty(),"same-revision restore cancels");
search.begin(game,world,{0,std::numeric_limits<float>::infinity(),0},Target{TargetKind::Place,5});expect(search.status()==WalkingRouteStatus::Failed,"infinite start rejected");
search.begin(game,world,from,Target{TargetKind::Place,99});int steps=0;while(search.status()==WalkingRouteStatus::Searching&&steps++<50)search.advance(game,world,1,std::chrono::microseconds::max());
expect(search.status()==WalkingRouteStatus::Failed&&search.route().empty(),"invalid target fails bounded");
std::printf("checks=%d failures=0\n",checks);
}catch(const std::exception&e){std::fprintf(stderr,"failure at %d: %s\n",checks,e.what());return 1;}}
