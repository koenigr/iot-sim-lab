// README.md
<div align="center">

# iot-sim-lab

**Hardware-free C++20 IoT telemetry pipeline — from simulated sensor nodes to live Grafana dashboards.**

![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-Build-064F8C?logo=cmake&logoColor=white)
![MQTT](https://img.shields.io/badge/MQTT-Mosquitto-3C5280?logo=eclipsemosquitto&logoColor=white)
![InfluxDB](https://img.shields.io/badge/TimeSeries-InfluxDB-22ADF6?logo=influxdb&logoColor=white)
![Grafana](https://img.shields.io/badge/Dashboard-Grafana-F46800?logo=grafana&logoColor=white)

<br />

<img src="docs/img/grafana_template.jpeg" alt="Grafana Dashboard Preview" width="860" />

</div>

---

## Architecture & Data Flow

```mermaid
flowchart LR
    subgraph Sim["Simulated Nodes"]
        N1["sensor-node #1<br/>(value · truth · anomaly)"]
        N2["sensor-node #N<br/>(fleet & LWT status)"]
    end

    API(["Open-Meteo API<br/>(open data, HTTPS)"])
    N3["sensor-node-opendata<br/>(Freiburg temperature)"]
    API -- "poll every 10 min" --> N3
    N3 -- "data & status" --> Broker

    Broker[("Mosquitto<br/>MQTT Broker")]
    Collector["collector (C++20)<br/>validate · stats · batch"]
    Influx[("InfluxDB<br/>Time Series")]
    Grafana["Grafana<br/>Dashboard"]
    Metrics["/metrics & /status<br/>HTTP Endpoints"]

    N1 -- "data & status" --> Broker
    N2 -- "data & status" --> Broker
    Broker -- "subscribe" --> Collector
    Collector -- "batched writes" --> Influx
    Collector -. "Prometheus & HTML" .-> Metrics
    Influx --> Grafana

    style Sim fill:#1e293b,stroke:#475569,color:#f8fafc
    style Broker fill:#3b0764,stroke:#a855f7,color:#faf5ff
    style Collector fill:#064e3b,stroke:#10b981,color:#ecfdf5
    style Influx fill:#0c4a6e,stroke:#0ea5e9,color:#f0f9ff
    style Grafana fill:#7c2d12,stroke:#f97316,color:#fff7ed
    style Metrics fill:#1e1b4b,stroke:#6366f1,color:#eef2ff
```

---

## Highlights

<table>
  <tr>
    <td width="33%" valign="top">
      <strong>Zero-Hardware Simulation</strong><br/><br/>
      Simulates sensor nodes with noisy readings, ground-truth signals, anomaly flags, fixed seeds, and MQTT Last Will status.
    </td>
    <td width="33%" valign="top">
      <strong>Heap-Free Streaming Stats</strong><br/><br/>
      Header-only C++20 filters and detectors (<code>RingBuffer</code>, <code>MovingAverage</code>, <code>Ewma</code>, <code>EwmaFixed</code>, <code>MedianFilter</code>, <code>Welford</code>, <code>ZScoreDetector</code>) with ground-truth tests and benchmarks.
    </td>
    <td width="33%" valign="top">
      <strong>Resilient Pipeline</strong><br/><br/>
      Validates topics and payloads, computes per-series metrics, writes batches with retry to InfluxDB, and exposes <code>/metrics</code> and <code>/status</code>.
    </td>
  </tr>
</table>

---

## Quickstart

> **Prerequisites:** C++20 compiler, CMake, Docker (Compose v2), Eclipse Paho MQTT C++, `nlohmann-json`, and `mosquitto-clients`.

1. **Create `.env` once** (set `INFLUX_PASSWORD`, `INFLUX_TOKEN`, and `GRAFANA_PASSWORD`; InfluxDB reads initial values on first start with an empty volume):
   ```bash
   cp deploy/.env.example deploy/.env
   ```

2. **Start Mosquitto & InfluxDB & Grafana** :
   ```bash
   make broker-up
   ```
   Grafana: Open `http://localhost:3000` using credentials from `deploy/.env` and open the `iot-sim-lab` dashboard.

3. **Run collector** :
   ```bash
   make collector
   ```
4. **Run one or more sensor nodes** (in separate terminals):
    ```bash
    make sensor-node            # simulated node, lab/room1/node01
    make sensor-node2           # second simulated node, lab/room2/node02
    make sensor-node-opendata   # Open-Meteo temperature, lab/freiburg/opendata01 (needs internet)
    ```
---

## Modules & Documentation

| Area | Role | Detailed Docs |
|------|------|---------------|
| `sensor-node/` | Data generator, CLI options, MQTT publish & Last Will status. Simulated data generator and open data source (Open-Meteo), CLI-options, MQTT publish & Last Will status | [docs/sensor-node.md](docs/sensor-node.md) |
| `collector/` | MQTT subscription, validation, streaming stats, InfluxDB batching & HTTP endpoints | [docs/collector.md](docs/collector.md), [docs/metrics-server.md](docs/metrics-server.md) |
| `stats/` | Header-only streaming filters, z-score anomaly detector, ground-truth tests & benchmarks | [docs/streaming-stats.md](docs/streaming-stats.md) |
| `deploy/` | Docker Compose stack (Mosquitto, InfluxDB, Grafana) & `.env.example` | [docs/grafana.md](docs/grafana.md) |
| `docs/` | Topics, payloads, glossary, and component docs | [docs/topics.md](docs/topics.md) |

---

## Development

```bash
make build        # configure and build (build/)
make test         # build and run ctest
make format       # run clang-format via scripts/format.sh
make bench        # Release build in build-rel/ and run stats_bench
make smoke-influx # end-to-end smoke test against Mosquitto & InfluxDB
```

Run `make` to list all targets.
