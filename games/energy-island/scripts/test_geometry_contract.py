#!/usr/bin/env python3
"""独立核对GLB原件、EIM/侧车及Scene上传；不调用转换器或作者测试生成参考。"""
import argparse
import collections
import hashlib
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / 'assets/models'
CHECKS = 0


def require(value, message):
    global CHECKS
    CHECKS += 1
    if not value:
        raise AssertionError(message)


class Reader:
    def __init__(self, data):
        self.data, self.offset = data, 0

    def take(self, size):
        result = self.data[self.offset:self.offset + size]
        require(len(result) == size, '独立读取完整长度')
        self.offset += size
        return result

    def integer(self):
        return struct.unpack('<I', self.take(4))[0]

    def string(self):
        return self.take(self.integer()).decode('ascii')


def read_eim(path):
    raw = path.read_bytes()
    reader = Reader(raw)
    require(reader.take(8) == b'EIMODEL1', '真实EIM1魔数')
    groups = []
    for _ in range(reader.integer()):
        name_size, count = reader.integer(), reader.integer()
        name = reader.take(name_size).decode('ascii')
        groups.append((name, [struct.unpack('<9f', reader.take(36)) for _ in range(count)]))
    require(reader.offset == len(raw), '真实EIM完整消费')
    return raw, groups


def read_metadata(path, eim):
    raw = Path(str(path) + '.geom').read_bytes()
    reader = Reader(raw)
    require(reader.take(8) == b'EIGEOM1\0', '元数据魔数')
    require(reader.take(32) == hashlib.sha256(raw[40:]).digest(), '独立hashlib验证元数据摘要')
    require(reader.take(32) == hashlib.sha256(eim).digest(), '独立hashlib验证EIM绑定')
    model = reader.string()
    components = []
    for _ in range(reader.integer()):
        values = struct.unpack('<8I', reader.take(32))
        name = reader.string()
        indices = [reader.integer() for _ in range(reader.integer())]
        components.append((*values, name, indices))
    require(reader.offset == len(raw), '元数据完整消费')
    return model, components


def glb_primitives(path):
    raw = path.read_bytes()
    magic, version, length = struct.unpack_from('<III', raw)
    require((magic, version, length) == (0x46546C67, 2, len(raw)), '真实GLB头')
    chunks, at = {}, 12
    while at < len(raw):
        size, kind = struct.unpack_from('<II', raw, at)
        at += 8
        chunks[kind] = raw[at:at + size]
        at += size
    document = json.loads(chunks[0x4E4F534A])
    binary = chunks[0x004E4942]

    def accessor(index):
        spec = document['accessors'][index]
        view = document['bufferViews'][spec['bufferView']]
        code, size = {5121: ('B', 1), 5123: ('H', 2), 5125: ('I', 4), 5126: ('f', 4)}[spec['componentType']]
        width = {'SCALAR': 1, 'VEC3': 3, 'VEC4': 4}[spec['type']]
        start = view.get('byteOffset', 0) + spec.get('byteOffset', 0)
        stride = view.get('byteStride', size * width)
        return [struct.unpack_from('<' + code * width, binary, start + stride * i)
                for i in range(spec['count'])]

    result, offsets = [], collections.Counter()
    for node_index, node in enumerate(document['nodes']):
        if 'mesh' not in node:
            continue
        name = node['name']
        group = name.split('__', 1)[0]
        for primitive_index, primitive in enumerate(document['meshes'][node['mesh']]['primitives']):
            positions = accessor(primitive['attributes']['POSITION'])
            indices = [v[0] for v in accessor(primitive['indices'])]
            triangles = [tuple(positions[i] for i in indices[k:k + 3])
                         for k in range(0, len(indices), 3)]
            result.append((group, node_index, primitive_index, name, offsets[group], triangles))
            offsets[group] += len(triangles)
    return result


