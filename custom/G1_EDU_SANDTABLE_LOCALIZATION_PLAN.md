# G1-EDU 29DoF 真机数字沙盘与定位二次开发实施方案

更新时间：2026-08-27  
目标机器人：Unitree G1-EDU，29DoF  
目标场地：固定室内路线，包含直行、上台阶、顶部平台、下台阶、继续前进和舞蹈区  
文档状态：可进入软件原型实施；真实场地尺寸、真机固件/服务版本和动作列表待现场补齐

## 1. 结论与推荐路线

本项目可实施，但应拆成两个相互隔离的工程：

1. **数字沙盘与定位工程**：只读取 G1-EDU 状态，在电脑网页同步显示场地、机器人位置、朝向、姿态、轨迹、动作阶段和定位质量。第一版不向机器人发送任何控制命令。
2. **真实楼梯运动工程**：根据真实楼梯尺寸重新建模、训练、仿真验收，并在防坠吊架下分级真机验证。它不能由网页项目顺带完成，也不能直接使用当前平地速度策略。

推荐开发顺序：

```text
现有 MuJoCo 日志回放网页
    → MuJoCo 实时数据接入
    → G1-EDU 平地只读 DDS 接入
    → 起点标定与短路线里程计显示
    → D435i + AprilTag 绝对修正
    → 29DoF 网页模型和关节同步
    → 真实楼梯专用策略研发与吊架验证
```

这样可以先交付低风险、可见的沙盘效果，同时不把真机楼梯风险混入网页开发。

## 2. 项目目标

### 2.1 第一阶段必须交付

- 操作员使用 G1 手持遥控器控制机器人。
- 网页实时显示固定场地简模。
- 网页实时显示机器人位置、朝向和运动轨迹。
- 网页显示当前阶段：`IDLE / APPROACH / ASCEND / PLATFORM / DESCEND / EXIT / DANCE / DONE`。
- 网页显示定位来源、数据时延、连接状态和定位质量。
- 支持保存一次完整演示的遥测日志。
- 支持脱离真机的日志回放。
- 网页刷新、崩溃、断网不影响机器人。

### 2.2 第二阶段增强项

- 使用 D435i 识别固定 AprilTag，对里程计漂移进行绝对修正。
- 可选接入 `unitree_slam` 的重定位里程计和全局地图。
- 使用与真机 `mode_machine` 匹配的 G1 29DoF URDF，在网页同步 29 个关节角。
- 显示电量、运控模式、动作 ID、报警和定位误差估计。

### 2.3 当前明确不属于第一阶段

- 浏览器遥控机器人。
- 浏览器直接发布 `LowCmd`、`user_lowcmd` 或模式切换 RPC。
- 自主导航、自动避障或自动触发舞蹈。
- 把显示定位当作楼梯安全控制或防碰撞定位。
- 直接让现有通用速度策略在真实建筑楼梯上运行。

## 3. 现有资产与可复用部分

现有本地交付已经验证：

- 官方 G1 完整 29DoF MuJoCo 模型。
- `unitree_rl_lab` 29DoF 普通行走策略。
- `unitree_rl_mjlab` 29DoF 高速行走与舞蹈策略。
- 四级上楼和下楼 MuJoCo 场景。
- 仿真基座位置、姿态、速度和脚接触遥测。
- Windows 到 WSL 的演示入口和安全限制。

对应文档：

- [仿真固定版本和策略基线](../docs/00_verified_baseline.md)
- [仿真源码改造规格](../docs/03_source_change_spec.md)
- [仿真运行和验收](../docs/04_run_acceptance_troubleshooting.md)

必须保留以下事实：

- 已验证楼梯是四级、每级 3.5 cm、总高 14 cm、踏面 45 cm 的保守仿真几何。
- 上下楼都使用通用 velocity policy，不是宇树发布的专用楼梯策略。
- 现有自动控制入口固定 `lo`、DDS domain 1，并要求 `--simulation-only`。
- 现有程序用于仿真和网页回放数据源，不允许通过删除安全判断来连接真机。

## 4. 系统架构

