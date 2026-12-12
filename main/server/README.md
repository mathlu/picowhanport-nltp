# NLTP → MQTT bridge

Receives the `han.json` files the Pico W firmware sends over NLTP (UDP) and publishes each one to an
MQTT broker as `picowhanport/data/<node_id>`. A message without `node_id` goes to
`picowhanport/data/unknown`. Messages that fail NLTP's SHA-256 check, or aren't valid JSON, are
dropped and logged.

## Settings

Everything is set with environment variables:

| Variable | Default | Meaning |
|---|---|---|
| `NLTP_PORT` | `9192` | UDP port to listen on; must match `NLTP_PEER_PORT` in the firmware |
| `MQTT_HOST` | `127.0.0.1` | MQTT broker host |
| `MQTT_PORT` | `1883` | MQTT broker port |
| `MQTT_USERNAME` | not set | MQTT user name, if the broker needs a login |
| `MQTT_PASSWORD` | not set | MQTT password |
| `MQTT_TOPIC_PREFIX` | `picowhanport/data` | Topic prefix; the node ID is appended |

The bridge keeps retrying if the broker is unreachable, and reconnects if it goes away.

## Run in a container

Build from the project root with Podman or Docker:

```sh
podman build -t picowhanport-server -f server/Containerfile server/
podman run -d --name picowhanport-server --restart unless-stopped \
    -p 9192:9192/udp \
    -e MQTT_HOST=192.168.1.10 -e MQTT_USERNAME=user -e MQTT_PASSWORD=secret \
    picowhanport-server
```

Replace `podman` with `docker` for Docker. Set `NLTP_PEER_IP` in the firmware to the address of the
machine running the container.

The firmware only accepts NLTP acknowledgements that come from `NLTP_PEER_IP` and `NLTP_PEER_PORT`.
With the port mapping above, they do. If transfers never complete (the Pico's log shows
`NLTP transfer not completed ... cancelling`), run the container with `--network host` instead of
`-p 9192:9192/udp`.

## Run without a container

Needs Python 3.9 or later:

```sh
python3 -m venv .venv
.venv/bin/pip install -r server/requirements.txt
MQTT_HOST=192.168.1.10 .venv/bin/python server/server.py
```

## Attribution

`server.py` is based on the "NLTP → MQTT First-Mile Edge Ingest Bridge" example by
**Amandeep Singh Bains** ([indian-aman](https://github.com/indian-aman)), published as a gist:
<https://gist.github.com/indian-aman/5a9ba38e85f7699fcd85e61212690040>.

The gist itself states no licence. It is a usage example for the author's
[NeckLink](https://github.com/indian-aman/necklink) project and its `pynltp` package, which are
MIT-licensed. The NLTP C library in [../nltp/](../nltp/), used by the firmware, is by the same
author under the MIT licence.

Changes from the gist: no encryption key (the firmware sends unencrypted NLTP), configurable port,
MQTT login and topic prefix, the topic taken from the firmware's `node_id`, automatic broker
reconnects, dropping invalid JSON instead of crashing, and no reflex-message handling (the firmware
doesn't send any).
