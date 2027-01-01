#!/usr/bin/env python3
"""无窗口验证共享世界原件、永久通路、棚屋净空与设施共同变换。"""
import hashlib
import json
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parent.parent
SOURCE = r'''
#include "world_geometry.hpp"
#include "facility_pose.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <numbers>
#include <set>
#include <stdexcept>
using namespace energy_island;
using gizlet::Vec3;
int checks{}, states{}, sequence_steps{}, pose_cases{}, closed_parts{};
void expect(bool value, const char *message)
{
    ++checks;
    if (!value) { throw std::runtime_error(message); }
}
bool close(float a, float b) { return std::abs(a-b)<0.00002f; }
using Key=std::array<long long,3>;
Key key(const ModelVertex &v)
{
    return {std::llround(v.x*100000),std::llround(v.y*100000),std::llround(v.z*100000)};
}
std::array<Vec3,2> bounds(const WorldGeometry &world,const WorldPart &part)
{
    Vec3 low{1000,1000,1000},high{-1000,-1000,-1000};
    for(std::size_t i=part.first_triangle*3;i<(part.first_triangle+part.triangle_count)*3;++i)
    {
        const auto &v=world.vertices()[i];
        low={std::min(low.x,v.x),std::min(low.y,v.y),std::min(low.z,v.z)};
        high={std::max(high.x,v.x),std::max(high.y,v.y),std::max(high.z,v.z)};
    }
    return {low,high};
}
void inspect(const WorldGeometry &world)
{
    std::set<std::string> names;
    std::size_t covered=0;
    for(const auto &part:world.parts())
    {
        expect(names.insert(part.id).second,"原件身份唯一");
        expect(part.first_triangle==covered && part.triangle_count>0,"原件精确覆盖三角范围");
        covered+=part.triangle_count;
        if(part.id.starts_with("terrain"))
        {
            expect(!part.closed && (part.semantic_mask&kGeometrySupport),"地形是有支撑语义的开放面");
        }
        if(part.id.starts_with("decor") || part.id.starts_with("evacuation_rope") ||
           part.id.starts_with("sun_water") || part.id.starts_with("sun_plant"))
        {
            expect(!(part.semantic_mask&(kGeometryCharacter|kGeometryVolume)),"装饰、绳、水、植物无角色实体");
        }
        if(part.semantic_mask&kGeometryVolume)
        {
            expect(part.closed && (part.semantic_mask&kGeometryCharacter),"体积仅用于闭合角色实体");
            std::map<std::array<Key,2>,int> edges;
            for(std::size_t i=part.first_triangle*3;i<(part.first_triangle+part.triangle_count)*3;i+=3)
            {
                const std::array<Key,3> points{key(world.vertices()[i]),key(world.vertices()[i+1]),key(world.vertices()[i+2])};
                for(int e=0;e<3;++e)
                {
                    std::array<Key,2> edge{points[e],points[(e+1)%3]};
                    std::sort(edge.begin(),edge.end());++edges[edge];
                }
            }
            expect(std::all_of(edges.begin(),edges.end(),[](const auto &e){return e.second==2;}),
                   "每个角色闭合原件独立满足边二流形");
            ++closed_parts;
        }
    }
    expect(covered*3==world.vertices().size(),"所有顶点属于真实原件");
    expect(world.terrain_end()<=world.decor_end() && world.decor_end()<=world.vertices().size(),"近景分割有界");
    expect(world.near_vertices().size()==world.vertices().size()-world.decor_end()+world.terrain_end(),
           "近景恰好剔除装饰代理");
    for(std::size_t i=0;i<world.near_vertices().size();++i)
    {
        const std::size_t full=i<world.terrain_end()?i:i-world.terrain_end()+world.decor_end();
        const auto &a=world.near_vertices()[i],&b=world.vertices()[full];
        expect(std::bit_cast<std::array<std::uint32_t,9>>(a)==std::bit_cast<std::array<std::uint32_t,9>>(b),
               "近景完整保留同次生成的地形和尾部顶点");
    }
}
void shelter(const WorldGeometry &world,const Game &game,int camp)
{
    Vec3 p=places()[camp].position;p.y=game.ground_height(p.x,p.z);
    float underside=0,top=0;
    int roofs=0,platforms=0,pillars=0;
    const std::string prefix="camp_"+std::to_string(camp)+"_shelter_";
    for(const auto &part:world.parts())
    {
        if(!part.id.starts_with(prefix)){continue;}
        const auto box=bounds(world,part);
        if(part.id.starts_with(prefix+"roof")){underside=box[0].y;++roofs;}
        if(part.id.starts_with(prefix+"platform")){top=box[1].y;++platforms;}
        if(part.id.starts_with(prefix+"pillar")){++pillars;expect(close(box[1].y-p.y,2.1f),"支柱随屋顶提高");}
        // 只检查原件；从中心四向通行的肩点不被整棚包围盒占据。
        for(const Vec3 offset:{Vec3{0,0,0},Vec3{0.6f,0,0},Vec3{-0.6f,0,0},Vec3{0,0,0.6f},Vec3{0,0,-0.6f}})
        {
            const Vec3 probe=p+Vec3{4.9f,0.27f+0.86f,3.5f}+offset;
            const bool inside=probe.x>box[0].x && probe.x<box[1].x && probe.y>box[0].y &&
                              probe.y<box[1].y && probe.z>box[0].z && probe.z<box[1].z;
            expect(!inside,"棚屋中心与四向肩部空隙开放");
        }
    }
    expect(roofs==1 && platforms==1 && pillars==2,"棚屋由四个独立闭合构件组成");
    expect(close(underside-top,1.85f),"实际顶点净高为1.85米");
    expect(underside-top>=1.72f+0.015f,"真实净空容纳候选胶囊及余量");
}
void worlds()
{
    for(int combination=0;combination<9;++combination)
    {
        for(int upgrades=0;upgrades<4;++upgrades)
        {
            Game game;game.new_game();game.panel=Panel::None;
            for(int i=2;i<6;++i)
            {
                const bool fixed=combination==8 || (i<5 && (combination&(1<<(i-2))));
                game.state.places[i]={true,fixed,fixed && i<5};
            }
            game.state.shelter=upgrades&1;game.state.press=upgrades&2;
            expect(game.valid_state(game.state),"36种输入均符合Game不变量");
            const auto snapshot=game.encode_snapshot();
            WorldGeometry world;expect(world.build(game),"合法世界CPU生成成功");
            inspect(world);shelter(world,game,1);if(game.state.shelter){shelter(world,game,0);}
            WorldGeometry repeat;expect(repeat.build(game) && repeat.digest()==world.digest(),"重复生成顶点哈希一致");
            expect(game.encode_snapshot()==snapshot,"CPU生成不改变权威State或快照");
            const auto previous=world.digest();
            game.state.game_seconds=120;game.state.boost_order={-1,-1,-1,-1};
            for(int i=2;i<5;++i){game.state.places[i].export_enabled=false;}
            expect(world.build(game) && world.digest()==previous,"停供和世界时间不撤销永久通路或重塑静态世界");
            ++states;
        }
    }
    std::array<int,3> order{2,3,4};
    do
    {
        Game game;game.new_game();game.panel=Panel::None;
        WorldGeometry world;expect(world.build(game),"六顺序开始世界就绪");
        for(const int place:order)
        {
            game.state.places[place]={true,true,true};
            expect(game.valid_state(game.state) && world.build(game),"六地方顺序的中间世界成立");
            const bool bridge=std::any_of(world.parts().begin(),world.parts().end(),[](const auto &p){return p.id.starts_with("wind_bridge");});
            const bool walkway=std::any_of(world.parts().begin(),world.parts().end(),[](const auto &p){return p.id.starts_with("tide_walkway");});
            expect(bridge==game.state.places[3].repaired && walkway==game.state.places[4].repaired,
                   "修复转换立即按永久事实开放桥与步道");++sequence_steps;
        }
    }while(std::next_permutation(order.begin(),order.end()));
}
void poses()
{
    for(int place=2;place<6;++place)
    {
        Game game;game.new_game();game.panel=Panel::None;
        for(int i=2;i<6;++i){game.state.places[i]={true,true,i<5};}
        Vec3 root=places()[place].position;root.y=game.ground_height(root.x,root.z);
        const Vec3 pivot=place==3?Vec3{0,4.6f,-0.25f}:place==2?Vec3{0,2.1f,1.1f}:Vec3{0,3,0};
        for(int phase=0;phase<=12;++phase)
        {
            game.state.game_seconds=4.3f;
            game.repair_place=phase<12?place:-1;
            game.repair_flash=std::max(0.0f,1.2f-static_cast<float>(phase)*0.1f);
            const auto snapshot=game.encode_snapshot();
            const auto rotor=facility_part_transform(game,place,"rotor");
            expect(gizlet::length(transformed_point(rotor,pivot)-(root+pivot))<0.00002f,"共同变换固定真实转轴");
            const Vec3 local{1.3f,2.7f,-0.8f};
            expect(gizlet::length(inverse_rigid_point(rotor,transformed_point(rotor,local))-local)<0.00002f,
                   "相机逆查询与共同刚体变换相符");
            const auto gate=facility_part_transform(game,place,"gate");
            expect(close(gate.m[13]-root.y,facility_restore_progress(game,place)),"闸板使用同一归位进度");
            const auto before=rotor.m;
            game.panel=Panel::Pause;
            expect(facility_part_transform(game,place,"rotor").m==before,"暂停不按壁钟推进活动件");
            for(int i=2;i<5;++i){game.state.places[i].export_enabled=false;}
            expect(facility_part_transform(game,place,"rotor").m==before,"停供不逆转本地归位");
            for(int i=2;i<5;++i){game.state.places[i].export_enabled=true;}
            expect(game.encode_snapshot()==snapshot,"共同变换与逆查询不改变快照");++pose_cases;
        }
    }
}
int main()
{
    worlds();poses();
    std::printf("{\"checks\":%d,\"geometry_states\":%d,\"sequence_steps\":%d,\"pose_cases\":%d,"
                "\"closed_part_checks\":%d,\"shelter_clearance_m\":1.85,\"failures\":0,\"cpu_only\":true}\n",
                checks,states,sequence_steps,pose_cases,closed_parts);
}
'''