def components_by_flood_fill(triangles):
    """参考按边邻接BFS，独立于生产union-find；同时检查有向边和非退化面。"""
    edges = collections.defaultdict(list)
    for index, tri in enumerate(triangles):
        for a, b in zip(tri, tri[1:] + tri[:1]):
            edges[tuple(sorted((a, b)))].append((index, a, b))
    adjacency = [set() for _ in triangles]
    for entries in edges.values():
        members = {entry[0] for entry in entries}
        for index in members:
            adjacency[index].update(members - {index})
    seen, result = set(), []
    for start in range(len(triangles)):
        if start in seen:
            continue
        queue, members = collections.deque([start]), set([start])
        seen.add(start)
        while queue:
            current = queue.popleft()
            for neighbor in adjacency[current] - seen:
                seen.add(neighbor)
                members.add(neighbor)
                queue.append(neighbor)
        selected = [entries for entries in edges.values() if entries[0][0] in members]
        closed = all(len(entries) == 2 and entries[0][1] == entries[1][2] and
                     entries[0][2] == entries[1][1] and entries[0][1] != entries[0][2]
                     for entries in selected)
        volume = 0.0
        for index in members:
            a, b, c = triangles[index]
            ab = tuple(b[i] - a[i] for i in range(3))
            ac = tuple(c[i] - a[i] for i in range(3))
            area = (ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2],
                    ab[0] * ac[1] - ab[1] * ac[0])
            closed &= sum(v * v for v in area) > 1e-24
            volume += (a[0] * (b[1] * c[2] - b[2] * c[1]) +
                       a[1] * (b[2] * c[0] - b[0] * c[2]) +
                       a[2] * (b[0] * c[1] - b[1] * c[0]))
        result.append((sorted(members), bool(closed and abs(volume) > 1e-15)))
    return result


def source_contract():
    models, components = 0, 0
    for path in sorted(ASSETS.glob('*.eim')):
        raw, groups = read_eim(path)
        model, metadata = read_metadata(path, raw)
        require(model == path.stem, '源模型身份')
        require([name for name, _ in groups] == sorted(name for name, _ in groups), 'EIM分组顺序')
        expected = []
        for group, node, primitive, name, first, triangles in glb_primitives(path.with_suffix('.glb')):
            group_index = next(i for i, item in enumerate(groups) if item[0] == group)
            eim_positions = [tuple(vertex[:3]) for vertex in groups[group_index][1][first * 3:(first + len(triangles)) * 3]]
            require(eim_positions == [point for tri in triangles for point in tri], 'GLB到EIM原件位置逐顶点相等')
            for component_index, (indices, closed) in enumerate(components_by_flood_fill(triangles)):
                expected.append((group_index, node, primitive, component_index, first, len(triangles),
                                 closed, name, [first + i for i in indices]))
        require(len(metadata) == len(expected), '元数据原件数量与真实GLB一致')
        for actual, reference in zip(metadata, expected):
            group, node, primitive, component, first, count, mask, closed, name, indices = actual
            require((group, node, primitive, component, first, count, bool(closed), name, indices) == reference,
                    '源身份/primitive范围/闭合分量与独立BFS相等')
            require(not mask & 16 or closed and mask & 2, '体积仅属于闭合角色实体')
            if model in ('lin-zhou', 'li', 'pine', 'rock', 'wood-bundle', 'crystal') or groups[group][0] == 'water':
                require(mask == 0, '非设施/水面不冒充角色实体')
            components += 1
        models += 1
    return {'models': models, 'source_components': components}


