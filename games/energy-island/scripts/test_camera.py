#!/usr/bin/env python3
"""独立检查真实三角镜头球扫与Scene取景；CPU mock不能替代GPU或真机体验。"""
import argparse
import json
import os
from pathlib import Path
import subprocess

from test_models import ROOT, SCENE_SOURCE, build_probe, sha256


SOURCE = SCENE_SOURCE.split('int main()\n', 1)[0] + r'''
#include "camera_geometry.hpp"
#include "scene_hud.hpp"
#include <limits>
#include <numbers>
#include <stdexcept>
#include <cstdint>
using namespace energy_island;
using gizlet::Vec3;
int checks{}, reference_cases{}, analytical_cases{}, scene_cases{}, continuous_cases{};
int composition_cases{}, blocked_origins{};
float maximum_outward_step{};
std::size_t maximum_queries{}, maximum_nodes{}, maximum_triangles{};
void expect(bool value, const char *message);
void check_stats(const Scene &scene)
{
    const auto stats=scene.camera_stats();
    expect(stats.queries<=18,"构图候选与最终安全查询数量有界");
    maximum_queries=std::max(maximum_queries,stats.queries);
    maximum_nodes=std::max(maximum_nodes,stats.nodes);
    maximum_triangles=std::max(maximum_triangles,stats.triangles);
}
void expect(bool value, const char *message)
{
    ++checks;
    if (!value) { throw std::runtime_error(message); }
}
bool close(float a, float b, float tolerance = 0.00004f)
{
    return std::abs(a - b) <= tolerance;
}
double squared(Vec3 v)
{
    return static_cast<double>(v.x) * v.x + static_cast<double>(v.y) * v.y +
           static_cast<double>(v.z) * v.z;
}
// 参考只计算静态点到三角距离，再对时间采样和二分；不调用生产扫球方程。
double segment_distance_squared(Vec3 p, Vec3 a, Vec3 b)
{
    const Vec3 edge = b - a;
    const double length = squared(edge);
    const double t = length == 0 ? 0 : std::clamp(
        static_cast<double>(gizlet::dot(p - a, edge)) / length, 0.0, 1.0);
    return squared(p - (a + edge * static_cast<float>(t)));
}
double triangle_distance_squared(Vec3 p, const CameraTriangle &triangle)
{
    const Vec3 a = triangle.a, b = triangle.b, c = triangle.c;
    const Vec3 ab = b - a, ac = c - a, n = gizlet::cross(ab, ac);
    const double nn = squared(n);
    const double signed_distance = gizlet::dot(p - a, n);
    if (nn > 1e-18)
    {
        const Vec3 q = p - n * static_cast<float>(signed_distance / nn);
        const double uu = squared(ab), vv = squared(ac), uv = gizlet::dot(ab, ac);
        const double qu = gizlet::dot(q - a, ab), qv = gizlet::dot(q - a, ac);
        const double denominator = uu * vv - uv * uv;
        if (std::abs(denominator) > 1e-18)
        {
            const double u = (qu * vv - qv * uv) / denominator;
            const double v = (qv * uu - qu * uv) / denominator;
            if (u >= 0 && v >= 0 && u + v <= 1)
            {
                return signed_distance * signed_distance / nn;
            }
        }
    }
    return std::min({segment_distance_squared(p, a, b),
                     segment_distance_squared(p, b, c),
                     segment_distance_squared(p, c, a)});
}
float sampled_contact(const std::vector<CameraTriangle> &triangles, Vec3 begin, Vec3 end,
                      float radius, int steps = 512)
{
    const double radius_squared = static_cast<double>(radius) * radius;
    const auto contact = [&](float t)
    {
        const Vec3 p = begin + (end - begin) * t;
        return std::any_of(triangles.begin(), triangles.end(), [&](const auto &triangle)
            { return triangle_distance_squared(p, triangle) <= radius_squared; });
    };
    if (contact(0)) { return 0; }
    for (int step = 1; step <= steps; ++step)
    {
        const float t = static_cast<float>(step) / static_cast<float>(steps);
        if (!contact(t)) { continue; }
        float low = static_cast<float>(step - 1) / static_cast<float>(steps), high = t;
        for (int iteration = 0; iteration < 25; ++iteration)
        {
            const float middle = (low + high) * 0.5f;
            if (contact(middle)) { high = middle; } else { low = middle; }
        }
        return high;
    }
    return 1;
}
float sweep(const std::vector<CameraTriangle> &triangles, Vec3 begin, Vec3 end, float radius)
{
    CameraGeometry geometry;
    geometry.build(triangles);
    CameraSweepStats stats{};
    const float result = geometry.sweep(begin, end, radius, stats);
    expect(std::isfinite(result) && result >= 0 && result <= 1, "扫球返回有限有界比例");
    return result;
}
void analytical()
{
    const std::vector<CameraTriangle> plane{{{-3,-3,0},{3,-3,0},{0,3,0}}};
    const auto case_of = [&](Vec3 begin, Vec3 end, float radius, float expected,
                              const char *message)
    {
        ++analytical_cases;
        expect(close(sweep(plane,begin,end,radius),expected),message);
    };
    case_of({0,0,2},{0,0,-2},0.25f,0.4375f,"正面接触精确比例");
    case_of({0,0,-2},{0,0,2},0.25f,0.4375f,"反面接触不依赖绕序");
    case_of({0,-3.15f,2},{0,-3.15f,-2},0.25f,0.45f,"边胶囊接触精确比例");
    const float vertex_hit = (2 - std::sqrt(0.25f*0.25f - 2*0.15f*0.15f)) / 4;
    case_of({-3.15f,-3.15f,2},{-3.15f,-3.15f,-2},0.25f,vertex_hit,
            "顶点球面接触精确比例");
    case_of({0,-3.25f,2},{0,-3.25f,-2},0.25f,0.5f,"边相切不遗漏");
    case_of({-3.25f,-3,2},{-3.25f,-3,-2},0.25f,0.5f,"顶点相切不遗漏");
    case_of({0,0,0.2f},{0,0,2},0.25f,0,"起点受阻返回零");
    case_of({0,0,0.2f},{0,0,0.2f},0.25f,0,"零长受阻返回零");
    case_of({0,0,2},{0,0,2},0.25f,1,"零长空闲保持比例一");
    case_of({0,0,2},{0,0,-2},0,0.5f,"零半径仍检查三角面");
    case_of({0,-3.251f,2},{0,-3.251f,-2},0.25f,1,"边外侧保持无遮挡");
    case_of({0,0,2},{0,0,1},0.25f,1,"线段之外的面不能提前阻挡");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    case_of({nan,0,0},{0,0,1},0.25f,0,"非有限起点安全拒绝");
    case_of({0,0,1},{inf,0,0},0.25f,0,"非有限终点安全拒绝");
    case_of({0,0,1},{0,0,-1},nan,0,"非有限半径安全拒绝");
    case_of({0,0,1},{0,0,-1},-0.1f,0,"负半径安全拒绝");
    expect(close(sweep({}, {0,0,1}, {0,0,-1},0.25f),1),"空世界无障碍");
    const std::vector<CameraTriangle> gap{{{-3,-3,0},{-1,-3,0},{-1,3,0}},
                                        {{1,-3,0},{3,-3,0},{1,3,0}}};
    expect(close(sweep(gap,{0,0,2},{0,0,-2},0.25f),1),
           "开放几何的整组包围盒不充作实心体");
    const std::vector<CameraTriangle> line{{{-1,0,0},{1,0,0},{1,0,0}}};
    expect(close(sweep(line,{0,0,2},{0,0,-2},0.25f),0.4375f),
           "退化线段保留胶囊接触");
    const std::vector<CameraTriangle> vertex{{{0,0,0},{0,0,0},{0,0,0}}};
    expect(close(sweep(vertex,{0,0,2},{0,0,-2},0.25f),0.4375f),
           "退化点保留球面接触");
    CameraGeometry retained;
    expect(retained.build(plane),"合法几何建树成功");
    expect(!retained.build({{{nan,0,0},{0,0,0},{1,0,0}}}),"非有限几何拒绝提交");
    CameraSweepStats retained_stats{};
    expect(close(retained.sweep({0,0,2},{0,0,-2},0.25f,retained_stats),0.4375f),
           "拒绝非法几何后保留旧树");
    expect(retained.build({}) && retained.triangle_count()==0 && retained.node_count()==0,
           "空树原子替换旧几何");
    for (const float scale : {0.25f,1.0f,2.7f})
    {
        for (const float yaw : {-2.15f,-0.45f,0.0f,1.57f,2.71f})
        {
            const auto transform = [&](Vec3 p)
            {
                return Vec3{p.x*std::cos(yaw)+p.z*std::sin(yaw),p.y,
                             -p.x*std::sin(yaw)+p.z*std::cos(yaw)} * scale + Vec3{13,4,-9};
            };
            const auto base = plane.front();
            const std::vector<CameraTriangle> transformed{{transform(base.a),transform(base.b),
                                                           transform(base.c)}};
            expect(close(sweep(transformed,transform({0,-3.15f,2}),
                               transform({0,-3.15f,-2}),0.25f*scale),0.45f,0.0001f),
                   "刚体旋转、平移与统一缩放保持球扫接触比例");
            ++analytical_cases;
        }
    }
}
std::uint32_t seed = 0x920fed11;
float random_signed()
{
    seed = seed * 1664525u + 1013904223u;
    return static_cast<float>((seed >> 8) & 0xffffffu) / 8388608.0f - 1;
}
void reference()
{
    std::vector<CameraTriangle> triangles;
    for (int x = -3; x <= 3; ++x)
    {
        for (int y = -3; y <= 3; ++y)
        {
            const Vec3 p{static_cast<float>(x)*2,static_cast<float>(y)*2,
                         random_signed()*0.4f};
            triangles.push_back({p+Vec3{-0.7f,-0.7f,0},p+Vec3{0.7f,-0.7f,0},
                                 p+Vec3{0,0.7f,0}});
        }
    }
    // 远处三角增加BVH体积，但不应增加近处逐三角窄相测试。
    for (int index = 0; index < 2000; ++index)
    {
        const float offset = 100 + static_cast<float>(index);
        triangles.push_back({{offset,0,0},{offset+0.5f,0,0},{offset,0.5f,0}});
    }
    CameraGeometry geometry;
    geometry.build(triangles);
    const std::vector<CameraTriangle> local(triangles.begin(),triangles.begin()+49);
    for (int index = 0; index < 240; ++index)
    {
        const Vec3 begin{random_signed()*6,random_signed()*6,2.5f};
        const Vec3 end{begin.x+random_signed()*0.6f,begin.y+random_signed()*0.6f,-2.5f};
        const float radius = 0.15f + (random_signed()+1)*0.075f;
        CameraSweepStats stats{};
        const float actual = geometry.sweep(begin,end,radius,stats);
        const float expected = sampled_contact(local,begin,end,radius);
        if (!close(actual,expected,0.0005f))
        {
            std::fprintf(stderr,"BVH参考失败 %d actual=%.9g expected=%.9g\n",index,actual,expected);
        }
        expect(close(actual,expected,0.0005f),"BVH与独立静态距离时间参考相符");
        expect(stats.triangles < 100,"远处几何通过BVH排除");
        expect(actual == geometry.sweep(begin,end,radius,stats),"固定输入球扫可重复");
        ++reference_cases;
    }
}
Vec3 vertex(const gizlet::Vertex3d &v) { return {v.x,v.y,v.z}; }
void append_transformed(std::vector<CameraTriangle> &result,
                        const std::vector<gizlet::Vertex3d> &vertices,
                        const gizlet::Mat4 &matrix)
{
    for (std::size_t index = 0; index < vertices.size(); index += 3)
    {
        result.push_back({point(matrix,vertex(vertices[index])),
                          point(matrix,vertex(vertices[index+1])),
                          point(matrix,vertex(vertices[index+2]))});
    }
}
std::vector<CameraTriangle> drawn_geometry(Scene &scene, const Game &game)
{
    std::vector<CameraTriangle> result;
    append_transformed(result,uploaded.at(&scene.near_world_),gizlet::Mat4::identity());
    std::vector<const gizlet::Mesh3d *> models;
    for (const auto &part : scene.workshop_.parts()) { models.push_back(&part.mesh); }
    for (const auto &model : scene.facilities_)
    {
        for (const auto &part : model.parts()) { models.push_back(&part.mesh); }
    }
    draws.clear();
    scene.draw_places(game);
    for (const auto &draw : draws)
    {
        if (std::find(models.begin(),models.end(),draw.mesh) != models.end())
        {
            append_transformed(result,uploaded.at(draw.mesh),draw.matrix);
        }
    }
    return result;
}
std::vector<CameraTriangle> local_geometry(const std::vector<CameraTriangle> &triangles,
                                          Vec3 begin, Vec3 end, float radius)
{
    // 独立线段外包范围筛选，仅降低点距采样成本，不使用生产BVH或球扫结果。
    std::vector<CameraTriangle> result;
    const Vec3 low{std::min(begin.x,end.x)-radius,std::min(begin.y,end.y)-radius,
                   std::min(begin.z,end.z)-radius};
    const Vec3 high{std::max(begin.x,end.x)+radius,std::max(begin.y,end.y)+radius,
                    std::max(begin.z,end.z)+radius};
    for (const auto &triangle : triangles)
    {
        if (std::max({triangle.a.x,triangle.b.x,triangle.c.x}) < low.x ||
            std::min({triangle.a.x,triangle.b.x,triangle.c.x}) > high.x ||
            std::max({triangle.a.y,triangle.b.y,triangle.c.y}) < low.y ||
            std::min({triangle.a.y,triangle.b.y,triangle.c.y}) > high.y ||
            std::max({triangle.a.z,triangle.b.z,triangle.c.z}) < low.z ||
            std::min({triangle.a.z,triangle.b.z,triangle.c.z}) > high.z) { continue; }
        result.push_back(triangle);
    }
    return result;
}
void move_to(Game &game, Vec3 p)
{
    p.y = game.ground_height(p.x,p.z);
    game.state.player = p;
}
void load_models(Scene &scene)
{
    const auto load = [&](BobModel &model, const char *name)
    {
        expect(model.load(scene.renderer_,std::string("assets/models/")+name+".eim"),
               "真实EIM加载成功");
    };
    load(scene.lin_,"lin-zhou"); load(scene.li_,"li"); load(scene.pine_,"pine");
    load(scene.rock_,"rock"); load(scene.wood_,"wood-bundle"); load(scene.crystal_,"crystal");
    load(scene.workshop_,"workshop");
    const std::array names{"sun-garden","windmill","tide-gate","island-core"};
    for (std::size_t index=0; index<names.size(); ++index) { load(scene.facilities_[index],names[index]); }
}
void repair_all(Game &game)
{
    // 独立诊断库存用于真实事务，不把这些材料和修复写作玩家成果。
    game.state.inventory.fill(100);
    for (int place=2; place<=5; ++place)
    {
        move_to(game,places()[place].position);
        expect(game.perform({CommandType::Repair,place}),"四设施按真实事务修复");
    }
    const auto snapshot=game.encode_snapshot();
    expect(game.restore_snapshot(snapshot)==LoadStatus::Ok,"稳定修后场有效读档清瞬态");
    game.panel=Panel::None;
}
Vec3 desired_eye(const Game &game)
{
    const float yaw=game.state.camera_yaw,pitch=game.state.camera_pitch;
    return game.state.player + Vec3{0,1.1f,0} +
        Vec3{std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)} *
        game.state.camera_distance;
}
void compare_scene_sweep(Scene &scene, const Game &game, Vec3 begin, Vec3 end,
                          const std::vector<CameraTriangle> &triangles, const char *label)
{
    const auto local = local_geometry(triangles,begin,end,0.25f);
    const float actual = scene.sweep_camera(game,begin,end,0.25f);
    const float expected = sampled_contact(local,begin,end,0.25f,1024);
    if (!close(actual,expected,0.001f))
    {
        std::fprintf(stderr,"真实Scene参考失败 %s actual=%.9g expected=%.9g local=%zu\n",
                     label,actual,expected,local.size());
    }
    expect(close(actual,expected,0.001f),"真实绘制三角与Scene球扫相符");
    ++scene_cases;
}
void old_failures(Scene &scene, Game &game)
{
    struct Sample { Vec3 player,eye; const char *label; bool shelter; };
    const std::array samples{
        Sample{{-8.7f,2.098298f,30.4f},{-8.7f,4.437564f,34.203186f},"workshop-roof",false},
        Sample{{-11,2.300247f,36},{-6.633512f,5.568962f,30.977007f},"workshop-crossing",false},
        Sample{{-7.1f,2.279404f,39.5f},{-2.069047f,5.975847f,43.616795f},"shelter-diagonal",true},
        Sample{{-7.1f,2.279404f,39.5f},{-7.1f,9.113745f,43.514641f},"shelter-lookdown",true},
        Sample{{0,10.715314f,-46},{0,14.411757f,-39.499348f},"core-crossing",false}};
    for (const auto &sample : samples)
    {
        game.new_game(); game.panel=Panel::None; game.state.shelter=sample.shelter;
        move_to(game,sample.player);
        const Vec3 shoulder=game.state.player+Vec3{0,1.1f,0};
        const Vec3 direction=sample.eye-shoulder;
        const float distance=gizlet::length(direction);
        game.state.camera_yaw=std::atan2(direction.x,direction.z);
        game.state.camera_pitch=std::asin(direction.y/distance);
        game.state.camera_distance=std::clamp(distance,4.0f,10.0f);
        expect(game.valid_state(game.state),"旧建筑穿透样本仍为合法状态");
        scene.rebuild_world(game);
        const auto triangles=drawn_geometry(scene,game);
        const auto snapshot=game.encode_snapshot();
        compare_scene_sweep(scene,game,shoulder,sample.eye,triangles,sample.label);
        expect(scene.sweep_camera(game,shoulder,sample.eye,0.25f)<0.9999f,
               "旧失败镜头确实命中真实几何");
        const auto draw_count=draws.size(), upload_count=uploaded.size();
        const int submitted=scene.submitted_triangles_;
        const auto view=scene.resolve_camera(game);
        check_stats(scene);
        expect(game.encode_snapshot()==snapshot,"镜头解析不改变快照");
        expect(draws.size()==draw_count && uploaded.size()==upload_count &&
               scene.submitted_triangles_==submitted,"镜头查询不上传或提交3D几何");
        const auto safe=local_geometry(triangles,view.target,view.eye,0.25f);
        expect(sampled_contact(safe,view.target,view.eye,0.25f,1024)==1,
               "旧失败场的最终target到eye在真实几何前保持余量");
        expect(gizlet::length(view.eye-view.target)<distance,
               "建筑命中后实际镜头立即缩距");
    }
}
void dynamics(Scene &scene, Game &game)
{
    for (int place=2; place<=5; ++place)
    {
        game.new_game(); game.panel=Panel::None;
        repair_all(game);
        move_to(game,places()[place].position+Vec3{0,0,5});
        scene.rebuild_world(game);
        for (int phase=0; phase<=12; ++phase)
        {
            game.state.game_seconds=static_cast<float>(phase)*0.4f;
            if (phase<4)
            {
                game.repair_place=place;
                game.repair_flash=1.2f-static_cast<float>(phase)*0.3f;
            }
            else { game.repair_place=-1; game.repair_flash=0; }
            expect(game.valid_state(game.state),"动态设施参考始终采用合法Game状态");
            const auto triangles=drawn_geometry(scene,game);
            Vec3 root=places()[place].position;
            root.y=game.ground_height(root.x,root.z);
            for (int axis=0; axis<3; ++axis)
            {
                const Vec3 direction=axis==0?Vec3{1,0,0}:axis==1?Vec3{0,1,0}:Vec3{0,0,1};
                const Vec3 center=root+Vec3{0,place==3?4.6f:place==2?2.1f:3.0f,0};
                compare_scene_sweep(scene,game,center-direction*6,center+direction*6,
                                    triangles,"facility-dynamic");
            }
        }
    }
}
void framing(Scene &scene, Game &game)
{
    game.new_game(); game.panel=Panel::None;
    move_to(game,places()[5].position+Vec3{0,0,5.5f});
    game.state.camera_yaw=0; game.state.camera_pitch=0.38f; game.state.camera_distance=7;
    scene.rebuild_world(game);
    const Vec3 shoulder=game.state.player+Vec3{0,1.1f,0};
    const auto ordinary=scene.resolve_camera(game);
    expect(close(gizlet::length(ordinary.eye-shoulder),7),"未发现中枢不自动改构图");
    game.state.places[5].discovered=true;
    for (int index=0; index<60; ++index)
    {
        game.state.game_seconds+=1.0f/30;
        scene.resolve_camera(game);
    }
    const auto snapshot=game.encode_snapshot();
    const auto view=scene.resolve_camera(game);
    check_stats(scene);
    expect(view.framed,"已发现中枢默认镜头触发有界构图");
    expect(view.target.y-shoulder.y>=0 && view.target.y-shoulder.y<=1.2001f,
           "构图目标抬升有界");
    expect(close(view.target.x,shoulder.x) && close(view.target.z,shoulder.z),
           "构图不改变横向目标或用户yaw");
    expect(gizlet::length(view.eye-view.target)<=9.0001f,"构图最多增加两米距离");
    Vec3 root=places()[5].position;
    root.y=game.ground_height(root.x,root.z);
    std::vector<Vec3> subjects{root+Vec3{0,5.99f,1.07f},
                              game.state.player+Vec3{0,0.1f,0},
                              game.state.player+Vec3{0,1.75f,0}};
    for (int index=0; index<4; ++index)
    {
        const float angle=-0.45f+static_cast<float>(index)*std::numbers::pi_v<float>*0.5f;
        subjects.push_back(root+Vec3{std::sin(angle)*1.58f,3.17f,std::cos(angle)*1.58f});
    }
    for (const auto size : {std::array{640,480},std::array{1024,768},std::array{720,540}})
    {
        for (const auto subject:subjects)
        {
            const auto projected=project_to_canvas(subject,view.eye,view.target,size[0],size[1]);
            expect(projected && projected->x>=8 && projected->x<=632 &&
                   projected->y>=8 && projected->y<=472,
                   "默认塔灯、节点与全身投影在三视口内留边");
        }
    }
    expect(game.encode_snapshot()==snapshot,"构图查询不改存档");
    const auto triangles=drawn_geometry(scene,game);
    expect(sampled_contact(local_geometry(triangles,view.target,view.eye,0.25f),
                           view.target,view.eye,0.25f)==1,"有界构图先保证安全");
    for (const float yaw:{1.2f,2.4f,3.14f})
    {
        game.state.camera_yaw=yaw;
        for (int index=0; index<60; ++index)
        {
            game.state.game_seconds+=1.0f/30;
            scene.resolve_camera(game);
        }
        const auto turned=scene.resolve_camera(game);
        expect(!turned.framed,"明显背离中枢的手动镜头不强制追塔");
    }
}
void bounded_compositions(Scene &scene, Game &game)
{
    for (const float radial:{2.4f,5.5f,11.0f})
    {
        for (int side=0; side<4; ++side)
        {
            const float yaw=static_cast<float>(side)*std::numbers::pi_v<float>*0.5f;
            for (const float pitch:{0.315f,0.38f,0.96f})
            {
                for (const float distance:{4.0f,7.0f,10.0f})
                {
                    game.new_game(); game.panel=Panel::None; game.state.places[5].discovered=true;
                    move_to(game,places()[5].position+Vec3{std::sin(yaw)*radial,0,std::cos(yaw)*radial});
                    game.state.camera_yaw=yaw; game.state.camera_pitch=pitch;
                    game.state.camera_distance=distance;
                    expect(game.valid_state(game.state),"有界构图采用合法极限输入");
                    scene.rebuild_world(game);
                    const auto triangles=drawn_geometry(scene,game);
                    const auto snapshot=game.encode_snapshot();
                    const auto view=scene.resolve_camera(game);
                    check_stats(scene);
                    const Vec3 shoulder=game.state.player+Vec3{0,1.1f,0};
                    expect(gizlet::length(view.eye-shoulder)<=std::min(10.0f,distance+2)+0.001f,
                           "互动、侧面与极限镜头的构图距离仍有界");
                    expect(view.target.y-shoulder.y>=0 && view.target.y-shoulder.y<=1.201f,
                           "互动、侧面与极限镜头的目标抬升仍有界");
                    const auto local=local_geometry(triangles,view.target,view.eye,0.25f);
                    const bool origin_blocked=sampled_contact(local,view.target,view.target,0.25f)==0;
                    if (origin_blocked) { ++blocked_origins; }
                    else
                    {
                        const float contact=sampled_contact(local,view.target,view.eye,0.25f,256);
                        if (contact!=1)
                        {
                            std::fprintf(stderr,"最终构图穿透 r=%.2f side=%d pitch=%.3f d=%.1f "
                                         "contact=%.9g eye=(%.4f,%.4f,%.4f) target=(%.4f,%.4f,%.4f)\n",
                                         radial,side,pitch,distance,contact,view.eye.x,view.eye.y,
                                         view.eye.z,view.target.x,view.target.y,view.target.z);
                        }
                        expect(contact==1,"有界构图的最终target-eye在真实三角前安全");
                    }
                    expect(game.encode_snapshot()==snapshot,"极限取景不改合法快照");
                    ++composition_cases;
                }
            }
        }
    }
}
void continuous(Scene &scene, Game &game)
{
    game.new_game(); game.panel=Panel::None; game.state.shelter=true;
    move_to(game,places()[0].position+Vec3{4.9f,0,3.5f});
    game.state.camera_pitch=0.38f; game.state.camera_distance=7;
    scene.rebuild_world(game);
    const auto triangles=drawn_geometry(scene,game);
    float previous_distance=0;
    bool saw_blocked=false, saw_free=false, saw_outward=false;
    for (int index=0; index<=240; ++index)
    {
        game.state.camera_yaw=static_cast<float>(index)*2*std::numbers::pi_v<float>/240;
        game.state.game_seconds=static_cast<float>(index)/30;
        const Vec3 shoulder=game.state.player+Vec3{0,1.1f,0};
        const float direct=scene.sweep_camera(game,shoulder,desired_eye(game),0.25f);
        const auto snapshot=game.encode_snapshot();
        const auto view=scene.resolve_camera(game);
        check_stats(scene);
        const float distance=gizlet::length(view.eye-view.target);
        expect(std::isfinite(distance) && distance>0,"连续绕棚镜头保持有限非零");
        expect(sampled_contact(local_geometry(triangles,view.target,view.eye,0.25f),
                               view.target,view.eye,0.25f,128)==1,
               "连续镜头每帧重新验证真实几何安全");
        expect(game.encode_snapshot()==snapshot,"连续取景不改世界快照");
        if (index>0 && distance>previous_distance)
        {
            maximum_outward_step=std::max(maximum_outward_step,distance-previous_distance);
            // 棚顶提高后可能解除整段遮挡，按既有8/s契约检查恢复比例。
            const float delta = static_cast<float>(index)/30 - static_cast<float>(index-1)/30;
            const float allowed = (game.state.camera_distance-previous_distance) *
                                  (1-std::exp(-8*delta));
            expect(distance-previous_distance<=allowed+0.001f,
                   "向外恢复保持世界时间8/s阻尼且不超调");
            saw_outward=true;
        }
        saw_blocked|=direct<0.9999f;
        saw_free|=direct==1;
        previous_distance=distance;
        ++continuous_cases;
    }
    expect(saw_blocked,"连续样本覆盖棚顶接触");
    // 棚屋中心四向均可能受顶遮挡；另移至台旁检查缩距后向外恢复与暂停。
    move_to(game,places()[0].position+Vec3{0,0,5});
    game.state.camera_yaw=3.14f;
    const auto first=scene.resolve_camera(game);
    game.panel=Panel::Pause;
    const auto paused=scene.resolve_camera(game);
    expect(close(gizlet::length(first.eye-first.target),gizlet::length(paused.eye-paused.target)),
           "暂停不消耗镜头恢复时间");
    game.panel=Panel::None;
    const auto resume=scene.resolve_camera(game);
    expect(close(gizlet::length(paused.eye-paused.target),gizlet::length(resume.eye-resume.target)),
           "恢复同一游戏时刻不补壁钟");
    for (int index=0; index<90; ++index)
    {
        game.state.game_seconds+=1.0f/30;
        const auto view=scene.resolve_camera(game);
        const float distance=gizlet::length(view.eye-view.target);
        saw_free|=scene.sweep_camera(game,view.target,desired_eye(game),0.25f)==1;
        saw_outward|=distance>gizlet::length(first.eye-first.target)+0.01f;
        ++continuous_cases;
    }
    expect(saw_free && saw_outward,"连续样本实际覆盖解除遮挡和向外恢复");
    const auto saved=game.encode_snapshot();
    expect(game.restore_snapshot(saved)==LoadStatus::Ok,"有效普通档恢复");
    game.panel=Panel::None;
    const auto restored=scene.resolve_camera(game);
    expect(close(gizlet::length(restored.eye-restored.target),game.state.camera_distance,0.01f),
           "有效读档清旧镜头缩距缓存");
}
void blocked_start()
{
    Scene scene;
    Game game; game.new_game(); game.panel=Panel::None;
    const Vec3 shoulder=game.state.player+Vec3{0,1.1f,0};
    expect(game.valid_state(game.state),"起点受阻probe采用合法Game输入");
    expect(scene.camera_geometry_.build({{shoulder+Vec3{-1,-1,0},
                                          shoulder+Vec3{1,-1,0},
                                          shoulder+Vec3{0,1,0}}}),"合成受阻几何建树");
    const auto snapshot=game.encode_snapshot();
    const auto view=scene.resolve_camera(game);
    check_stats(scene);
    expect(view.blocked,"起点在三角表面明确标记受阻");
    expect(std::isfinite(view.eye.x) && std::isfinite(view.eye.y) && std::isfinite(view.eye.z),
           "受阻fallback保留有限眼点");
    expect(gizlet::length(view.eye-view.target)>0,"受阻fallback不生成零长渲染镜头");
    expect(game.encode_snapshot()==snapshot,"受阻fallback不修改游戏状态");
}
void interaction_hud(Scene &scene, Game &game)
{
    for (const float time:{0.0f,std::numbers::pi_v<float>/0.6f})
    {
        game.new_game(); game.panel=Panel::None; repair_all(game);
        move_to(game,places()[5].position+Vec3{0,0,2.39f});
        game.state.camera_yaw=0; game.state.camera_pitch=0.38f; game.state.camera_distance=7;
        game.state.game_seconds=time;
        expect(game.valid_state(game.state),"互动HUD采用合法已修设施与镜头");
        scene.rebuild_world(game);
        const auto view=scene.resolve_camera(game);
        const Vec3 right=gizlet::normalized(gizlet::cross(view.target-view.eye,{0,1,0}));
        const Vec3 up=gizlet::normalized(gizlet::cross(right,view.target-view.eye));
        std::vector<HudRect> zones;
        const auto protect=[&](Vec3 p,float radius)
        {
            const auto center=project_to_canvas(p,view.eye,view.target,640,480);
            expect(center.has_value(),"互动HUD关键主体全部投影在屏内");
            float h=12,v=12;
            if(auto edge=project_to_canvas(p+right*radius,view.eye,view.target,640,480))
            { h+=std::abs(edge->x-center->x); }
            if(auto edge=project_to_canvas(p+up*radius,view.eye,view.target,640,480))
            { v+=std::abs(edge->y-center->y); }
            HudRect rect{center->x-h,center->y-v,2*h,2*v}; zones.push_back(rect);return rect;
        };
        Vec3 root=places()[5].position;root.y=game.ground_height(root.x,root.z);
        const auto beacon=protect(root+Vec3{0,5.99f,1.07f},0.22f);
        const float turn=std::sin(time*0.3f)*0.12f;
        for(int index=0;index<4;++index)
        {
            float a=turn+static_cast<float>(index)*std::numbers::pi_v<float>*0.5f;
            protect(root+Vec3{std::sin(a)*1.58f,3.17f,std::cos(a)*1.58f},0.3f);
        }
        protect(game.state.player+Vec3{0,1.65f,0},0.4f);
        protect(game.state.player+Vec3{0,0.45f,0},0.4f);
        const auto facing=game.facing_direction();const Vec3 companion_right{-facing.z,0,facing.x};
        Vec3 companion=game.state.player-facing*1.1f-companion_right*0.8f;
        companion.y=game.ground_height(companion.x,companion.z)+0.3f;
        protect(companion,0.4f);
        const auto layout=choose_hud_layout(zones,0,false);
        expect(hud_overlap(layout.goal,beacon)==0 && hud_overlap(layout.summary,beacon)==0,
               "真正互动镜头的目标与摘要不盖塔灯");
        for(const auto zone:zones)
        {
            expect(hud_overlap(layout.goal,zone)==0 && hud_overlap(layout.summary,zone)==0,
                   "互动HUD也让开缓冲节点、人物与砾");
        }
        ++composition_cases;
    }
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/camera-results.json')
    args = parser.parse_args()
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', ROOT / '../../sdk')).resolve()
    directory = ROOT / 'build/camera-probe'
    directory.mkdir(parents=True, exist_ok=True)
    paths = [ROOT / 'src' / name for name in ('camera_geometry.hpp', 'scene.hpp', 'scene.cpp',
                                             'scene_hud.hpp', 'scene_pose.hpp', 'bob_model.cpp',
                                             'bob_model.hpp', 'game.cpp', 'production_content.cpp', 'game.hpp',
                                             'content.cpp', 'content.hpp', 'model_geometry.cpp', 'model_geometry.hpp',
                                             'world_geometry.cpp', 'world_geometry.hpp',
                                             'facility_pose.hpp')]
    paths.append(Path(__file__).resolve())
    before = {str(path.relative_to(ROOT)): sha256(path) for path in paths}
    source = SOURCE + r'''
