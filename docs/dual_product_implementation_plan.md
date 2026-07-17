# 双产品实现架构计划

> 本文已被 ADR 0006 取代。当前产品为单一 `behavior_guard` 抽烟/打电话告警系统；
> 此文仅保留为设计演进记录。

## 1. 目标与边界

本计划在同一套智能视觉平台上实现两个产品 profile：

| Profile | 板卡形态 | AI 输入 | 用户界面 | 核心结果 |
| --- | --- | --- | --- | --- |
| `face_access` | 板载 Qt 门禁终端 | 低分辨率触发流 + 识别照片 | 板载 Qt + 本地语音 | 通过、拒绝或错误 |
| `compliance_audit` | 无 Qt 抓拍终端 | 周期 JPEG | 浏览器管理页面 | 合规状态和违规记录 |

两个产品共享采集、JPEG 上传、任务队列、模型调度、结果存储、认证、日志和部署基础，
不复制 `edge/` 或 `server/` 源码树。产品差异通过配置和 pipeline 组合完成。

首版边界：

- i.MX6ULL 不执行人脸或违规 AI 推理。
- JPEG 通过 HTTP multipart 上传，WebSocket 不传图片。
- `face_access` 在未完成活体、受控注册、TLS、审计和失效安全继电器前只作为演示原型。
- `compliance_audit` 首版只识别单帧可见违规，不宣称识别打架、跌倒或徘徊等时序行为。

## 2. 总体共享架构

```mermaid
flowchart LR
    subgraph EDGE[i.MX6ULL Edge]
        CAMERA[OV5640 capture owner]
        SCHED[Profile scheduler]
        QUEUE[Bounded upload queue]
        UPLOAD[Authenticated JPEG uploader]
        HEALTH[SysV supervisor and health]
        CAMERA --> SCHED --> QUEUE --> UPLOAD
        HEALTH --> SCHED
    end

    subgraph SERVER[AI Server]
        HTTP[HTTP job API]
        STORE[Job and result store]
        WORKERS[Bounded analysis workers]
        ROUTER[Profile pipeline router]
        FACE[Face access pipeline]
        PPE[Compliance pipeline]
        EVENTS[WebSocket event publisher]
        HTTP --> STORE --> WORKERS --> ROUTER
        ROUTER --> FACE
        ROUTER --> PPE
        FACE --> STORE
        PPE --> STORE
        STORE --> EVENTS
    end

    UPLOAD --> HTTP
    EVENTS --> QT[Face-access Qt]
    EVENTS --> WEB[Compliance browser]
    STORE --> REST[REST query API]
    REST --> WEB
```

### 2.1 共享作业生命周期

```text
captured -> queued_on_edge -> uploading -> queued_on_server
-> running -> completed | failed | expired
```

1. 端侧生成唯一 `request_id`，保存 JPEG 和元数据。
2. 上传失败时进入有限离线队列，按退避策略重试。
3. 服务器以 `request_id + device_id` 做幂等检查。
4. HTTP 返回 `202 Accepted` 和 `job_id`。
5. worker 根据 `profile` 选择识别 pipeline。
6. 结果先持久化，再广播 WebSocket 通知。
7. Qt/WebSocket 断线后可通过 REST 查询权威结果。

### 2.2 共享服务端接口

接口以 `harness/contracts/image_analysis_api.md` 为准：

- `POST /api/v1/analysis/jobs`：创建 JPEG 分析任务。
- `GET /api/v1/analysis/jobs/{id}`：查询任务状态和结果。
- `GET /api/v1/analysis/jobs/{id}/image`：受控读取原始图片。
- `GET /api/v1/devices`：查询设备状态。
- WebSocket：`capture_request`、`access_result`、`violation_result`。

首版使用现有 Boost.Beast 扩展 HTTP 路由和静态文件服务，避免并行引入第二套 C++
网络框架。任务和业务逻辑放在 HTTP handler 之外，保证后续可替换传输层。

### 2.3 共享存储设计

原型继续使用 SQLite 和文件系统：