CPU_SOURCE = r'''
#include "model_geometry.hpp"
#include <cstdio>
#include <cstdint>
#include <string>
std::uint64_t digest(const energy_island::ModelGeometry &model)
{
    std::uint64_t value=14695981039346656037ull;
    const auto mix=[&](const void *p,std::size_t n){const auto *b=static_cast<const unsigned char*>(p);
        for(std::size_t i=0;i<n;++i){value=(value^b[i])*1099511628211ull;}};
    for(const auto &part:model.parts()){mix(part.name.data(),part.name.size());mix(part.vertices.data(),part.vertices.size()*sizeof(energy_island::ModelVertex));}
    for(const auto &c:model.components())
    {
        for(const auto n:{c.group,c.node_index,c.primitive_index,c.component_index,c.primitive_first,c.primitive_count,c.semantic_mask}){mix(&n,sizeof(n));}
        mix(&c.closed,sizeof(c.closed));mix(c.node_name.data(),c.node_name.size());mix(c.triangle_indices.data(),c.triangle_indices.size()*sizeof(std::uint32_t));
    }
    mix(model.model_name().data(),model.model_name().size());
    return value;
}
int main(int argc,char **argv)
{
    energy_island::ModelGeometry model;
    for(int i=1;i<argc;++i)
    {
        const auto before=digest(model);
        const bool ok=model.load(argv[i]);
        std::printf("{\"ok\":%s,\"retained\":%s,\"components\":%zu,\"triangles\":%d,\"closed\":[",ok?"true":"false",digest(model)==before?"true":"false",model.components().size(),model.triangles());
        bool first=true;
        for(const auto &c:model.components()){std::printf("%s%s",first?"":",",c.closed?"true":"false");first=false;}
        std::printf("]}\n");
    }
}
'''


def tetra(offset=(0, 0, 0)):
    points = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)]
    points = [tuple(p[i] + offset[i] for i in range(3)) for p in points]
    return [tuple(points[i] for i in face) for face in ((0, 2, 1), (0, 1, 3), (0, 3, 2), (1, 2, 3))]


def fixture(directory, triangles, records=None):
    directory.mkdir(parents=True, exist_ok=True)
    path = directory / 'workshop.eim'
    raw = b'EIMODEL1' + struct.pack('<III', 1, 4, len(triangles) * 3) + b'core'
    raw += b''.join(struct.pack('<9f', *point, 0, 0, 1, 0.5, 0.5, 0.5)
                    for tri in triangles for point in tri)
    if records is None:
        records = []
        for component, (indices, closed) in enumerate(components_by_flood_fill(triangles)):
            records.append((0, 0, 0, component, 0, len(triangles), 31 if closed else 15,
                            int(closed), 'core__frame', indices))
    payload = hashlib.sha256(raw).digest() + struct.pack('<I', 8) + b'workshop' + struct.pack('<I', len(records))
    for *values, name, indices in records:
        payload += struct.pack('<8I', *values)
        payload += struct.pack('<I', len(name)) + name.encode('ascii')
        payload += struct.pack('<I', len(indices)) + struct.pack('<' + 'I' * len(indices), *indices)
    metadata = b'EIGEOM1\0' + hashlib.sha256(payload).digest() + payload
    path.write_bytes(raw)
    Path(str(path) + '.geom').write_bytes(metadata)
    return path, raw, metadata


