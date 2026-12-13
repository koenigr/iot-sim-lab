# iot-sim-lab

Hardware-free C++/IoT practice project: simulated sensor nodes publish data via MQTT to a collector, which writes the results to InfluxDB and displays them at Grafana Dashboard. It is possible to run several nodes with simulated data and/or open data.

## Requirements

| Tool | Needed for | Install (Debian/Ubuntu) |
|------|------------|-------------------------|
| C++ compiler (C++20 or newer), `make` | build | `sudo apt install build-essential` |
| CMake | build, tests, benchmarks | `sudo apt install cmake` |
| `git` + network access | FetchContent (GoogleTest, Google Benchmark, cpp-httplib) | `sudo apt install git` |
| Docker + Compose v2 | Mosquitto broker and InfluxDB (`make broker-*`) | `sudo apt install docker.io docker-compose-v2` |
| `mosquitto-clients` | `broker-sub`, `broker-pub`, `make smoke` | `sudo apt install mosquitto-clients` |
| `clang-format` | `make format` | `sudo apt install clang-format-18` |
| `pre-commit` | commit hooks | `pip install pre-commit` |
| Eclipse Paho MQTT C++ | `sensor-node`, `collector` (MQTT client) | `sudo apt install libpaho-mqttpp-dev libpaho-mqtt-dev` |
| `clang-tidy-18` | `make tidy`, `make smoke` | `sudo apt install clang-tidy-18` |
| `nlohmann-json3-dev` | `collector` (JSON payload parsing) | `sudo apt install nlohmann-json3-dev` |

GoogleTest, Google Benchmark and cpp-httplib (InfluxDB HTTP client) are fetched by CMake (see `CMakeLists.txt` and `collector/CMakeLists.txt`).

Add your user to the `docker` group to run Docker without `sudo`:

    sudo usermod -aG docker $USER

## Structure

- `sensor-node/`: simulated sensor node and data generator (noisy value, noise-free `truth`, `is_anomaly` flag, fixed seed); publishes to MQTT (v1 payload with `seq`, Last Will status). See [sensor-node.md](docs/sensor-node.md).
- `collector/`: MQTT subscriber to data(`+/+/+/+/+`) and status(`+/+/+/status`) with topic parser, payload validator and automatic reconnect; keeps source and ingest time per reading, computes a moving average, an EWMA and a z-score anomaly flag per series (`site/area/node/sensor/metric`) and writes them to InfluxDB in batches (flush interval, retry). See [collector.md](docs/collector.md)
- `stats/`: header-only streaming statistics with tests and benchmarks
- `deploy/`: docker compose (Mosquitto broker, InfluxDB), `.env.example`
- `docs/`: documentation, glossary
- `AGENTS.md`: conventions and commands for coding agents

## Streaming statistics (`stats/`)

No heap allocation, header-only, namespace `stats`.

| Component | Header | Notes |
|-----------|--------|-------|
| `RingBuffer<T, N>` | `ring_buffer.hpp` | fixed size, overwrites oldest |
| `MovingAverage<T, N>` | `moving_average.hpp` | running sum, O(1) per sample |
| `Ewma<T>` | `ewma.hpp` | exponentially weighted average |
| `EwmaFixed` | `ewma_fixed.hpp` | integer-only, Q16.16 |
| `MedianFilter<T, N>` | `median_filter.hpp` | removes single-sample spikes |
| `Welford` | `welford.hpp` | online mean/variance, numerically stable |
| `ZScoreDetector` | `zscore_detector.hpp` | z-score anomaly detection on Welford statistics |

The detector does not feed anomalous samples into its statistics (avoids masking); see the header comment for the trade-off.

See more details: [streaming-stats.md](docs/streaming-stats.md)

### Tests with known data

`stats/tests/test_ground_truth.cpp` runs filters and the detector on generator data (seed 42):

- filter error against `truth`
- detector precision/recall against `is_anomaly`

### Benchmarks

Google Benchmark, reported as samples/s, including float vs. fixed-point EWMA. Release build only:

    make bench

## Development

    make build     # configure and build
    make test      # build and run tests
    make format    # run clang-format
    make bench     # build (Release) and run micro-benchmarks
    make clean     # remove build directory
    make tidy      # run clang-tidy (needs clang-tidy-18)
    make smoke     # build, test, tidy, format, bench, broker round-trip

Run `make` to list all targets.

Pre-commit hooks (once per clone):

    pip install pre-commit
    pre-commit install

## Start the broker and InfluxDB

One-time setup: create the credentials file (`deploy/.env` is gitignored) and set `INFLUX_PASSWORD` and `INFLUX_TOKEN`:

    cp deploy/.env.example deploy/.env

Then:

    make broker-up
    curl localhost:8086/health       # "status":"pass"

InfluxDB reads user, password, org, bucket and token from `.env` only on its first start with an empty volume. After changing them: `docker compose -f deploy/docker-compose.yml down -v`.

## Test the broker

    make broker-sub                  # subscribe to lab/#
    make broker-pub                  # publish "hello" to test/topic
    make broker-pub TOPIC=sensors/temp MSG=21.