| 数据 | 存储方式 |
| --- | --- |
| Job 元数据和状态 | SQLite `analysis_jobs` |
| 设备和令牌摘要 | SQLite `devices` |
| 人员身份元数据 | SQLite `face_identities` |
| 人脸 embedding | 受限文件或 BLOB，不提交 Git |
| 门禁事件 | SQLite `access_events` |
| 违规事件 | SQLite `violation_events` |
| JPEG | `deploy/ai_server/data/images/<date>/<job_id>.jpg` |

数据库写入由单一 repository 边界完成。HTTP、模型和 WebSocket 模块不得直接拼 SQL。
后续多服务器部署再评估 PostgreSQL 和对象存储，不在首版提前引入。

### 2.4 共享源码目录规划

```text
edge/
  capture/                 统一摄像头 owner，后续替代独立脚本争用
  profile/                 profile 配置和调度器
  upload/                  HTTP 上传、幂等 request_id、离线队列
  audio/                   门禁本地音频接口
  scripts/                 现有抓拍、推流和 supervisor

server/
  http/                    REST、multipart、静态 Web 服务
  jobs/                    AnalysisJob、队列、状态机、幂等
  product/                 profile router 和配置
  face/                    人脸检测、对齐、embedding、匹配
  compliance/              PPE 检测和违规规则
  persistence/             SQLite repositories 和迁移
  websocket/               结构化事件广播
  inference/               共享 TensorRT runtime 边界

client/
  ui/                      face_access Qt
  audio/                   Qt 语音反馈适配
  web/                     compliance_audit Web 源码

deploy/
  edge_imx6ull/            两个 profile 的配置和端侧运行产物
  ai_server/               server、models、data、web 静态文件
  qt_client/               只用于 face_access
```

## 3. Profile A：人脸识别门禁

### 3.1 运行架构

```mermaid
sequenceDiagram
    participant Cam as OV5640/Edge
    participant Qt as Board Qt
    participant Stream as Low-res RTSP
    participant AI as Face Server
    participant API as Image Job API

    Cam->>Qt: Local preview frame
    Cam->>Stream: 320x240 trigger stream
    Stream->>AI: Face presence frames
    AI-->>Qt: capture_request(request_id)
    Qt->>Cam: Request recognition still
    Cam->>API: JPEG + request_id + metadata
    API-->>Qt: 202/job_id
    API->>AI: Face analysis job
    AI->>AI: Detect, align, embed, match
    AI-->>Qt: access_result(pass/deny/error)
    Qt->>Qt: Display result and play audio
```

### 3.2 端侧模块

1. **本地预览**：复用 `VideoFrameSource`/Qt 显示边界，生产实现接统一 V4L2 owner。
2. **触发流**：320x240@15 fps RTSP 仅用于服务器判断是否存在可用人脸。
3. **抓拍协调器**：收到 `capture_request` 后按 `request_id` 去重，串行访问摄像头。
4. **识别抓拍**：优先验证 640x480 和 1280x720；当前 2592x1944/6.13 秒路径不作为门禁默认。
5. **上传器**：上传 JPEG，展示 queued/uploading/recognizing 状态，失败可重试。
6. **结果控制器**：处理 pass/deny/error 和超时，禁止旧结果覆盖新请求。
7. **音频输出**：首版播放本地 WAV 资源；TTS 作为后续扩展。
8. **继电器接口**：只定义 `AccessActuator`，演示版默认禁用 GPIO。

### 3.3 Qt 状态机

```text
Idle
 -> FaceDetected
 -> Capturing
 -> Uploading
 -> Recognizing
 -> Granted | Denied | Error
 -> Cooldown
 -> Idle
```

Qt 页面首版包含：

- 实时本地画面。
- 当前状态和网络状态。
- 抓拍人脸缩略图。
- 姓名或“陌生人”、相似度和通过/失败原因。
- 最近门禁结果列表。
- 管理入口只链接到服务器注册页面，不在板卡直接维护 embedding。

### 3.4 服务端人脸 pipeline

接口顺序：

