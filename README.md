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

    Broker[("Mosquitto<br/>MQTT Broker")]
    Collector["collector (C++20)<br/>validate · stats · batch"]
    Influx[("InfluxDB<br/>Time Series")]
    Grafana["Grafana<br/>Dashboard"]
    Metrics["/metrics<br/>Counters"]

    N1 -- "data & status" --> Broker
    N2 -- "data & status" --> Broker
    Broker -- "subscribe" --> Collector
    Collector -- "batched writes" --> Influx
    Collector -. "Prometheus format" .-> Metrics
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
      <strong>🎛️ Zero-Hardware Simulation</strong><br/><br/>
      Simulates multi-node sensor fleets with noisy readings, ground-truth signals, anomaly flags, fixed seeds, and MQTT Last Will status.
    </td>
    <td width="33%" valign="top">
      <strong>📐 Heap-Free Streaming Stats</strong><br/><br/>
      Header-only C++20 filters and detectors (<code>RingBuffer</code>, <code>MovingAverage</code>, <code>Ewma</code>, <code>EwmaFixed</code>, <code>MedianFilter</code>, <code>Welford</code>, <code>ZScoreDetector</code>) with ground-truth tests and benchmarks.
    </td>
    <td width="33%" valign="top">
      <strong>🛡️ Resilient Pipeline</strong><br/><br/>
      Validates topics and payloads, computes per-series metrics, writes batches with retry to InfluxDB, and exposes <code>/metrics</code>.
    </td>
  </tr>
</table>

---

## Quickstart

> **Prerequisites:** C++20 compiler, CMake, Docker (Compose v2), Paho MQTT C++, `nlohmann-json`, and `mosquitto-clients`. Full setup & non-`make` commands: [docs/setup.md](docs/setup.md).

1. **Create `.env` once** (edit credentials as needed; InfluxDB reads initial values on first start with an empty volume):
   ```bash
   cp deploy/.env.example deploy/.env
   ```

2. **Start Mosquitto & InfluxDB:**
   ```bash
   make broker-up
   ```

3. **Run sensor node & collector** (in separate terminals):
   ```bash
   make sensor-node
   make collector
   ```

4. **Start Grafana:**
   ```bash
   cd deploy && docker compose up -d grafana
   ```
   Open `http://localhost:3000` using credentials from `deploy/.env` and open the `iot-sim-lab` dashboard.

---

## Modules & Documentation

| Area | Role | Detailed Docs |
|------|------|---------------|
| `sensor-node/` | Data generator, CLI options, MQTT publish & Last Will status | [docs/sensor-node.md](docs/sensor-node.md) |
| `collector/` | MQTT subscription, validation, streaming stats, InfluxDB batching & `/metrics` | [docs/collector.md](docs/collector.md) |
| `stats/` | Header-only streaming filters, z-score anomaly detector, ground-truth tests & benchmarks | [docs/streaming-stats.md](docs/streaming-stats.md) |
| `deploy/` | Docker Compose stack (Mosquitto, InfluxDB, Grafana) & `.env.example` | [docs/grafana.md](docs/grafana.md) |
| `docs/` | Topics, payloads, setup, and project docs | [docs/topics.md](docs/topics.md) |

---

## Development

```bash
make build     # configure and build
make test      # build and run tests
make format    # run clang-format
make tidy      # run clang-tidy
make bench     # build (Release) and run micro-benchmarks
make smoke     # build, test, tidy, format, bench & broker round-trip
```

Run `make` to list all targets, or see [docs/setup.md](docs/setup.md) for `cmake` / `docker compose` commands without `make`.
