# sensor-node

Simulated sensor node: generates synthetic readings and publishes them over MQTT.

## Structure

| File | Target | Role |
|------|--------|------|
| `src/generator.{hpp,cpp}` | `generator` (library) | synthetic data with ground truth |
| `src/payload.{hpp,cpp}` | `payload` (library) | v1 JSON payload (`v`, `ts`, `value`, `unit`, `seq`), no MQTT dependency |
| `src/publisher.{hpp,cpp}` | part of `sensor-node` | MQTT connection, topics, `seq`, Last Will (paho-mqtt-cpp) |
| `src/main.cpp` | `sensor-node` (executable) | wires `Generator` to `Publisher`, CLI identity args & `MQTT_URI` |
| `tests/` | tests | generator and payload unit tests |

Dependencies: `sensor-node` -> `payload` -> `generator`. Only `sensor-node` links Eclipse Paho MQTT C++.

## Data flow

    Generator::next() -> Sample -> payload -> Publisher::publish() -> broker

## Generator

`Generator` is configured by `GeneratorConfig` and is deterministic for a fixed `seed`. Each `Sample` contains:

| Field | Meaning |
|-------|---------|
| `timestamp` | `start_ts` + step |
| `value` | noisy reading (published) |
| `truth` | noise-free reference (tests only) |
| `is_anomaly` | spike was injected (tests only) |

Signal: `base` + `drift` * t + `amplitude` * sin(2 pi t / `period`), plus Gaussian noise (`noise_sigma`). With probability `anomaly_rate` a spike of random sign and magnitude in [`spike_min`, `spike_max`] is added.

The ground-truth tests in `stats/tests/` depend on the generator defaults. Do not change them without updating those tests.

`write_csv_header` / `write_csv_row` write samples as CSV (not used by `main`; used by `tests/test_generator.cpp` to inspect generator output).

## Payload

The v1 payload contains `v`, `ts`, `value`, `unit`, `seq` (`{"v":1,"ts":..,"value":..,"unit":"..","seq":..}`). Format and topic rules: [topics.md](topics.md).

`truth` and `is_anomaly` are test-only and are never part of the published payload.

## Publisher

- Connects with client ID `<site>-<area>-<node>`, clean session, automatic reconnect (1 s to 30 s backoff) and initial connect retry every 2 s.
- Registers the Last Will `offline` (retained, QoS 1) on `<site>/<area>/<node>/status`, then publishes `online` (retained) after connecting.
- Publishes readings on `<site>/<area>/<node>/<sensor>/<metric>` with `seq` starting at 0 per process run and incrementing per message.
- The destructor publishes `offline` explicitly and disconnects, because the broker only sends the Last Will on unclean disconnects.

Two nodes running with the same `<site>-<area>-<node>` client ID disconnect each other at the broker.

## CLI and environment

Identity and unit are set via CLI arguments in `main.cpp`:

    --site --area --node --sensor --metric --unit

The broker address is read from `MQTT_URI` (default `tcp://localhost:1883`).

## Build and run

    make broker-up                    # start Mosquitto (and InfluxDB via compose)
    make sensor-node                  # run with default identity (lab/room1/node01)
    make sensor-node2                 # second node (default NODE_ARGS="--node node02 --area room2")
    make broker-sub                   # subscribe to lab/#
    make broker-status                # subscribe to +/+/+/status

Needs `libpaho-mqttpp-dev libpaho-mqtt-dev` (see [setup.md](setup.md)).

## Tests

| Test | What it checks |
|------|----------------|
| `test_generator.cpp` | generator behaviour and CSV helpers |
| `test_payload.cpp` | v1 JSON fields; `truth` and `is_anomaly` not leaked |
| `make smoke` | publisher round-trip: first message on a data topic has `"seq":0` |

Manual checks in `AGENTS.md`: Last Will / `offline` on unclean disconnect (`kill -9`) while watching `make broker-status`.

## Known limitations

- One sensor/metric per node process.
- Publisher connection/LWT behaviour is only checked manually (`kill -9`), not via an automated test.
- Open-data node is not implemented yet.