def cpu_contract(directory):
    source, binary = directory / 'cpu.cpp', directory / 'cpu'
    source.write_text(CPU_SOURCE)
    subprocess.run(shlex.split(os.environ.get('CXX', 'g++')) + ['-std=c++23', '-O2', '-Wall', '-Wextra',
        '-Wpedantic', '-Werror', '-I', str(ROOT / 'src'), str(source), str(ROOT / 'src/model_geometry.cpp'),
        '-o', str(binary)], check=True)
    # 该链接命令没有SDK、raylib、mock或GPU依赖。
    triangles = tetra() + tetra((3, 0, 0))
    valid, raw, metadata = fixture(directory / 'valid', triangles)
    mixed, _, _ = fixture(directory / 'mixed', triangles + [((7, 0, 0), (8, 0, 0), (7, 1, 0))])
    overlapping, _, _ = fixture(directory / 'overlap', tetra() + tetra((0.2, 0.2, 0.2)))
    nonmanifold, _, _ = fixture(directory / 'nonmanifold', tetra() + [tetra()[0]])
    reversed_face = tetra()
    reversed_face[0] = tuple(reversed(reversed_face[0]))
    winding, _, _ = fixture(directory / 'winding', reversed_face)
    paths = [valid, mixed, overlapping, nonmanifold, winding]
    expected = [[True, True], [True, True, False], [True, True], [False], [False]]
    outputs = [json.loads(line) for line in subprocess.check_output([str(binary), *map(str, paths)], text=True).splitlines()]
    for output, closed in zip(outputs, expected):
        require(output['ok'] and output['closed'] == closed, '独立构造分离/开放/重叠/非流形/反向面正确解析')
    bad_paths = []
    for index in range(len(metadata)):
        path, _, _ = fixture(directory / ('cut-' + str(index)), triangles)
        Path(str(path) + '.geom').write_bytes(metadata[:index])
        bad_paths.append(path)
    cases = {'extra-byte': metadata + b'X', 'bad-payload-hash': metadata[:40] + bytes([metadata[40] ^ 1]) + metadata[41:]}
    # 以下故障重算摘要，验证解析/拓扑本身，防止全部测试只覆盖hash拒绝。
    name_length = struct.unpack_from('<I', metadata, 72)[0]
    component_at = 72 + 4 + name_length + 4
    for label, offset, value in [('group', 0, 9), ('range', 4, 999), ('first', 16, 1),
                                 ('count', 20, 3), ('mask', 24, 0), ('closed', 28, 0)]:
        candidate = bytearray(metadata)
        struct.pack_into('<I', candidate, component_at + offset, value)
        candidate[8:40] = hashlib.sha256(candidate[40:]).digest()
        cases[label] = bytes(candidate)
    candidate = bytearray(metadata)
    candidate[76:84] = b'unknownx'
    candidate[8:40] = hashlib.sha256(candidate[40:]).digest()
    cases['model-identity'] = bytes(candidate)
    for label, candidate in cases.items():
        path, _, _ = fixture(directory / label, triangles)
        Path(str(path) + '.geom').write_bytes(candidate)
        bad_paths.append(path)
    results = [json.loads(line) for line in subprocess.check_output([str(binary), str(valid), *map(str, bad_paths)], text=True).splitlines()]
    require(results[0]['ok'], '失败原子性先加载合法基线')
    for result in results[1:]:
        require(not result['ok'] and result['retained'], '损坏侧车拒绝且保留原件/顶点/身份完整对象')
    actual = [json.loads(line) for line in subprocess.check_output([str(binary), *map(str, sorted(ASSETS.glob('*.eim')))], text=True).splitlines()]
    require(all(row['ok'] for row in actual), 'CPU读取全部真实模型')
    return {'cpu_valid_cases': len(paths) + len(actual), 'cpu_bad_cases': len(bad_paths), 'cpu_without_sdk': True}


