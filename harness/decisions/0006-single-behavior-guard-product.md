# ADR 0006: Single Smoking and Phone-Call Behavior Guard Product

## Status

Accepted. Supersedes ADR 0005 as the active product definition. Earlier Qt,
face-access, and generic compliance work remains as reusable experiments, but
is not part of the production delivery path.

## Decision

The product is a headless behavior alarm system for detecting `smoking` and
`phone_call` from periodic images captured by an i.MX6ULL edge device.

```text
OV5640 periodic JPEG capture
  -> durable authenticated upload queue
  -> HTTP analysis job
  -> user-supplied model adapter
  -> temporal behavior confirmation
  -> SQLite observation/alarm lifecycle
  -> REST history + WebSocket live event
  -> browser alarm dashboard
```

The edge device does not run Qt or AI inference. The server confirms a behavior
across multiple observations before creating an alarm and records start,
ongoing occurrence, acknowledgement, and recovery state.

## Boundaries

- Image bytes use authenticated HTTP multipart upload, never WebSocket.
- WebSocket carries only structured `behavior_result` and `behavior_alarm` events.
- The model adapter outputs `smoking` and `phone_call` candidates with confidence
  and bounding boxes. Model conversion and validation are pending because the
  model is supplied separately by the user.
- Capture quality, scheduler installation, uploader execution, and offline
  recovery still require board validation.

## Consequences

- `behavior_guard` is the only accepted upload profile.
- The old dual-profile configuration templates are removed.
- Qt is not required for the production product.
- Host development can complete the API, rules, persistence, dashboard,
  scheduling wrapper, and mock end-to-end behavior without board hardware.
