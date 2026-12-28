#!/usr/bin/env python3
"""核查候选路网、修复顺序与资源自举；不冒充连续空间测试。"""
from itertools import permutations, product
import json

places = {"landing", "meadow", "sun", "wind", "tide", "core"}
base = {(a, "meadow") for a in places - {"meadow"}}
checked = 0
for sun, wind, tide, core, shelter, press in product((False, True), repeat=6):
    if core and not (sun and wind and tide):
        continue
    for exports in product((False, True), repeat=3):
        if any(on and not fixed for on, fixed in zip(exports, (sun, wind, tide))):
            continue
        edges = base | ({("wind", "core")} if wind else set())
        edges |= {("landing", "tide")} if tide else set()
        reached = {"landing"}
        while True:
            expanded = reached | {b for a, b in edges if a in reached}
            expanded |= {a for a, b in edges if b in reached}
            if expanded == reached:
                break
            reached = expanded
        assert reached == places, (sun, wind, tide, core, exports, shelter, press)
        checked += 1
for order in permutations(("sun", "wind", "tide")):
    repaired = set()
    for source in order:
        assert len(repaired) < 3
        repaired.add(source)
    assert repaired == {"sun", "wind", "tide"}
dependency = {"wood": (), "stone": (), "crystal": (),
              "brace": ("wood", "stone"), "wire": ("crystal",)}
visiting, done = set(), set()

def visit(item):
    assert item not in visiting, "制造循环"
    if item in done:
        return
    visiting.add(item)
    for source in dependency[item]:
        visit(source)
    visiting.remove(item)
    done.add(item)

for item in dependency:
    visit(item)
print(json.dumps({"legal_states_connected": checked, "source_orders": 6,
                  "craft_graph_acyclic": True, "all_materials_bootstrap": True}, indent=2))