```mermaid
flowchart LR
    RC[手持遥控器] --> IMC[宇树内置运控]
    IMC --> ROBOT[G1-EDU 真机]

    ROBOT -->|rt/lf/odommodestate| BRIDGE[PC2 只读数据桥]
    ROBOT -->|rt/lf/lowstate| BRIDGE
    ROBOT -->|rt/sportmodestate| BRIDGE

    CAMERA[D435i + AprilTag] --> FUSION[位姿融合与质量管理]
    SLAM[Mid360 SLAM 可选] --> FUSION
    BRIDGE --> FUSION

    FUSION -->|WebSocket 20Hz| WEB[Three.js 网页沙盘]
    COURSE[course_parameters.yaml] --> WEB
    FUSION --> RECORDER[JSONL/MCAP 记录]
    RECORDER --> REPLAY[回放适配器]
    REPLAY --> WEB
```

### 4.1 推荐部署位置

第一版推荐把数据桥、位姿融合、日志记录和静态网页都部署在 G1-EDU 的 PC2：

- PC2 位于机器人内部网络，可以稳定订阅 DDS。
- 浏览器通过有线局域网访问 `http://<PC2-IP>:8080`。
- 不依赖 Windows WSL 的 DDS 多播和 NAT 行为。
- 机器人控制链与展示链仍然分离。

如果 PC2 软件环境不便安装前端构建工具，可在开发电脑构建静态网页，再把 `dist/` 复制到 PC2；运行时无需 Node.js。

### 4.2 进程拆分

建议进程如下：

```text
g1-telemetry-bridge     订阅只读 DDS，标准化原始消息
g1-pose-fusion          里程计、AprilTag、SLAM 融合和质量状态
g1-sandtable-server     FastAPI、WebSocket、静态文件和日志记录
g1-sandtable-web        Three.js 前端静态资源
```

原型阶段可将前三个合并为一个 Python 服务，但代码内部仍应使用独立模块和有界队列。

## 5. 数据源与官方接口

### 5.1 必选话题

| 话题 | 消息类型 | 建议使用频率 | 用途 |
|---|---|---:|---|
| `rt/lf/odommodestate` | `unitree_go::msg::dds_::SportModeState_` | 20Hz | 基座位置、速度、RPY、四元数和 yaw 角速度 |
| `rt/lf/lowstate` | `unitree_hg::msg::dds_::LowState_` | 低频 | 29关节、电量、IMU、电机状态 |
| `rt/sportmodestate` | `unitree_hg::msg::dds_::SportModeState_` | 状态更新 | `fsm_id`、`fsm_mode`、`task_id`、`task_time` |

里程计服务要求 `State Estimator >= 1.0.0.1`。官方同时提供 `rt/odommodestate` 500Hz 和 `rt/lf/odommodestate` 20Hz；网页显示使用 20Hz 即可，不应把 500Hz 原始数据直接推给浏览器。

注意消息命名差异：G1 底层状态使用 `unitree_hg`，但官方 G1 里程计例程的 `odommodestate` 使用 `unitree_go::SportModeState_`。必须按具体话题和实际 IDL 编译结果处理，不能只按机器人型号推断消息包。

### 5.2 可选 SLAM 话题

| 话题 | 消息类型 | 用途 |
|---|---|---|
| `rt/unitree/slam_relocation/odom` | `nav_msgs::msg::dds_::Odometry_` | 预建地图中的全局定位 |
| `rt/unitree/slam_relocation/points` | `sensor_msgs::msg::dds_::PointCloud2_` | 重定位实时点云，可选显示/诊断 |
| `rt/unitree/slam_relocation/global_map` | `sensor_msgs::msg::dds_::PointCloud2_` | 定位启动后发送一次的全局地图 |
| `rt/slam_info` | `std_msgs::msg::dds_::String_` | 定位状态、错误和当前位姿 JSON |
| `rt/slam_key_info` | `std_msgs::msg::dds_::String_` | 单次任务结果 |

