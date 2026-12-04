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

## Summary line

    summary: ok=5982 bad_topic=0 bad_schema=3 out_of_range=41 bad_timestamp=0 duplicate=0 out_of_order=0 restarts=1

## Tests

    ctest --test-dir build -R 'TopicParser|Validator' --output-on-failure
