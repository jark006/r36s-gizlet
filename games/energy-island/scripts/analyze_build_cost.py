#!/usr/bin/env python3
"""独立核算一次最终建树的16场真机证据，保留旧场解析并明确新分项边界。"""
import argparse
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import sys

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
DEFAULT_EVIDENCE = ROOT.parents[1] / "docs/energy-island/p07/evidence/device-build-cost"
BASE_PATH = ROOT / "scripts/analyze_frame_cost.py"
SPEC = importlib.util.spec_from_file_location("build_cost_independent_base", BASE_PATH)
BASE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(BASE)
ORIGINAL_PROFILES = BASE.profiles
require = BASE.require


def stages(value):
    return {stage["name"]: stage["ms"] for stage in value["stages"]}


def parse_profiles(evidence, label, rows, enabled, reuse, repair):
    # 旧入口继续验证原日志／汇总、有限值、阶段加和、开关、启动及退出截图。
    result = ORIGINAL_PROFILES(evidence, label, rows, enabled, reuse, False)
    if not enabled or not repair:
        return result
    values = [row for row in rows if row.get("event") == "operation_profile"]
    worlds = [row for row in values if row["operation"] == "transaction_world"]
    placements = [row for row in values if row["operation"] == "transaction_geometry"]
    require(len(worlds) == len(placements) == 1, "修复必须只有一次几何事务")
    revision = worlds[0]["revision"]
    require(revision >= 0 and placements[0]["revision"] == revision, "事务revision不匹配")
    scenes = [row for row in values if row["operation"] == "scene_world" and row["revision"] == revision]
    frames = [row for row in values if row["operation"] == "frame" and row["revision"] == revision and
              stages(row).get("game_update", 0) > 100]
    require(len(scenes) == len(frames) == 1, "缺唯一修复Scene及实际帧profile")
    scene = stages(scenes[0])
    candidate_reused = "candidate_reuse" in scene
    if candidate_reused:
        require("candidate_miss" not in scene, "Scene同时记录命中及未命中")
        if "cpu_world_and_models" in scene:
            require(scene["cpu_world_and_models"] < 2, "复用Scene仍进行CPU组合构建")
        else:
            require(scene.get("cpu_world_build", 2) < 2 and scene.get("cpu_models_attach", 2) < 2,
                    "复用Scene仍进行旧两段CPU构建")
    else:
        require(not reuse, "新修复Scene未复用已证明候选")
        require(scene.get("cpu_world_and_models", 0) > 1 or
                scene.get("cpu_world_build", 0) > 1 and scene.get("cpu_models_attach", 0) > 1,
                "基线未命中场缺真实CPU构建")
    grouped = {name: [row for row in values if row["operation"] == name and row["revision"] == revision]
               for name in ("world_base", "world_models", "combined_world")}
    if reuse:
        require(all(len(rows) == 1 for rows in grouped.values()), "新事务缺唯一基础/模型/组合profile")
        base, models, combined = (grouped[name][0] for name in grouped)
        require("query_trees_skipped" in stages(base) and "query_trees" not in stages(base) and
                stages(base)["query_trees_skipped"] < 2, "组合世界没有跳过基础四树")
        require(stages(models).get("final_query_trees", 0) > 0,
                "模型附加没有实际建立最终查询树")
        require(stages(combined).get("base_geometry", 0) > 0 and
                stages(combined).get("models_and_queries", 0) > 0 and
                stages(worlds[0]).get("cpu_world_and_models", 0) > 0,
                "新事务缺组合构建分项，不能沿用旧两段语义")
    else:
        require(all(len(rows) <= 1 for rows in grouped.values()), "基线分项不唯一")
        if grouped["world_base"]:
            require("query_trees" in stages(grouped["world_base"][0]) and
                    "query_trees_skipped" not in stages(grouped["world_base"][0]),
                    "基线已经跳过四树，不能当作旧串联参考")
        require(not grouped["combined_world"], "基线使用新组合入口，前后路线无法区分")
    result.update(transaction_world=worlds[0], placement=placements[0], scene_world=scenes[0],
                  repair_frame=frames[0], candidate_reused=candidate_reused,
                  world_base=grouped["world_base"][0] if grouped["world_base"] else None,
                  world_models=grouped["world_models"][0] if grouped["world_models"] else None,
                  combined_world=grouped["combined_world"][0] if grouped["combined_world"] else None,
                  profile_layout="single_final_query_build" if reuse else "legacy_build_then_attach",
                  scene_cpu_scope="组合入口总量" if "cpu_world_and_models" in scene else "旧基础与附加两段")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--evidence", type=Path, default=DEFAULT_EVIDENCE)
    parser.add_argument("--labels", nargs="+")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    BASE.profiles = parse_profiles
    # 旧主入口负责全部下载／FNV／原生／Launcher／原档／修复／Replay／生命周期关系。
    original_argv = sys.argv
    sys.argv = [str(Path(__file__)), "--evidence", str(args.evidence)]
    if args.labels:
        sys.argv += ["--labels", *args.labels]
    buffer = io.StringIO()
    try:
        with contextlib.redirect_stdout(buffer):
            code = BASE.main()
    finally:
        sys.argv = original_argv
    result = json.loads(buffer.getvalue())
    result["base_analyzer_sha256"] = result["analyzer_sha256"]
    result["analyzer_sha256"] = BASE.sha(Path(__file__).read_bytes())
    result["base_analyzer_path"] = str(BASE_PATH)
    result["build_cost_profile_adapter"] = True
    for comparison in result["comparisons"].values():
        before, _, after, _ = [result["cases"][label] for label in comparison["labels"]]
        comparison["before_transaction_world"] = before["profiles"]["transaction_world"]
        comparison["after_transaction_world"] = after["profiles"]["transaction_world"]
        comparison["before_foundation_query_trees"] = before["profiles"]["world_base"]
        comparison["after_foundation_query_trees"] = after["profiles"]["world_base"]
        comparison["after_models_and_final_queries"] = after["profiles"]["world_models"]
        comparison["scope"] = "各独立修复短场最大帧；Scene候选复用与基础跳树分别验证，不是纯负载统计"
    result["limitations"] = [value for value in result["limitations"] if "字体因生成器" not in value]
    result["limitations"] += ["新cpu_world_and_models是组合入口总量，不能解释为旧基础阶段",
                              "新基础跳树及最终建树只对profile-on修复逐项验证，off场仅核对完整行为及最大帧",
                              "素材／字体差异以本批冻结包核对为准，本工具不推断仅ELF不同"]
    text = json.dumps(result, ensure_ascii=False, indent=2) + "\n"
    if args.output:
        args.output.write_text(text)
    print(text, end="")
    return code


if __name__ == "__main__":
    raise SystemExit(main())
