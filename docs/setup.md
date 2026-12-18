# Setup & Local Build Guide

Everything needed to install dependencies, configure the environment, and build or run iot-sim-lab on Debian/Ubuntu—both via make and directly with cmake and docker compose.

---

## Requirements

| Tool | Needed for | Install (Debian/Ubuntu) |
|------|------------|-------------------------|
| C++ compiler (C++20 or newer), make | build | sudo apt install build-essential |
| CMake | build, tests, benchmarks | sudo apt install cmake |
| git + network access | FetchContent (GoogleTest, Google Benchmark, cpp-httplib) | sudo apt install git |
| Docker + Compose v2 | Mosquitto broker and InfluxDB (make broker-*) | sudo apt install docker.io docker-compose-v2 |
| mosquitto-clients | broker-sub, broker-pub, make smoke | sudo apt install mosquitto-clients |
| clang-format | make format | sudo apt install clang-format-18 |
| pre-commit | commit hooks | pip install pre-commit |
| Eclipse Paho MQTT C++ | sensor-node, collector (MQTT client) | sudo apt install libpaho-mqttpp-dev libpaho-mqtt-dev |
| clang-tidy-18 | make tidy, make smoke | sudo apt install clang-tidy-18 |
| nlohmann-json3-dev | collector (JSON payload parsing) | sudo apt install nlohmann-json3-dev |

GoogleTest, Google Benchmark, and cpp-httplib (InfluxDB HTTP client) are fetched automatically by CMake via FetchContent (see CMakeLists.txt and collector/CMakeLists.txt).

---

## Docker & Pre-Commit Setup

Add your user to the docker group so you can run Docker commands without sudo (re-login afterwards for the group change to take effect):

    sudo usermod -aG docker $USER

Install Git pre-commit hooks once per clone:

    pip install pre-commit
    pre-commit install

---

## Environment Configuration

Create your local credentials file from the template (deploy/.env is gitignored):

    cp deploy/.env.example deploy/.env

Set INFLUX_PASSWORD and INFLUX_TOKEN (as well as GRAFANA_PASSWORD if needed) in deploy/.env.

> Note: InfluxDB reads user, password, org, bucket, and token from .env only on its first start with an empty volume. If you change them later, reset the volume with:
>
>     docker compose -f deploy/docker-compose.yml down -v

Outside of make, export the variables from deploy/.env in your shell before running binaries directly:

    set -a
    source deploy/.env
    set +a

---

## Build & Run Without make

If you prefer calling cmake, ctest, and docker compose directly instead of make targets:

### Configure, build, and test

    cmake -B build
    cmake --build build
    ctest --test-dir build --output-on-failure

### Formatting & release benchmarks

    ./scripts/format.sh
    cmake -S . -B build-rel -DCMAKE_BUILD_TYPE=Release
    cmake --build build-rel --target stats_bench
    build-rel/stats/stats_bench

### Broker & InfluxDB stack

    docker compose -f deploy/docker-compose.yml up -d
    docker compose -f deploy/docker-compose.yml down

### Run the collector binary directly

    cmake --build build --target collector
    MQTT_URI=tcp://localhost:1883 build/collector/collector

## Automated Setup

On Debian/Ubuntu, you can use the provided setup script to install the required dependencies and prepare the local environment:

```bash
chmod +x setup.sh
./setup.sh