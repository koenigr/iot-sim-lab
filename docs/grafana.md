# Grafana

Datasource and dashboard are provisioned from deploy/grafana/ (no manual setup).

    cd deploy
    docker compose up -d mosquitto influxdb grafana

Open http://localhost:3000 (user admin, password GRAFANA_PASSWORD from deploy/.env), dashboard iot-sim-lab (/d/iot-sim-lab).

## Files

| Path | Purpose |
|------|---------|
| deploy/grafana/provisioning/datasources/influxdb.yml | InfluxDB datasource (Flux), org, bucket and token from env |
| deploy/grafana/provisioning/dashboards/dashboards.yml | file provider, reads /etc/grafana/dashboards |
| deploy/grafana/dashboards/iot-sim-lab.json | dashboard |

## Panels

| Panel | Shows |
|-------|-------|
| Value, moving average, EWMA | fields value, avg, ewma per series |
| Anomaly markers | value line plus red points where anomaly = 1 |
| Node Status | state timeline from node status data (node_status measurement from status topic) |
| Message rate | messages/s per series, 10 s windows |

Variables site, area, node, sensor (multi-select) filter all panels except node status.

## Limits and workflow

- allowUiUpdates is off: edit deploy/grafana/dashboards/iot-sim-lab.json rather than relying on UI saves (Grafana rescans every 10 s). Tip: build or tweak a panel in the UI, then export/copy the JSON (Share > Export > Save to file or Inspect > Panel JSON) into iot-sim-lab.json.
- Datasource settings are only read at Grafana start; after changing deploy/.env or the datasource file, run:

    docker compose up -d --force-recreate grafana
