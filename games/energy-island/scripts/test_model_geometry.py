#!/usr/bin/env python3
"""纯CPU模型/原件拓扑验收；不链接SDK或raylib。"""
import copy
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent.parent
SOURCE = r'''
#include "model_geometry.hpp"
#include <cstdio>
#include <cstdint>
std::uint64_t fingerprint(const energy_island::ModelGeometry &model)
{
    std::uint64_t value = 14695981039346656037ull;
    for (const auto &part : model.parts())
    {
        const auto *bytes = reinterpret_cast<const unsigned char *>(part.vertices.data());
        for (std::size_t index = 0; index < part.vertices.size() * sizeof(energy_island::ModelVertex); ++index)
        {
            value = (value ^ bytes[index]) * 1099511628211ull;
        }
    }
    for (const auto &component : model.components())
    {
        value = (value ^ component.semantic_mask) * 1099511628211ull;
        value = (value ^ component.closed) * 1099511628211ull;
        for (auto index : component.triangle_indices)
        {
            value = (value ^ index) * 1099511628211ull;
        }
    }
    return value;
}
int main(int argc, char **argv)
{
    energy_island::ModelGeometry model;
    if (argc < 2 || (argc > 2 && !model.load(argv[2]))) { return 2; }
    const auto before = fingerprint(model);
    const bool ok = model.load(argv[1]);
    int closed = 0, volumes = 0, characters = 0;
    for (const auto &component : model.components())
    {
        closed += component.closed;
        volumes += (component.semantic_mask & energy_island::kGeometryVolume) != 0;
        characters += (component.semantic_mask & energy_island::kGeometryCharacter) != 0;
    }
    std::printf("{\"loaded\":%s,\"triangles\":%d,\"components\":%zu,\"closed\":%d,\"volumes\":%d,\"characters\":%d,\"fingerprint\":%llu,\"before\":%llu}\n",
                ok ? "true" : "false", model.triangles(), model.components().size(), closed, volumes, characters,
                static_cast<unsigned long long>(fingerprint(model)), static_cast<unsigned long long>(before));
}
'''


def module():
    spec = importlib.util.spec_from_file_location('geometry_converter', ROOT / 'tools/convert_models.py')
    loaded = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(loaded)
    return loaded


def cube(offset=(0, 0, 0)):
    positions = [(x + offset[0], y + offset[1], z + offset[2])
                 for x, y, z in [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0),
                                 (0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)]]
    faces = [(0, 2, 1), (0, 3, 2), (4, 5, 6), (4, 6, 7), (0, 1, 5), (0, 5, 4),
             (3, 7, 6), (3, 6, 2), (0, 4, 7), (0, 7, 3), (1, 2, 6), (1, 6, 5)]
    return [(*positions[index], 0, 1, 0, 1, 1, 1) for face in faces for index in face]


def fixture(directory, model, primitives):
    converter = module()
    groups, records = {}, []
    for node_index, (name, vertices) in enumerate(primitives):
        group = name.split('__', 1)[0]
        merged = groups.setdefault(group, [])
        first = len(merged) // 3
        merged.extend(vertices)
        for component_index, (indices, closed) in enumerate(converter.topology_components(vertices)):
            records.append({'group': group, 'node_index': node_index, 'primitive_index': 0,
                            'component_index': component_index, 'primitive_first': first,
                            'primitive_count': len(vertices) // 3,
                            'semantic_mask': converter.semantic_mask(model, name, group, closed),
                            'closed': closed, 'node_name': name,
                            'triangle_indices': [first + index for index in indices]})
    data = bytearray(b'EIMODEL1' + struct.pack('<I', len(groups)))
    for name, vertices in sorted(groups.items()):
        data += struct.pack('<II', len(name), len(vertices)) + name.encode()
        for vertex in vertices:
            data += struct.pack('<9f', *vertex)
    path = directory / (model + '.eim')
    path.write_bytes(data)
    metadata = converter.metadata_bytes(model, data, records, groups)
    Path(str(path) + '.geom').write_bytes(metadata)
    return path, data, metadata, records, groups


