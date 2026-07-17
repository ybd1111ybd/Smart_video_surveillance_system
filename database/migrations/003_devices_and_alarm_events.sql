CREATE TABLE IF NOT EXISTS devices (
    device_id TEXT PRIMARY KEY,
    display_name TEXT NOT NULL DEFAULT '',
    location TEXT NOT NULL DEFAULT '',
    status TEXT NOT NULL DEFAULT 'unknown'
        CHECK (status IN ('online', 'offline', 'unknown')),
    last_camera_id INTEGER NOT NULL DEFAULT 0,
    last_seen_at TEXT NOT NULL DEFAULT '',
    created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE IF NOT EXISTS alarm_events (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    alarm_id INTEGER NOT NULL,
    event_type TEXT NOT NULL
        CHECK (event_type IN ('started', 'acknowledged', 'recovered')),
    occurred_at TEXT NOT NULL,
    job_id INTEGER,
    note TEXT NOT NULL DEFAULT '',
    created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (alarm_id) REFERENCES behavior_alarms(id) ON DELETE CASCADE,
    FOREIGN KEY (job_id) REFERENCES analysis_jobs(id)
);
CREATE INDEX IF NOT EXISTS idx_alarm_events_alarm_time
    ON alarm_events(alarm_id, occurred_at, id);

INSERT OR IGNORE INTO schema_migrations(version, name)
VALUES(3, 'devices_and_alarm_events');
