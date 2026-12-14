# Metrics Server

`MetricsServer` (`collector/src/metrics_server.{hpp,cpp}`, CMake target `metrics_http`) exposes runtime counters of the collector over HTTP on a dedicated thread via `cpp-httplib` (kept private to `metrics_http`).

## Endpoints

| Route | Content-Type | Purpose |
|---|---|---|
| `GET /metrics` | `text/plain; version=0.0.4` | Machine-readable counters in Prometheus text format |
| `GET /status` | `text/html; charset=utf-8` | Human-readable HTML status view (no JavaScript/auto-refresh) |

Data collection is separated from formatting: a snapshot is collected from `Validator` and `influx::BatchWriter` and passed into separate render functions for `/metrics` and `/status`.

## Exposed Counters

- **Validator:**
  - `received` (sum of all verdicts)
  - `invalid` (sum of all non-`ok` verdicts)
  - per-verdict counts (`ok`, `bad_topic`, `bad_schema`, `out_of_range`, `bad_timestamp`, `duplicate`, `out_of_order`)
- **InfluxDB BatchWriter:**
  - `written`
  - `write_errors` (incremented per failed attempt)
  - `dropped`

## Configuration & Lifetime

- Listens on `0.0.0.0:${METRICS_PORT}` (default `9100`, `0` disables the server).
- In `collector/src/main.cpp`, `MetricsServer` is constructed **after** `influx::BatchWriter` and `Subscriber` so it is destroyed first on shutdown and render callbacks never access destroyed objects.

## Verification & Current Limits

- `/metrics` is verified end-to-end by `scripts/smoke_influx.sh` (`make smoke-influx`).
- Prometheus is not deployed in `deploy/docker-compose.yml`.
- There are no automated unit tests for `MetricsServer` or `/status` yet; `/status` is checked manually in a browser or via `curl`.
