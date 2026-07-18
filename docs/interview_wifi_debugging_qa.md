# i.MX6ULL WiFi 联调与故障排查面试问答

## 1. 这次 WiFi 改造的目标是什么？

目标是把 `behavior_guard` 从开发阶段的网线直连改为生产 WiFi 传输：

```text
OV5640
  -> i.MX6ULL 320x240@15 H.264
  -> WiFi
  -> Windows WLAN IP:8554
  -> MediaMTX
  -> 浏览器 WebRTC 实时画面
  -> AI Server 每 5 秒从 RTSP 取证据帧
```

网线不被删除，而是保留为首次部署、故障恢复和调试通道。WiFi 断开时，
端侧 realtime supervisor 继续负责 RTSP 发布重试。

## 2. 使用了什么无线硬件和网络管理组件？

板卡的 USB 无线网卡连接在 `USB_HOST2`，芯片驱动为 RTL8188EU：

```text
8188eu
RTL871X: rtw_ndev_init(wlan0)
```

板卡系统是较老的 Yocto Linux 4.1.15，使用 ConnMan 管理网络，启动系统为
SysVinit，不是 systemd。无线接口名称为 `wlan0`。

## 3. 最初 `connmanctl enable wifi` 为什么失败？

最初 ConnMan 只注册了 Ethernet，没有注册 WiFi technology：

```text
/net/connman/technology/ethernet
```

因此执行 `connmanctl enable wifi` 时，对应的 WiFi D-Bus 对象不存在，出现：

```text
Method "SetProperty" ... doesn't exist
```

这不是密码错误，也不是热点问题，而是 ConnMan 尚未接管 `wlan0`。

## 4. “wlan0 默认处于 DOWN”是什么意思？

它表示 USB 设备和驱动已经正常，系统也创建了 `wlan0`，但接口的软件状态还未启用。
此时无线网卡不能正常参与扫描、关联和 DHCP。

关键状态可以分为：

```text
接口不存在          -> USB、供电或驱动问题
接口存在但 DOWN     -> 驱动正常，接口尚未启用
接口 UP 但未关联    -> 无线已启用，尚未连接热点
接口已关联但无 IP   -> WiFi 认证成功，DHCP 尚未完成
接口有 IPv4 地址    -> 无线网络基本打通
```

本次板卡需要先执行等价于下面的操作：

```sh
ip link set wlan0 up
```

## 5. 如何证明无线硬件本身没有故障？

排查没有直接修改密码或反复重启，而是逐层验证：

1. `lsmod` 确认 `8188eu` 模块已加载。
2. `dmesg` 确认驱动成功创建 `wlan0`。
3. `ifconfig wlan0 up` 能正常拉起接口。
4. `iwconfig wlan0` 显示 Managed 模式和 2.4 GHz 能力。
5. `iwlist wlan0 scan` 能扫描出多个附近热点。

直接扫描成功说明 USB_HOST2、RTL8188EU、固件、射频和天线链路均能工作，问题位于
ConnMan 接管和连接时序，而不是硬件层。

## 6. 为什么拉起 wlan0 后还要重启 ConnMan？

这个 RTL8188EU 厂商驱动在接口 DOWN 时没有被当前 ConnMan 正确注册。先拉起接口，再
重启 ConnMan 后，WiFi technology 才出现：

```text
/net/connman/technology/wifi
  Powered = False
  Connected = False
```

因此最终管理器固定使用以下顺序：

```text
确认 wlan0 存在
  -> 拉起 wlan0
  -> 重启 ConnMan
  -> enable wifi
  -> 扫描并连接目标热点
```

## 7. 为什么热点一开始没有出现在扫描结果中？

RTL8188EU 主要支持 2.4 GHz 802.11b/g/n。手机热点如果使用仅 5 GHz、隐藏 SSID 或
WPA3-only，旧网卡可能无法发现或无法认证。

本次将热点调整为可兼容的 2.4 GHz 和 WPA2 后，扫描结果出现：

```text
ESSID:"REDMIK80"
Protocol:IEEE 802.11bgn
Frequency:2.412 GHz
```

排查手机热点时应确认：热点开启、2.4 GHz、WPA2-Personal、未隐藏 SSID。

## 8. 为什么第一次运行部署服务提示没有配置 SSID？

程序和 SysV 脚本最初还没有复制到目标目录，之后创建的 `edge-wifi.env` 又缺少完整的
`KEY=value` 字段，因此管理器拒绝启动：

```text
EDGE_WIFI_SSID must be configured
```

解决方法是区分三个部署对象：

```text
/opt/smart_video/edge/bin/edge_wifi_manager
/opt/smart_video/edge/config/edge-wifi.env
/etc/init.d/smart-video-edge-wifi
```

真实 SSID 和密码只保存在板卡 root-owned 配置中，文件权限设置为 `0600`，不提交 Git，
日志和 `dry-run` 也不输出密码。

## 9. 为什么热点已经能扫描到，自动连接仍然超时？