```text
JPEG decode
-> face detection
-> quality checks: count, size, blur, pose
-> landmark alignment
-> embedding extraction
-> normalized similarity search
-> threshold and policy decision
-> access event persistence
-> access_result
```

模型层通过 `FaceDetector`、`FaceEmbedder`、`FaceMatcher` 接口隔离。实现可采用成熟的
人脸检测与 ArcFace 类 embedding 模型并转换为 TensorRT，但模型文件、训练来源和许可
必须单独记录。首版注册人数较少时可线性比较 embedding；数据量增长后再引入向量索引。

### 3.5 注册与安全边界

- 注册必须由管理员在服务器 Web 页面完成，并记录操作者、时间和数据来源。
- 每人至少采集多张不同角度/光照样本，生成模板后可删除原始注册图或按策略保留。
- 人脸模板加密存储，日志和 UI 使用最小必要身份信息。
- 阈值必须通过本项目采集数据评估 FAR/FRR，不能直接照搬示例值。
- 未通过活体检测时 UI 必须标明“演示模式”，继电器保持关闭。
- 网络、服务、超时或多脸状态默认 deny，不能 fail-open。

### 3.6 门禁 MVP 验收

- 单人进入画面后只生成一个有效 `capture_request`，重复消息被幂等抑制。
- 已注册人、陌生人、无人脸、多脸、低质量和服务器错误都有明确结果。
- 识别抓拍分辨率与耗时完成板卡实测；目标总反馈时间小于 2 秒，未达到则记录瓶颈。
- Qt 在服务器断开时仍可预览，并明确显示“识别服务离线”。
- pass/deny 音频不阻塞 UI；结果超时后回到 Idle。
- 演示版不驱动真实门锁。

## 4. Profile B：人员违规审计

### 4.1 运行架构

```mermaid
sequenceDiagram
    participant Timer as Edge Scheduler
    participant Cam as OV5640
    participant Queue as Offline Queue
    participant API as Image Job API
    participant AI as Compliance Pipeline
    participant DB as Result Store
    participant Web as Browser Dashboard

    Timer->>Cam: Periodic capture
    Cam->>Queue: JPEG + request_id
    Queue->>API: Multipart upload
    API-->>Queue: 202/job_id
    API->>AI: Compliance job
    AI->>DB: Result + image reference
    DB-->>Web: violation_result notification
    Web->>DB: REST list/detail/acknowledge
```

### 4.2 端侧模块

1. **周期调度器**：使用 monotonic timer，间隔配置化，避免任务执行时间累积漂移。
2. **抓拍器**：首版验证 1280x720；间隔较长时可评估 2592x1944。
3. **离线队列**：每项包含 JPEG、元数据、重试次数和创建时间；达到上限按最旧策略清理并报警。
4. **上传器**：限制并发为 1，指数退避，服务端通过 `request_id` 防重复。
5. **健康上报**：最近抓拍、队列深度、最后上传和最后错误。
6. **无 Qt**：只运行 SysV 服务和日志，不部署显示库。

### 4.3 服务端违规 pipeline

首版建议明确为 PPE/静态合规审计：

```text
JPEG decode
-> person/PPE detector
-> person and equipment association
-> configured ROI/rule evaluation
-> compliant or violation result
-> snapshot/reference persistence
-> violation_result
```

建议首版类别：`person`、`helmet`、`safety_vest`，业务结果由关联规则生成
`no_helmet`、`no_safety_vest`。不能仅依靠当前 COCO YOLOv8n 声称 PPE 能力，必须准备
授权明确的数据集、训练/验证集和专用 engine。

### 4.4 Web 前端

前端源码位于 `client/web/`，构建到 `deploy/ai_server/web/`，由 AI Server 或反向代理
提供静态资源和 API。

首版页面：

1. **总览**：设备在线状态、今日抓拍数、违规数、待确认数、最近事件。
2. **违规列表**：时间、设备、类型、状态筛选，分页加载。
3. **违规详情**：原图、检测框、规则、置信度、时间和确认操作。
4. **设备页面**：最后在线、最后抓拍、队列深度、错误状态。
5. **规则配置**：首版只读展示服务端配置，后续再开放编辑。

