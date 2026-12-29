#!/usr/bin/env python3
"""把Bob的标准Y-up GLB转换为顶点色分件；保留骨骼前缀，确定性导出。"""
import hashlib
import json
import math
import re
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent.parent
FORMATS = {5121: ('B', 1), 5123: ('H', 2), 5125: ('I', 4), 5126: ('f', 4)}
WIDTHS = {'SCALAR': 1, 'VEC3': 3, 'VEC4': 4}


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
    for node in gltf['nodes']:
        if 'mesh' not in node:
            continue
        # Bob在导出时已烘焙几何变换和Z-up→Y-up转换，禁止重复旋转。
        assert not any(key in node for key in ('matrix', 'rotation', 'translation', 'scale'))
        name = node['name']
        assert '__' in name
        group = name.split('__', 1)[0]
        assert re.fullmatch('[a-z0-9_]+', group)
        vertices = groups.setdefault(group, [])
        triangles = 0
        primitives = item(gltf['meshes'], node['mesh'])['primitives']
        assert primitives
        for primitive in primitives:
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
    destination.write_bytes(out)
    return {'source': path.name, 'source_sha256': hashlib.sha256(data).hexdigest(),
            'output': destination.name, 'sha256': hashlib.sha256(out).hexdigest(),
            'up_axis': 'Y', 'forward_axis': '-Z', 'groups': {k: len(v) // 3 for k, v in groups.items()},
            'triangles': sum(len(v) // 3 for v in groups.values()), 'parts': parts}


if __name__ == '__main__':
    report = {path.stem: convert(path) for path in sorted((ROOT / 'assets/models').glob('*.glb'))}
    (ROOT / 'assets/models/report.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n')
    print('Bob模型转换：' + ', '.join(f'{name} {entry["triangles"]}tris' for name, entry in report.items()))
