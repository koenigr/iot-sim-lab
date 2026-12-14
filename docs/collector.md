# Collector

Subscribes to data and status topics in `Subscriber::message_arrived`, validates payloads, computes per-series streaming statistics, writes batches to InfluxDB, and serves HTTP endpoints (`/metrics` and `/status`). Nothing in the message handling path throws.

## Topics and dispatch

- **Data topics:** `<site>/<area>/<node>/<sensor>/<metric>` (`+/+/+/+/+`, QoS 0) — 5 non-empty levels, characters `[a-z0-9_-]` only.
- **Status topics:** `<site>/<area>/<node>/status` (`+/+/+/status`, QoS 1) — 4 non-empty levels, last level `status`, other levels `[a-z0-9_-]`. Retained messages arrive right after every (re)connect.

`Subscriber` checks status topics first, then data topics. Invalid topics are logged and dropped (`bad_topic`).

## Payload (v1)

    {"v":1,"ts":<epoch ms>,"value":21.50,"unit":"C","seq":0}

## Verdicts

| Verdict | Cause |
|---------|-------|
| `ok` | accepted |
| `bad_topic` | topic is not a valid 5-level data topic |
| `bad_schema` | not JSON, missing or wrongly typed field, `v` != 1, unknown metric, wrong unit |
| `out_of_range` | value outside the range of the metric (`temperature`: -40..125 C) or not finite |
| `bad_timestamp` | `ts` more than 5 min from collector time (fixed) |
| `duplicate` | same `seq` as the last accepted message of this stream |
| `out_of_order` | `seq` lower than the last one (and above 3) |

A stream is `site/area/node/sensor/metric`. Rejected messages do not update stream or statistics state.

## Sequence rules

- `seq` gaps are accepted.
- A drop to `seq <= 3` counts as a node restart (counted as `restarts`) and is accepted.
- Any other drop is `out_of_order`.

## Streaming statistics and anomaly detection

Each valid reading keeps both source time (`ts_ms` from payload) and ingest time (`ingest_ms` from collector `system_clock`) and updates per-series state (`site/area/node/sensor/metric`):

- `MovingAverage<double, 8>` (window 8, running sum)
- `Ewma<double>` (`alpha = 0.2`)
- `ZScoreDetector` (first 10 samples are warm-up and never flagged; `ZSCORE_THRESHOLD` defaults to `3.0` and must be finite and `> 0`; anomalous samples are not fed back into the detector to avoid masking)

## Delivery and reconnect

- Data is subscribed with QoS 0 (`SubscriberConfig::qos`), so messages are delivered at most once, and messages sent while disconnected are lost (clean session).
- `start()` retries the initial connection every 2 s; once connected, Paho `automatic_reconnect` backs off from 1 s to 30 s and re-subscribes on reconnect.
- Note on client IDs: `<site>-<area>-<node>` must be unique per active node, or nodes with matching IDs kick each other off and trigger status changes.

## InfluxDB output

Accepted readings and valid status changes (`online` or `offline`; anything else is logged and dropped) are written to InfluxDB 2.x via the HTTP API (line protocol).

| Variable | Meaning |
|----------|---------|
| `INFLUX_URL` | e.g. `http://localhost:8086` |
| `INFLUX_ORG` | InfluxDB organization |
| `INFLUX_BUCKET` | target bucket |
| `INFLUX_TOKEN` | API token (never logged) |
| `ZSCORE_THRESHOLD` | optional anomaly threshold (default `3.0`, must be finite and `> 0`) |
| `METRICS_PORT` | optional HTTP port for `/metrics` and `/status` (default `9100`, `0` = off) |

The collector exits at start if any required `INFLUX_*` variable is missing.

### Line formats

`reading` measurement (source timestamp `ts_ms * 1e6` in ns; `z` and `ingest_ms` are not written):

    reading,site=lab,area=room1,node=node01,sensor=temp01 value=21.5,avg=21.25,ewma=21,anomaly=0i 1765411200000000000

`node_status` measurement (tags `site`, `area`, `node`; field `online` as `1i` or `0i`; server timestamp):

    node_status,site=lab,area=room1,node=node01 online=1i

### Batching and retry

- Tags are escaped (`,` `=` space). NaN/inf points are skipped (`to_line` returns `std::nullopt`).
- Writes are batched on a worker thread: flush at 500 lines or after 1 s (`WriterConfig`).
- Bounded queue of 10000 lines; oldest lines are dropped when full.
- Exponential backoff retry (200 ms up to 10 s, 5 attempts) on network errors, 429, and 5xx.
- Non-429 4xx or exhausted retries drop the batch and increment drop/error counters.
- On shutdown, the queue is drained and the worker thread is joined.

Local setup:

    cd deploy
    cp .env.example .env        # set INFLUX_PASSWORD, INFLUX_TOKEN and GRAFANA_PASSWORD
    cd ..
    make broker-up
    make collector              # make loads deploy/.env

Data is visible at `http://localhost:8086` (Data Explorer, bucket `sensors`, measurements `reading` and `node_status`) and in the Grafana dashboard ([grafana.md](grafana.md)).

## Metrics and status endpoints

`MetricsServer` listens on `0.0.0.0:${METRICS_PORT}` (default `9100`, `0` = off) and separates metric snapshot collection from rendering ([metrics-server.md](metrics-server.md)):

- `GET /metrics` (`text/plain; version=0.0.4`): counters in Prometheus text format.
- `GET /status` (`text/html; charset=utf-8`): human-readable HTML status view (no JavaScript/auto-refresh; not yet covered by automated tests).

| Counter | Meaning |
|---------|---------|
| `collector_messages_received_total` | all messages that reached the validator |
| `collector_messages_invalid_total` | received minus accepted (any verdict except `ok`) |
| `collector_influx_written_total` | lines accepted by InfluxDB |
| `collector_influx_write_errors_total` | failed write attempts (each retry counts) |
| `collector_influx_dropped_total` | lines dropped (retries exhausted, 4xx, queue full) |

## Summary line

Printed every 60 s and on shutdown:

    summary: ok=5982 bad_topic=0 bad_schema=3 out_of_range=41 bad_timestamp=0 duplicate=0 out_of_order=0 restarts=1 influx_written=5982 influx_dropped=0

## Smoke test

`make smoke-influx` (also a CI step) runs `scripts/smoke_influx.sh`: compose up (mosquitto, influxdb), start the collector, publish a test message to `smoke/ci/node01/temp01/temperature` until the point is found in InfluxDB, then check that received and written are above 0 and write errors are 0. It uses throwaway credentials and removes the containers and volumes afterwards.

## Tests

    ctest --test-dir build -R 'TopicParser|Validator|SeriesStats|LineProtocol|BatchWriter' --output-on-failure
