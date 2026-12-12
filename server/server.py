#!/usr/bin/env python3
"""
NLTP -> MQTT bridge for the Pico W HAN port reader.

Receives the han.json files the firmware sends over NLTP (UDP) and publishes each one to
MQTT as <MQTT_TOPIC_PREFIX>/<node_id>.

Based on the "NLTP -> MQTT First-Mile Edge Ingest Bridge" example by Amandeep Singh Bains
(https://gist.github.com/indian-aman/5a9ba38e85f7699fcd85e61212690040), author of NeckLink and
pynltp (https://github.com/indian-aman/necklink, MIT licence). See README.md for attribution.

Settings (environment variables):
  NLTP_PORT          UDP port to listen on (default 9192; must match NLTP_PEER_PORT in the firmware)
  MQTT_HOST          MQTT broker host (default 127.0.0.1)
  MQTT_PORT          MQTT broker port (default 1883)
  MQTT_USERNAME      MQTT user name (optional)
  MQTT_PASSWORD      MQTT password (optional)
  MQTT_TOPIC_PREFIX  topic prefix (default picowhanport/data)
"""
import json
import os

import paho.mqtt.client as mqtt
from nltp import NLTPServer

NLTP_PORT = int(os.environ.get("NLTP_PORT", "9192"))
MQTT_HOST = os.environ.get("MQTT_HOST", "127.0.0.1")
MQTT_PORT = int(os.environ.get("MQTT_PORT", "1883"))
MQTT_USERNAME = os.environ.get("MQTT_USERNAME")
MQTT_PASSWORD = os.environ.get("MQTT_PASSWORD")
MQTT_TOPIC_PREFIX = os.environ.get("MQTT_TOPIC_PREFIX", "picowhanport/data").rstrip("/")


def topic_for(payload: str) -> str:
    """MQTT topic for one JSON payload from the firmware."""
    record = json.loads(payload)
    node_id = record.get("node_id") if isinstance(record, dict) else None
    return f"{MQTT_TOPIC_PREFIX}/{node_id or 'unknown'}"


def main() -> None:
    mq = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
    if MQTT_USERNAME:
        mq.username_pw_set(MQTT_USERNAME, MQTT_PASSWORD)
    # connect_async + loop_start: keeps retrying and reconnects if the broker goes away.
    mq.connect_async(MQTT_HOST, MQTT_PORT, keepalive=60)
    mq.loop_start()

    with NLTPServer(("0.0.0.0", NLTP_PORT)) as ingest:
        print(f"Listening for NLTP on UDP :{NLTP_PORT} -> MQTT {MQTT_HOST}:{MQTT_PORT}", flush=True)
        while True:
            item = ingest.recv(timeout=5.0)
            if item is None:
                continue
            if not item.sha256_verified:
                print(f"Dropping stream {item.stream_id} from {item.peer_addr}: checksum mismatch",
                      flush=True)
                continue
            for line in item.as_text().splitlines():
                if not line.strip():
                    continue
                try:
                    topic = topic_for(line)
                except json.JSONDecodeError as err:
                    print(f"Dropping invalid JSON from {item.peer_addr}: {err}", flush=True)
                    continue
                mq.publish(topic, line, qos=1)


if __name__ == "__main__":
    main()