def main():
    destination = ROOT / 'build/model-geometry-review'
    destination.mkdir(parents=True, exist_ok=True)
    results = {'scope': '标准库CPU读取/闭合语义/资源完整性；不代表Game碰撞、GPU或设备验证',
               'valid': {}, 'invalid': {}, 'real_models': {}}
    with tempfile.TemporaryDirectory(dir=destination) as temporary:
        work = Path(temporary)
        source, binary = work / 'probe.cpp', work / 'probe'
        source.write_text(SOURCE)
        subprocess.run(shlex.split(os.environ.get('CXX', 'g++')) + [
            '-std=c++23', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
            '-I', str(ROOT / 'src'), str(source), str(ROOT / 'src/model_geometry.cpp'),
            '-o', str(binary)], check=True)

        def load(path, baseline=None):
            args = [str(binary), str(path)] + ([str(baseline)] if baseline else [])
            return json.loads(subprocess.check_output(args, text=True))

        fixtures = {
            'two-separated-in-one-primitive': ([('core__frame', cube() + cube((3, 0, 0)))], 2, 2),
            'two-overlapping-originals': ([('core__a', cube()), ('core__b', cube((0.5, 0.5, 0.5)))], 2, 2),
            'open-face': ([('core__frame', cube()[:6])], 1, 0),
            'non-manifold': ([('core__frame', cube() + cube()[:3])], 1, 0),
            'zero-volume': ([('core__frame', [(0, 0, 0, 0, 1, 0, 1, 1, 1)] * 3)], 1, 0),
            'decorative-plant': ([('core__plant_leaf_0', cube())], 1, 1),
            'water': ([('water__surface', cube())], 1, 1),
        }
        baseline_dir = work / 'baseline'
        baseline_dir.mkdir()
        baseline = fixture(baseline_dir, 'workshop', [('core__frame', cube())])[0]
        for name, (primitives, expected_count, expected_closed) in fixtures.items():
            directory = work / name
            directory.mkdir()
            path = fixture(directory, 'workshop', primitives)[0]
            actual = load(path)
            assert actual['loaded'] and actual['components'] == expected_count and actual['closed'] == expected_closed, (name, actual)
            if name in ('decorative-plant', 'water'):
                assert actual['characters'] == 0 and actual['volumes'] == 0, actual
            elif expected_closed == 0:
                assert actual['characters'] == 1 and actual['volumes'] == 0, actual
            else:
                assert actual['volumes'] == expected_closed, actual
            results['valid'][name] = actual

        valid, data, metadata, records, groups = fixture(work, 'workshop', [('core__frame', cube())])
        converter = module()
        mutations = {
            'bad-group': lambda r: r[0].update(group='unknown'),
            'bad-node-name': lambda r: r[0].update(node_name='wrong__frame'),
            'false-open': lambda r: r[0].update(closed=False, semantic_mask=15),
            'bad-semantic': lambda r: r[0].update(semantic_mask=0),
            'missing-triangle': lambda r: r[0]['triangle_indices'].pop(),
            'duplicate-triangle': lambda r: r[0]['triangle_indices'].__setitem__(1, 0),
            'out-of-range': lambda r: r[0]['triangle_indices'].__setitem__(0, 999999),
            'bad-component-id': lambda r: r[0].update(component_index=1),
            'bad-primitive-range': lambda r: r[0].update(primitive_count=999999),
            'duplicate-component': lambda r: r.append(copy.deepcopy(r[0])),
        }
        cases = {'truncated-' + str(i): metadata[:i] for i in range(len(metadata))}
        cases['trailing'] = metadata + b'X'
        wrong_digest = bytearray(metadata)
        wrong_digest[40:72] = bytes(32)
        wrong_digest[8:40] = hashlib.sha256(wrong_digest[40:]).digest()
        cases['wrong-eim-hash'] = bytes(wrong_digest)
        cases['oversized'] = metadata + bytes(16 * 1024 * 1024)
        for name, mutate in mutations.items():
            changed = copy.deepcopy(records)
            mutate(changed)
            if name == 'bad-group':
                continue  # 二进制group变异另测，转换器本身拒绝不存在的group。
            cases[name] = converter.metadata_bytes('workshop', data, changed, groups)
        forged = bytearray(metadata)
        at = 72 + 4 + len('workshop') + 4
        struct.pack_into('<I', forged, at, 32)
        forged[8:40] = hashlib.sha256(forged[40:]).digest()
        cases['bad-group'] = bytes(forged)
        cases['wrong-model-name'] = converter.metadata_bytes('unknown', data, records, groups)
        for name, candidate in cases.items():
            sidecar = Path(str(valid) + '.geom')
            sidecar.write_bytes(candidate)
            fresh, kept = load(valid), load(valid, baseline)
            assert not fresh['loaded'] and fresh['triangles'] == 0, (name, fresh)
            assert not kept['loaded'] and kept['triangles'] == 12 and kept['fingerprint'] == kept['before'], (name, kept)
            results['invalid'][name] = {'fresh_rejected': True, 'previous_preserved': True}
        Path(str(valid) + '.geom').unlink()
        assert not load(valid)['loaded']
        results['invalid']['missing-sidecar'] = {'fresh_rejected': True}
        report = json.loads((ROOT / 'assets/models/report.json').read_text())
        for name, expected in report.items():
            actual = load(ROOT / 'assets/models' / expected['output'])
            assert actual['loaded'] and actual['triangles'] == expected['triangles']
            assert actual['components'] == len(expected['geometry']['components'])
            results['real_models'][name] = actual
    output = destination / 'results.json'
    output.write_text(json.dumps(results, ensure_ascii=False, indent=2) + '\n')
    print(f'CPU模型通过：{len(results["valid"])}种独立拓扑情境，{len(results["invalid"])}项坏侧车/缺失保护，11真实模型；不链接SDK/raylib')
    print(output)


if __name__ == '__main__':
    main()