官方 SLAM 服务要求 `unitree_slam` 和 `lidar_driver` 开启，并明确限定于特征丰富的静态室内平地；剧烈动作可能导致定位丢失。因此本项目只把它作为平地区域的可选绝对观测，不把它作为楼梯和舞蹈期间的唯一定位源。

### 5.3 传感器原始话题

- Mid360 原始点云：`rt/utlidar/cloud_livox_mid360`
- Mid360 原始 IMU：`rt/utlidar/imu_livox_mid360`

2026年4月后生产的部分 G1 可能改用 Mid360S。必须在 [robot_and_service_inventory.template.yaml](./robot_and_service_inventory.template.yaml) 中记录实物型号，随后选择匹配的 Livox SDK 和驱动。

## 6. 定位设计

### 6.1 坐标系

项目统一使用以下坐标系：

| 坐标系 | 定义 |
|---|---|
| `body` | 机器人机身坐标系，x前、y左、z上 |
| `odom` | G1 开机时建立的里程计世界坐标系 |
| `camera` | D435i 相机坐标系 |
| `lidar` | Mid360 IMU/雷达坐标系 |
| `course` | 固定场地沙盘坐标系，原点是演示起点地面投影 |
| `three` | 网页渲染坐标系，Three.js 的 y 轴向上 |

在操作员按下网页“校准起点”后记录当前位姿：

```text
T_course_odom = T_course_start × inverse(T_odom_body_at_start)
T_course_body = T_course_odom × T_odom_body
```

第一版 `T_course_start` 取零平移、零 yaw；后续可由地面定位标记或起点 AprilTag 自动确定。

Three.js 位置轴转换建议固定为：

```text
course (x, y, z) → three (x, z, -y)
```

四元数必须通过同一基变换转换，不能只交换位置轴。

### 6.2 第一版：里程计连续定位

第一版只使用 `rt/lf/odommodestate`：

1. 机器人在固定起点、固定朝向开机或重新校准。
2. 数据桥订阅 20Hz 里程计。
3. 位姿变换到 `course` 坐标系。
4. 网页在相邻样本之间做短时插值，显示60FPS动画。
5. 原始样本、变换后样本和校准矩阵全部记录。

该方案没有新增硬件，适合先判断整条短路线实际漂移是否满足展示要求。不得提前承诺误差；应完成至少10次往返/整程测试后统计终点误差、横向误差和 yaw 漂移。

### 6.3 推荐增强：D435i + AprilTag

真实环境包含大片玻璃和相对规则的室内结构，单独依赖 LiDAR SLAM 容易受到反射和特征不足影响。推荐在哑光硬板上布置 AprilTag：

- 起点区：确定每次演示的绝对初始位姿。
- 上层平台：上楼后修正漂移。
- 下楼终点/舞蹈区：下楼后再次修正。

每个标签记录：

- ID。
- 实际边长。
- 在 `course` 坐标系下的六自由度位姿。
- 安装方式和复测日期。

融合流程：

```text
里程计作为连续运动预测
    + AprilTag 作为低频绝对位姿观测
    + SLAM 作为可选平地绝对观测
    → 输出 fused pose 和误差估计
```

原型可使用扩展卡尔曼滤波；如果最初只需要平面沙盘，也可以先融合 `x/y/yaw`，`z/roll/pitch` 保留里程计值。标签观测与预测差异超过门限、重投影误差过大或标签面积过小时必须拒绝该帧。

### 6.4 定位质量状态

| 状态 | 建议判据 | 网页行为 |
|---|---|---|
| `GOOD` | 最新遥测小于200ms，且最近1秒有可信绝对修正 | 正常颜色显示 |
| `ODOM_ONLY` | 里程计正常，但绝对修正超过1秒未更新 | 黄色提示，继续显示 |
| `DEGRADED` | 位姿跳变、协方差过大或传感器互相冲突 | 橙色提示，限制插值 |
| `LOST` | 超过500ms无新遥测，或所有来源无效 | 冻结最后位置并变灰 |

断流时不允许前端根据上一速度无限外推，避免制造机器人仍在运动的假象。

## 7. 数据桥与服务端实施

### 7.1 推荐技术栈

