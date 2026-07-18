# ADR 0010: WiFi As The Production Board Transport

## Status

Accepted and implemented. USB_HOST2 RTL8188EU driver loading, interface bring-up,
2.4 GHz scan, ConnMan registration, WPA2 association, DHCP, ICMP, SSH, delayed
service discovery, persistent disconnect recovery, and unattended reboot-to-RTSP
recovery have been validated on the board. Long-duration loss/throughput soak
testing remains.

## Context

The board and development host currently communicate over a direct Ethernet
IPv4LL link. The product must operate wirelessly, carrying the RTSP/H.264 stream
from i.MX6ULL to MediaMTX. The ATK image exposes `wlan0` and runs ConnMan, but no
repeatable WiFi provisioning or boot integration existed.

WSL2 and Windows use different network identities. A board on the WLAN must
publish to the Windows WLAN IPv4 address that exposes Docker port 8554, not to a
WSL-only interface address.

## Decision

1. WiFi is the production transport; Ethernet remains the initial provisioning,
   recovery, and diagnostics path.
2. The board uses ConnMan provisioning generated from a root-only
   `/opt/smart_video/edge/config/edge-wifi.env` file.
3. The provisioning service uses DHCP and `AutoConnect=true`. Stable addressing
   should be provided through a router DHCP reservation instead of embedding a
   site-specific static address in Git.
4. `smart-video-edge-wifi` starts before the realtime publisher. ConnMan owns
   association and automatic reconnection; the existing realtime supervisor
   retries RTSP publication when the WLAN or server returns.
5. The board publishes `rtsp://<windows-wlan-ip>:8554/live`. MediaMTX remains the
   only video ingress and browser gateway. WebSocket continues to carry only
   structured events.
6. Windows Firewall must allow board access to TCP 8554. TCP 8080 is required
   only for the retained board-upload fallback.
7. SSID and passphrase are runtime secrets and must never be committed.
8. The RTL8188EU interface is raised before restarting ConnMan. Since wired
   bootstrap can suppress WiFi AutoConnect and ConnMan service enumeration is
   asynchronous after restart, the manager retries discovery and explicitly
   connects the configured service before waiting for DHCP.
9. A persistent `edge_wifi_supervisor` checks the link after boot and during
   runtime. It retries manager recovery when the interface has no IPv4 address,
   but does not reset WiFi merely because the configured Windows host is down.
   SysV start is idempotent and never restarts ConnMan when the link is already
   connected.

## Consequences

- The deployment package now includes WiFi provisioning, status checks, SysV
  boot integration, and a host-only probe.
- WiFi loss stops new RTSP evidence sampling, but the board publisher retries
  without accumulating application frames.
- Wireless bandwidth, packet loss, channel congestion, roaming, and antenna
  quality become production variables and require on-board soak testing.
- The direct link-local addresses remain useful for recovery but are no longer
  the intended production topology.
- Restarting ConnMan from a WiFi-carried SSH session interrupts the management
  path. WiFi provisioning and recovery tests must retain Ethernet or serial
  access until wireless reconnection is proven.
- ConnMan AutoConnect remains configured, but the persistent supervisor is the
  application-owned recovery layer for boot-time hotspot delay and later link
  loss on this legacy driver/image combination.