WORLD_SOURCE = r'''
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "game.hpp"
#include "gizlet/render3d.hpp"
#define private public
#include "scene.hpp"
#undef private
namespace
{
int uploads{},fail_upload{},next_id{1};
std::map<unsigned int,std::vector<gizlet::Vertex3d>> uploaded;
struct Draw{unsigned int id;gizlet::Mat4 transform;};
std::vector<Draw> draws;
int checks{};
void expect(bool value,const char *message){++checks;if(!value){std::fprintf(stderr,"%s\n",message);std::abort();}}
}
namespace gizlet
{
struct Render3d::Impl{};
Render3d::Render3d()=default;Render3d::~Render3d()=default;
Mesh3d::~Mesh3d()=default;Mesh3d::Mesh3d(Mesh3d&&)noexcept=default;
Mesh3d &Mesh3d::operator=(Mesh3d&&)noexcept=default;
void RenderTargetDeleter::operator()(RenderTarget*)const{}
bool Render3d::upload_mesh(std::span<const Vertex3d> vertices,Mesh3d &mesh)
{
    if(++uploads==fail_upload){return false;}
    mesh.mesh_.vaoId=static_cast<unsigned int>(next_id++);mesh.valid_=true;
    uploaded[mesh.mesh_.vaoId]={vertices.begin(),vertices.end()};return true;
}
void Render3d::draw_mesh(const Mesh3d &mesh,const Mat4 &transform,Color){draws.push_back({mesh.mesh_.vaoId,transform});}
}
// 观察器独立记录实际上传顶点；不改生产WorldGeometry或Scene。
bool same(const std::vector<energy_island::ModelVertex> &cpu,const std::vector<gizlet::Vertex3d> &gpu)
{
    if(cpu.size()!=gpu.size()){return false;}
    for(std::size_t i=0;i<cpu.size();++i)
    {
        if(std::bit_cast<std::array<std::uint32_t,9>>(cpu[i])!=std::bit_cast<std::array<std::uint32_t,9>>(gpu[i])){return false;}
    }
    return true;
}
int main()
{
    using namespace energy_island;
    using gizlet::Vec3;
    Scene scene;
    int states{},failure_cases{},draw_cases{};
    for(int repairs=0;repairs<9;++repairs)
    {
        for(int upgrades=0;upgrades<4;++upgrades)
        {
            Game game;
            game.state.shelter=upgrades&1;game.state.press=upgrades&2;
            for(int p=2;p<5;++p){game.state.places[p].repaired=(std::min(repairs,7)&(1<<(p-2)))!=0;}
            game.state.places[5].repaired=repairs==8;
            const auto before=game.encode_snapshot();
            const int upload_begin=uploads;
            scene.rebuild_world(game);
            expect(uploads==upload_begin+2,"两次实际mesh上传");
            expect(same(scene.world_geometry_.vertices(),uploaded[static_cast<unsigned int>(next_id-2)]),"CPU全景与实际上传逐float一致");
            expect(same(scene.world_geometry_.near_vertices(),uploaded[static_cast<unsigned int>(next_id-1)]),"CPU近景与实际上传逐float一致");
            const auto &near=scene.world_geometry_.near_vertices();
            expect(scene.camera_geometry_.triangles_.size()==near.size()/3,"空Bob观察器的镜头树恰好引用全部near三角");
            for(std::size_t i=0;i<near.size();i+=3)
            {
                const auto &t=scene.camera_geometry_.triangles_[i/3];
                for(const auto &pair:{std::pair{t.a,i},std::pair{t.b,i+1},std::pair{t.c,i+2}})
                {
                    const auto &v=near[pair.second];
                    expect(pair.first.x==v.x && pair.first.y==v.y && pair.first.z==v.z,"镜头三角来自实际绘制顶点");
                }
            }
            expect(game.encode_snapshot()==before,"world和镜头查询不改变State快照");++states;
            const auto digest=scene.world_digest_,cpu_digest=scene.world_geometry_.digest();
            const auto triangles=scene.triangles_;const auto revision=scene.world_revision_;
            const auto camera_count=scene.camera_geometry_.triangle_count();
            for(int fail=1;fail<=2;++fail)
            {
                fail_upload=uploads+fail;scene.rebuild_world(game);fail_upload=0;
                expect(scene.world_digest_==digest && scene.world_geometry_.digest()==cpu_digest && scene.triangles_==triangles && scene.world_revision_==revision && scene.camera_geometry_.triangle_count()==camera_count,"任何mesh上传失败不部分提交CPU/相机/统计缓存");++failure_cases;
            }
        }
    }

    std::map<std::pair<int,std::string>,unsigned int> part_ids;
    const auto load=[&](BobModel &model,int place,const std::string &name)
    {
        const auto begin=static_cast<unsigned int>(next_id);
        expect(model.load(scene.renderer_,"assets/models/"+name+".eim"),"实际Bob模型就绪");
        for(std::size_t i=0;i<model.parts().size();++i){part_ids[{place,model.parts()[i].name}]=begin+static_cast<unsigned int>(i);}
    };
    load(scene.workshop_,0,"workshop");
    const std::array<std::string,4> names{"sun-garden","windmill","tide-gate","island-core"};
    for(int p=2;p<6;++p){load(scene.facilities_[p-2],p,names[p-2]);}
    for(const float time:{0.0f,1.7f,16.2f,100.0f})
    {
        for(const bool repaired:{false,true})
        {
            Game game;game.state.game_seconds=time;
            for(int p=2;p<6;++p){game.state.places[p].repaired=repaired;}
            game.panel=Panel::Title;const auto snapshot=game.encode_snapshot();draws.clear();scene.draw_places(game);
            for(int p=2;p<6;++p)
            {
                const auto origin=places()[p].position;
                const float y=game.ground_height(origin.x,origin.z);
                const Vec3 pivot=p==3?Vec3{0,4.6f,-0.25f}:p==2?Vec3{0,2.1f,1.1f}:Vec3{0,3,0};
                const double angle=repaired?(p==3?double(time)*0.21:std::sin(double(time)*0.3)*0.12):-0.45;
                for(const auto &part:scene.facilities_[p-2].parts())
                {
                    if(part.name=="water" && !repaired){continue;}
                    const auto id=part_ids.at({p,part.name});
                    const auto draw=std::find_if(draws.begin(),draws.end(),[id](const auto &v){return v.id==id;});
                    expect(draw!=draws.end(),"实际设施分件提交存在");
                    for(const auto &v:uploaded[id])
                    {
                        const auto &m=draw->transform.m;
                        const Vec3 actual{m[0]*v.x+m[4]*v.y+m[8]*v.z+m[12],m[1]*v.x+m[5]*v.y+m[9]*v.z+m[13],m[2]*v.x+m[6]*v.y+m[10]*v.z+m[14]};
                        Vec3 expected{v.x,v.y,v.z};
                        if(part.name=="rotor")
                        {
                            const double a=v.x-pivot.x,b=v.y-pivot.y,c=v.z-pivot.z;
                            const double cs=std::cos(angle),sn=std::sin(angle);
                            if(p==3){expected={float(a*cs-b*sn)+pivot.x,float(a*sn+b*cs)+pivot.y,float(c)+pivot.z};}
                            else if(p==2){expected={float(a)+pivot.x,float(b*cs-c*sn)+pivot.y,float(b*sn+c*cs)+pivot.z};}
                            else{expected={float(a*cs+c*sn)+pivot.x,float(b)+pivot.y,float(-a*sn+c*cs)+pivot.z};}
                        }
                        if(part.name=="gate" && repaired){expected.y+=1;}
                        expected+=Vec3{origin.x,y,origin.z};
                        expect(gizlet::length(actual-expected)<0.00005f,"实际draw矩阵与独立双精度轴旋转/平移参考一致");
                    }
                    ++draw_cases;
                }
            }
            expect(game.encode_snapshot()==snapshot,"实际设施绘制不改变State快照");
        }
    }
    std::printf("{\"scene_checks\":%d,\"scene_states\":%d,\"gpu_mock_failure_cases\":%d,\"actual_draw_parts\":%d}\n",checks,states,failure_cases,draw_cases);

}
'''


