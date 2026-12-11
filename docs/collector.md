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

- Measurement `reading`. Tags: `site`, `area`, `node`, `sensor`. Fields: `value`, `avg` (moving average), `ewma`, `anomaly`