def main():
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', ROOT / '../../sdk')).resolve()
    directory = ROOT / 'build/world-geometry-probe'
    directory.mkdir(parents=True, exist_ok=True)
    source = directory / 'probe.cpp'
    source.write_text(SOURCE)
    inputs = [ROOT / 'src' / name for name in ('character_geometry.hpp', 'world_geometry.cpp', 'world_geometry.hpp',
              'facility_pose.hpp', 'model_geometry.hpp', 'game.cpp', 'production_content.cpp', 'game.hpp', 'content.cpp', 'content.hpp')]
    inputs.append(Path(__file__).resolve())
    before = {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs}
    binary = directory / 'probe'
    subprocess.run([os.environ.get('CXX', 'g++'), '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wpedantic',
                    '-Werror', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
                    '-I', str(ROOT / 'src'), '-I', str(sdk / 'include'), '-isystem', str(sdk / 'third_party/raylib'),
                    str(source), str(ROOT / 'src/world_geometry.cpp'), str(ROOT / 'src/production_content.cpp'), str(ROOT / 'src/game.cpp'),
                    str(ROOT / 'src/content.cpp'), str(sdk / 'src/math3d.cpp'), '-o', str(binary)], check=True)
    result = json.loads(subprocess.check_output([str(binary)], cwd=ROOT, text=True))
    if any(hashlib.sha256(path.read_bytes()).hexdigest() != before[str(path.relative_to(ROOT))] for path in inputs):
        raise RuntimeError('验证期间源码改变，请对稳定输入重跑')
    result['sources'] = before
    (ROOT / 'build/world-geometry-results.json').write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(result, ensure_ascii=False))


if __name__ == '__main__':
    main()
