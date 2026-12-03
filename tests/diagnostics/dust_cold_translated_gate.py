"""Audit selected packet transport using the original API draw, independent of status success."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import struct


BACKEND_RETURN_RVA = 0x32ED1
ROW = struct.Struct("<48I")


def read(path):
    return json.loads(path.read_bytes())


def digest(raw):
    return hashlib.sha256(raw).hexdigest().upper()


def rgba_render(r):
    return r["gpu_rtv_format"] == 28 and r["gpu_rtv"] != 0 and r["gpu_rtv"] != r["scratch"]


def rgb565_render(r):
    return r["gpu_rtv_format"] == 85 and r["gpu_rtv"] != 0 and r["gpu_rtv"] == r["scratch"]


def audit(path):
    run_raw = (path / "run.json").read_bytes()
    run = json.loads(run_raw)
    assert run["status"] == "complete" and not run["errors"]
    assert run["ring"]["overflow"] == run["ring"]["suspect_source"] == run["ring"]["foreign"] == 0
    assert run["admission"]["initial_selects"] == 0
    raw = (path / "rows.bin").read_bytes()
    events = [dict(zip(run["columns"], row, strict=True)) for row in ROW.iter_unpack(raw)]
    assert events == read(path / "events.json") and len(events) == run["ring"]["count"]
    assert all(run["first"] <= r["sim"] <= run["last"] for r in events)
    owning_run_path = path.parents[2] / "trials" / path.name / "run.json"
    viewport = None
    if owning_run_path.is_file():
        owning_run = read(owning_run_path)
        assert owning_run.get("status") == "captured"
        viewport = owning_run.get("viewport")

    per_packet = defaultdict(list)
    for r in events:
        if r["packet"]:
            per_packet[r["packet"]].append(r)
    pre_callers = {r["caller"] for r in events if r["what"] == 3}
    caller_records = [r for r in run.get("callers", []) if int(r["address"], 16) in pre_callers]
    if caller_records:
        assert {int(r["address"], 16) for r in caller_records} == pre_callers
        assert all(r["rva"] == BACKEND_RETURN_RVA and
                   Path(r["module"]).name.casefold() == "dgvoodoo_d3d9.dll" for r in caller_records)

    classes = Counter()
    phases = Counter()
    gpu_classes = Counter()
    om_flags = Counter()
    ledgers = []
    for packet, rows in sorted(per_packet.items()):
        up, = [r for r in rows if r["what"] == 1]
        done, = [r for r in rows if r["what"] == 2]
        pre = [r for r in rows if r["what"] == 3]
        gpu = [r for r in rows if r["what"] == 4]
        post = [r for r in rows if r["what"] == 5]
        assert up["arg2"] == 0x00F3FDC7 and up["remaining"] == 3 * up["arg1"] == 12 * (up["verts"] // 5)
        assert not done["retval"] and len(pre) == len(gpu) == len(post)
        backend_wholly_deferred = bool(pre) and rows.index(done) < rows.index(pre[0])
        assert all(r["sim"] == up["sim"] and r["frame"] == up["frame"] for r in (*pre, *gpu))
        color = "pure-gray" if up["grays"] == up["verts"] // 5 else (
            "pure-brown" if up["browns"] == up["verts"] // 5 else "mixed-or-other")
        phases[color] += 1
        assert all(before["arg1"] == actual["arg1"] and before["arg2"] == actual["arg2"] and
                   before["arg3"] == actual["arg3"] and before["gpu_resource"] == actual["gpu_resource"]
                   for before, actual in zip(pre, gpu))
        gpu_types = ["scratch85" if rgb565_render(r) else
                     "rgba28" if rgba_render(r) else "unknown" for r in gpu]
        gpu_classes.update(gpu_types)
        om_flags.update(r["flags"] for r in gpu)
        independent_index_total = sum(r["arg1"] for r in gpu)
        proof = (len(gpu) > 0 and independent_index_total == up["remaining"] and
                 all((r["gpu_texture_width"], r["gpu_texture_height"]) == (256, 256) and r["gpu_resource"]
                     for r in gpu))
        category = "unknown"
        if proof:
            if set(gpu_types) == {"scratch85"}:
                category = "scratch-on-all-indices"
            if set(gpu_types) == {"rgba28"}:
                category = "rgba-on-all-indices"
        classes[category] += 1
        ledgers.append({
            "packet": packet, "sim": up["sim"], "frame": up["frame"], "color": color,
            "atlas9_id": up["atlas9"], "source_gray_billboards": up["grays"],
            "source_index_count": up["remaining"], "gpu_index_count": independent_index_total,
            "classification": category, "fully_deferred_pre_call": bool(pre) and all(r["flags"] & 2 for r in pre),
            "first_gpu_after_original_draw_up_return": backend_wholly_deferred,
            "cached_before_upstream": [up["known_srv"], up["known_shader"]],
            "cached_from_gpu_pre": [[r["known_srv"], r["known_shader"]] for r in pre],
            "gpu_pre_identities": [[r["gpu_srv"], r["gpu_resource"], r["gpu_shader"]] for r in pre],
            "gpu_calls": [{"count": r["arg1"], "srv": r["gpu_srv"], "texture": r["gpu_resource"],
                           "shader": r["gpu_shader"], "target": r["gpu_rtv"],
                           "scratch_dimensions": [r["scratch_width"], r["scratch_height"]],
                           "format": r["gpu_rtv_format"], "state": r["flags"]} for r in gpu],
            "corrected_before_after": [up["corrected"], rows[-1]["corrected"]],
            "all_error_counters": [rows[-1][n] for n in
                                   ("failed", "begin_failed", "end_failed", "missing", "target_changes")],
        })
    assert len(ledgers) == run["ring"]["packets"]
    missed = [row for row in ledgers if row["classification"] == "rgba-on-all-indices"]
    repaired = [row for row in ledgers if row["classification"] == "scratch-on-all-indices"]
    if missed and repaired:
        warm_pre_identities = {tuple(i) for row in repaired for i in row["gpu_pre_identities"]}
        assert all(r["fully_deferred_pre_call"] and r["cached_before_upstream"] == [0, 0] and
                   r["cached_from_gpu_pre"] == [[0, 0]] and
                   tuple(r["gpu_pre_identities"][0]) in warm_pre_identities and
                   r["corrected_before_after"] == [0, 0] and r["all_error_counters"] == [0] * 5 for r in missed)
    return {
        "run": str(path), "run_sha256": digest(run_raw), "binary_sha256": digest(raw),
        "publisher": run["proxy_sha256"], "upstream_families": dict(phases), "viewport": viewport,
        "gpu_calls_by_actual_target": dict(gpu_classes), "gpu_original_flags_histogram": dict(om_flags),
        "packet_ledger_classes": dict(classes), "live_caller_records": caller_records,
        "unselected_same_site_rows": sum(r["what"] == 11 for r in events),
        "shape_only_late_gray_rows": sum(r["what"] == 11 and r["grays"] and not r["browns"] and
                                        r["first_color"] != 0x202020 for r in events),
        "cold_raw_packets": missed, "first_scratch_packet": repaired[0] if repaired else None,
        "all_packets": ledgers,
    }


def assert_corrected(candidate):
    packets = candidate["all_packets"]
    assert len(packets) >= 10, "Complete enough of the original collapse case"
    assert packets[0]["color"] == "pure-gray" and packets[0]["first_gpu_after_original_draw_up_return"], (
        "The backend must still defer the first selected game packet until its original DrawUp has returned")
    assert all(r["classification"] == "scratch-on-all-indices" and not any(r["all_error_counters"])
               for r in packets), (
        "All actual A1R5G5B5 game dust packets must use the same-sized RGB565 scratch, with complete indices")
    if candidate["viewport"]:
        assert all(call["scratch_dimensions"] == candidate["viewport"]
                   for packet in packets for call in packet["gpu_calls"])
    assert candidate["live_caller_records"], "Confirm original backend provenance"


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--trial", required=True, action="append", type=Path)
    p.add_argument("--out", required=True, type=Path)
    p.add_argument("--require-fixed", action="store_true")
    a = p.parse_args()
    data = {path.name: audit(path) for path in a.trial}
    with a.out.open("x", encoding="utf-8") as stream:
        json.dump(data, stream, indent=2)
        stream.write("\n")
    for label, row in data.items():
        print(label, row["packet_ledger_classes"], row["gpu_calls_by_actual_target"],
              [r["source_index_count"] for r in row["cold_raw_packets"]],
              row["live_caller_records"])
        if a.require_fixed:
            assert_corrected(row)


if __name__=="__main__":
    main()