- PC2 Ubuntu / Jetson Linux 实际版本待清点。
- Python 3.8+。
- `unitree_sdk2_python`。
- CycloneDDS 0.10.2。
- FastAPI、Uvicorn、WebSocket。
- NumPy、SciPy 或 FilterPy。
- AprilTag 检测使用 OpenCV AprilTag、pupil-apriltags 或 ROS2 对应组件，最终选择由 PC2 当前系统决定。

真实机器人使用的 SDK 提交必须经过当前固件兼容性测试后固定，不应默认复用纯仿真文档中的旧提交。

### 7.2 内部线程/任务模型

```text
DDS callback
  只做字段复制、序号和时间戳记录
  写入 latest-state / 有界环形缓冲

pose-fusion task
  读取最新 odom、tag、slam
  进行时间对齐、异常值剔除和融合
  输出统一 TelemetryV1

websocket broadcaster (20Hz)
  读取最新 TelemetryV1
  向所有浏览器客户端广播

recorder
  按原始到达顺序保存 source + raw/fused 数据
```

DDS回调不得执行相机处理、磁盘写入、JSON序列化或网络发送。

### 7.3 HTTP/WebSocket接口

| 方法 | 路径 | 功能 | 是否可控制机器人 |
|---|---|---|---:|
| GET | `/health` | 服务、DDS、相机和数据年龄 | 否 |
| GET | `/api/inventory` | 脱敏后的机器人/服务版本 | 否 |
| GET | `/api/course` | 返回完整场地配置 | 否 |
| POST | `/api/calibrate-origin` | 把当前只读位姿设为沙盘起点 | 否 |
| POST | `/api/operator-event` | 标注开始上楼、下楼、舞蹈等事件 | 否 |
| POST | `/api/recording/start` | 开始遥测记录 | 否 |
| POST | `/api/recording/stop` | 停止遥测记录 | 否 |
| WS | `/ws/telemetry` | 20Hz统一遥测 | 否 |

第一版代码中不得依赖或导入运动控制 Client；通过静态检查确保没有 Publisher 指向 `lowcmd`、`user_lowcmd` 或其他控制话题。

统一 WebSocket 消息必须通过 [telemetry_message.schema.json](./telemetry_message.schema.json) 校验。

### 7.4 日志格式

至少保存：

```text
session.json                 会话元数据、版本、course hash、校准矩阵
raw_odom.jsonl               原始里程计
raw_lowstate.jsonl           低频关节/电量/IMU
raw_tag.jsonl                AprilTag观测
raw_slam.jsonl               SLAM观测和状态
fused_telemetry.jsonl        网页实际收到的数据
operator_events.jsonl        操作员阶段标记
```

后续如使用 ROS2，可额外记录 MCAP/rosbag2，但 JSONL 回放必须始终可用，避免网页测试依赖完整机器人环境。

## 8. 网页沙盘实施

### 8.1 推荐技术栈

- Vite + TypeScript。
- Three.js；团队熟悉 React 时可使用 React Three Fiber。
- Zod 或 Ajv 校验 WebSocket 消息。
- 静态构建后由 FastAPI 同端口提供，避免 CORS 和跨主机配置。

### 8.2 第一版视图

第一版采用轻量的2.5D/3D沙盘：

- 场地按 `course_parameters.yaml` 程序化生成。
- 楼梯逐级绘制，不能只用斜坡代替。
- 使用带朝向箭头的简化 G1 模型。
- 显示最近一段时间的轨迹线和全程轨迹。
- 显示当前 `x/y/z/yaw`、线速度、阶段、数据年龄和定位来源。
- 可切换俯视、斜视和跟随相机。
- `LOST` 状态时冻结模型并显示明显遮罩。

### 8.3 完整29DoF模型

第二版使用 `unitree_ros/robots/g1_description` 中与真机 `mode_machine` 完全对应的 29DoF URDF和mesh。不可因为已有旧 `g1_29dof.urdf` 就忽略腕部电机、髋部减速比和锁腰变体。

实现建议：