浏览器断线后通过 REST 重新加载，WebSocket 只用于新事件提示。前端不得直接拼接未验证
图片路径，所有图片通过受控 API 获取。

### 4.5 违规审计 MVP 验收

- 周期抓拍在 10 秒示例间隔下连续运行，不能并发打开摄像头。
- 断网期间任务进入有限队列，恢复后上传且服务器不产生重复记录。
- 服务端能处理合规、单项违规、多项违规、无人和推理失败。
- Web 总览、列表、详情、筛选、确认和设备状态可用。
- 图片、数据库和日志均有明确保留策略。
- 模型指标使用独立验证集记录 precision、recall 和混淆情况。
- 不展示或宣传未实现的时序行为类型。

## 5. 实现阶段与依赖顺序

### M0：架构和契约（已完成）

- ADR 0005。
- 图片 job API 和 WebSocket 扩展。
- 两个 profile 配置模板。
- 源码与部署目录边界。

### M1：共享图片 Job 基础（服务端已完成）

- 已新增 `server/http`、`server/jobs`、`server/persistence` 和 `server/product`。
- 已实现 multipart 限制、JPEG 校验、开发期 Bearer 认证、数据库幂等、job 查询和原图读取。
- 已增加 mock pipeline，可按 profile 返回带 `mock: true` 的固定结构化结果。
- 已新增 SQLite schema、自动初始化、job repository 和 HTTP handler 探针。
- 已验证重复提交同一 `(device_id, request_id)` 只产生一个 job；宿主机 live socket/curl 命令保留在 runbook。
- 正式 migration、设备/profile 授权映射、启动任务恢复和结果 WebSocket 通知留到 M7 前完成。

### M2：端侧上传器（ARM 构建完成，上板验收待完成）

- 已新增 `edge/upload`，profile scheduler 留到 Compliance M3。
- 已支持 JPEG + 元数据 multipart、Bearer token、超时、持久化退避和有界离线队列。
- 已通过主机队列恢复探针和 edge/server multipart 兼容探针。
- 已提供抓拍入队脚本、上传 daemon、SysV 模板和 root-owned 环境文件。
- 已使用出厂 Poky SDK/GCC 5.3 完成 ARMv7 hard-float 构建；仍需在板卡验证服务器停止/恢复后队列自动清空且无重复 job。

### M3：Compliance Audit 后端 MVP

- 接入 PPE mock/真实 pipeline 接口和 violation repository。
- 实现违规列表、详情、确认和设备状态 API。
- 先用标注样例验证规则，再替换真实 TensorRT engine。

### M4：Compliance Web MVP

- 初始化 `client/web` 工程。
- 完成总览、列表、详情、设备状态和 WebSocket 新事件提示。
- 构建产物输出到 `deploy/ai_server/web/`。
- 完成浏览器刷新、断线恢复和空/错/加载状态。

### M5：Face Access 服务端 MVP

- 实现 face detector/embedder/matcher 接口和 mock。
- 实现注册 API、模板 repository、capture request 和 access result。
- 使用离线人脸样例先完成 known/unknown/quality 状态测试。
- 再接 TensorRT 人脸模型并评估本地数据阈值。

### M6：Face Access 板端 Qt MVP

- 确认 ARMv7 Qt/QPA/Framebuffer/音频环境。
- 实现 `BoardLocalFrameSource`、门禁状态机、抓拍协调器和音频输出。
- 对 640x480/1280x720 抓拍分别测量耗时和质量。
- 联调 capture request -> upload -> access result -> display/audio。

### M7：安全、稳定性和打包

- 设备令牌、管理员认证、HTTPS/WSS 部署说明。
- 数据保留/删除、日志脱敏、上传大小/频率限制。
- 两 profile 独立启动配置、SysV 服务和部署 runbook。
- 断网、重启、磁盘满、重复请求、损坏 JPEG、模型失败测试。
- 8 小时稳定性和资源指标记录。

## 6. 主机开发与上板分工

### 无板卡可以完成