当时网线 Ethernet 已经在线，ConnMan 将有线网络作为当前可用服务，没有主动执行
WiFi AutoConnect。配置文件虽然包含：

```text
AutoConnect=true
IPv4=dhcp
```

但只等待 DHCP 并不能保证无线关联已经发生。因此第一版管理器等待 30 秒后超时，
`wlan0` 仍然没有 IPv4 地址。

手工执行下面的显式连接后立即成功，证明配置和密码正确：

```sh
connmanctl connect wifi_<mac>_<ssid_hex>_managed_psk
```

板卡随后通过 DHCP 获得了首次验证地址：

```text
10.132.143.105/24
```

## 10. 为什么加入显式连接后，第一次自动恢复仍失败？

ConnMan 重启之后，WiFi technology 和目标 service 不是同时出现的。第一版修复只扫描
和查找一次，执行得太早时找不到目标 service，随后又回到被动等待 AutoConnect，最终
仍会超时。

这属于典型的异步服务发现竞态：

```text
ConnMan 已启动
  != WiFi technology 已就绪
  != 扫描已完成
  != 目标 service 已枚举
```

最终修复增加了限定时间的循环扫描和 service 查找，目标出现后再执行显式连接。

## 11. 最终 WiFi 管理器采用什么状态机？

最终启动流程为：

```text
校验 root-only 配置
  -> 原子生成 ConnMan provisioning 文件
  -> ip link set wlan0 up
  -> 重启 ConnMan
  -> enable wifi
  -> 在 discovery timeout 内循环 scan/services
  -> 通过 SSID 十六进制后缀定位目标 service
  -> connmanctl connect
  -> 等待 DHCP IPv4
  -> 可选 ping Windows WLAN 主机
  -> 返回服务状态
```

默认 service 发现等待为 10 秒，DHCP/连通等待为 30 秒。主机探针模拟了“第一次查询
不可见、第二次才出现”的场景，防止后续改动重新引入单次扫描竞态。

## 12. 为什么重启 WiFi 服务时 SSH 看起来卡死？

如果 SSH 本身通过 `10.132.143.105` 无线地址连接，重启 ConnMan 会主动中断承载当前
SSH 的无线链路。终端停止输出不代表服务进程一定死锁，而可能只是管理链路被自己重启。

正确做法是：

1. WiFi 部署和重启测试期间保留网线或串口。
2. 使用 `SSH_CONNECTION` 确认当前会话的服务端地址。
3. 从 `169.254.219.210` 网线地址执行 WiFi 重启。
4. 另开终端分别 ping 网线地址和 WiFi 地址。
5. WiFi 恢复后再通过无线地址登录验证。

这也是为什么生产设计仍保留 Ethernet 作为救援通道。

## 13. 最终验证结果是什么？

已完成以下实机验证：

- USB_HOST2 RTL8188EU 驱动加载正常。
- `wlan0` 拉起和 2.4 GHz 热点扫描正常。
- ConnMan 能注册、启用和连接 WiFi technology。
- `REDMIK80` WPA2 热点关联成功。
- DHCP 获得 `10.132.143.105/24`。
- 链路质量约 `99/100`，协商速率显示为 150 Mb/s。
- WSL/Windows 与板卡 WiFi 地址之间 ICMP 和 SSH 通信成功。
- 修订后的管理器可处理接口启动、ConnMan 重启、延迟发现和显式连接。

真实密码不属于工程记忆，不写入仓库。

## 14. 还有哪些 WiFi 项目需要继续验证？

WiFi 关联成功不等于视频产品验收完成，后续还需要：

1. 把板卡 RTSP 目标改为 Windows WLAN IPv4 的 TCP 8554。
2. 更新 Windows Firewall，使板卡 WiFi 地址能访问 MediaMTX。
3. 验证 320x240@15 H.264 通过 WiFi 连续发布和浏览器 WebRTC 播放。
4. 验证 AI Server 每 5 秒 RTSP 取帧不受影响。
5. 验证拔掉网线后 WiFi 独立运行。
6. 验证板卡重启后 SysV 自动联网和 RTSP 自动恢复。
7. 验证热点短时关闭、重新开启后的自动重连。
8. 进行长时间丢包、延迟、带宽和稳定性测试。

## 15. 面试中如何简洁介绍这次工作？

可以回答：

> 我在 i.MX6ULL Yocto 设备上完成了 RTL8188EU WiFi 生产链路。排查时先通过内核模块、
> `wlan0`、Wireless Extensions 扫描分层证明硬件正常，再定位到厂商驱动要求接口先 UP
> 才能被 ConnMan 注册。后续又解决了有线在线时 ConnMan 不主动连接 WiFi，以及 ConnMan
> 重启后的 service 枚举竞态。我实现了 root-only provisioning、循环扫描、显式 service
> 连接、DHCP/主机连通检查和 SysV 启动管理，并保留网线作为部署和故障恢复通道。

简历条目可以写为：