1. 使用 Three.js URDF Loader 加载模型。
2. 建立 DDS motor index 到 URDF joint name 的显式29项映射。
3. 每次启动先检查映射长度、重复项和缺失项。
4. 前端对关节角做约50～100ms平滑，不修改真实数据日志。
5. 基座使用融合位姿；各关节使用 `LowState.motor_state[i].q`。

### 8.4 阶段判定

阶段判定不得只依赖单个 x 阈值。建议组合：

- 机器人在测量路线中心线上的弧长 `s`。
- 当前沙盘地面标高。
- 基座 z 和垂直速度。
- 操作员事件标记。
- 真机动作状态，若当前固件可以可靠提供。

自动判定仅用于显示。舞蹈和楼梯控制不得因阶段判定自动触发。

## 9. 场地参数补录

所有场地参数集中在 [course_parameters.template.yaml](./course_parameters.template.yaml)。首次现场测量至少需要：

- 起点中心、朝向和地面物理标记。
- 起点到楼梯的中心线距离。
- 上楼实际级数。
- 每一级的独立高度、踏面、宽度、前缘位置和表面材料。
- 顶部平台标高、长宽、左右净空。
- 下楼实际级数及每一级独立尺寸。
- 下楼后直行长度。
- 舞蹈区中心、净空半径和地面材料。
- 玻璃、扶手、墙体和潜在碰撞物坐标。
- 防坠吊架覆盖范围、软垫和人员应急通道。

测量要求：

- 每个关键尺寸至少测两次。
- 级高和踏面不得只填平均值，应保留逐级尺寸。
- 检查上楼总高是否等于平台标高。
- 检查下楼总下降是否与最终地面标高一致。
- 现场图纸、测量照片和填写后的 YAML 一起纳入版本管理。

## 10. G1-EDU 真机清点

使用 [robot_and_service_inventory.template.yaml](./robot_and_service_inventory.template.yaml) 记录：

- `mode_machine`、29DoF结构、电机变体。
- 系统、运控、APP和SDK版本。
- PC2系统、网卡、地址和剩余空间。
- Mid360/Mid360S、D435i和外参状态。
- `ai_sport`、`State Estimator`、`lidar_driver`、`unitree_slam` 等服务版本。
- 所有只读话题能否收到、实际频率和消息类型。
- 当前固件 `GetActionList`、`GetMimicMotion` 的原始输出。
- 遥控急停、防坠吊架、软垫和现场责任人。

完成该清单前，只允许进行网络和只读数据探测，不进入低层控制。

## 11. 真实动作链设计

### 11.1 平地直行

第一阶段继续使用宇树手持遥控器和内置运控。数据桥仅订阅状态。这一阶段要完成：

- 静止5分钟稳定性测试。
- 直行1m、2m、完整平地路线测试。
- 10次起点重新校准和终点误差统计。
- 网页断开、重连和PC2服务重启测试。

### 11.2 上下楼必须作为独立研发项

宇树当前 G1 遥控说明明确提示普通行走模式未部署爬楼功能。现有 MuJoCo 通用速度策略在3.5cm保守台阶上的成功，不构成真实楼梯放行证据。

真实楼梯研发必须按以下顺序：

1. 填完真实场地逐级尺寸和材料。
2. 使用与实物结构匹配的 G1 模型重建场景。
3. 将楼梯尺寸、摩擦、机器人质量、质心、电机强度、观测噪声、指令延迟和初始横向/航向误差纳入随机化。
4. 基于 `unitree_rl_mjlab` Rough 类任务训练可遥控速度策略；没有合格专用 checkpoint 时不得用现有平地权重代替。
5. 上楼和下楼分别统计成功率、脚碰撞、滑移、最低基座高度、姿态峰值和关节/扭矩限制。
6. 建立独立 `real_g1_ctrl`，使用明确的真机编译配置、网络白名单、硬件版本检查和操作员解锁。
7. 如采用官方用户开发模式，切入和切出动作必须是标准站姿；自定义控制器使用 `rt/user_lowcmd`，不得与内置运控同时发指令。
8. 首次真机测试必须使用额定防坠吊架、软垫、至少两名现场人员和可触达的遥控阻尼急停。
9. 按“平地→低障碍→单级低台阶→单级实测台阶→多级上楼→多级下楼”逐级放行；任一级失败即回到仿真或参数调整。
10. 完成至少约定次数的重复成功后，才允许在完整演示路线使用。

