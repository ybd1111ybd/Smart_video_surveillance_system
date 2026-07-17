# ADR 0005: Shared Platform With Two Product Profiles

## Status

Superseded by ADR 0006. Retained only as historical design context.

## Context

The current system proves camera capture, snapshots, RTSP transport, server-side
TensorRT inference boundaries, WebSocket results, and a board-local Qt UI. A
single generic "smart surveillance" product does not explain which user problem
the system solves.

Two concrete products are required:

1. A face-recognition access-control terminal with a board display and voice
   feedback.
2. A headless personnel-compliance audit camera that periodically uploads still
   images and exposes results through a browser.

Forking the repository would duplicate camera, upload, inference, storage,
health, and deployment code. The products therefore share one platform and
select behavior through a product profile.

## Decision

### Shared Platform

- Product profile values are `face_access` and `compliance_audit`.
- i.MX6ULL owns capture, local scheduling, upload retry, offline queueing, and
  watchdog behavior. It does not run recognition models.
- The AI server owns image decode, model inference, business decisions, result
  persistence, and result APIs.
- Still images use authenticated HTTP multipart upload. WebSocket carries
  commands and structured results, never image bytes.
- Shared modules remain under `edge/`, `server/`, and `client/`; profiles select
  composition and configuration instead of duplicating source trees.

### Profile A: Face Access

```text
OV5640 local preview -> board Qt
          |
          +-> low-resolution RTSP -> server face detector
                                      |
                                      +-> capture_request WebSocket
                                                |
board captures recognition still -> HTTP analysis job
                                                |
server face embedding + enrolled-person match + decision
                                                |
                          access_result WebSocket -> board Qt
                                                |
                               display + pass/fail voice prompt
```

- ADR 0004 board-local Qt preview applies to this profile.
- The server detects a usable face in the live analysis stream and sends a
  `capture_request` with a `request_id`.
- The board captures a recognition still and uploads it. The initial target is
  a configurable 640x480 or 1280x720 capture, not the validated 2592x1944 path,
  because the latter currently takes about 6.13 seconds.
- The server performs face detection, alignment, embedding extraction, and
  enrolled-person similarity matching.
- Qt shows the face, identity/unknown state, confidence, and pass/fail result,
  then plays a local pass or deny audio prompt.
- GPIO relay control is a later output boundary. Until liveness detection,
  authenticated enrollment, encrypted transport, audit logging, and fail-safe
  relay behavior exist, this profile is a demonstration terminal and must not
  control a real security door.

### Profile B: Compliance Audit

```text
OV5640 periodic still capture
          |
          +-> authenticated HTTP upload -> AI server
                                              |
                          PPE/static violation inference
                                              |
                         result + snapshot + database record
                                              |
                         REST/WebSocket -> browser dashboard
```

- This profile is headless on the board and does not deploy Qt.
- A configurable timer captures a still image and uploads it. Failed uploads
  enter a bounded offline retry queue.
- The initial AI scope is visible single-image compliance state, for example
  `no_helmet`, `no_safety_vest`, or a person inside a configured area.
- Fighting, falling, loitering, and other temporal behavior cannot be claimed
  from periodic still images. Those require a continuous video analysis
  profile and temporal tracking/model logic.
- The AI server stores violations and image references and serves a browser UI
  for current status, filters, details, acknowledgement, and history.
- Web source lives under `client/web/`; built static assets deploy under
  `deploy/ai_server/web/` so the AI server can expose one operational package.

## Shared Image Analysis Flow

1. The producer creates a unique `request_id`.
2. It uploads JPEG plus device, profile, capture time, and trigger metadata.
3. The server returns `202 Accepted` with a job ID.
4. Inference runs under the selected product pipeline.
5. The result is available through job REST lookup and a profile-specific
   WebSocket event carrying the same `request_id`.
6. Clients deduplicate retries by `request_id`.

## Consequences

- The next shared implementation is the still-image job API and edge uploader,
  not another video transport test.
- Face access needs a face model, enrollment store, recognition threshold,
  latency benchmark, and privacy/security controls.
- Compliance audit needs a domain dataset/model and cannot use the current COCO
  model to claim PPE violations.
- The existing ROI/tracking and dual-view Qt work remains useful but belongs to
  the appropriate profile instead of defining the entire product.
- Product-specific acceptance tests and deployment manifests are required even
  though most source modules are shared.