BASELINE_OBSERVER = r'''
            const auto old_begin=static_cast<unsigned int>(next_id);
            legacy.rebuild_world(game);
            const auto &old=uploaded.at(old_begin);
            const auto &current=scene.world_geometry_.vertices();
            expect(old.size()==current.size(),"旧/新全景顶点数量相等");
            for(const auto &part:scene.world_geometry_.parts())
            {
                const bool roof=part.id.find("_shelter_roof_")!=std::string::npos;
                const bool pillar=part.id.find("_shelter_pillar_")!=std::string::npos;
                for(std::size_t i=part.first_triangle*3;i<(part.first_triangle+part.triangle_count)*3;++i)
                {
                    auto a=std::bit_cast<std::array<std::uint32_t,9>>(current[i]);
                    const auto b=std::bit_cast<std::array<std::uint32_t,9>>(old[i]);
                    if(roof || pillar)
                    {
                        const float delta=current[i].y-old[i].y;
                        expect(std::abs(delta)<0.000005f || std::abs(delta-0.3f)<0.000005f,"棚顶/柱仅有预期0.3米抬高");
                        if(std::abs(delta)>0.00001f){++changed_vertices;}
                        a[1]=b[1];
                    }
                    expect(a==b,"抽取前后仅棚顶/柱y坐标改变，其余顶点位/法线/色彩逐float相等");
                }
            }
            ++legacy_states;
'''


