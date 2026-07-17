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

INSERT OR IGNORE INTO schema_migrations(version, name)
VALUES(1, 'behavior_guard_analysis_jobs');
