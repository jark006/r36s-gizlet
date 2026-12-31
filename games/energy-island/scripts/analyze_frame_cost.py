#!/usr/bin/env python3
"""只读核算启动／修复分项前后真机证据，不把短场P99或虚拟输入当作实体品质。"""
import argparse
import importlib.util
import json
import math
from pathlib import Path
import re
import sys

sys.dont_write_bytecode = True
PROJECT = Path(__file__).resolve().parents[1]
DEFAULT_ROOT = PROJECT.parents[1] / "docs/energy-island/p07/evidence/device-frame-cost"
APP = "io.github.jark006.energy-island-frame-cost-validation"
PLACES = ("garden", "wind", "core")
LIFE = ("core-lifecycle", "camera-continue", "core-menu-exit")
# 复用旧独立分析器的标准库快照／PNG／原生身份解析，不导入设备执行器。
PARSER_PATH = PROJECT / "scripts/analyze_device_performance_supply.py"
SPEC = importlib.util.spec_from_file_location("frame_cost_evidence_parser", PARSER_PATH)
PARSER = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(PARSER)
PARSER.APP = APP
require = PARSER.require
sha = PARSER.sha
snapshot = PARSER.snapshot


class Evidence:
    def __init__(self, root):
        self.root = root
        self.inputs = {}

    def read(self, name):
        data = (self.root / name).read_bytes()
        digest = sha(data)
        require(name not in self.inputs or self.inputs[name] == digest,
                "分析期间已读取证据变化：" + name)
        self.inputs[name] = digest
        return data

    def json(self, name):
        return json.loads(self.read(name))

    def stable(self):
        return all(sha((self.root / name).read_bytes()) == digest
                   for name, digest in self.inputs.items())


def filename(label, suffix):
    return "frame-cost-" + label + suffix


def calls_by_label(evidence):
    result = {}
    for line in evidence.read("collision-device-calls.jsonl").decode().splitlines():
        row = json.loads(line)
        result.setdefault(row["label"], []).append(row)
    return result


def receipt(evidence, label, suffix, calls):
    data = evidence.read(filename(label, suffix))
    part = "-previous" if suffix == "-previous.save" else "-image" if suffix == ".png" else suffix
    name = label + part + "-download"
    value = evidence.json(filename(name, ".json"))
    require(value["exit_code"] == 0 and value["bytes"] == len(data) and
            value["sha256"] == sha(data), "下载回执不匹配：" + label + suffix)
    source = value["source"]
    prefix = "/tmp/energy-island-frame-cost-" + evidence.root.name + "-"
    save_dir = "/run/gizlet/profile/apps/" + APP + "/"
    require(source.startswith((prefix, save_dir)), "下载来源不属于本临时series：" + source)
    remote = calls.get(name + "-sha", [])
    require(remote and remote[-1]["exit_code"] == 0 and
            remote[-1]["stdout"].split()[0] == sha(data), "缺远端同SHA回执：" + name)
    return data


def summary(evidence, label, rows, suffix, predicate):
    found = [row for row in rows if predicate(row)]
    require(len(found) == 1, "原日志缺少唯一汇总：" + label + suffix)
    require(found[0] == evidence.json(filename(label, "-" + suffix + ".json")),
            "原日志与汇总JSON不符：" + label + suffix)
    return found[0]


