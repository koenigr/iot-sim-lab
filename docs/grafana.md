# Grafana

Datasource and dashboard are provisioned from `deploy/grafana/` (no manual setup).

    cd deploy
    docker compose up -d mosquitto influxdb grafana

Open `http://localhost:3000` (user `admin`, password `GRAFANA_PASSWORD` from `deploy/.env`), dashboard `iot-sim-lab` (`/d/iot-sim-lab`).

## Files

| Path | Purpose |
|------|---------|
| `deploy/grafana/provisioning/datasources/influxdb.yml` | InfluxDB datasource (Flux), org, bucket and token from env |
| `deploy/grafana/provisioning/dashboards/dashboards.yml` | file provider, reads `/etc/grafana/dashboards` |
| `deploy/grafana/dashboards/iot-sim-lab.json` | dashboard |

## Panels

| Panel | Shows |
|-------|-------|
| Value, moving average, EWMA | fields `value`, `avg`, `ewma` per series |
| Anomaly markers | `value` line plus red points where `anomaly` = 1 |
| Node last seen | seconds since the newest reading per node in the last 10 min (red above 10 s) |
| Message rate | messages/s per series, 10 s windows |

Variables `site`, `area`, `node`, `sensor` (multi-select) filter all panels except node last seen.

## Limits

- Node status is derived from the data stream, not from the retained status topic. The collector does not store `+/+/+/status` yet.
- A node that sent nothing for more than 10 min disappears from the status panel.
- `allowUiUpdates` is off: change the dashboard by editing the JSON file (Grafana rescans every 10 s). Tip: build a panel in the UI, then Inspect > Panel JSON.
- Datasource settings are only read at Grafana start; after changing `.env` or the datasource file: `docker compose up -d --force-recreate grafana`.
