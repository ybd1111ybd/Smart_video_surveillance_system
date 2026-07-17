PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS schema_migrations (
    version INTEGER PRIMARY KEY,
    name TEXT NOT NULL,
    applied_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE IF NOT EXISTS analysis_jobs (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    request_id TEXT NOT NULL,
    device_id TEXT NOT NULL,
    camera_id INTEGER NOT NULL,
    profile TEXT NOT NULL CHECK (profile = 'behavior_guard'),
    captured_at TEXT NOT NULL,
    trigger TEXT NOT NULL CHECK (trigger IN ('periodic', 'manual')),
    image_path TEXT NOT NULL DEFAULT '',
    status TEXT NOT NULL DEFAULT 'queued'
        CHECK (status IN ('queued', 'running', 'completed', 'failed', 'expired')),
    result_json TEXT NOT NULL DEFAULT '',
    error_message TEXT NOT NULL DEFAULT '',
    created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%f', 'now')),
    updated_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%f', 'now')),
    completed_at TEXT NOT NULL DEFAULT '',
    UNIQUE (device_id, request_id)
);
CREATE INDEX IF NOT EXISTS idx_analysis_jobs_status_created
    ON analysis_jobs(status, created_at);
CREATE INDEX IF NOT EXISTS idx_analysis_jobs_profile_created
    ON analysis_jobs(profile, created_at);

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

INSERT OR IGNORE INTO schema_migrations(version, name) VALUES
    (1, 'behavior_guard_analysis_jobs'),
    (2, 'behavior_observations_and_alarms'),
    (3, 'devices_and_alarm_events');