网页项目不得提供“跳过放行”“强制开始楼梯”等功能。

### 11.3 舞蹈

当前固件是否自带完整全身舞蹈必须通过 `GetActionList`、`GetMimicMotion`、遥控按键贴纸和实际服务版本确认：

- 如果有官方内置舞蹈，优先由遥控器或受控的官方动作接口触发；网页只显示和记录。
- 如果没有，才考虑部署已验证的 `dance1_subject2` 自定义策略。
- 自定义舞蹈与内置行走之间的切换必须经过标准站姿和真机吊架测试。
- 舞蹈区净空、地面摩擦和人与机器人距离必须写入场地配置。

## 12. 实施阶段和完成定义

### P0：现场清点与测量

输入：G1-EDU真机、服务状态、场地。  
输出：填写完整的两份YAML、现场图和只读话题探测日志。

完成标准：

- 机器人结构和服务版本可追溯。
- 楼梯逐级尺寸无 `null`。
- 只读DDS话题消息类型和频率已实测。
- 未发送任何运动或电机控制指令。

### P1：仿真日志回放网页

输入：现有 MuJoCo `[telemetry]` 日志。  
输出：沙盘、机器人简模、轨迹、阶段、播放/暂停/倍速。

完成标准：

- 同一日志重复播放结果一致。
- 场地尺寸完全从配置加载。
- 所有消息通过 JSON Schema。

### P2：MuJoCo实时接入

输入：现有 `unitree_mujoco` 和控制器。  
输出：实时网页显示，不改变现有仿真安全参数。

完成标准：

- `lo / domain 1 / simulation-only`保持不变。
- 网页断开不影响仿真控制器。
- 20Hz输出稳定，断流可在500ms内显示。

### P3：G1-EDU平地只读接入

输入：PC2、真机只读DDS。  
输出：真机平地遥控时网页同步显示。

完成标准：

- 服务端没有控制Publisher和运动RPC依赖。
- 浏览器端到端延迟目标 P95 小于150ms。
- 连续30分钟无崩溃、无无界内存增长。
- 断开网页、重启网页、断开客户端均不影响机器人。

### P4：绝对定位修正

输入：AprilTag地图，SLAM可选。  
输出：融合位姿、误差估计和定位质量状态。

完成标准：

- 完成至少10次完整短路线重复测试。
- 记录纯里程计和融合结果，比较终点误差。
- 标签误识别和异常跳变不会直接污染输出。
- 楼梯或舞蹈期间绝对定位丢失时能安全退化为 `ODOM_ONLY`。

### P5：完整29DoF网页模型

输入：匹配真机 `mode_machine` 的 URDF和29关节数据。  
输出：基座与关节同步动画。

完成标准：

- 29项映射无缺失、重复或顺序错位。
- 静止站姿、抬臂和遥控行走画面与真机方向一致。
- 前端平滑不改变原始日志。

### P6：真实楼梯策略研发

此阶段单独立项。完成定义见 [ACCEPTANCE_CHECKLIST.md](./ACCEPTANCE_CHECKLIST.md) 的楼梯安全门；没有全部通过时，完整路线演示不包含真机楼梯。

## 13. 建议代码目录

```text
custom/
├── README.md
├── G1_EDU_SANDTABLE_LOCALIZATION_PLAN.md
├── robot_and_service_inventory.template.yaml
├── course_parameters.template.yaml
├── telemetry_message.schema.json
├── ACCEPTANCE_CHECKLIST.md
└── implementation/                  # 后续实施时创建
    ├── bridge/
    │   ├── g1_topics.py
    │   ├── message_adapter.py
    │   └── health.py
    ├── localization/
    │   ├── frames.py
    │   ├── origin_calibration.py
    │   ├── apriltag_source.py
    │   ├── slam_source.py
    │   └── pose_fusion.py
    ├── server/
    │   ├── app.py
    │   ├── websocket.py
    │   ├── recording.py
    │   └── replay.py
    ├── web/
    │   ├── src/
    │   └── public/models/
    ├── config/
    │   ├── course.yaml
    │   ├── robot.yaml
    │   └── tag_map.yaml
    └── tests/
        ├── fixtures/
        ├── test_frames.py
        ├── test_schema.py
        ├── test_replay.py
        └── test_stale_detection.py
```

