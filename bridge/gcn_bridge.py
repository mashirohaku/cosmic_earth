"""GCN速報を受信し、同一LAN内のCosmic EarthへUDP送信する。

Python 3.11以降で `pip install gcn-kafka` を実行する。プロジェクト直下の
.envにGCN_CLIENT_IDとGCN_CLIENT_SECRETをKEY=VALUE形式で保存し、
`python bridge/gcn_bridge.py` で起動する。認証情報は送信パケットに含めない。
`--demo` は実際の速報を使わず、DEMOと明示したデータを一度だけ送信する。
設定はconfig/cosmic_earth.toml。GCNは公式gcn-kafkaの継続接続で受信する。
"""
from __future__ import annotations

import argparse
import json
import math
import os
from pathlib import Path
import socket
import tomllib

ROOT = Path(__file__).resolve().parents[1]


def load_env(path: Path) -> None:
    if not path.exists():
        return
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if line and not line.startswith("#") and "=" in line:
            key, value = line.split("=", 1)
            os.environ.setdefault(key.strip(), value.strip().strip('"').strip("'"))


TOPICS = {
    "gcn.notices.icecube.gold_bronze_track_alerts": "ICECUBE NEUTRINO",
    "gcn.notices.icecube.lvk_nu_track_search": "ICECUBE GW FOLLOWUP",
    "gcn.notices.chime.frb": "CHIME RADIO BURST",
    "gcn.notices.dsa110.frb": "DSA-110 RADIO BURST",
    "gcn.notices.einstein_probe.wxt.alert": "EINSTEIN X-RAY",
    "gcn.notices.swift.bat.guano": "SWIFT GAMMA",
    "igwn.gwalert": "LVK GRAVITY WAVE",
    "gcn.notices.maxi.gsc.known": "MAXI KNOWN X-RAY",
    "gcn.notices.maxi.gsc.unknown": "MAXI NEW X-RAY",
    "gcn.notices.superk.sn_alert": "SUPER-K NEUTRINO",
    "gcn.notices.snews2.coincidence": "SNEWS2 NEUTRINO",
}


def normalize(notice: dict, topic: str = "gcn.notices.icecube.gold_bronze_track_alerts", rarity: dict | None = None) -> dict | None:
    if not isinstance(notice, dict) or topic not in TOPICS:
        return None
    if str(notice.get("alert_tense", "current")).lower() != "current":
        return None
    if topic == "igwn.gwalert" and (str(notice.get("superevent_id", "")).startswith("M") or
                                    str(notice.get("role", "observation")).lower() in ("test", "simulation")):
        return None
    names = notice.get("id") or notice.get("event_name") or notice.get("superevent_id") or notice.get("ref_ID")
    if isinstance(names, list):
        names = names[0] if names else None
    if not isinstance(names, (str, int)) or not str(names):
        return None
    try:
        revision = int(notice.get("record_number", 0))
    except (TypeError, ValueError):
        return None
    ra = dec = None
    location = notice.get("most_probable_direction") if topic == "gcn.notices.icecube.lvk_nu_track_search" else notice
    if not isinstance(location, dict):
        location = {}
    if location.get("ra") is not None and location.get("dec") is not None:
        try:
            ra, dec = float(location["ra"]), float(location["dec"])
        except (TypeError, ValueError):
            return None
        if not math.isfinite(ra) or not math.isfinite(dec) or not (0 <= ra < 360 and -90 <= dec <= 90):
            return None
    pipeline = str(notice.get("pipeline", "")).lower()
    grade = "GOLD" if "gold" in pipeline else "BRONZE" if "bronze" in pipeline else "UNKNOWN"
    probability = notice.get("p_astro")
    if not isinstance(probability, (float, int)) or not math.isfinite(probability) or not 0 <= probability <= 1:
        probability = None
    rate_key = None
    if topic == "gcn.notices.icecube.gold_bronze_track_alerts" and grade in ("GOLD", "BRONZE"):
        rate_key = "icecube_" + grade.lower()
    elif topic == "igwn.gwalert":
        rate_key = "gravitational_wave"
    elif topic == "gcn.notices.swift.bat.guano":
        rate_key = "swift_grb"
    stars = rarity_stars(rarity, rate_key)
    return {"id": str(names)[:40], "revision": revision, "ra": ra, "dec": dec,
            "kind": TOPICS[topic], "retracted": str(notice.get("alert_type", "")).lower() == "retraction",
            "grade": grade, "p_astro": probability, "rarity": stars}


def rarity_stars(settings: dict | None, key: str | None) -> int | None:
    """TOMLの年間件数と境界を使い、欠損時は未評価を返す。"""
    if not settings or not key:
        return None
    value = settings.get("annual_rates", {}).get(key)
    limits = settings.get("boundaries", [])
    if (isinstance(value, bool) or not isinstance(value, (float, int)) or not math.isfinite(value)
            or value < 0 or len(limits) != 4 or any(isinstance(v, bool) or not isinstance(v, (float, int))
            or not math.isfinite(v) or v <= 0 for v in limits) or sorted(set(limits)) != limits):
        return None
    return 5 - sum(value >= v for v in limits)


def send(sock: socket.socket, host: str, port: int, payload: dict) -> bool:
    try:
        sock.sendto(json.dumps(payload, separators=(",", ":"), allow_nan=False).encode(), (host, port))
        return True
    except OSError as exc:
        print(f"UDP送信失敗: {exc}。Wi-Fi接続と送信先を確認してください。", flush=True)
        return False


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--demo", action="store_true")
    args = parser.parse_args()
    settings = tomllib.loads((ROOT / "config/cosmic_earth.toml").read_text())
    config = settings["bridge"]
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    if args.demo:
        if not send(sock, config["udp_host"], config["udp_port"],
                    {"id": "DEMO-NOT-REAL", "revision": 0, "ra": 345.82, "dec": 9.01,
                     "kind": "DEMO ALERT", "grade": "DEMO", "p_astro": None, "rarity": 4, "new": True}):
            raise SystemExit(1)
        print("デモデータを送信しました。", flush=True)
        return
    load_env(ROOT / ".env")
    client_id, secret = os.getenv("GCN_CLIENT_ID"), os.getenv("GCN_CLIENT_SECRET")
    if not client_id or not secret:
        raise SystemExit(".envにGCN_CLIENT_IDとGCN_CLIENT_SECRETを設定してください。")
    from gcn_kafka import Consumer
    consumer = Consumer(client_id=client_id, client_secret=secret,
                        config={"auto.offset.reset": "latest"})
    consumer.subscribe([*config["topics"], "gcn.heartbeat"])
    print("GCN速報を待機中（接続状況はエラーログも確認）", flush=True)
    connected = False
    seen = set()
    try:
        while True:
            for message in consumer.consume(timeout=1):
                if message.error():
                    print(f"GCN受信エラー: {message.error()}", flush=True)
                    continue
                if message.topic() == "gcn.heartbeat":
                    if not connected:
                        print("GCN接続確認: heartbeatを受信", flush=True)
                        connected = True
                    continue
                try:
                    event = normalize(json.loads(message.value()), message.topic(), settings.get("rarity"))
                except (ValueError, UnicodeDecodeError, TypeError):
                    continue
                if event:
                    event_key = (message.topic(), event["id"])
                    event["new"] = event_key not in seen and not event["retracted"]
                    seen.add(event_key)
                    if send(sock, config["udp_host"], config["udp_port"], event):
                        print(f"速報を転送: {event['id']} revision {event['revision']}", flush=True)
    finally:
        consumer.close()
        sock.close()


if __name__ == "__main__":
    main()
