#!/usr/bin/env python3
"""把Bob的标准Y-up GLB转换为顶点色分件；保留骨骼前缀，确定性导出。"""
import hashlib
import json
import math
import os
import re
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent.parent
FORMATS = {5121: ('B', 1), 5123: ('H', 2), 5125: ('I', 4), 5126: ('f', 4)}
WIDTHS = {'SCALAR': 1, 'VEC3': 3, 'VEC4': 4}


def semantic_mask(model, node, group, closed):
    """显式碰撞语义；细节仍可遮挡镜头，植物/水不阻挡角色。"""
    facilities = {'workshop', 'sun-garden', 'windmill', 'tide-gate', 'island-core'}
    if model not in facilities or group == 'water':
        return 0
    mask = 1 | 8
    detail = node.split('__', 1)[1]
    fine = ('plant_', 'seed_label', 'rope', 'cable', 'needle', 'chain', 'hammer',
            'wrench', 'driver', 'tool_hook', 'waterlevel_mark', 'service_rivet',
            'gauge_face', 'instrument_dial')
    if not any(token in detail for token in fine):
        mask |= 2
        if group == 'core':
            mask |= 4
        if closed:
            mask |= 16
    return mask


def topology_components(vertices):
    """按EIM float32位置焊接同一primitive的边，不跨源原件合并。"""
    positions = [struct.unpack('<3f', struct.pack('<3f', *v[:3])) for v in vertices]
    parent = list(range(len(vertices) // 3))

    def root(index):
        while parent[index] != index:
            parent[index] = parent[parent[index]]
            index = parent[index]
        return index

    edges = {}
    for index in range(len(parent)):
        tri = positions[index * 3:index * 3 + 3]
        for edge in range(3):
            a, b = tri[edge], tri[(edge + 1) % 3]
            key = tuple(sorted((a, b)))
            entries = edges.setdefault(key, [])
            if entries:
                parent[root(index)] = root(entries[0][0])
            entries.append((index, a < b))
    components = {}
    for index in range(len(parent)):
        components.setdefault(root(index), []).append(index)
    closed_components = {key: True for key in components}
    for (a, b), entries in edges.items():
        key = root(entries[0][0])
        closed_components[key] &= a != b and len(entries) == 2 and entries[0][1] != entries[1][1]
    result = []
    for indices in sorted(components.values(), key=lambda values: values[0]):
        closed = closed_components[root(indices[0])]
        volume = 0.0
        for index in indices:
            a, b, c = positions[index * 3:index * 3 + 3]
            cross = (b[1] * c[2] - b[2] * c[1], b[2] * c[0] - b[0] * c[2],
                     b[0] * c[1] - b[1] * c[0])
            volume += sum(a[i] * cross[i] for i in range(3))
            ab, ac = tuple(b[i] - a[i] for i in range(3)), tuple(c[i] - a[i] for i in range(3))
            area = (ab[1] * ac[2] - ab[2] * ac[1], ab[2] * ac[0] - ab[0] * ac[2],
                    ab[0] * ac[1] - ab[1] * ac[0])
            closed &= sum(value * value for value in area) > 1e-24
        closed &= abs(volume) > 1e-15
        result.append((indices, bool(closed)))
    return result


def metadata_bytes(model, eim_data, records, groups):
    """EIGEOM1: EIM SHA256、模型名、源索引及完整的分组三角归属。"""
    out = bytearray(hashlib.sha256(eim_data).digest())

    def string(value):
        encoded = value.encode('ascii')
        assert 0 < len(encoded) < 128
        return struct.pack('<I', len(encoded)) + encoded

    out += string(model) + struct.pack('<I', len(records))
    group_indices = {name: index for index, name in enumerate(sorted(groups))}
    for record in records:
        out += struct.pack('<8I', group_indices[record['group']], record['node_index'],
                           record['primitive_index'], record['component_index'],
                           record['primitive_first'], record['primitive_count'],
                           record['semantic_mask'], int(record['closed']))
        out += string(record['node_name'])
        indices = record['triangle_indices']
        out += struct.pack('<I', len(indices)) + struct.pack('<' + 'I' * len(indices), *indices)
    assert len(out) <= 16 * 1024 * 1024
    return b'EIGEOM1\0' + hashlib.sha256(out).digest() + bytes(out)


def component_summary(record):
    """报告保留连续区间，完整三角归属由同源二进制侧车提供。"""
    indices = record['triangle_indices']
    ranges = []
    for index in indices:
        if ranges and ranges[-1][0] + ranges[-1][1] == index:
            ranges[-1][1] += 1
        else:
            ranges.append([index, 1])
    return {**{key: value for key, value in record.items() if key != 'triangle_indices'},
            'triangle_ranges': ranges}


def convert(path):
    data = path.read_bytes()
    assert len(data) <= 16 * 1024 * 1024
    magic, version, length = struct.unpack_from('<III', data)
    assert magic == 0x46546c67 and version == 2 and length == len(data)
    offset = 12
    chunks = {}
    while offset < len(data):
        size, kind = struct.unpack_from('<II', data, offset)
        offset += 8
        assert kind not in chunks and offset + size <= len(data)
        chunks[kind] = data[offset:offset + size]
        offset += size
    gltf = json.loads(chunks[0x4e4f534a])
    binary = chunks[0x004e4942]
    assert gltf['asset']['generator'] == 'bob'
    assert len(gltf['buffers']) == 1 and 'uri' not in gltf['buffers'][0]
    assert gltf['buffers'][0]['byteLength'] <= len(binary)
    assert len(gltf['nodes']) <= 65536
    declared_length = gltf['buffers'][0]['byteLength']

    def item(sequence, index):
        assert isinstance(index, int) and 0 <= index < len(sequence)
        return sequence[index]

    def accessor(index):
        spec = item(gltf['accessors'], index)
        assert 'sparse' not in spec and 0 < spec['count'] <= 200000
        code, component_size = FORMATS[spec['componentType']]
        width = WIDTHS[spec['type']]
        view = item(gltf['bufferViews'], spec['bufferView'])
        assert view['buffer'] == 0
        element_size = width * component_size
        stride = view.get('byteStride', element_size)
        view_start = view.get('byteOffset', 0)
        accessor_offset = spec.get('byteOffset', 0)
        assert view_start >= 0 and accessor_offset >= 0 and view['byteLength'] >= 0
        assert view_start + view['byteLength'] <= declared_length
        start = view_start + accessor_offset
        end = start + (spec['count'] - 1) * stride + element_size
        assert stride >= element_size and end <= view.get('byteOffset', 0) + view['byteLength']
        assert end <= len(binary)
        values = [struct.unpack_from('<' + code * width, binary, start + n * stride)
                  for n in range(spec['count'])]
        if spec.get('normalized'):
            assert spec['componentType'] in (5121, 5123)
            maximum = 255 if component_size == 1 else 65535
            values = [tuple(v / maximum for v in row) for row in values]
        return values

    groups = {}
    parts = []
    records = []
    model = path.stem
    for node_index, node in enumerate(gltf['nodes']):
        if 'mesh' not in node:
            continue
        # Bob在导出时已烘焙几何变换和Z-up→Y-up转换，禁止重复旋转。
        assert not any(key in node for key in ('matrix', 'rotation', 'translation', 'scale'))
        name = node['name']
        assert '__' in name
        assert re.fullmatch('[a-z0-9_]+', name) and len(name) < 128
        group = name.split('__', 1)[0]
        assert re.fullmatch('[a-z0-9_]+', group)
        vertices = groups.setdefault(group, [])
        triangles = 0
        primitives = item(gltf['meshes'], node['mesh'])['primitives']
        assert primitives and len(primitives) <= 65536
        for primitive_index, primitive in enumerate(primitives):
            primitive_first = len(vertices) // 3
            assert primitive.get('mode', 4) == 4
            positions = accessor(primitive['attributes']['POSITION'])
            normals = accessor(primitive['attributes']['NORMAL'])
            assert len(positions) == len(normals)
            colors = accessor(primitive['attributes']['COLOR_0']) if 'COLOR_0' in primitive['attributes'] else None
            indices = [row[0] for row in accessor(primitive['indices'])]
            assert len(indices) % 3 == 0
            assert len(vertices) + len(indices) <= 200000
            material = item(gltf['materials'], primitive['material'])
            assert material.get('alphaMode', 'OPAQUE') == 'OPAQUE'
            pbr = material.get('pbrMetallicRoughness', {})
            assert 'baseColorTexture' not in pbr
            color = pbr.get('baseColorFactor', [1, 1, 1, 1])
            assert len(color) == 4 and color[3] == 1
            for index in indices:
                position, normal = item(positions, index), item(normals, index)
                normal_length = math.sqrt(sum(v * v for v in normal))
                assert 0.9 < normal_length < 1.1
                rgb = tuple(color[i] * (colors[index][i] if colors else 1) for i in range(3))
                vertex = (*position, *(v / normal_length for v in normal), *rgb)
                assert all(math.isfinite(v) for v in vertex)
                assert all(-512 < v < 512 for v in position)
                assert all(0 <= v <= 1 for v in rgb)
                vertices.append(vertex)
            primitive_count = len(indices) // 3
            for component_index, (members, closed) in enumerate(
                    topology_components(vertices[primitive_first * 3:])):
                records.append({'group': group, 'node_index': node_index,
                                'primitive_index': primitive_index,
                                'component_index': component_index, 'node_name': name,
                                'primitive_first': primitive_first,
                                'primitive_count': primitive_count,
                                'triangle_indices': [primitive_first + i for i in members],
                                'closed': closed, 'semantic_mask': semantic_mask(model, name, group, closed)})
            triangles += len(indices) // 3
        parts.append({'name': name, 'triangles': triangles})
    assert groups and len(groups) <= 32
    out = bytearray(b'EIMODEL1' + struct.pack('<I', len(groups)))
    for name, vertices in sorted(groups.items()):
        encoded = name.encode()
        assert len(encoded) < 128 and 0 < len(vertices) <= 200000 and len(vertices) % 3 == 0
        assert len(out) + 8 + len(encoded) + len(vertices) * 36 <= 16 * 1024 * 1024
        out += struct.pack('<II', len(encoded), len(vertices)) + encoded
        for vertex in vertices:
            out += struct.pack('<9f', *vertex)
    destination = path.with_suffix('.eim')
    metadata = metadata_bytes(model, out, records, groups)
    sidecar = destination.with_suffix('.eim.geom')
    # 两份候选完整生成后再替换；跨文件中断由读取器哈希校验拒绝。
    candidate = destination.with_name(destination.name + '.tmp')
    candidate_metadata = sidecar.with_name(sidecar.name + '.tmp')
    try:
        candidate.write_bytes(out)
        candidate_metadata.write_bytes(metadata)
        os.replace(candidate, destination)
        os.replace(candidate_metadata, sidecar)
    finally:
        candidate.unlink(missing_ok=True)
        candidate_metadata.unlink(missing_ok=True)
    return {'source': path.name, 'source_sha256': hashlib.sha256(data).hexdigest(),
            'output': destination.name, 'sha256': hashlib.sha256(out).hexdigest(),
            'up_axis': 'Y', 'forward_axis': '-Z', 'groups': {k: len(v) // 3 for k, v in groups.items()},
            'triangles': sum(len(v) // 3 for v in groups.values()), 'parts': parts,
            'geometry': {'output': sidecar.name, 'sha256': hashlib.sha256(metadata).hexdigest(),
                         'component_count': len(records),
                         'closed_count': sum(record['closed'] for record in records),
                         'components': [component_summary(record) for record in records]}}


if __name__ == '__main__':
    report = {path.stem: convert(path) for path in sorted((ROOT / 'assets/models').glob('*.glb'))}
    (ROOT / 'assets/models/report.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n')
    print('Bob模型转换：' + ', '.join(f'{name} {entry["triangles"]}tris' for name, entry in report.items()))
