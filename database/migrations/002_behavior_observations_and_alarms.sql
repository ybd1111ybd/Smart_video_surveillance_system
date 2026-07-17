CREATE TABLE IF NOT EXISTS behavior_observations (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    job_id INTEGER NOT NULL,
    device_id TEXT NOT NULL,
    camera_id INTEGER NOT NULL,
    behavior_type TEXT NOT NULL CHECK (behavior_type IN ('smoking', 'phone_call')),
    confidence REAL NOT NULL CHECK (confidence >= 0.0 AND confidence <= 1.0),
    bbox_x INTEGER NOT NULL,
    bbox_y INTEGER NOT NULL,
    bbox_w INTEGER NOT NULL CHECK (bbox_w >= 0),
    bbox_h INTEGER NOT NULL CHECK (bbox_h >= 0),
    captured_at TEXT NOT NULL,
    created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    UNIQUE (job_id, behavior_type),
    FOREIGN KEY (job_id) REFERENCES analysis_jobs(id) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS idx_behavior_observation_device_time
    ON behavior_observations(device_id, camera_id, captured_at DESC);

CREATE TABLE IF NOT EXISTS behavior_alarms (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    device_id TEXT NOT NULL,
    camera_id INTEGER NOT NULL,
    behavior_type TEXT NOT NULL CHECK (behavior_type IN ('smoking', 'phone_call')),
    status TEXT NOT NULL DEFAULT 'active'
        CHECK (status IN ('active', 'acknowledged', 'recovered', 'ignored')),
    started_at TEXT NOT NULL,
    last_seen_at TEXT NOT NULL,
    recovered_at TEXT NOT NULL DEFAULT '',
    max_confidence REAL NOT NULL CHECK (max_confidence >= 0.0 AND max_confidence <= 1.0),
    first_job_id INTEGER NOT NULL,
    latest_job_id INTEGER NOT NULL,
    occurrence_count INTEGER NOT NULL DEFAULT 1 CHECK (occurrence_count > 0),
    acknowledged_at TEXT NOT NULL DEFAULT '',
    note TEXT NOT NULL DEFAULT '',
    created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (first_job_id) REFERENCES analysis_jobs(id),
    FOREIGN KEY (latest_job_id) REFERENCES analysis_jobs(id)
);
CREATE INDEX IF NOT EXISTS idx_behavior_alarm_status_time
    ON behavior_alarms(status, started_at DESC);
CREATE INDEX IF NOT EXISTS idx_behavior_alarm_device_type
    ON behavior_alarms(device_id, camera_id, behavior_type, status);

INSERT OR IGNORE INTO schema_migrations(version, name)
VALUES(2, 'behavior_observations_and_alarms');
