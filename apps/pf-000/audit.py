"""Compare nm -D --defined-only outputs; never infer vendor signatures."""
import argparse
import json
from pathlib import Path

REQUIRED = set("""retro_api_version retro_init retro_deinit retro_set_environment
retro_set_video_refresh retro_set_audio_sample retro_set_audio_sample_batch
retro_set_input_poll retro_set_input_state retro_get_system_info
retro_get_system_av_info retro_set_controller_port_device retro_reset retro_run
retro_serialize_size retro_serialize retro_unserialize retro_cheat_reset
retro_cheat_set retro_load_game retro_load_game_special retro_unload_game
retro_get_region retro_get_memory_data retro_get_memory_size""".split())

def exports(text):
    result = set()
    for line in text.splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[-2] in ("T", "W"):
            result.add(parts[-1].split("@")[0])
    return result

def audit(candidate, stock=None):
    actual = exports(candidate)
    original = exports(stock) if stock is not None else set()
    return {"missing_standard": sorted(REQUIRED - actual),
            "candidate_extra": sorted(actual - REQUIRED),
            "stock_only_retro": sorted({s for s in original - actual if s.startswith("retro_")}),
            "stock_reference_supplied": stock is not None,
            "vendor_compatibility": "unverified"}

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("candidate")
    p.add_argument("--stock")
    a = p.parse_args()
    result = audit(Path(a.candidate).read_text(), Path(a.stock).read_text() if a.stock else None)
    print(json.dumps(result, indent=2))
    return bool(result["missing_standard"] or result["candidate_extra"])

if __name__ == "__main__":
    raise SystemExit(main())
