"""Summarize Stage 1-3 experimental datasets for RimbaNet.

Reads the anonymized CSV/JSON files in ../data/ and prints key summary statistics
reported in Tables V-X of the manuscript.
"""

import csv
import json
import statistics
from pathlib import Path

DATA_DIR = Path(__file__).resolve().parent.parent / "data"


def summarize_stage2():
    tg_rows = list(csv.DictReader((DATA_DIR / "stage2_telegram_telemetry.csv").open(encoding="utf-8-sig")))
    cor_rows = list(csv.DictReader((DATA_DIR / "stage2_corroboration_telemetry.csv").open(encoding="utf-8-sig")))
    total_samples = len(tg_rows) + len(cor_rows)
    tg_ok_pdr = sum(1 for r in tg_rows if float(r["espnow_pdr_pct"]) == 100.0)
    cor_ok_pdr = sum(1 for r in cor_rows if float(r["espnow_pdr_pct"]) == 100.0)
    rtts = [float(r["espnow_rtt_ms"]) for r in tg_rows if float(r["espnow_rtt_ms"]) > 0]
    print(f"[Stage 2] Telemetry samples: {len(tg_rows)} (Telegram) + {len(cor_rows)} (Corroboration) = {total_samples}")
    print(f"[Stage 2] 100% PDR samples: {tg_ok_pdr + cor_ok_pdr}/{total_samples} | S1 median RTT: {statistics.median(rtts):.2f} ms")


def summarize_stage3():
    f_rows = list(csv.DictReader((DATA_DIR / "stage3_flame_distance_summary.csv").open(encoding="utf-8-sig")))
    print("\n[Stage 3] 5-Channel Flame Sweep (180-260 cm, 5x repetitions/step):")
    for r in f_rows:
        print(f"  {r['jarak_cm']:>3s} cm | active={r['ulangan_aktif']} ({r['d_aktif_total']}) | det={float(r['deteksi_mean_pct']):5.1f} +- {float(r['deteksi_sd_pct']):4.1f}%")

    dht_rows = list(csv.DictReader((DATA_DIR / "stage3_dht22_thermal_cycle.csv").open(encoding="utf-8-sig")))
    temps = [float(r["suhu_c"]) for r in dht_rows]
    rhs = [float(r["rh_pct"]) for r in dht_rows]
    print(f"\n[Stage 3] DHT22 Thermal Cycle (n={len(dht_rows)}): Temp {min(temps):.1f}-{max(temps):.1f} C | RH {min(rhs):.1f}-{max(rhs):.1f}%")

    tg5_rows = list(csv.DictReader((DATA_DIR / "stage3_telegram_5user_broadcast.csv").open(encoding="utf-8-sig")))
    http_ok = sum(1 for r in tg5_rows if int(r["http_code"]) == 200)
    print(f"[Stage 3] 5-User Broadcast: {http_ok}/{len(tg5_rows)} HTTP 200 deliveries")


if __name__ == "__main__":
    summarize_stage2()
    summarize_stage3()