- HTTP job API、SQLite repository、mock pipeline 和接口测试。
- 端侧上传器的主机 JPEG 模式和离线队列测试。
- Compliance Web 全部页面和模拟事件。
- 人脸注册、embedding/matcher 接口和离线图片测试。
- Qt 门禁状态机、模拟 capture/access 消息和音频接口 mock。

### 必须上板完成

- 640x480/1280x720 抓拍延迟、曝光、对焦和人脸质量。
- Qt ARMv7/QPA/Framebuffer/触摸/音频。
- 单一 V4L2 owner 下预览、触发流和识别抓拍协调。
- 周期抓拍时 CPU、内存、温度和存储队列。
- SysV 启动、断网恢复和完整部署包。

## 7. 测试矩阵

| 层级 | 共享 | Face Access | Compliance Audit |
| --- | --- | --- | --- |
| 单元 | request_id 幂等、状态机、队列、JPEG 校验 | 相似度决策、超时、旧结果抑制 | PPE 关联、规则、确认状态 |
| 接口 | multipart、认证、job REST、WebSocket 恢复 | capture/access 消息关联 | violations 列表/详情/确认 |
| 集成 | 上传失败恢复、数据库、图片访问 | mock -> Qt display/audio | mock -> Web dashboard |
| 模型 | 解码失败、空结果、阈值配置 | known/unknown、质量、FAR/FRR | precision/recall、类别混淆 |
| 板卡 | 重启、断网、摄像头锁、资源 | 抓拍延迟、Qt、音频 | 定时器、离线队列、长期运行 |

## 8. 风险与处理

| 风险 | 影响 | 处理 |
| --- | --- | --- |
| 5MP 抓拍约 6.13 秒 | 门禁反馈过慢 | 先测 640x480/1280x720，必要时从预览帧识别 |
| 人脸照片攻击 | 非法通过 | 演示版禁用继电器，后续加入活体与安全策略 |
| 人脸隐私和泄漏 | 高风险个人数据 | TLS、权限、加密模板、留存删除和审计 |
| PPE 模型无专用数据 | 违规结果不可信 | 明确数据集、标注、独立验证和版本记录 |
| 定时照片漏掉短时事件 | 漏检 | 产品限定静态审计；时序行为改为视频 profile |
| 网络断开 | 上传丢失 | 有界离线队列、幂等和退避重试 |
| 板卡存储耗尽 | 服务异常 | 队列上限、磁盘水位和最旧清理策略 |
| 两产品代码分叉 | 维护成本增加 | profile router + 共享 job/uploader/repository 接口 |

## 9. 完成标准

### Shared Foundation Done

- API 契约、HTTP job、SQLite、mock pipeline、端侧上传和幂等测试通过。
- 无网络、重复请求、损坏文件和服务重启行为可控。

### Face Access Prototype Done

- 板载 Qt 完成预览、自动抓拍、上传、识别结果和语音反馈闭环。
- 已注册/陌生/低质量/多脸/超时状态完整。
- 实测延迟和识别评估有记录；未做活体时继电器保持关闭。

### Compliance Audit MVP Done

- 板卡定时抓拍、断网队列和恢复上传稳定。
- 专用模型能输出声明范围内的静态违规。
- Web 总览、列表、详情、确认、设备状态和历史查询完成。
- 模型指标、8 小时稳定性和数据保留策略有记录。

## 10. 下一批具体任务

按顺序执行：

1. 在板卡运行官方 SDK 构建的 uploader 并核对动态加载器。
2. 验证服务器离线、队列保留、服务恢复补传和无重复 job。
3. 将 uploader 接入 `compliance_audit` 周期调度器。
4. 增加周期抖动、拍照失败退避和调度状态日志。
5. 增加服务端启动时 queued/running job 恢复策略。
6. 增加完成结果 WebSocket 通知。
7. 开始 Compliance REST/Web 页面。
8. 准备 PPE 数据集与真实 pipeline 接口。
9. 记录板卡长期队列的存储、内存和网络恢复指标。
10. 并行准备人脸模型和注册样例，不阻塞 Compliance MVP。