def launcher(evidence, label, boot):
    before = evidence.json(filename(label, "-session-before.json"))
    value = evidence.json(filename(label, "-launcher.json"))
    text = evidence.read(filename(label, "-launcher.log")).decode()
    require(before["boot_id"] == value["boot_id"] == boot and
            before["offset"] == value["offset"] and before["offset"] >= 0,
            "Launcher启动前偏移或boot不符")
    require(before["result"]["exit_code"] == value["exit_code"] == 0 and
            text == value["stdout"], "Launcher原日志与实际请求不符")
    command = "\n".join(value.get("arguments", []))
    command += value.get("executed_command", "")
    require("tail -c +" + str(before["offset"] + 1) in command and boot in command,
            "Launcher回执缺实际同boot偏移查询")
    relevant = [line for line in text.splitlines() if "Gizlet launcher:" in line and APP in line]
    starts = [index for index, line in enumerate(relevant) if line == "Gizlet launcher: starting " + APP]
    ends = [index for index, line in enumerate(relevant)
            if line == "Gizlet launcher: " + APP + " finished with status 0"]
    require(len(starts) == len(ends) == 1 and starts[0] < ends[0], "Launcher启动或退出0不唯一")
    require(not any("finished with status" in line and "finished with status 0" not in line
                    for line in relevant), "Launcher有非0退出")
    return {"boot_id": boot, "offset": before["offset"], "finished_status": 0}


def profiles(evidence, label, rows, enabled, reuse, repair):
    values = [row for row in rows if row.get("event") == "operation_profile"]
    path = evidence.root / filename(label, "-profiles.json")
    if path.exists():
        require(values == evidence.json(path.name), "profile数组与原始日志不符")
    elif not label.startswith("life-"):
        raise FileNotFoundError(path)
    require(bool(values) == enabled, "profile开关与日志不符")
    for item in values:
        require(math.isfinite(item["total_ms"]) and item["total_ms"] >= 0, "profile总量非有限")
        parts = item["stages"]
        require(len(parts) <= 16 and len({part["name"] for part in parts}) == len(parts),
                "profile阶段超限或重复")
        require(all(math.isfinite(part["ms"]) and part["ms"] >= 0 for part in parts),
                "profile分项非有限")
        require(-.00002 <= item["total_ms"] - sum(part["ms"] for part in parts) < 1,
                "profile阶段加和超出计时边界")
    result = {"enabled": enabled, "count": len(values), "repair_frame": None,
              "startup": None, "exit_screenshot_frames": []}
    if not enabled:
        return result
    startup = [item for item in values if item["operation"] == "startup"]
    require(len(startup) == 1, "缺唯一启动profile")
    result["startup"] = startup[0]
    for item in values:
        if item["operation"] == "frame":
            stages = {part["name"]: part["ms"] for part in item["stages"]}
            if stages.get("screenshot", 0) > 1:
                result["exit_screenshot_frames"].append(item)
    if repair:
        worlds = [item for item in values if item["operation"] == "transaction_world"]
        placements = [item for item in values if item["operation"] == "transaction_geometry"]
        require(len(worlds) == len(placements) == 1, "修复不是唯一几何事务")
        revision = worlds[0]["revision"]
        require(revision >= 0 and placements[0]["revision"] == revision, "事务profile revision不符")
        scenes = [item for item in values if item["operation"] == "scene_world" and
                  item["revision"] == revision]
        frames = [item for item in values if item["operation"] == "frame" and
                  item["revision"] == revision and
                  next((part["ms"] for part in item["stages"] if part["name"] == "game_update"), 0) > 100]
        require(len(scenes) == len(frames) == 1, "缺唯一修复Scene／帧profile")
        stages = {part["name"]: part["ms"] for part in scenes[0]["stages"]}
        if reuse:
            require("candidate_reuse" in stages and "candidate_miss" not in stages and
                    stages["cpu_world_build"] < 2 and stages["cpu_models_attach"] < 2,
                    "成功修复未复用候选或再次执行CPU世界建树")
        else:
            require(stages["cpu_world_build"] > 1 and stages["cpu_models_attach"] > 1,
                    "基线缺真实CPU重复构建")
        result.update({"transaction_world": worlds[0], "placement": placements[0],
                       "scene_world": scenes[0], "repair_frame": frames[0],
                       "candidate_reused": reuse})
    return result


