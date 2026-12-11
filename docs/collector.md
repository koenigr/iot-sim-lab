# Collector

Subscribes to `+/+/+/+/+` and handles each message in `Subscriber::message_arrived`:
parse topic, validate payload, hand valid readings to the handler. Nothing in this path throws.

## Topic

`<site>/<area>/<node>/<sensor>/<metric>`: exactly 5 non-empty levels, no wildcards. Anything else is `bad_topic`.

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

A stream is `site/area/node/sensor/metric`. Rejected messages do not update the stream state.

## Sequence rules

- `seq` gaps are accepted.
- A drop to `seq <= 3` counts as a node restart (counted as `restarts`) and is accepted.
- Any other drop is `out_of_order`.

## Delivery

The collector subscribes with QoS 0 (`SubscriberConfig::qos`), so even though the publisher sends with QoS 1, messages are delivered at most once. Messages sent while the collector is disconnected are lost (clean session).

## InfluxDB output

Every accepted reading is run through the statistics (moving average, EWMA, z-score) and written to InfluxDB 2.x via the HTTP API (line protocol).

| Variable | Meaning |
|----------|---------|
| `INFLUX_URL` | e.g. `http://localhost:8086` |
| `INFLUX_ORG` | InfluxDB organization |
| `INFLUX_BUCKET` | target bucket |
| `INFLUX_TOKEN` | API token (never logged) |

The collector exits at start if one of them is missing.

Line format:

    reading,site=lab,area=room1,node=node01,sensor=temp01 value=21.5,avg=21.25,ewma=21,anomaly=0i 1765411200000000000

- Measurement `reading`. Tags: `site`, `area`, `node`, `sensor`. Fields: `value`, `avg` (moving average), `ewma`, `anomaly` (`0i`/`1i`). Timestamp in ns (source time).
- Tag values are escaped (`,` `=` space). NaN/inf values are skipped (not valid in line protocol).
- Writes are batched in a separate thread: flush at 500 lines or after 1 s (`WriterConfig`).
- Retry with exponential backoff (200 ms up to 10 s, 5 attempts) on network errors, 429 and 5xx.
- 4xx (except 429) or exhausted retries: the batch is dropped and counted.
- The queue is bounded (10000 lines); the oldest lines are dropped when it is full.
- On shutdown the queue is drained.

Local setup:

    cd deploy
    cp .env.example .env        # set INFLUX_PASSWORD, INFLUX_TOKEN and GRAFANA_PASSWORD
    docker compose up -d mosquitto influxdb
    cd ..
    set -a; source deploy/.env; set +a
    export INFLUX_URL=http://localhost:8086 INFLUX_ORG=iot-sim-lab INFLUX_BUCKET=sensors
    export MQTT_URI=tcp://localhost:1883
    ./build/collector/collector

Data is visible at `http://localhost:8086` (Data Explorer, bucket `sensors`, measurement `reading`) and in the Grafana dashboard ([grafana.md](grafana.md)).

## Metrics

The collector serves counters in Prometheus text format on `http://localhost:9100/metrics` (`METRICS_PORT`, default 9100, `0` = off).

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

    ctest --test-dir build -R 'TopicParser|Validator|LineProtocol|BatchWriter' --output-on-failure