## 14. 关键风险与处理

| 风险 | 后果 | 处理 |
|---|---|---|
| 真实楼梯与仿真尺寸不同 | 策略直接失败或摔倒 | 逐级实测、重建、重训，禁止照搬 |
| 玻璃导致雷达/视觉异常 | SLAM漂移或丢定位 | AprilTag哑光板、里程计退化、质量显示 |
| WSL/NAT导致DDS不稳定 | 网页断流 | 数据桥部署PC2，有线局域网访问 |
| G1硬件模型版本不匹配 | 网页关节错位；低层控制风险更高 | 清点 `mode_machine`，使用对应URDF/控制模型 |
| 网页意外获得控制能力 | 网络错误影响机器人 | 第一版不链接控制Client、不发布控制话题 |
| 内置运控和自定义策略冲突 | 抖动、失控 | 单一控制权、标准站姿切换、独立进程和放行 |
| 舞蹈动作在当前固件不存在 | 现场无法触发 | 预先导出动作列表，不硬编码未知动作ID |
| 定位断流后前端继续外推 | 屏幕显示虚假位置 | 500ms转 `LOST`，冻结最后位姿 |
| 场地配置仍有未知量 | 沙盘与实景不一致 | 启动时校验必填字段，正式模式拒绝 `null` |

## 15. 第一轮现场操作清单

第一次到场只做以下事项：

1. 填写机器人和服务清单。
2. 测量并填写真实场地配置。
3. 验证PC到PC2、PC2到雷达和运控PC的网络。
4. 运行只读话题探测，记录实际消息类型与频率。
5. 静止记录5分钟。
6. 遥控平地直行1m、2m各多次并记录，不接近楼梯。
7. 统计里程计距离、横漂和yaw漂移。
8. 检查D435i画面和计划中的AprilTag可见位置。
9. 导出当前可用动作列表。
10. 停止；不进行真机楼梯和自定义低层控制测试。

完成这一轮后，才确定第一版是否仅靠里程计即可满足展示精度，或必须立即加入AprilTag。

## 16. 官方参考

- G1硬件、PC2、Mid360、D435i及二次开发说明：<https://support.unitree.com/home/zh/G1_developer/about_G1>
- G1遥控、模式切换和楼梯警告：<https://support.unitree.com/home/zh/G1_developer/remote_control>
- G1里程计服务：<https://support.unitree.com/home/zh/G1_developer/odometer_service_interface>
- G1高层运动服务与用户开发模式：<https://support.unitree.com/home/zh/G1_developer/sport_services_interface>
- G1 LiDAR服务：<https://support.unitree.com/home/zh/G1_developer/lidar_services_interface>
- G1 SLAM导航服务：<https://support.unitree.com/home/zh/G1_developer/slam_navigation_services_interface>
- Unitree SDK2：<https://github.com/unitreerobotics/unitree_sdk2>
- Unitree SDK2 Python：<https://github.com/unitreerobotics/unitree_sdk2_python>
- G1 URDF/MJCF描述：<https://github.com/unitreerobotics/unitree_ros/tree/master/robots/g1_description>
- Unitree RL MjLab：<https://github.com/unitreerobotics/unitree_rl_mjlab>

## 17. 方案批准点

开始软件原型前需确认：

- G1-EDU 29DoF：已由用户确认。
- 第一版网页只读：按本方案执行。
- 场地尺寸：保持未知量，等待现场补录。
- 真机楼梯：独立研发和安全放行，不直接复用现有仿真策略。
- 定位主路线：里程计起步，AprilTag推荐，SLAM可选。

任何对以上五点的修改都应更新本文档、对应模板和验收清单后再实施。