int main()
{
    analytical(); reference();
    Scene scene; Game game;
    load_models(scene);
    old_failures(scene,game); dynamics(scene,game); framing(scene,game);
    bounded_compositions(scene,game); continuous(scene,game);
    blocked_start();
    interaction_hud(scene,game);
    std::printf("{\"checks\":%d,\"analytical_cases\":%d,\"reference_cases\":%d,"
                "\"scene_cases\":%d,\"continuous_cases\":%d,\"composition_cases\":%d,"
                "\"blocked_origins\":%d,\"maximum_outward_step_m\":%.9g,\"failures\":0,"
                "\"maximum_queries\":%zu,\"maximum_nodes\":%zu,\"maximum_triangles\":%zu,"
                "\"cpu_mock_only\":true}\n",checks,analytical_cases,reference_cases,
                scene_cases,continuous_cases,composition_cases,blocked_origins,maximum_outward_step,
                maximum_queries,maximum_nodes,maximum_triangles);
}
'''
    binary = build_probe(directory, sdk, 'camera-probe', source,
                         [ROOT / 'src/scene.cpp', ROOT / 'src/bob_model.cpp',
                          ROOT / 'src/game.cpp', ROOT / 'src/content.cpp', ROOT / 'src/production_content.cpp',
                          ROOT / 'src/model_geometry.cpp', ROOT / 'src/world_geometry.cpp',
                          sdk / 'src/math3d.cpp'])
    result = json.loads(subprocess.check_output([str(binary)], cwd=ROOT, text=True))
    if any(sha256(ROOT / name) != digest for name, digest in before.items()):
        raise RuntimeError('验证期间源码改变，请对稳定输入重跑')
    result['sources'] = before
    result['scope'] = '真实C++源码、独立静态点距时间参考；CPU mock，不代表GPU或真机'
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(result, ensure_ascii=False))


if __name__ == '__main__':
    main()