def analyze_case(evidence, label, candidate, boot, calls):
    PARSER.ELF_SHA = candidate["elf_sha256"]
    start = evidence.json(filename(label, "-start.json"))
    require(start["exit_code"] == 0 and APP in start["stdout"], "缺实际Launcher启动响应")
    life = label.startswith("life-")
    case = label[5:] if life else None
    config_path = evidence.root / filename(label, "-config.json")
    config = evidence.json(config_path.name) if config_path.exists() else None
    if not life:
        require(config is not None and config["app"] == APP and
                config["elf_sha256"] == candidate["elf_sha256"] and
                config["candidate_sha256"] == candidate["bundle_sha256"], "场配置不属于本候选")
        case = config["case"]
        enabled = config["profile"]
        require(type(enabled) is bool and label.endswith("-profile-" + ("on" if enabled else "off")),
                "场名与profile配置不符")
    else:
        require(case in LIFE and evidence.root.name == "reuse", "未知生命周期场")
        enabled = False
    require(case in (*PLACES, "replay", *LIFE), "未知分析情境")
    identity = evidence.json(filename(label, "-identity.json"))
    native = PARSER.native_rows(identity["stdout"])
    require(len(native) == 1, "初始原生身份不唯一")
    pid, supervisor = map(int, native[0][:2])
    uid, command = PARSER.native_identity(identity, pid, supervisor)
    if "app_pid" in identity:
        require(identity["app_pid"] == pid and identity["supervisor_pid"] == supervisor,
                "原生身份字段与实际PID不符")
    samples = evidence.json(filename(label, "-samples.json"))
    first_path = evidence.root / filename(label, "-first-sample.json")
    first = [evidence.json(first_path.name)] if first_path.exists() else []
    original = [row for key, values in calls.items() if key.startswith(label + "-sample-")
                for row in values]
    active, hwms, available = [], [], []
    seen = set()
    for value in [identity, *first, *samples, *original]:
        key = (value.get("utc"), value["stdout"])
        if key in seen:
            continue
        seen.add(key)
        require(value["exit_code"] == 0, "采样失败")
        if PARSER.native_rows(value["stdout"]):
            PARSER.native_identity(value, pid, supervisor, uid)
            active.append(value)
            hwms.extend(map(int, re.findall(r"^VmHWM:\s+(\d+) kB\s*$", value["stdout"], re.M)))
            available.extend(map(int, re.findall(r"^MemAvailable:\s+(\d+) kB\s*$", value["stdout"], re.M)))
    require(active and hwms and available, "缺实际运行HWM及系统余量")
    log = receipt(evidence, label, ".log", calls)
    rows = [json.loads(line) for line in log.decode().splitlines() if line.startswith("{")]
    metrics = summary(evidence, label, rows, "metrics", lambda row: "target_fps" in row)
    feedback = summary(evidence, label, rows, "feedback-totals", lambda row: row.get("event") == "feedback_totals")
    character = summary(evidence, label, rows, "character-totals", lambda row: row.get("event") == "character_totals")
    camera = summary(evidence, label, rows, "camera-totals", lambda row: row.get("event") == "camera_totals")
    require(metrics["version"] == "0.1.0" and metrics["target_fps"] == 30 and metrics["audio_ok"] and
            metrics["frames"] > 0 and metrics["max_rss_kib"] > 0 and camera["queries"] > 0,
            "版本／目标帧率／音频／帧数或RSS错误")
    for field in ("startup_ms", "p50_ms", "p95_ms", "p99_ms", "max_ms"):
        require(math.isfinite(metrics[field]) and metrics[field] >= 0, "聚合帧指标非有限")
    require(metrics["p50_ms"] <= metrics["p95_ms"] <= metrics["p99_ms"] <= metrics["max_ms"] + .101,
            "帧分位数次序错误")
    final_data = receipt(evidence, label, "-final.save", calls)
    current_data = receipt(evidence, label, "-current.save", calls)
    require(final_data == current_data, "current不等于同场final")
    final = snapshot(final_data, label + "-final")
    snapshot(current_data, label + "-current")
    recorded = evidence.json(filename(label, "-snapshot.json"))
    require(recorded["sha256"] == final["sha256"] and recorded["bytes"] == final["bytes"] and
            recorded["generation"] == final["generation"] and recorded["fnv_verified"] and
            recorded["body"] == final_data.split(b"\n", 1)[1].decode(), "快照汇总与原字节不符")
    require(metrics["generation"] == final["generation"], "报告代数与final不符")
    previous_data, previous = None, None
    if (evidence.root / filename(label, "-previous.save")).exists():
        previous_data = receipt(evidence, label, "-previous.save", calls)
        previous = snapshot(previous_data, label + "-previous")
        require(previous["generation"] <= final["generation"], "previous代数大于final")
    checked = evidence.json(filename(label, "-save-check.json"))
    require(checked["exit_code"] == 0 and checked["stdout"].count(final["sha256"]) == 2,
            "缺远端current与final逐字节cmp／同SHA证明")
    result = {"status": "passed", "series": evidence.root.name, "case": case, "profile_on": enabled,
              "elf_sha256": candidate["elf_sha256"], "native_pid": pid, "supervisor_pid": supervisor,
              "uid": uid, "native_command": command, "launcher": launcher(evidence, label, boot),
              "metrics": metrics, "snapshot": final, "previous_snapshot": previous,
              "current_equals_final": True, "feedback": feedback, "character": character,
              "camera": camera, "hwm_peak_kib": max(hwms), "mem_available_min_kib": min(available),
              "hwm_scope": "长场实际运行采样；短场可能仅覆盖启动期，报告RSS另列",
              "screenshot": None, "repair": None}
    if case == "replay":
        require(metrics["replay_complete"] and metrics["frames"] < 30000 and
                metrics["fixed_delta_ms"] == 50 and character["fallbacks"] == 0,
                "完整Replay未完成或存在fallback")
        require(all(final["places"][place][0] for place in PARSER.PLACES) and
                all(final["places"][place][1] for place in PARSER.PLACES[2:]) and
                final["upgrades"] == [1, 1] and final["ending"] == [1] and
                set(final["records"]) == set(PARSER.RECORDS), "Replay最终永久事实不完整")
        require(not (evidence.root / filename(label, ".png")).exists(), "Replay有截图，不能归为无截图负载")
    else:
        image = receipt(evidence, label, ".png", calls)
        dimensions = PARSER.png_size(image)
        require(dimensions == [640, 480] and metrics["screenshot_ok"], "截图尺寸或报告失败")
        result["screenshot"] = {"sha256": sha(image), "bytes": len(image), "dimensions": dimensions}
        actions = evidence.json(filename(label, "-input-actions.json"))
        require(actions["result"]["exit_code"] == 0 and actions["result"]["stdout"].startswith("OK\n"),
                "实际输入发送失败")
        if case in PLACES:
            require(not actions["terminated_after_input"], "修复短场不是常规菜单退出")
            place, cost = {"garden": ("sun_garden", (4, 2, 0, 1, 1)),
                           "wind": ("wind_crossing", (3, 4, 0, 1, 2)),
                           "core": ("island_core", (0, 6, 0, 2, 3))}[case]
            seed = PARSER.seed_snapshot(candidate, case)
            expected = {item: seed["inventory"][item] - amount for item, amount in zip(PARSER.ITEMS, cost)}
            require(final["inventory"] == expected and final["places"][place][1] and
                    final["generation"] == seed["generation"] + 1 and
                    feedback["repair_started"] == 1 and feedback["ending"] == 0 and
                    any(row.get("panel_after") == 4 for row in rows), "一次修复费用／事实／反馈错误")
            verified = evidence.json(filename(label, "-repair-check.json"))
            require(verified["one_cost"] and verified["one_feedback"] and
                    verified["inventory"] == [expected[item] for item in PARSER.ITEMS],
                    "独立扣料关系与原记录不符")
            result["repair"] = {"place": place, "seed_inventory": seed["inventory"],
                                "cost": dict(zip(PARSER.ITEMS, cost)), "final_inventory": expected,
                                "one_feedback": True}
        if case in ("core-lifecycle", "camera-continue"):
            timing = re.findall(r"SIGTERM process_and_supervisor_exit_ms=(\d+)", actions["result"]["stdout"])
            require(actions["terminated_after_input"] and len(timing) == 1 and int(timing[0]) < 3000,
                    "SIGTERM原生及监督退出未量测在3秒内")
            result["sigterm_exit_ms"] = int(timing[0])
        if case == "core-lifecycle":
            focus = [row for row in rows if row.get("event") == "focus"]
            require(len(focus) == 2 and not focus[0]["active"] and focus[1]["active"], "FN失焦／恢复不完整")
            delta = focus[1]["game_seconds"] - focus[0]["game_seconds"]
            require(0 <= delta <= .1 and any(row.get("panel_after") == 2 for row in rows),
                    "FN驻留补入世界时间或没有Pause输入")
            result["fn_world_seconds_delta"] = delta
        if case == "camera-continue":
            source = evidence.read(filename("life-core-lifecycle", "-final.save"))
            snapshot(source, "life-core-lifecycle-source")
            require(previous_data == source and feedback["repair_started"] == feedback["ending"] == 0,
                    "普通继续previous不是源场final或重播首次反馈")
            result["previous_equals_continue_source"] = True
        if case == "core-menu-exit":
            require(not actions["terminated_after_input"] and any(row.get("panel_after") == 2 for row in rows),
                    "未通过常规菜单退出")
    result["profiles"] = profiles(evidence, label, rows, enabled, evidence.root.name == "reuse", case in PLACES)
    result["short_case_p99_is_load_budget"] = False
    return result


