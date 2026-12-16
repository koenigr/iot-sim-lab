# AGENTS.md

Guidance for coding agents working in `iot-sim-lab`.

## Project

Hardware-free C++/IoT practice project that resembles embedded work: a simulated sensor node publishes data over MQTT, a collector processes and stores it, and a dashboard shows the result. Everything runs without hardware (Docker, Mosquitto).

Current scope: **Phase 3, Collector + Storage + Dashboard** ([milestone](https://github.com/koenigr/iot-sim-lab/milestone/2)). The collector subscribes to the sensor-node topics (v1 payload, `seq`, node status via Last Will), the streaming statistics from Phase 2 (`stats/`) are its processing building blocks, results are written to InfluxDB, the collector exposes counters on `/metrics` and status HTML on `/status`, and CI runs an end-to-end smoke test. Phase 2 is finished; its status table below is kept for reference.

Rule for all docs, README and commit messages: **only claim what is provable in the repo** (code, test, benchmark, doc). No buzzwords without evidence.

## Layout

```
common/include/iot/payload.hpp        Payload (ts_ms, value, unit, seq), PAYLOAD_VERSION, to_json, parse_payload (namespace iot; CMake target: payload)
common/src/payload.cpp                v1 serialization and schema check (nlohmann_json), shared by sensor-node and collector
common/tests/                         payload tests (test_payload.cpp)

sensor-node/src/sample.hpp, source.hpp     Sample; Observation + ObservationSource interface (CMake target: sensor_core, interface)
sensor-node/src/generator.{hpp,cpp}        synthetic sensor data with ground truth (CMake target: generator)
sensor-node/src/publisher.{hpp,cpp}        MQTT publisher (paho-mqtt-cpp): topic scheme, iot::Payload, seq, Last Will (CMake target: publisher)
sensor-node/src/main.cpp                   wires Generator -> Publisher, identity via CLI args (--site --area --node --sensor --metric --unit), broker URI via MQTT_URI (CMake target: sensor-node)
sensor-node/src/open_meteo.{hpp,cpp}       parse(Open-Meteo JSON) -> Observation, to_sample; no network (CMake target: opendata_core)
sensor-node/src/open_meteo_http.{hpp,cpp}  HttpOpenMeteoSource: cpp-httplib + OpenSSL, timeouts (CMake target: opendata_http)
sensor-node/src/main_opendata.cpp          wires HttpOpenMeteoSource -> Publisher (CMake target: sensor-node-opendata), CLI --site --area --node --sensor --interval
sensor-node/tests/                         smoke, generator, open_meteo and open_meteo_http tests

stats/include/stats/                  header-only library (ring_buffer, moving_average, ewma,
                                      ewma_fixed, median_filter, welford, zscore_detector)
stats/tests/                          GoogleTest, files named test_*.cpp
stats/bench/stats_bench.cpp           Google Benchmark

collector/src/topic.{hpp,cpp}         parse_topic (data, 5 levels) and parse_status_topic (status, 4 levels): topic string to Topic / NodeId, no MQTT dependency

collector/src/validator.{hpp,cpp}     Validator: parses via iot::parse_payload; metric/unit, value range, timestamp, seq checks, verdict counters (namespace collector; same CMake target: topic)

collector/src/series_stats.{hpp,cpp}  SeriesStats: per-series MovingAverage, Ewma and ZScoreDetector, SeriesResult with ts_ms, ingest_ms and anomaly flag (namespace collector; same CMake target: topic)

collector/src/influx/line_protocol.{hpp,cpp}  influx::Point, influx::StatusPoint, escape_tag, to_line (Point -> `reading`, StatusPoint -> `node_status`), no network dependency (CMake target: influx_core)

collector/src/influx/batch_writer.{hpp,cpp}   influx::BatchWriter (own thread, bounded queue, flush interval, retry) and the influx::Sender interface (CMake target: influx_core)

collector/src/influx/http_sender.{hpp,cpp}    influx::HttpSender (cpp-httplib behind a pimpl) and InfluxConfig::from_env (CMake target: influx_http)

collector/src/metrics_output.hpp      metric snapshot collection + Prometheus text & HTML status renderers

collector/src/metrics_server.{hpp,cpp}  MetricsServer: GET /metrics (Prometheus text) and GET /status (HTML) via httplib on its own thread (CMake target: metrics_http)

collector/src/subscriber.{hpp,cpp}    MQTT subscriber: data and status subscription, reconnect, re-subscribe, validate, call handlers (CMake target: collector)

collector/src/main.cpp                valid readings -> SeriesStats -> BatchWriter; status changes -> BatchWriter; summary every 60 s, config via env (MQTT_URI, ZSCORE_THRESHOLD, INFLUX_*). `collector` also links `metrics_http` (`MetricsServer`), which links `Threads::Threads` and, privately, `httplib::httplib`.

collector/tests/                      topic parser, validator, series stats, line protocol and batch writer tests (GoogleTest)

deploy/                               docker-compose.yml (mosquitto, influxdb, grafana), mosquitto/mosquitto.conf, grafana/ (provisioning/datasources, provisioning/dashboards, dashboards/iot-sim-lab.json), .env.example (copy to .env, gitignored)

docs/                                 glossary.md, streaming-stats.md (Phase 2 notes), topics.md (topic scheme, payload), sensor-node.md (component overview), collector.md (collector overview, InfluxDB output), metrics-server.md, grafana.md, setup.md.

scripts/format.sh                     clang-format wrapper
scripts/smoke_influx.sh               end-to-end smoke test (compose up, publish, query InfluxDB, check counters).
```

### Dependencies:
`payload` links `nlohmann_json` privately. It depends on neither `sensor-node/` nor `collector/`. `payload_tests` links `payload` + `gtest_main`.

`stats_tests` links `stats` (INTERFACE) + `generator` + `gtest_main`.
GoogleTest, Google Benchmark and cpp-httplib (v0.18.3) come via FetchContent. `httplib` is fetched in the root `CMakeLists.txt` with `HTTPLIB_REQUIRE_OPENSSL` (`libssl-dev`; also installed in CI).

`sensor-node` links `generator` + `publisher`. `publisher` links `sensor_core`, Eclipse Paho MQTT C++ (`libpaho-mqttpp-dev libpaho-mqtt-dev`; also installed in CI) and, privately, `payload`.
`sensor-node-opendata` links `publisher` + `opendata_http`. `opendata_core` links `sensor_core` + `nlohmann_json`. `opendata_http` links `opendata_core` and, privately, `httplib::httplib`.

`collector` links `topic` + `influx_core` + `influx_http` + Eclipse Paho MQTT C++. `topic` (parser + validator + series stats) links `payload`, `nlohmann_json` (`nlohmann-json3-dev`; also installed in CI) and `stats`. `influx_core` links `Threads::Threads` only. `influx_http` links `influx_core` and, privately, `httplib::httplib`, so httplib stays out of every other target.

`collector_tests` links `topic` + `influx_core` + `gtest_main`.

`collector` also links `metrics_http` (`MetricsServer`), which links `Threads::Threads` and, privately, `httplib::httplib`.

## Commands

```
make                       # list targets (make help)
make build                 # configure + build (build/)
make test                  # build + ctest --output-on-failure (alias: make tests)
make format                # clang-format via scripts/format.sh
make tidy                  # run clang-tidy
make clean                 # rm -rf build/
make bench                 # Release build in build-rel/, runs stats_bench
make smoke                 # build, test, tidy, format, bench & broker round-trip
make broker-up             # start Mosquitto (docker compose, deploy/)
make broker-down           # stop and remove broker containers
make broker-sub            # mosquitto_sub, SUB_TOPIC=lab/# (-v)
make broker-status         # mosquitto_sub on STATUS_TOPIC=+/+/+/status
make broker-pub            # mosquitto_pub, TOPIC=test/topic MSG=...
make sensor-node           # run the publisher with default identity (lab/room1/node01)
make sensor-node2          # second node, NODE_ARGS="--node node02 --area room2"
make sensor-node-opendata  # Open-Meteo node (lab/freiburg/opendata01), OPENDATA_ARGS="--interval 60"
make collector             # build and run the subscriber against localhost:1883
make smoke-influx          # compose up, publish a test message, read it back from InfluxDB, check /metrics counters
pre-commit run --all-files
```

InfluxDB: `cd deploy && cp .env.example .env` (set `INFLUX_PASSWORD`, `INFLUX_TOKEN`), then `docker compose up -d mosquitto influxdb`. The collector exits at start if `INFLUX_URL`, `INFLUX_ORG`, `INFLUX_BUCKET` or `INFLUX_TOKEN` is missing, `make` loads `deploy/.env` (`-include` plus `export` in the Makefile), so `make collector` needs no manual exports. Outside of make use `set -a; source deploy/.env; set +a`. `.env` needs `INFLUX_URL`, `INFLUX_ORG`, `INFLUX_BUCKET`, `INFLUX_TOKEN`, `INFLUX_PASSWORD`, `GRAFANA_PASSWORD`; no spaces around `=`, no quotes (Make and Compose both read it). Credentials in `.env` are only read on the first start with an empty volume; after changing them run `docker compose down -v`.

Direct filter run: `build/stats/stats_tests --gtest_filter='GroundTruth.*'`

Benchmarks only count in Release (`-DCMAKE_BUILD_TYPE=Release`, dir `build-rel/`). Never report Debug numbers.

## Tooling

- **CI:** `.github/workflows/ci.yml` (build + tests). Keep it green. The runner needs `git` and network access for FetchContent.
- **clang-tidy** (`.clang-tidy`): `bugprone-*`, `clang-analyzer-*`, `cppcoreguidelines-*`, `modernize-*`, `performance-*`, `readability-*`; disabled: trailing return types, magic numbers, pointer arithmetic. `HeaderFilterRegex` covers `sensor-node/` and `collector/` only, so `stats/` and `common/` headers are not tidy-checked yet. Minimum variable name length: 2.
- **pre-commit:** `trailing-whitespace`, `end-of-file-fixer`, `check-yaml`, `check-added-large-files`, `mixed-line-ending`, `clang-format` (mirrors-clang-format v18.1.8). Install once per clone: `pre-commit install`.
- Hooks that modify files fail the first commit: `git add -A` and commit again.
- **Influx smoke test:** CI step runs `scripts/smoke_influx.sh` (needs `mosquitto-clients`). It binds ports 1883, 8086 and 9100, so no other step may keep the stack running.

## Code rules

- C++20. Header-only templates in `stats/include/stats/`, namespace `stats`.
- No heap allocation in `stats` (fixed-size `std::array`, template parameter `N`). Keep it usable on an MCU.
- Avoid exceptions and floating point in code meant for MCUs (`EwmaFixed` is integer-only). Note: `Ewma` currently throws on an invalid alpha.
- Every new component gets a test in `stats/tests/test_<name>.cpp` (stats), `collector/tests/test_<name>.cpp` (collector) or `common/tests/test_<name>.cpp` (common), registered in the matching `CMakeLists.txt`.
- `clang-format` and `clang-tidy` must pass. Tests have their own `stats/tests/.clang-tidy`.
- Do not use `float`/`double` in the fixed-point path except in `to_fixed`/`to_double` helpers (tests and setup only).
- Document non-obvious design decisions in a header comment (see `zscore_detector.hpp`).
- The MCU/no-exceptions rules apply to `stats/` only. `common/`, `sensor-node/` (publisher) and `collector/` may use exceptions and the heap.
- Payload contains `v`, `ts`, `value`, `unit`, `seq`. `truth` and `is_anomaly` are test-only and are never published.
- Indentation in C++ is tabs. YAML uses spaces.
- Never commit `deploy/.env` and never log `INFLUX_TOKEN`.
- Classes with a virtual or non-default destructor declare all four copy/move operations (`= delete`), trivial getters are `[[nodiscard]]`, data members are private, every `if`/`else` has braces, no C arrays, no `snprintf` (clang-tidy findings hit in `influx/`).

## Design decisions (keep consistent)

- **Welford:** online mean/variance, stable on large offsets (test data `1e9+4, 1e9+7, 1e9+13, 1e9+16`, variance 30).
- **MovingAverage:** running sum, O(1) per update; while the window is not full it averages over the samples received so far.
- **Ewma:** `y = a*x + (1-a)*y_prev`, first sample initializes `y`.
- **MedianFilter:** odd window, no heap; returns `std::optional` until the window is full.
- **EwmaFixed:** Q16.16, alpha in Q16 (0.25 = 16384), `int64_t` intermediates, round half up, alpha clamped to `[0, 1]`.
- **ZScoreDetector:** uses population stddev. Anomalous samples are **not** fed into the statistics (avoids masking), except during warm-up (`min_samples`). Trade-off: no adaptation after a permanent level shift; `feed_anomalies = true` or `reset()` as remedy.
- **Topics:** data `site/area/node/sensor/metric`, status `site/area/node/status` (retained). Details in `docs/topics.md`.
- **Payload v1:** `{"v":1,"ts":..,"value":..,"unit":"..","seq":..}`, value with two decimals. Defined once in `common/` (`iot::Payload`, `to_json`, `parse_payload`). `parse_payload` checks the schema only and returns `std::nullopt` without throwing; range, timestamp and `seq` rules belong to the collector. `seq` starts at 0 per process run and increments per published sample; the collector can detect gaps.
- **Last Will:** `offline` (retained, QoS 1) on the status topic; `online` is published after connect; the destructor publishes `offline` explicitly, because the LWT only fires on unclean disconnects.
- **Open data node:** source Open-Meteo `current=temperature_2m`, Freiburg. `parse` maps `°C` to `C` and rejects other units. External samples have `truth = value`, `is_anomaly = false`. `Publisher` keeps overwriting the timestamp with now, because `current.interval` is 900 s and the validator tolerance is 5 min. Failures are logged and skip the cycle; the node stays `online`. Default interval 600 s, minimum 60 s. Source and mapping are testable without network (`ObservationSource` interface, `opendata_core` vs `opendata_http`).
- **Collector topics:**
  - Data: subscribes to `+/+/+/+/+`, QoS 0 (as in `docs/topics.md`).
  - Status: subscribes to `+/+/+/status`, QoS 1. Retained messages arrive right after every (re)connect.
  - Message dispatch: `parse_status_topic` first, then the data path.
- **parse_topic:** exactly 5 non-empty levels, characters `[a-z0-9_-]` only. Anything else returns `std::nullopt`. The subscriber logs and drops messages with an invalid topic.
- **Reconnect:** clean session, Paho `automatic_reconnect` (1 s to 30 s backoff). `connected()` re-subscribes after every (re)connect. `start()` retries the first connect every 2 s, because Paho only auto-reconnects after a first successful connect.
- **Handler:** `Subscriber` validates every message and calls a `MessageHandler` (`std::function<void(const Topic&, const collector::Reading&)>`) only for valid readings, so later stages (stats, storage) plug in without changing the subscriber.
- **Validator:** checks in this order: JSON schema (`iot::parse_payload`: `v` = 1, field types), known metric and unit, value range per metric, `ts` within ±5 min of collector time (fixed), `seq`. Verdicts: `ok`, `bad_topic`, `bad_schema`, `out_of_range`, `bad_timestamp`, `duplicate`, `out_of_order`. Rejected messages never update stream state. `seq` gaps are accepted; a drop to `seq <= 3` counts as a node restart (accepted, counted); any other drop is `out_of_order`. Counters are atomic, `summary()` is printed every 60 s and on shutdown. `message_arrived` catches all exceptions: bad input must never crash the collector.
- **Timestamps:** `Reading` keeps source time `ts_ms` (from the payload) and ingest time `ingest_ms` (collector clock, read once per message and passed into `Validator::check`). Both are Unix epoch ms from `system_clock`, never `steady_clock`.
- **Series stats:** key `site/area/node/sensor/metric` via `series_key(Topic)`, shared with the Validator. Per series one `MovingAverage<double, 8>`, one `Ewma<double>` (alpha 0.2) and one `ZScoreDetector`, created on the first valid reading. `SeriesStats::update` returns a `SeriesResult` (key, `ts_ms`, `ingest_ms`, value, `ma`, `ewma`, `z`, `anomaly`) and stores nothing; one mutex guards the map because the handler runs on the Paho thread. The z-score threshold defaults to 3.0, is set via env `ZSCORE_THRESHOLD` and must be finite and > 0 (`SeriesStats` throws `std::invalid_argument` otherwise). `ma` and `ewma` receive every value, including anomalies. `feed_anomalies` stays false, so the detector does not adapt after a permanent level shift.
- **InfluxDB schema:** InfluxDB 2.x HTTP API (`POST /api/v2/write?org=..&bucket=..&precision=ns`, header `Authorization: Token ..`). Measurement `reading`; tags `site`, `area`, `node`, `sensor`; fields `value`, `avg` (= `SeriesResult::ma`), `ewma`, `anomaly` (integer `0i`/`1i`); timestamp = source `ts_ms` * 1e6. `z` and `ingest_ms` are not written. Tag values are escaped (`,` `=` space). Points with NaN/inf are skipped (`to_line` returns `std::nullopt`), because line protocol cannot represent them. `node_status:` tags `site`, `area`, `node`; field `online` (integer `1i / 0i`); no timestamp (server time);
- **BatchWriter:** `enqueue` only appends to a queue (max 10000 lines, oldest dropped when full); a worker thread sends batches of up to 500 lines, or whatever is queued after 1 s (`WriterConfig`). Retry with exponential backoff (200 ms up to 10 s, 5 attempts) on status 0 (network error), 429 and 5xx; other 4xx are not retried. After the last attempt or on a 4xx the batch is dropped and counted (`written()`, `dropped()` and write_errors() (one per failed attempt), shown in the summary line as `influx_written`/`influx_dropped`). The destructor drains the queue and joins the thread. `Sender` is an interface so tests run with a fake sender and no network.
- **Influx config and lifetime:** `InfluxConfig::from_env` reads `INFLUX_URL`, `INFLUX_ORG`, `INFLUX_BUCKET`, `INFLUX_TOKEN` and throws if one is missing, so it is called inside `main()`, not at namespace scope. In `main()` the `BatchWriter` is declared before the `Subscriber`, so it is destroyed after it and no handler call can reach a destroyed writer.
- **Metrics:** counters come from the Validator (received = sum of all verdicts, invalid = sum of non-Ok verdicts) and the BatchWriter (written, write errors, dropped). `MetricsServer` listens on 0.0.0.0:`METRICS_PORT` (default 9100, 0 = off), serves `GET /metrics` (`text/plain; version=0.0.4`) and `GET /status` (`text/html; charset=utf-8`), and keeps data collection separate from rendering so `/metrics` stays scraper-compatible. It is declared after the Subscriber and BatchWriter in `main()`, so it is destroyed first and the render callbacks never touch a destroyed object.
- **Grafana:** datasource and dashboard are provisioned from `deploy/grafana/` (`allowUiUpdates` off, edit the JSON file). Panel `Node Status` (state timeline) reads `node_status` (written from status topic).
- **Parse Status Topic:** exactly 4 non-empty levels, last level `status`, other levels `[a-z0-9_-]`. Anything else returns to the `StatusHandler`.
- **Status Payload:** `online` or `offline`. Anything else is logged and dropped. Valid changes are logged and passed to the `StatusHandler`
- **ClientID:** `<site>-<area>-<node>` Two nodes with the same ID kick each other off, which looked like online/offline flapping.

## Testing conventions

- Unit tests per component, ground-truth tests in `test_ground_truth.cpp`.
- `common/tests/test_payload.cpp` compares `to_json` against a literal v1 string, so format changes are noticed.
- Ground-truth tests use the generator with a fixed seed (42) against `truth` and `is_anomaly`.
  - Filter test: `drift = 0`, `anomaly_rate = 0` (mean-type filters are not meant to handle spikes; a trend makes MA lag).
  - Detector test: `drift = 0` (global stddev would grow with the trend and hide spikes), warm-up samples skipped in the metrics.
  - Metrics: precision = TP / (TP + FP), recall = TP / (TP + FN). Pinned result for seed 42: TP=21, FP=0, FN=0.
- `std::normal_distribution` is not bit-exact across standard libraries, so pinned counts may differ on other toolchains; if CI differs from local, loosen to bounds instead of exact counts.
- `test_batch_writer.cpp` uses a scripted `FakeSender` and short intervals (ms); wait with a polling helper and timeout, never a fixed sleep.
- `test_open_meteo.cpp` uses fixed JSON strings. `test_open_meteo_http.cpp` starts a local httplib server on a random port; no internet in tests.
- `scripts/smoke_influx.sh` uses throwaway credentials, publishes with rising `seq` until the point appears (QoS 0 loses messages sent before the subscription), polls the counters instead of reading them once, and tears everything down with `down -v` on exit.

## Phase 2 status (done, reference)

| # | Task | Status |
|---|------|--------|
| 1 | RingBuffer | done |
| 2 | RingBuffer tests | done |
| 3 | MovingAverage | done |
| 4 | Ewma | done |
| 5 | MedianFilter | done |
| 6 | Welford (+ stability test) | done |
| 7 | ZScoreDetector | done |
| 8 | EwmaFixed (+ error vs. float) | done |
| 9 | Generator ground truth | done |
| 10 | Ground-truth tests | done (pin exact counts, close) |
| 11 | Micro-benchmarks | in progress: run in Release, record results |
| 12 | `docs/streaming-stats.md` | done |

## Phase 3 status (issues)

| # | Task | Status |
|---|------|--------|
| 16 | Publisher: new topics, v1 payload, seq, LWT | done: code, payload unit test (`common/tests/test_payload.cpp`) and `make smoke` round-trip |
| 17 | Collector: MQTT subscriber and topic parser | done: `topic` + `Subscriber` code, tests (`test_topic.cpp`); reconnect check manual |
| 18 | Validator | done: `Validator` code and tests (`test_validator.cpp`) |
| 19 | Collector: timestamps and per-series statistics | done: `ingest_ms` in `Reading`, `SeriesStats` code and tests (`test_series_stats.cpp`) |
| 20 | Collector: anomaly flag | done: `ZScoreDetector` per series, configurable threshold, tests in `test_series_stats.cpp` |
| 21 | InfluxDB in Compose and writer | done: `influxdb` service, `influx/` writer, tests (`test_line_protocol.cpp`, `test_batch_writer.cpp`), `docs/collector.md`; data checked manually in the InfluxDB UI |
| 22 | Grafana provisioning and dashboard | done: `deploy/grafana/`, dashboard with raw/filter/anomaly/node-status/message-rate panels, `docs/grafana.md` |
| 23 | Collector self-metrics and smoke test in CI | done: `/metrics` counters, `scripts/smoke_influx.sh`, CI step |

### Open housekeeping:
- `parse_payload` has no direct unit tests yet; it is only covered through `test_validator.cpp`.
- Publisher connection/LWT behaviour is only covered by the manual `kill -9` check; no automated test for the `offline` message yet.
- Subscriber reconnect is only covered by a manual check (`make broker-stop`, then `make broker-up`); no automated test.
- Influx writing is covered end to end by `make smoke-influx`; unit tests use a fake sender.
- `metric` is not an InfluxDB tag (schema from issue #21), so two metrics of the same sensor with the same timestamp would overwrite each other. Not an issue while the publisher sends one metric per sensor.
- No Dockerfile and no Compose service for the collector yet; it runs from `build/collector/collector`.
- Dashboard JSON is only checked manually in the Grafana UI.
- `MetricsServer` has no unit test; it is only covered by `make smoke-influx`.
- `/status` HTML endpoint has no automated test yet; check manually in browser or via `curl` alongside `make smoke-influx`.
- Several nodes work manually (`make sensor-node2`, `make sensor-node-opendata`). The live Open-Meteo fetch and the `main_opendata.cpp` loop have no automated test; `make smoke` does not cover the open data node.
- Try alarm settings in Grafana (e.g. temperature too hot).
- Status handling in `Subscriber` (`handle_status`) has no automated test, and `make smoke-influx` has no status step.
- Prometheus is not set up. `/metrics` is only checked by `make smoke-influx`.

## Definition of done (per issue)

1. Code in the path named by the issue, test registered in CMake.
2. `make smoke` passes, CI-Actions pass.
3. Design decision documented (header comment or in `docs/`).
4. Commit message ends with `Closes #N`.

## Do not

- Commit `build/`, `build-rel/` or `deploy/.env`.
- Add dependencies without need (keep `stats` header-only and dependency-free).
- Change `generator` defaults without updating the ground-truth tests; they depend on them.
- Weaken a test to make it pass without stating why.
