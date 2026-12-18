
#!/usr/bin/env bash
# Smoke test: compose up, publish a test message, read it back from InfluxDB.
set -euo pipefail
cd "$(dirname "$0")/.."

mkdir -p build

export INFLUX_PASSWORD="${INFLUX_PASSWORD:-ci-password-123}"
export INFLUX_TOKEN="${INFLUX_TOKEN:-ci-token-0123456789abcdef}"
export GRAFANA_PASSWORD="${GRAFANA_PASSWORD:-ci-password-123}"
export INFLUX_URL=http://localhost:8086
export INFLUX_ORG=iot-sim-lab
export INFLUX_BUCKET=sensors
export MQTT_URI=tcp://localhost:1883
export METRICS_PORT=9100

COMPOSE=(docker compose -f deploy/docker-compose.yml)
LOG=build/smoke-collector.log
COLLECTOR_PID=""

cleanup() {
    if [[ -n "$COLLECTOR_PID" ]]; then
        kill "$COLLECTOR_PID" 2>/dev/null || true
        wait "$COLLECTOR_PID" 2>/dev/null || true
    fi
    "${COMPOSE[@]}" down -v >/dev/null 2>&1 || true
}
trap cleanup EXIT

fail() {
    echo "SMOKE FAIL: $*" >&2
    echo "--- collector log ---" >&2
    tail -30 "$LOG" >&2 || true
    exit 1
}

query() {
    curl -sf --max-time 5 "$INFLUX_URL/api/v2/query?org=$INFLUX_ORG" \
        -H "Authorization: Token $INFLUX_TOKEN" \
        -H "Accept: application/csv" \
        -H "Content-Type: application/vnd.flux" \
        --data 'from(bucket: "sensors") |> range(start: -10m) |> filter(fn: (r) => r._measurement == "reading" and r.site == "smoke" and r._field == "value") |> last()'
}

"${COMPOSE[@]}" up -d --wait mosquitto influxdb

./build/collector/collector >"$LOG" 2>&1 &
COLLECTOR_PID=$!

for _ in $(seq 1 30); do
    curl -sf "http://localhost:$METRICS_PORT/metrics" >/dev/null && break
    sleep 1
done
curl -sf "http://localhost:$METRICS_PORT/metrics" >/dev/null || fail "metrics endpoint not reachable"

# QoS 0 messages sent before the collector has subscribed are lost.
found=0
for i in $(seq 0 39); do
    ts=$(date +%s%3N)
    mosquitto_pub -h localhost -t smoke/ci/node01/temp01/temperature \
        -m "{\"v\":1,\"ts\":$ts,\"value\":21.5,\"unit\":\"C\",\"seq\":$i}"

    sleep 1
    out=$(query) || fail "InfluxDB query failed"

    if [[ "$out" == *"21.5"* ]]; then
        found=1
        break
    fi
done
[[ $found -eq 1 ]] || fail "point not found in InfluxDB"

metrics=""
for _ in $(seq 1 10); do
    metrics=$(curl -sf "http://localhost:$METRICS_PORT/metrics" || true)
    grep -Eq '^collector_influx_written_total [1-9]' <<<"$metrics" && break
    sleep 1
done
echo "$metrics"

grep -Eq '^collector_messages_received_total [1-9]' <<<"$metrics" || fail "received counter is 0"
grep -Eq '^collector_influx_written_total [1-9]' <<<"$metrics" || fail "written counter is 0"
grep -Eq '^collector_influx_write_errors_total 0$' <<<"$metrics" || fail "write errors reported"

echo "SMOKE OK"
