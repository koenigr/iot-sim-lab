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
- `collector/`: MQTT subscriber (`+/+/+/+/+`) with topic parser, payload validator and automatic reconnect; keeps source and ingest time per reading, computes a moving average, an EWMA and a z-score anomaly flag per series (`site/area/node/sensor/metric`) and writes them to InfluxDB in batches (flush interval, retry). See [collector.md](docs/collector.md)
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

    make broker-sub                  # subscribe to test/topic
    make broker-pub                  # publish "hello" to test/topic
    make broker-pub TOPIC=sensors/temp MSG=21.

## Run the sensor node

    make broker-up
    make sensor-node                 # publishes 20 samples, 1 per second
    make broker-sub               # subscribe to lab/# (override with TOPIC=...)

The broker URI can be overridden with `MQTT_URI` (default `tcp://localhost:1883`).

Topics and payload: [topics.md](docs/topics.md)

Check the Last Will: kill the node with `kill -9`. The retained status topic `lab/<area>/<node>/status` switches from `online` to `offline` after the keep-alive timeout.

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

## Check the data in InfluxDB

Open `http://localhost:8086`, log in with user `admin` and the `INFLUX_PASSWORD` from `deploy/.env`, then Data Explorer, bucket `sensors`, measurement `reading`. Tags: `site`, `area`, `node`, `sensor`. Fields: `value`, `avg`, `ewma`, `anomaly`.

The summary line of the collector shows `influx_written` and `influx_dropped`. Details (batching, retry, line format): [collector.md](docs/collector.md)

## Dashboard

    cd deploy && docker compose up -d grafana

Open `http://localhost:3000` (user `admin`, password `GRAFANA_PASSWORD` from `deploy/.env`), dashboard `iot-sim-lab`. Details: [grafana.md](docs/grafana.md)

## Show metrics
...explanation...

Open `http://localhost:9100/metrics`

To test some failures:
`mosquitto_pub -t asd/asd/asd/asd/asd -m "invalid topic"`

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