```text
设计并实现 i.MX6ULL WiFi 生产通信链路，适配 RTL8188EU 与 ConnMan/SysVinit，解决接口
启动顺序、有线优先导致的无线不连接、ConnMan service 延迟枚举及管理链路自重启问题；
实现安全凭据配置、DHCP 自动联网、目标服务显式连接和断线恢复，为 RTSP/H.264 无线传输
提供可靠网络基础。
```

## 16. 为什么第一次重启后 WiFi 和视频都没有恢复？

重启后的检查结果是：

```text
smart-video-edge-realtime is running
WiFi is not connected
wlan0 没有 IPv4 地址
```

`/etc/init.d/smart-video-edge-wifi` 和管理器文件都已安装，但 `/etc/rc2.d` 到
`/etc/rc5.d` 中没有任何 `S18smart-video-edge-wifi` 链接。也就是说服务可以手工执行，
却从未注册进 SysV 开机流程。与此同时 realtime 已有 `S20` 链接，因此开机后只启动了
摄像头推流进程，没有先建立 WiFi。

当时到 Windows WLAN 地址的路由错误地退回网线恢复链路：

```text
10.132.143.222 via 169.254.238.47 dev eth1
```

修复方法是注册 WiFi 服务并确保它早于 realtime：

```sh
update-rc.d smart-video-edge-wifi defaults 18
```

期望启动顺序为：

```text
S18smart-video-edge-wifi
S20smart-video-edge-realtime
```

手工启动 WiFi 后，`wlan0` 和正确 WLAN 路由恢复，已有 realtime supervisor 随网络恢复
重新建立 RTSP 发布，视频随之恢复。这个问题说明“init 脚本文件存在”和“已注册开机
启动”是两个独立验收项，部署检查必须同时验证 `/etc/init.d` 文件及 `/etc/rc?.d` 链接。

## 17. 为什么手工恢复后，后续 WiFi 仍可能再次离线？

原来的 `smart-video-edge-wifi` 是一次性服务：开机只调用一次 `edge_wifi_manager start`。
如果当时热点尚未准备好、关联超过等待时间，或运行期间无线连接丢失，脚本退出后没有
常驻进程继续检查。旧 ConnMan 的 `AutoConnect=true` 在 RTL8188EU 上不能作为唯一恢复
机制，因此再次出现了 `wlan0` 无地址、手工启动立即恢复的现象。

最终增加 `edge_wifi_supervisor` 常驻看门狗：

```text
定期检查 WiFi 状态
  -> 已连接且服务器可达：保持
  -> 已连接但电脑关闭：保持 WiFi，不重启 ConnMan
  -> wlan0 无 IPv4：调用 manager 扫描、连接、DHCP
  -> 恢复失败：延时后继续重试
  -> 配置错误：停止重试并记录日志
```

SysV `start` 同时改为幂等操作：WiFi 已连接时只启动 supervisor，不再重启 ConnMan，
避免通过 WiFi 执行统一启动脚本时中断自身 SSH。supervisor 日志位于：

```text
/opt/smart_video/edge/logs/edge-wifi-supervisor.log
```

## 18. 为什么板卡 WiFi 已恢复，视频仍然没有恢复？

这次并不是板卡故障。板卡已经恢复到 `10.132.143.105/24`，但电脑从手机热点切换到了
另一个网络，WSL/Windows 地址从 `10.132.143.222/24` 变成了 `192.168.0.100/24`。
板卡配置仍向旧地址发布：

```text
rtsp://10.132.143.222:8554/live
```

因此板卡 TCP 测试直接返回 `No route to host`，MediaMTX 本机 8554 虽然正常监听，日志中
却只有浏览器和取帧器的 `no stream is available`，没有板卡 publisher。

电脑重新连接 `REDMIK80`、恢复原 WLAN 网段后，板卡到 MediaMTX 的路由和视频发布恢复。
这说明排查分布式视频链路时，不能只检查服务进程，还必须核对：

```text
板卡IP
电脑WLAN IP
是否处于同一网段
EDGE_RTSP_URL是否仍指向当前电脑地址
Windows防火墙规则是否匹配当前板卡地址
Docker 8554端口是否监听
```

长期部署不应依赖会自动切换的手机热点，应让电脑和板卡连接同一个固定路由器，并通过
DHCP reservation 或静态规划稳定服务器和板卡地址。

## 19. 最终开机自动恢复是否通过？

通过。修复 `S18` 注册并部署常驻 WiFi supervisor 后，保持电脑、热点和 MediaMTX
运行，执行板卡 `sync && reboot`。重启后无需手工命令，系统按以下顺序恢复：

```text
S18 WiFi supervisor
  -> REDMIK80关联与DHCP
  -> S20 realtime supervisor
  -> OV5640采集与H.264发布
  -> MediaMTX /live
  -> 浏览器WebRTC
  -> 服务端周期取帧
```

WiFi、RTSP、网页视频和周期证据链路均恢复，开机自恢复功能验收通过。剩余网络工作属于
长时间丢包/吞吐测试和固定路由器地址规划，不再阻塞模型接入。
