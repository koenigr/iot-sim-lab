# sensor-node

Sensor nodes: a simulated node (generator) and an open data node (Open-Meteo). Both publish over MQTT through the same Publisher.

## Structure


| File | Target | Role |
|------|--------|------|
| `src/sample.hpp`, `src/source.hpp` | `sensor_core` (interface) | `Sample`; `Observation` and `ObservationSource` interface |
| `src/generator.{hpp,cpp}` | `generator` (library) | synthetic data with ground truth |
| `src/payload.{hpp,cpp}` | `payload` (library) | v1 JSON payload, no MQTT dependency |
| `src/publisher.{hpp,cpp}` | `publisher` (library) | MQTT connection, topics, `seq`, Last Will (paho-mqtt-cpp) |
| `src/main.cpp` | `sensor-node` (executable) | wires `Generator` to `Publisher`, CLI identity args & `MQTT_URI` |
| `src/open_meteo.{hpp,cpp}` | `opendata_core` (library) | parses the Open-Meteo response, maps it to `Sample`, no network |
| `src/open_meteo_http.{hpp,cpp}` | `opendata_http` (library) | `HttpOpenMeteoSource` (cpp-httplib + OpenSSL, timeouts) |
| `src/main_opendata.cpp` | `sensor-node-opendata` (executable) | polls Open-Meteo, publishes via `Publisher` |
| `tests/` | `tests` | `generator`, `payload`, `open_meteo` and `open_meteo_http` unit tests |


Dependencies: `sensor-node` -> `generator`, `publisher`. `sensor-node-opendata` -> `opendata_http` -> `opendata_core`, `publisher`. `payload`, `generator` and `opendata_core` link `sensor_core`. Only the executables and `publisher` link Eclipse Paho MQTT C++; only `opendata_http` links httplib and OpenSSL.

## Data flow

    Generator::next() -> Sample -> payload -> Publisher::publish() -> broker
    HttpOpenMeteoSource::fetch() -> Observation -> to_sample() -> Sample -> payload -> Publisher::publish() -> broker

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

## Open data node

- Source: Open-Meteo `current=temperature_2m` for Freiburg (47.9990, 7.8421), no API key, HTTPS, connect/read/write timeout 5 s.
- `parse` accepts only unit `°C` and maps it to `C` (the unit the collector validator expects). Invalid JSON, missing section, null/non-numeric value or another unit gives `nullopt`.
- Defaults: `--area freiburg --node opendata01 --sensor temp01`, metric `temperature`, unit `C`.
- External data has no ground truth: `truth = value`, `is_anomaly = false` (never published).
- Timestamp is the publish time (`Publisher` sets it). The observation time is not used: `current.interval` is 900 s, and the collector rejects `|now - ts| > 5 min`.
- Poll interval: default 600 s, `--interval <seconds>` (>= 60). The loop sleeps in 1 s steps; Paho's background thread handles keepalive.
- Errors (HTTP error, timeout, unexpected body, publish exception) are logged and the cycle is skipped; the node stays `online`.
- SIGINT/SIGTERM end the loop; the destructor publishes `offline`.


## CLI and environment

Identity and unit are set via CLI arguments in `main.cpp`:

    --site --area --node --sensor --metric --unit

The broker address is read from `MQTT_URI` (default `tcp://localhost:1883`).

## Build and run

    make broker-up                    # start Mosquitto (and InfluxDB via compose)
    make sensor-node                  # run with default identity (lab/room1/node01)
    make sensor-node2                 # second node (default NODE_ARGS="--node node02 --area room2")
    make sensor-node-opendata         # OPENDATA_ARGS="--interval 60" for testing
    make broker-sub                   # subscribe to lab/#
    make broker-status                # subscribe to +/+/+/status

Needs `libpaho-mqttpp-dev libpaho-mqtt-dev` (see [setup.md](setup.md)).

## Tests

| Test | What it checks |
|------|----------------|
| `test_generator.cpp` | generator behaviour and CSV helpers |
| `test_payload.cpp` | v1 JSON fields; `truth` and `is_anomaly` not leaked |
| `make smoke` | publisher round-trip: first message on a data topic has `"seq":0` |
| `test_open_meteo.cpp` | parsing from fixed JSON strings (valid, extra fields, bad JSON, missing sections, null/string value, wrong unit), `Sample` defaults |
| `test_open_meteo_http.cpp` | `HttpOpenMeteoSource` against a local httplib server on 127.0.0.1: 200, HTTP 500, garbage body, connection refused |


Manual checks in `AGENTS.md`: Last Will / `offline` on unclean disconnect (`kill -9`) while watching `make broker-status`.

## Known limitations

- One sensor/metric per node process.
- Publisher connection/LWT behaviour is only checked manually (`kill -9`), not via an automated test.
- The live Open-Meteo request and the `main_opendata.cpp` loop (interval, signals) are only checked manually; `make smoke` does not cover the open data node.
