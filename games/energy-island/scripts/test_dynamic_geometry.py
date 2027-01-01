#!/usr/bin/env python3
"""解析运动、闭合体与真实Bob设施的无窗口独立探针。"""
from pathlib import Path
import os
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get("GIZLET_SDK_DIR", ROOT / "../../sdk")).resolve()
SOURCE = r'''
#include "game.hpp"
#include "model_geometry.hpp"
#include "facility_pose.hpp"
#include "character_geometry.hpp"
#include <string>
#include <vector>
#include <cstdio>
#include <stdexcept>
#include <limits>
#define private public
#include "world_geometry.hpp"
#undef private
using namespace energy_island;
using gizlet::Vec3;
int checks = 0;
void expect(bool value, const char *message)
{
    ++checks;
    if (!value) throw std::runtime_error(message);
}
std::vector<CharacterTriangle> wall()
{
    return {{{0, -3, -3}, {0, 3, -3}, {0, 3, 3}, 1},
            {{0, -3, -3}, {0, 3, 3}, {0, -3, 3}, 2}};
}
std::vector<CharacterTriangle> box(float extent)
{
    const std::array<Vec3,8> v{{{-extent,-extent,-extent},{extent,-extent,-extent},
        {extent,extent,-extent},{-extent,extent,-extent},{-extent,-extent,extent},
        {extent,-extent,extent},{extent,extent,extent},{-extent,extent,extent}}};
    const std::array<std::array<int,4>,6> faces{{{0,3,2,1},{4,5,6,7},{0,4,7,3},
        {1,2,6,5},{0,1,5,4},{3,7,6,2}}};
    std::vector<CharacterTriangle> result;
    for (const auto &f:faces)
    {
        result.push_back({v[f[0]],v[f[1]],v[f[2]],result.size()});
        result.push_back({v[f[0]],v[f[2]],v[f[3]],result.size()});
    }
    return result;
}
void continuous()
{
    CharacterGeometry geometry;
    expect(geometry.build(wall()), "解析墙体就绪");
    CapsuleSweepStats stats{};
    auto hit = geometry.sweep_motion([](float t)
        {return std::pair{Vec3{-1 + 2*t, 0.28f, 0},Vec3{-1 + 2*t, 1.44f, 0}};},
        0.28f, 2, stats);
    expect(hit.hit && hit.converged && std::abs(hit.fraction-0.36f)<0.00002f,
           "平移相对运动首交符合解析比例0.36");
    CharacterGeometry blade;
    expect(blade.build({{{0.5f,-3,0},{2,-3,0},{2,3,0},3},
        {{0.5f,-3,0},{2,3,0},{0.5f,3,0},4}}), "旋转薄板就绪");
    const auto sample = [](float t)
    {
        const double angle = -1.5707963267948966 + t*3.141592653589793;
        // 独立双精度绕Y逆旋转；首末两帧板外，中间穿过。
        const float x = static_cast<float>(std::cos(angle));
        const float z = static_cast<float>(std::sin(angle));
        return std::pair{Vec3{x,0.28f,z},Vec3{x,1.44f,z}};
    };
    expect(blade.proximity(sample(0).first,sample(0).second,0.3f,stats).distance>0.28f &&
           blade.proximity(sample(1).first,sample(1).second,0.3f,stats).distance>0.28f,
           "首末姿态均不接触");
    hit=blade.sweep_motion(sample,0.28f,3.141593f,stats);
    const double reference=(1.5707963267948966-std::asin(0.28))/3.141592653589793;
    expect(hit.hit && hit.converged && std::abs(hit.fraction-reference)<0.00003,
           "弧线中途首交符合独立解析参考");
    const auto tilted=geometry.proximity({-0.7f,0,0},{0.7f,1,0},1,stats);
    expect(tilted.distance<0.00001f,"非竖直局部中心线完整穿过墙面");
    hit=blade.sweep_motion([](float){return std::pair{Vec3{0,0,0},Vec3{0,1,0}};},
        0.28f,std::numeric_limits<float>::quiet_NaN(),stats);
    expect(hit.hit && !hit.converged,"非法速度界安全停止");
}
void volumes_and_escape()
{
    CharacterGeometry geometry;
    expect(geometry.build(box(2),{{0,12,{},{}}}),"独立闭合立方体就绪");
    CapsuleSweepStats stats{};
    const auto inside=geometry.proximity({0,0.28f,0},{0,1.44f,0},0.3f,stats);
    expect(inside.distance<0 && gizlet::length(inside.normal)>0.99f,
           "胶囊深处无近面时仍检测内部及外向脱离法线");
    const auto outside=geometry.proximity({3,0.28f,0},{3,1.44f,0},0.3f,stats);
    expect(outside.distance>0.28f,"闭合体外部不被填充");
    // 两个独立闭合体之间保留空洞，不能把整个组包围盒充实。
    auto first=box(0.5f), second=box(0.5f);
    for(auto &t:first){t.a.x-=2;t.b.x-=2;t.c.x-=2;}
    for(auto &t:second){t.a.x+=2;t.b.x+=2;t.c.x+=2;}
    first.insert(first.end(),second.begin(),second.end());
    expect(geometry.build(first,{{0,12,{},{}},{12,12,{},{}}}),"独立组件就绪");
    expect(geometry.proximity({0,0.28f,0},{0,1.44f,0},0.3f,stats).distance>0.28f,
           "组件间真实空洞仍开放");
    Game game;
    WorldGeometry world;
    expect(world.character_geometry_.build(wall()),"浅穿入墙就绪");
    Vec3 p{-0.2f,0,0};
    CharacterDynamicsStats dynamics;
    expect(world.escape_character(game,p,facility_phase(game),dynamics) && p.x<-0.28f,
           "浅穿入在有限预算内向外脱离");
    expect(dynamics.escapes<=8 && dynamics.escape_distance<=0.5f,
           "脱离累计预算成立");
    expect(world.character_geometry_.build(box(2),{{0,12,{},{}}}),"深穿入世界就绪");
    p={0,0,0}; dynamics={};
    expect(!world.escape_character(game,p,facility_phase(game),dynamics) && p.x==0 && p.y==0,
           "深穿入超过0.5米时不部分提交调位");
}
void stationary_push()
{
    Game game;
    game.state.places[4]={true,true,true};
    const Vec3 origin=places()[4].position;
    const float height=game.ground_height(origin.x,origin.z);
    game.state.player={origin.x,height,origin.z};
    WorldGeometry world;
    WorldGeometry::MovingComponent board;
    board.place=4;board.part="gate";
    game.repair_place=4;game.repair_flash=0.75f;
    expect(board.geometry.build({{{-3,-0.28f,-3},{3,-0.28f,-3},{3,-0.28f,3},1},
        {{-3,-0.28f,-3},{3,-0.28f,3},{-3,-0.28f,3},2}}),"上移闸板就绪");
    world.moving_components_.push_back(std::move(board));
    auto start=facility_phase(game);
    start.elapsed[4]=0.4f;
    CharacterDynamicsStats stats;
    const auto moved=world.move_dynamic(game,start,game.state.player,game.state.player,stats);
    expect(moved.converged && moved.position.y>height+0.03f && stats.contacts>0,
           "角色不按方向键时上移闸板仍推动完整胶囊");
    CapsuleSweepStats check{};
    expect(world.clear_character(game,moved.position,facility_phase(game),check),
           "推挤后完整实体无帧末重叠");
}
void budget_and_blocked()
{
    Game game;
    game.new_game();game.panel=Panel::None;
    WorldGeometry world;
    expect(world.character_geometry_.build(wall()),"跨段预算墙体");
    CharacterDynamicsStats stats;
    stats.escapes=8;
    Vec3 p{-0.2f,0,0};
    expect(!world.escape_character(game,p,facility_phase(game),stats) && stats.escapes==8,
           "后段不重置8次脱离预算");
    stats={};stats.escape_distance=0.49f;
    expect(!world.escape_character(game,p,facility_phase(game),stats) && p.x==-0.2f,
           "后段不重置0.5米累计脱离预算");
    expect(world.character_geometry_.build(box(100),{{0,12,{},{}}}),"无落点闭合体");
    game.set_character_geometry(&world.character_geometry());game.set_world_geometry(&world);
    const auto inventory=game.state.inventory;
    const auto player=game.state.player;
    game.reconcile_player_position();
    expect(game.placement_blocked() && game.state.player.x==player.x &&
           game.state.inventory==inventory,"全部候选受阻时保留位置经济并封锁输入");
    const auto before=game.encode_snapshot();
    game.update({},0.05f);
    expect(game.encode_snapshot()==before && game.character_stats.blocked,
           "封锁状态不推进世界或设施");
    game.panel=Panel::Title;game.update({},0.05f);
    expect(game.placement_blocked(),"标题清理瞬态不能解除无安全落点封锁");
}
void bob_and_game()
{
    std::array<ModelGeometry,5> models;
    const std::array<const char*,5> names{"workshop","sun-garden","windmill","tide-gate","island-core"};
    std::array<const ModelGeometry*,5> refs{};
    for(std::size_t i=0;i<models.size();++i)
    {
        expect(models[i].load(std::string("assets/models/")+names[i]+".eim"),"真实Bob原件读取");
        refs[i]=&models[i];
    }
    Game game;
    game.new_game();game.panel=Panel::None;
    WorldGeometry world;
    expect(world.build(game) && world.attach_models(game,refs),"真实静态与活动设施构建");
    expect(!world.moving_components_.empty(),"真实活动原件参与角色查询");
    game.set_character_geometry(&world.character_geometry());game.set_world_geometry(&world);
    game.reconcile_player_position();
    const auto inventory=game.state.inventory;
    for(int frame=0;frame<10;++frame){game.update({},0.05f);}
    expect(game.state.inventory==inventory && !game.character_stats.fallback,
           "开阔静止输入不调位或改写经济");
    const auto before=game.encode_snapshot();
    const float time=game.state.game_seconds;
    game.panel=Panel::Pause;game.update({},0.05f);
    expect(game.state.game_seconds==time && game.encode_snapshot()==before && game.character_stats.queries==0,
           "暂停冻结活动件、角色和查询");
    for(int repairs=0;repairs<9;++repairs)
    {
      for(int upgrades=0;upgrades<4;++upgrades)
      {
        game.state.shelter=upgrades&1;game.state.press=upgrades&2;
        for(int p=2;p<5;++p){game.state.places[p].repaired=(std::min(repairs,7)&(1<<(p-2)))!=0;}
        game.state.places[5].repaired=repairs==8;
        expect(world.build(game) && world.attach_models(game,refs),"36合法组合真实角色几何");
        for(int place=0;place<kPlaceCount;++place)
        {
        Vec3 landing;
        expect(game.find_safe_position(place,landing),"真实六地点存在有限合法落点");
        CapsuleSweepStats stats{};
        expect(world.clear_character(game,landing,facility_phase(game),stats),"落点完整胶囊无重叠");
        }
      }
    }
}
int main()
{
    try
    {
        continuous();volumes_and_escape();stationary_push();budget_and_blocked();bob_and_game();
        std::printf("{\"checks\":%d,\"dynamic\":true,\"failures\":0}\n",checks);
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr,"动态探针第%d项失败：%s\n",checks,error.what());return 1;
    }
}
'''

def main() -> None:
    build=ROOT / "build/dynamic-review"
    build.mkdir(parents=True,exist_ok=True)
    source=build / "probe.cpp"
    source.write_text(SOURCE)
    binary=build / "probe"
    subprocess.run([os.environ.get("CXX","g++"),"-std=c++23","-O2","-Wall","-Wextra",
        "-Wpedantic","-Werror","-I",str(ROOT / "src"),"-I",str(SDK / "include"),
        "-isystem",str(SDK / "third_party/raylib"),str(source),
        *[str(ROOT / "src" / name) for name in ("world_geometry.cpp","model_geometry.cpp","game.cpp", "production_content.cpp","content.cpp")],
        str(SDK / "src/math3d.cpp"),"-o",str(binary)],check=True)
    subprocess.run([str(binary)],cwd=ROOT,check=True)

if __name__=="__main__":
    main()