def world_contract(directory, baseline=None):
    sdk = Path(os.environ.get('GIZLET_SDK_DIR', ROOT / '../../sdk')).resolve()
    source, binary = directory / 'scene.cpp', directory / 'scene'
    implementation = WORLD_SOURCE
    legacy_inputs = []
    if baseline:
        prefix = 'games/energy-island/src/'
        for name in ('scene.hpp', 'scene.cpp', 'scene_pose.hpp'):
            raw = subprocess.check_output(['git', 'show', baseline + ':' + prefix + name], cwd=ROOT, text=True)
            raw = raw.replace('scene.hpp', 'legacy_scene.hpp').replace('scene_pose.hpp', 'legacy_pose.hpp')
            raw = raw.replace('Scene', 'LegacyScene').replace('CameraView', 'LegacyCameraView').replace('CameraFrameStats', 'LegacyCameraFrameStats')
            destination = directory / {'scene.hpp': 'legacy_scene.hpp', 'scene.cpp': 'legacy_scene.cpp',
                                       'scene_pose.hpp': 'legacy_pose.hpp'}[name]
            destination.write_text(raw)
            if name == 'scene.cpp':
                legacy_inputs.append(str(destination))
        implementation = implementation.replace('#include "scene.hpp"', '#include "scene.hpp"\n#include "legacy_scene.hpp"')
        implementation = implementation.replace('    Scene scene;', '    Scene scene;LegacyScene legacy;int legacy_states{}, changed_vertices{};')
        implementation = implementation.replace('            expect(game.encode_snapshot()==before,', BASELINE_OBSERVER + '\n            expect(game.encode_snapshot()==before,')
        implementation = implementation.replace('checks,states,failure_cases,draw_cases);', 'checks,states,failure_cases,draw_cases);\n    expect(legacy_states==36 && changed_vertices>0,"完成36旧基线状态与预期净空变化");')
    source.write_text(implementation)
    subprocess.run(shlex.split(os.environ.get('CXX', 'g++')) + ['-std=c++23', '-O2', '-Wall', '-Wextra',
        '-Wpedantic', '-Werror', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
        '-I', str(ROOT / 'src'), '-I', str(sdk / 'include'), '-isystem', str(sdk / 'third_party/raylib'),
        str(source), *[str(ROOT / 'src' / name) for name in ('scene.cpp', 'world_geometry.cpp', 'model_geometry.cpp', 'bob_model.cpp', 'game.cpp', 'production_content.cpp', 'content.cpp')],
        str(sdk / 'src/math3d.cpp'), *legacy_inputs, '-o', str(binary)], check=True)
    result = json.loads(subprocess.check_output([str(binary)], cwd=ROOT, text=True, stderr=subprocess.DEVNULL))
    if baseline:
        result['legacy_world_states'] = 36
        result['legacy_baseline'] = baseline
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--baseline', help='可选Git提交：逐顶点对照抽取前的世界生成；日常测试不依赖历史')
    args = parser.parse_args()
    sources = [ROOT / 'src' / name for name in ('character_geometry.hpp', 'model_geometry.cpp', 'model_geometry.hpp', 'world_geometry.cpp',
               'world_geometry.hpp', 'facility_pose.hpp', 'scene.cpp', 'scene.hpp', 'bob_model.cpp', 'bob_model.hpp',
               'game.cpp', 'production_content.cpp', 'game.hpp', 'content.cpp', 'content.hpp')]
    sources.extend(path for path in sorted(ASSETS.iterdir()) if path.suffix in ('.glb', '.eim', '.geom'))
    sources.append(Path(__file__).resolve())
    before = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sources}
    (ROOT / 'build').mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='geometry-contract-', dir=ROOT / 'build') as work:
        result = source_contract()
        result.update(cpu_contract(Path(work)))
        result.update(world_contract(Path(work), args.baseline))
    require(all(hashlib.sha256(p.read_bytes()).hexdigest() == before[str(p.relative_to(ROOT))] for p in sources),
            '独立验证期间源码保持一致')
    result.update({'reference_checks': CHECKS, 'sources': before, 'failures': 0,
                   'physical_device': False, 'character_collision': True,
                   'character_collision_cpu': True, 'character_collision_scope': 'static_world_horizontal'})
    (ROOT / 'build/geometry-contract-results.json').write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps({key: value for key, value in result.items() if key != 'sources'}, ensure_ascii=False))


if __name__ == '__main__':
    main()