def analyze_series(evidence):
    candidate = evidence.json("frame-cost-candidate.json")
    require(candidate["app"] == APP and candidate["series"] == evidence.root.name and
            candidate["original_payload_unchanged"] and candidate["original_files_verified"] > 0,
            "series候选不是同源临时包装")
    for field in ("elf_sha256", "source_sha256", "bundle_sha256"):
        require(re.fullmatch(r"[0-9a-f]{64}", candidate[field]), "候选SHA格式错误")
    baseline = evidence.json("frame-cost-baseline.json")
    require(baseline["exit_code"] == 0, "原档基线请求失败")
    boot = baseline["stdout"].splitlines()[0]
    originals = {}
    expected = PARSER.normal_hashes(baseline["stdout"])
    for name in ("save", "previous"):
        originals[name] = snapshot(evidence.read("frame-cost-normal-" + name + ".save"), "normal-" + name)
        require(originals[name]["sha256"] == expected[name], "原正式两档与基线SHA不符")
    calls = calls_by_label(evidence)
    for row in calls.get("baseline", []):
        require(row["exit_code"] == 0 and row["stdout"].splitlines()[0] == boot and
                PARSER.normal_hashes(row["stdout"]) == expected, "某场前后boot或正式两档变化")
    latest = evidence.json("frame-cost-baseline-latest.json")
    require(latest["exit_code"] == 0 and latest["stdout"].splitlines()[0] == boot and
            PARSER.normal_hashes(latest["stdout"]) == expected, "最新原档基线不符")
    return candidate, boot, calls, originals


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--evidence", type=Path, default=DEFAULT_ROOT)
    parser.add_argument("--labels", nargs="+", help="只分析指定场，明确标为子集")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    expected = [("baseline", "before-01-" + case + "-profile-on") for case in PLACES]
    expected += [("baseline", "before-02-" + case + "-profile-off") for case in PLACES]
    expected += [("reuse", "after-01-" + case + "-profile-on") for case in PLACES]
    expected += [("reuse", "after-02-" + case + "-profile-off") for case in PLACES]
    expected += [("reuse", "after-03-replay-profile-off")]
    expected += [("reuse", "life-" + case) for case in LIFE]
    require(not args.labels or len(args.labels) == len(set(args.labels)), "所选label重复")
    mapping = {label: series for series, label in expected}
    selected = args.labels or list(mapping)
    require(all(label in mapping for label in selected), "所选label不属于本轮计划")
    evidences, metadata, cases = {}, {}, {}
    for series in sorted({mapping[label] for label in selected}):
        evidence = Evidence(args.evidence / series)
        evidences[series] = evidence
        candidate, boot, calls, originals = analyze_series(evidence)
        metadata[series] = {"candidate": {key: candidate[key] for key in
                             ("elf_sha256", "source_sha256", "bundle_sha256", "source_code")},
                            "boot_id": boot, "originals": originals}
        for label in selected:
            if mapping[label] != series:
                continue
            try:
                cases[label] = analyze_case(evidence, label, candidate, boot, calls)
            except FileNotFoundError as error:
                cases[label] = {"status": "incomplete", "error": str(error)}
            except (ValueError, KeyError, IndexError, TypeError) as error:
                cases[label] = {"status": "failed", "error": str(error)}
    if len(metadata) == 2:
        require(metadata["baseline"]["boot_id"] == metadata["reuse"]["boot_id"] and
                metadata["baseline"]["originals"] == metadata["reuse"]["originals"],
                "前后series不属于同boot或原档")
    for evidence in evidences.values():
        require(evidence.stable(), "分析期间证据变化，请在本次采证结束后重跑")
    passed = [label for label in selected if cases[label]["status"] == "passed"]
    comparisons = {}
    for case in PLACES:
        labels = [prefix + case + suffix for prefix, suffix in
                  (("before-01-", "-profile-on"), ("before-02-", "-profile-off"),
                   ("after-01-", "-profile-on"), ("after-02-", "-profile-off"))]
        if all(label in passed for label in labels):
            before_on, before_off, after_on, after_off = [cases[label] for label in labels]
            a, b = before_off["metrics"]["max_ms"], after_off["metrics"]["max_ms"]
            comparisons[case] = {"labels": labels, "profile_on_before_max_ms": before_on["metrics"]["max_ms"],
                                  "profile_on_after_max_ms": after_on["metrics"]["max_ms"],
                                  "profile_off_before_max_ms": a, "profile_off_after_max_ms": b,
                                  "profile_off_max_reduction_percent": (a - b) / a * 100 if a else None,
                                  "before_scene_world": before_on["profiles"]["scene_world"],
                                  "after_scene_world": after_on["profiles"]["scene_world"],
                                  "scope": "各独立短场最大帧比较，包含退出截图；不是纯负载或严格重复统计"}
    complete = len(passed) == len(selected)
    output = {"status": "passed" if complete and args.labels is None else
                        "passed_selection" if complete else "incomplete_or_failed",
              "planned_labels": list(mapping), "selected_labels": selected, "passed_labels": passed,
              "all_planned_complete": complete and args.labels is None, "checks": PARSER.CHECKS,
              "series": metadata, "cases": cases, "comparisons": comparisons,
              "inputs": {series: evidence.inputs for series, evidence in evidences.items()},
              "analyzer_sha256": sha(Path(__file__).read_bytes()), "parser_sha256": sha(PARSER_PATH.read_bytes()),
              "physical_buttons_audio_confirmed": False, "g07_approved": False,
              "limitations": ["profile日志可扰动父阶段，profile-off最大帧独立记录",
                              "短场包含输入／菜单／退出截图，P99不能当纯负载预算",
                              "GPU字段仅表示主线程提交；首场启动不代表所有冷启动",
                              "候选前后字体因生成器扫描新增文字有所变化，不能称资源全部逐字节相同",
                              "本工具审计场与原档关系，不审计正式安装或最后清理"]}
    text = json.dumps(output, ensure_ascii=False, indent=2) + "\n"
    if args.output:
        args.output.write_text(text)
    print(text, end="")
    return 0 if complete else 1


if __name__ == "__main__":
    raise SystemExit(main())