## Run the sensor node

    make broker-up
    make sensor-node                 # runs in endless loop
    make broker-sub                  # subscribe to lab/# (override with SUB_TOPIC=...)

The broker URI can be overridden with `MQTT_URI` (default `tcp://localhost:1883`).

Topics and payload: [topics.md](docs/topics.md)

Check the Last Will: kill the node with `kill -9` or `Ctrl + C`. The retained status topic `<site>/<area>/<node>/status` switches from `online` to `offline` after the keep-alive timeout. Retained, QoS 1, and the client sets `online` after connecting.

## Run several sensor nodes

Each node has its own identity: `<site>/<area>/<node>/<sensor>/<metric>`. It is set with command line arguments (`--site`, `--area`, `--node`, `--sensor`, `--metric`, `--unit`). The defaults are `lab/room1/node01/temp01/temperature`.

    make sensor-node                                  # terminal 1: lab/room1/node01
    make sensor-node2                                 # terminal 2: lab/room2/node02 (NODE_ARGS default)
    make sensor-node2 NODE_ARGS="--node node03 --area room3"

The MQTT client ID is `<site>-<area>-<node>`, so two running nodes must differ in at least one of these. Otherwise the broker disconnects the older one.

Watch the status of all nodes:

    make broker-status               # subscribes to +/+/+/status

## Run the collector

The collector needs the InfluxDB settings (`INFLUX_URL`, `INFLUX_ORG`, `INFLUX_BUCKET`, `INFLUX_TOKEN`) and exits at start if one is missing. `make` loads them from `deploy/.env` (`cp deploy/.env.example deploy/.env` once). Outside of `make`, load the file yourself: `set -a; source deploy/.env; set +a`.

    make broker-up
    make sensor-node                 # terminal 1
    make collector                   # terminal 2, prints each valid reading with ma, ewma and anomaly

The collector subscribes to `+/+/+/+/+` (data topics only). Each message is validated (topic, payload schema, value range, timestamp, `seq`). Invalid messages are logged and dropped, and a counter summary is printed every 60 s and on shutdown. Counters are also served at `http://localhost:9100/metrics` (`METRICS_PORT`, `0` = off).

Each valid reading is fed into a moving average (window 8) and an EWMA (alpha 0.2) of its series. The output shows `ts` (sensor time) and `ingest` (collector time), both Unix epoch ms.

The anomaly flag comes from a z-score detector per series (first 10 samples are warm-up and never flagged). The threshold defaults to 3.0 and can be changed with `ZSCORE_THRESHOLD`, which must be greater than 0:

    ZSCORE_THRESHOLD=2.5 make collector

Check reconnect: with both running, `make broker-stop`, wait a few seconds, then `make broker-up`. The collector prints `connection lost`, then `connected, subscribing`, and messages resume. It also retries with backoff if the broker is down at startup.

Status topics (`+/+/+/status`, QoS 1) are parsed separately. The payload must be `online` or `offline`; anything else is dropped. Each change is logged and written to InfluxDB as `node_status`.

## Check the data in InfluxDB

Open `http://localhost:8086`, log in with user `admin` and the `INFLUX_PASSWORD` from `deploy/.env`, then Data Explorer, bucket `sensors`, measurement `reading`. Tags: `site`, `area`, `node`, `sensor`. Fields: `value`, `avg`, `ewma`, `anomaly`. Measurement `node_status`. Tags: `site`, `area`, `node`, field `online` (1 = online, 0 = offline).

The summary line of the collector shows `influx_written` and `influx_dropped`. Details (batching, retry, line format): [collector.md](docs/collector.md)

## Dashboard

    cd deploy && docker compose up -d grafana

Open `http://localhost:3000` (user `admin`, password `GRAFANA_PASSWORD` from `deploy/.env`), dashboard `iot-sim-lab`. Details: [grafana.md](docs/grafana.md)

The dashboard is provisioned, so the Grafana UI can't save changes. Edit in Grafana, export the JSON (Share > Export > Save to file) and replace `deploy/grafana/dashboards/iot-sim-lab.json`.

## Show metrics

The collector serves its own health counters in Prometheus text format:

    curl localhost:9100/metrics

| Metric | Meaning |
|--------|---------|
| `collector_messages_received_total` | all data messages that arrived |
| `collector_messages_invalid_total` | messages dropped by the validator |
| `collector_influx_written_total` | points written to InfluxDB |
| `collector_influx_write_errors_total` | failed write attempts (including retries) |
| `collector_influx_dropped_total` | points lost (queue full or retries used up) |

All are counters: they only grow. `METRICS_PORT=0` turns the endpoint off.

## Close the broker

    make broker-down     # stop and remove containers
    make broker-stop     # stop, keep containers

## Without make

    cmake -B build
    cmake --build build
    ctest --test-dir build --output-on-failure
    ./scripts/format.sh
    cmake -S . -B build-rel -DCMAKE_BUILD_TYPE=Release
    cmake --build build-rel --target stats_bench
    build-rel/stats/stats_bench
    docker compose -f deploy/docker-compose.yml up -d
    docker compose -f deploy/docker-compose.yml down
    cmake --build build --target collector
    MQTT_URI=tcp://localhost:1883 build/collector/collector
