# G1 × Xiaomi MiMo V2.5 纯语音对话二次开发方案

> 文档日期：2026-08-27  
> 固定模型：`mimo-v2.5`、`mimo-v2.5-tts`  
> 目标设备：大众款 Unitree G1 真机  
> 功能边界：只进行人机语音对话，不控制机器人运动

## 0. 最终结论

本项目不采用“ASR → 文字大模型 → TTS”的三模型链路，也不采用实时语音到语音模型。已经确定的两款 MiMo 模型可以组成更短的两模型链路：

```text
G1 麦克风 16 kHz PCM16
  → 本地 VAD 切分出一轮完整语音
  → 封装为内存 WAV、Base64 编码
  → mimo-v2.5：直接听懂当前音频并生成回答文本
  → mimo-v2.5-tts：把回答文本流式合成为语音
  → 24 kHz PCM16LE 流式重采样为 16 kHz PCM16LE
  → G1 AudioClient.PlayStream
  → G1 扬声器
```

`mimo-v2.5` 同时承担“理解用户当前语音”和“生成对话回答”两项工作，不再单独调用 `mimo-v2.5-asr`，也不需要另一个文字大模型。为了保留可读的多轮历史，每轮让它返回结构化结果：

```json
{
  "heard_speech": true,
  "transcript": "用户本轮说的话",
  "reply": "G1 本轮应该说出的回答"
}
```

`transcript` 只用于对话历史、调试和字幕；真正送入 TTS 的是 `reply`。

必须注意：`mimo-v2.5` 的音频理解接口接收的是一段完整的 WAV/MP3 等音频文件，并不是持续接收原始麦克风帧的实时 WebSocket。因此第一版应设计成稳定的半双工轮次对话：用户说完一轮，G1 思考并回答；G1 播放时暂停接受新一轮输入。

## 1. 范围与安全边界

### 1.1 本期实现

- 使用 G1 自带麦克风收音。
- 自动判断用户开始和结束说话。
- 使用 `mimo-v2.5` 理解音频并生成简短回答文本。
- 使用 `mimo-v2.5-tts` 流式生成回答语音。
- 使用 G1 自带扬声器播放回答。
- 保存有限长度的文字对话历史。
- 支持断网、限流、超时、无效音频和 JSON 异常降级。
- 以独立 Linux 服务部署，支持开机启动和自动重启。

### 1.2 本期明确不实现

- 不控制机器人行走、舞蹈、手臂、腰部或任何关节。
- 不导入 `SportClient`、`LocoClient`、`LowCmd` 或运动策略模块。
- 不发布 `rt/lowcmd`、运动控制 DDS Topic 或动作指令。
- 不向 MiMo 注册任何运动工具、函数调用或执行器。
- 不与现有 29DoF MuJoCo 控制器共进程运行。
- 第一版不支持 G1 说话时被人打断；全双工打断需要声学回声消除，另列为后续功能。
- 第一版不做唤醒词；服务进入 `LISTENING` 后直接使用 VAD 检测人声。

安全隔离必须由代码和进程边界保证，不能只依赖系统提示词。语音工程只允许依赖 Unitree 的 `AudioClient` 和麦克风 UDP 接收代码。

建议在 CI 或交付前执行静态检查：

```bash
rg -n "SportClient|LocoClient|LowCmd|rt/lowcmd|sportmodestate" g1_voice
```

预期无任何匹配。

## 2. 已固定的接口与音频格式

| 环节 | 输入 | 输出 | 固定要求 |
|---|---|---|---|
| G1 麦克风 | G1 硬件 | 原始 PCM | `16 kHz`、单声道、signed PCM16 little-endian |
| 本地分段 | 连续 PCM | 单轮 PCM | 20 ms VAD 帧，保留前置音频 |
| MiMo 音频理解 | Base64 WAV | JSON 文本 | 模型固定 `mimo-v2.5` |
| MiMo TTS | 回答文本 | 流式 PCM | 模型固定 `mimo-v2.5-tts`，`24 kHz`、单声道、PCM16LE |
| 重采样 | 24 kHz PCM16 | 16 kHz PCM16 | 必须使用一个持续到本轮结束的有状态重采样器 |
| G1 扬声器 | 16 kHz PCM16 | 声音 | `AudioClient.PlayStream(app_name, stream_id, pcm_data)` |

Unitree 官方 G1 C++ 音频示例使用组播 `239.168.123.161:5555`，按 `16000 × 2` 字节/秒接收麦克风数据；Python 官方播放示例拒绝非 16 kHz 单声道 WAV。MiMo 官方说明 `mimo-v2.5` 支持音频输入和文本输出，`mimo-v2.5-tts` 流式输出为 24 kHz PCM16LE 单声道。

不要使用 G1 的 `rt/audio_msg` 板载 ASR 结果作为本方案的输入；本方案直接使用麦克风原始 PCM。

## 3. 系统架构

```text
┌──────────────────────── G1 内部网络 ────────────────────────┐
│                                                             │
│  G1 麦克风                                                  │
│      │  UDP multicast 239.168.123.161:5555                 │
│      ▼                                                      │
│  MicReceiver → FrameBuffer → WebRTC VAD → UtteranceQueue    │
│                                      │                      │
│                                      ▼                      │
│                               DialogueManager               │
│                                      │ HTTPS                │
└──────────────────────────────────────┼──────────────────────┘
                                       ▼
                            Xiaomi MiMo API
                         ┌─────────────────────┐
                         │ mimo-v2.5           │
                         │ audio → JSON text   │
                         └──────────┬──────────┘
                                    │ reply
                         ┌──────────▼──────────┐
                         │ mimo-v2.5-tts       │
                         │ text → 24 kHz PCM   │
                         └──────────┬──────────┘
                                    │ streamed chunks
┌───────────────────────────────────┼──────────────────────────┐
│                                   ▼                          │
│  StreamingResampler → SpeakerQueue → AudioClient.PlayStream │
│                                             │                │
│                                             ▼                │
│                                         G1 扬声器            │
└──────────────────────── G1 内部网络 ────────────────────────┘
```

生产实现使用一个 Python 主进程即可，但每个硬件或网络对象必须只有一个所有者：

- `MicReceiver` 独占 UDP socket。
- `DialogueWorker` 独占 MiMo 对话请求。
- `TtsSpeakerWorker` 独占 MiMo TTS 流和 Unitree `AudioClient`。
- 线程或协程之间只通过有界队列传递不可变的 `bytes` 或数据类对象。

不要让多个线程同时调用同一个 `AudioClient`。

## 4. 部署位置和网络拓扑

### 4.1 首选位置

首选把语音服务部署在能够同时访问以下两张网络的 Linux 计算机上：

1. G1 内部网络：具有 `192.168.123.x` 地址，用于麦克风组播和 `AudioClient`。
2. 互联网出口：Wi-Fi、4G/5G 或另一张以太网卡，用于访问 `api.xiaomimimo.com`。

可以是 G1 PC2，也可以是外接 Ubuntu 小主机/笔记本。若 PC2 不方便安装 Python 依赖、不能稳定访问互联网或固件限制较多，外接双网卡 Ubuntu 主机更容易调试。

现有 Windows/macOS MuJoCo 环境只用于仿真，不适合作为最终真机语音服务。音频验收必须在连接真实 G1 的 Linux 上完成。

### 4.2 部署前只读检查

```bash
uname -a
python3 --version
ip -br addr
ip route
ip route get 239.168.123.161
getent ahosts api.xiaomimimo.com
curl -I --connect-timeout 5 https://api.xiaomimimo.com
```

记录两项配置，不要在代码中猜测：

```text
G1_IFACE=<连接 G1 的真实网卡名>
G1_LOCAL_IP=<该网卡上的 192.168.123.x 地址>
```

麦克风 socket 加入组播时必须显式使用 `G1_LOCAL_IP`；Unitree DDS 初始化必须显式使用 `G1_IFACE`。默认互联网路由应走另一张可上网的网卡。不要自动修改路由表；发现路由不正确时先报告实际拓扑，再由现场人员确认静态路由。

## 5. 对话状态机

第一版采用严格半双工：

```text
STARTING
   │ 初始化成功
   ▼
LISTENING ──检测到人声──▶ RECORDING
   ▲                         │ 连续静音 700 ms
   │                         ▼
COOLDOWN ◀────────────── SPEAKING
   ▲                         ▲
   │                         │ 收到首段 TTS 音频
   │                     SYNTHESIZING
   │                         ▲
   │                         │ 获得 reply
   └──────────────────── THINKING
```

所有状态都可以进入 `ERROR_RECOVERY`；恢复后清空旧的音频和队列，重新进入 `LISTENING`。

各状态行为：

| 状态 | 麦克风 | MiMo 请求 | 扬声器 |
|---|---|---|---|
| `LISTENING` | 接收、进入前置环形缓冲 | 无 | 静音 |
| `RECORDING` | 收集当前轮次 | 无 | 静音 |
| `THINKING` | 接收但丢弃，不生成新轮次 | `mimo-v2.5` | 静音 |
| `SYNTHESIZING` | 接收但丢弃 | `mimo-v2.5-tts` | 等待首块 |
| `SPEAKING` | 接收但丢弃 | TTS 流仍可能进行 | 播放 |
| `COOLDOWN` | 丢弃 300 ms | 无 | 已结束 |

播放结束后的 `COOLDOWN` 用于排除扬声器和房间混响尾音。初始值 300 ms，现场回声大时可以提高到 500 ms。

## 6. 推荐工程目录

本仓库继续保持文档交接性质。实际机器人代码建议建立独立工程，例如目标机 `/opt/g1-voice`：

```text
g1-voice/
├── pyproject.toml
├── requirements.lock
├── .env.example
├── README.md
├── assets/
│   ├── network_error_16k.pcm
│   ├── not_heard_16k.pcm
│   └── startup_16k.pcm
├── g1_voice/
│   ├── __init__.py
│   ├── __main__.py
│   ├── app.py
│   ├── config.py
│   ├── models.py
│   ├── state_machine.py
│   ├── audio/
│   │   ├── g1_mic.py
│   │   ├── vad.py
│   │   ├── wav_codec.py
│   │   ├── resampler.py
│   │   └── g1_speaker.py
│   ├── providers/
│   │   ├── mimo_dialogue.py
│   │   └── mimo_tts.py
│   ├── conversation/
│   │   ├── history.py
│   │   └── prompts.py
│   └── observability/
│       ├── logging.py
│       └── metrics.py
├── tests/
│   ├── fixtures/
│   ├── test_vad.py
│   ├── test_wav_codec.py
│   ├── test_mimo_response.py
│   ├── test_resampler.py
│   └── test_state_machine.py
└── deploy/
    ├── g1-voice.service
    └── g1-voice.env.example
```

## 7. 环境和依赖

建议 Python 3.10 或 3.11，使用独立虚拟环境：

```bash
sudo apt-get update
sudo apt-get install -y python3-venv ffmpeg

python3 -m venv /opt/g1-voice/.venv
source /opt/g1-voice/.venv/bin/activate
python -m pip install -U pip
```

应用层建议依赖：

```text
openai                 # 调用 MiMo 的 OpenAI-compatible API
numpy                  # PCM 数组处理
soxr                   # 有状态高质量流式重采样
webrtcvad-wheels       # 轻量 VAD；若目标架构无 wheel，再评估源码构建
jsonschema             # 校验 mimo-v2.5 返回结构
pydantic-settings      # 配置解析和启动校验
```

调试期可增加 `soundfile`，但生产主链路不需要把语音写入磁盘。

Unitree SDK 按官方 `unitree_sdk2_python` README 安装。其 CycloneDDS 版本要求与安装方式必须跟随官方仓库，不能随意升级到最新大版本。完成真机验收后再冻结全部版本：

```bash
python -m pip freeze > requirements.lock
```

## 8. 配置和密钥

开发配置示例：

```dotenv
# G1 音频网络
G1_IFACE=eth0
G1_LOCAL_IP=192.168.123.xxx
G1_MIC_GROUP=239.168.123.161
G1_MIC_PORT=5555
G1_AUDIO_APP_NAME=g1-dialogue
G1_VOLUME=70

# 固定格式
G1_SAMPLE_RATE=16000
G1_CHANNELS=1
G1_SAMPLE_WIDTH=2
MIMO_TTS_SAMPLE_RATE=24000

# MiMo
MIMO_API_BASE=https://api.xiaomimimo.com/v1
MIMO_API_KEY=<只放在目标机，不提交 Git>
MIMO_DIALOGUE_MODEL=mimo-v2.5
MIMO_TTS_MODEL=mimo-v2.5-tts
MIMO_TTS_VOICE=mimo_default

# VAD
VAD_FRAME_MS=20
VAD_AGGRESSIVENESS=2
VAD_PRE_ROLL_MS=400
VAD_END_SILENCE_MS=700
VAD_MIN_SPEECH_MS=300
VAD_MAX_UTTERANCE_MS=20000

# 对话
MAX_HISTORY_TURNS=8
MAX_REPLY_CHARS=80
POST_PLAYBACK_COOLDOWN_MS=300
MIMO_DIALOGUE_TIMEOUT_S=20
MIMO_TTS_TIMEOUT_S=20

# 隐私与调试
SAVE_RAW_AUDIO=false
LOG_TRANSCRIPT=false
LOG_LEVEL=INFO
```

生产环境使用 `/etc/g1-voice.env`，权限设为 `0600`。启动日志只能显示“API key 已配置/未配置”，绝不打印 key、请求头、Base64 音频或完整 API 请求体。

## 9. 分阶段实施计划

必须逐阶段通过验收再继续，避免把 G1 固件、组播、MiMo 鉴权、TTS 和播放问题混在一起排查。

### P0：网络和进程安全基线

目标：确认部署主机同时可访问 G1 和 MiMo，且没有运动控制进程被本方案启动。

检查：

```bash
ip -br addr
ip route get 239.168.123.161
curl -I --connect-timeout 5 https://api.xiaomimimo.com
pgrep -a g1_ctrl || true
```

通过条件：

- 存在明确的 `G1_IFACE` 和 `G1_LOCAL_IP`。
- MiMo 域名能够解析并建立 TLS 连接。
- 本语音服务启动脚本中没有任何控制器命令。

### P1：G1 麦克风和扬声器独立验收

#### P1.1 扬声器

生成一秒 440 Hz、16 kHz 单声道 PCM WAV：

```bash
ffmpeg -f lavfi -i "sine=frequency=440:duration=1" \
  -ar 16000 -ac 1 -c:a pcm_s16le /tmp/g1_test.wav
```

运行 Unitree 官方示例：

```bash
python unitree_sdk2_python/example/g1/audio/g1_audio_client_play_wav.py \
  "$G1_IFACE" /tmp/g1_test.wav
```

通过条件：声音清楚、音量正常、无 RPC 错误。

#### P1.2 麦克风

先确认组播包存在：

```bash
sudo tcpdump -ni "$G1_IFACE" \
  'udp and dst host 239.168.123.161 and dst port 5555' -c 10
```

使用官方 C++ 示例或独立测试脚本录制 5 秒，保存为 16 kHz 单声道 PCM16 WAV。检查：

- 接收字节数接近 `5 × 16000 × 2 = 160000` 字节。
- 字节长度为偶数。
- 数据不全部为零。
- 静音和说话时 RMS 有明显差异。
- 回放能够听懂讲话内容。

不得假设每个 UDP 数据报固定多大；接收后统一放入 byte buffer，再按 20 ms 帧切分。

若数据全零或完全没有包，先解决固件/voice service/网卡组播问题。Unitree 官方仓库曾有用户报告部分 G1 状态下组播数据全零或超时；在麦克风测试通过前不要继续调 MiMo。无法短期解决时，可临时用接在部署主机上的 USB 麦克风推进 P2-P4，但最终仍需回到 G1 麦克风验收。

### P2：MiMo 两模型离线闭环

目标：使用 P1 保存的 WAV 完成一次不依赖实时线程的闭环。

步骤：

1. 把 WAV Base64 编码后发送给 `mimo-v2.5`。
2. 校验返回 JSON 的 `heard_speech`、`transcript`、`reply`。
3. 把 `reply` 发送给 `mimo-v2.5-tts`。
4. 把流式 TTS 输出先完整保存为 `/tmp/reply_24k.pcm`。
5. 离线转换为 G1 格式：

```bash
ffmpeg -f s16le -ar 24000 -ac 1 -i /tmp/reply_24k.pcm \
  -ar 16000 -ac 1 -c:a pcm_s16le /tmp/reply_16k.wav
```

6. 用 P1 的官方播放示例播放 `/tmp/reply_16k.wav`。

通过条件：

- `transcript` 基本忠实反映原话。
- `reply` 是回答，而不是单纯复述。
- TTS 内容与 `reply` 一致。
- 转换后播放速度、音调、字词都正常。

### P3：本地 VAD 和自动轮次

目标：不用按键，由 G1 麦克风自动切出一句完整语音。

WebRTC VAD 只接受 10/20/30 ms PCM 帧。固定使用 20 ms：

```text
16000 samples/s × 0.020 s × 2 bytes = 640 bytes/frame
```

推荐算法：

1. `LISTENING` 时维护 400 ms 环形缓冲，即最近 20 帧。
2. 最近 5 帧中至少 3 帧为人声时进入 `RECORDING`。
3. 把前置环形缓冲一并复制到当前轮次，避免切掉第一个字。
4. `RECORDING` 中累计连续 700 ms 非人声后结束，即 35 帧。
5. 小于 300 ms 的录音当成瞬态噪声丢弃。
6. 超过 20 秒强制结束并提交，防止持续噪声导致无限缓冲。
7. 对每轮 PCM 计算 peak、RMS、时长；只记录数值，不记录原始内容。

通过条件：连续进行 20 次不同长度的说话测试，首字和末字不被频繁截断，敲击、脚步和短促风扇噪声不会大量触发请求。

### P4：在线半双工闭环

目标：完成自动“听 → 想 → 说”。

核心规则：

- `LISTENING/RECORDING` 之外不允许生成新轮次。
- `THINKING/SYNTHESIZING/SPEAKING/COOLDOWN` 中收到的麦克风数据直接丢弃。
- 每轮使用唯一 `turn_id` 和 `stream_id`。
- TTS 或播放失败时立即清空本轮队列，不能把迟到音频播放到下一轮。
- 扬声器队列必须有界，建议最多缓存 1 秒 16 kHz PCM，即 32000 字节。

通过条件：连续 20 轮对话不出现机器人听到自己声音后自问自答，不出现旧回答串入下一轮。

### P5：服务化、可靠性和隐私

目标：30 分钟稳定运行，断网后可恢复。

- systemd 单实例运行。
- MiMo 401/403 不重试，进入配置错误状态。
- 429、连接重置和 5xx 使用有限指数退避。
- 同一轮总重试时间不超过 6 秒；超过后播放本地缓存的网络错误提示。
- 默认不保存原始语音，也不记录转录文本。
- 使用 journald 记录阶段耗时、状态和错误码。
- 进程退出或异常时调用 `PlayStop(app_name)`，防止遗留播放。

### P6：可选的全双工打断

只有 P5 稳定后才考虑。G1 扬声器离麦克风很近，仅仅在播放时重新打开 VAD 会把机器人自己的声音判定为人声。要实现自然打断，必须引入 WebRTC AEC3 或等效声学回声消除，并把以下两路同时提供给 AEC：

- near-end：G1 麦克风 PCM。
- far-end：实际送入 G1 扬声器的 16 kHz PCM。

检测到真实用户插话时才执行：停止 G1 播放、清空 speaker queue、取消 TTS HTTP 流、丢弃旧 `turn_id`、开始新轮次。此功能不属于首版完成条件。

## 10. G1 麦克风接收实现规格

Python 接收器的核心行为：

```python
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 20)
sock.bind(("", config.g1_mic_port))

mreq = struct.pack(
    "=4s4s",
    socket.inet_aton(config.g1_mic_group),
    socket.inet_aton(config.g1_local_ip),
)
sock.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, mreq)
sock.settimeout(1.0)
```

要求：

- 启动时检查 `G1_LOCAL_IP` 确实存在于本机网卡。
- `recvfrom()` 返回的数据先追加到 byte buffer。
- 只从 buffer 头部切出 640 字节 VAD 帧；不足一帧的尾部留待下一包。
- 收到奇数字节长度时记录协议异常，并把最后一个字节留到下一包，不能静默错位。
- 1 秒没有包记一次健康告警；连续 5 秒没有包进入恢复状态。
- 每 10 秒计算一次包速率、字节速率、零样本比例和 RMS。
- 不在 UDP 接收线程中做 Base64、HTTP、JSON 或 TTS。

## 11. WAV 内存封装

MiMo 接收完整音频文件，因此将当前轮 PCM 在内存中封装成标准 PCM WAV，不需要先写临时文件：

```python
def pcm16_to_wav_bytes(pcm: bytes) -> bytes:
    if len(pcm) % 2:
        raise ValueError("PCM16 byte length must be even")

    buffer = io.BytesIO()
    with wave.open(buffer, "wb") as wav_file:
        wav_file.setnchannels(1)
        wav_file.setsampwidth(2)
        wav_file.setframerate(16000)
        wav_file.writeframes(pcm)
    return buffer.getvalue()
```

20 秒 PCM 只有约 640 KB，Base64 后约 853 KB，远低于 MiMo 音频理解接口限制。仍应保留 20 秒上限，主要目的是控制交互时延，而不是文件大小。

## 12. `mimo-v2.5` 对话调用规格

### 12.1 固定提示词

```text
你是部署在宇树 G1 机器人上的中文语音助手。
你只能与人进行自然对话，不能控制机器人的行走、关节、舞蹈或任何物理动作。
请理解当前音频，并结合提供的文字对话历史直接回答用户。

只返回一个合法 JSON 对象，不要输出 Markdown、代码块或 JSON 以外的说明：
{
  "heard_speech": boolean,
  "transcript": string,
  "reply": string
}

规则：
1. transcript 忠实记录当前清晰可辨的人声。
2. reply 是对用户的自然回答，不是简单复述 transcript。
3. reply 使用口语化普通话，通常 1 到 3 句，不超过 80 个汉字。
4. 如果没有清晰人声，heard_speech=false，transcript=""，reply=""。
5. 用户要求控制机器人动作时，说明你只能对话，但不要产生任何动作指令。
6. 不确定时明确说明，不编造事实。
```

### 12.2 请求骨架

```python
client = OpenAI(
    api_key=config.mimo_api_key,
    base_url="https://api.xiaomimimo.com/v1",
    timeout=config.mimo_dialogue_timeout_s,
    max_retries=0,  # 由应用统一决定本轮是否重试
)

audio_data_url = "data:audio/wav;base64," + base64.b64encode(wav_bytes).decode()

messages = [
    {"role": "system", "content": SYSTEM_PROMPT},
    *history.as_messages(),
    {
        "role": "user",
        "content": [
            {
                "type": "input_audio",
                "input_audio": {"data": audio_data_url},
            },
            {
                "type": "text",
                "text": "请听懂这段当前轮语音，并按约定 JSON 直接回答。",
            },
        ],
    },
]

response = client.chat.completions.create(
    model="mimo-v2.5",
    messages=messages,
    response_format={"type": "json_object"},
    max_completion_tokens=256,
    extra_body={"thinking": {"type": "disabled"}},
)
```

语音闲聊优先低时延，因此显式关闭 thinking。厂商扩展参数放在 `extra_body`，避免 OpenAI Python SDK 因未知关键字而报错。

### 12.3 响应校验

`json_object` 只保证 JSON 语法，不保证字段完全正确。应用层必须校验：

```json
{
  "type": "object",
  "properties": {
    "heard_speech": {"type": "boolean"},
    "transcript": {"type": "string", "maxLength": 1000},
    "reply": {"type": "string", "maxLength": 300}
  },
  "required": ["heard_speech", "transcript", "reply"],
  "additionalProperties": false
}
```

业务层再执行：

- `heard_speech=false`：不调用 TTS，直接回到 `LISTENING`。
- `heard_speech=true` 但 `reply` 为空：使用本地“我刚才没有听清”提示。
- `reply` 超过配置长度：按句子边界截断，不在一个汉字中间截断 UTF-8。
- JSON 无法解析或 Schema 不通过：同一轮最多重试一次；仍失败则降级，不无限重试。

## 13. 文字对话历史

每轮只保存文字，不保存旧 Base64 音频：

```python
history.append_user(result.transcript)
history.append_assistant(result.reply)
```

规则：

- 内存中保留最近 8 轮 user/assistant 对话。
- system prompt 永远单独注入，不进入可裁剪历史。
- 超过 8 轮时直接丢弃最早轮次即可；首版不需要额外总结模型。
- 服务重启默认清空历史，避免跨人员串话。
- 如果未来要持久化历史，必须先定义用户告知、保留周期和删除机制。
- 不把 TTS 风格提示写进对话历史。

## 14. `mimo-v2.5-tts` 调用规格

目标文本必须放在 `assistant` 消息中；`user` 消息用于描述声音风格。首版使用固定预置音色 `mimo_default`，避免每轮音色漂移。

```python
stream = client.chat.completions.create(
    model="mimo-v2.5-tts",
    messages=[
        {
            "role": "user",
            "content": (
                "请使用自然、友好、清晰的普通话，像面对面交流。"
                "语速中等，不使用夸张播音腔，不添加原文之外的内容。"
            ),
        },
        {"role": "assistant", "content": reply_text},
    ],
    audio={"format": "pcm16", "voice": config.mimo_tts_voice},
    stream=True,
)

for chunk in stream:
    if not chunk.choices:
        continue
    audio = getattr(chunk.choices[0].delta, "audio", None)
    if audio:
        pcm24 = base64.b64decode(audio["data"])
        yield pcm24
```

实现必须容忍 SDK 将 `audio` 返回为普通字典或对象；先做类型检查再取 `data`。每个 Base64 块解码后都应为偶数字节，奇数尾字节暂存在下一块之前拼接。

TTS 请求的 `stream=True` 表示输出音频流式返回；它不改变前面的 `mimo-v2.5` 音频输入仍需整段上传这一事实。

## 15. 流式重采样和 G1 播放

### 15.1 重采样

为每一轮回答创建一个重采样会话：

```text
输入：24 kHz、mono、PCM16LE
输出：16 kHz、mono、PCM16LE
```

要求：

- 同一轮所有 TTS chunk 共用一个有状态 resampler。
- 只在收到整轮结束标志时 flush。
- 不能对每个 API chunk 单独调用一次无状态转换，否则块边界可能产生爆音、丢样本和时间漂移。
- 每轮结束后销毁 resampler，下一轮重新创建。
- 测试 10 秒音频时，输出样本数应接近输入样本数的 `2/3`，允许滤波器尾部有极小差异。

### 15.2 G1 扬声器

初始化：

```python
ChannelFactoryInitialize(0, config.g1_iface)

audio_client = AudioClient()
audio_client.SetTimeout(10.0)
audio_client.Init()
audio_client.SetVolume(config.g1_volume)
```

每轮使用：

```python
app_name = "g1-dialogue"
stream_id = turn_id
code, _ = audio_client.PlayStream(app_name, stream_id, pcm16_chunk)
```

发送策略：

- 起始建议累计 160 ms 再发送：`16000 × 0.160 × 2 = 5120` 字节。
- 块大小可在真机上于 80–320 ms 范围调优，不能写死地假设厂商服务的最优值。
- 16 kHz 单声道 PCM16 的字节率是 32000 bytes/s。
- 使用 `time.monotonic()` 按已发送音频时长控制节奏，目标保持 0.2–0.5 秒的扬声器前向缓冲。
- 本地 speaker queue 上限为 1 秒；超过上限说明上游过快，应暂停读取 TTS 或丢弃整轮并报错，不能无限堆积。
- 同一回答的所有块使用相同 `stream_id`。
- 正常结束时先确保最后一块已经按时间播放，再进入 `COOLDOWN`；异常或取消时立即调用 `PlayStop(app_name)`。

Unitree 官方示例默认使用较大的 3 秒块，适合文件播放但首包延迟高。本项目为对话场景缩小块大小，必须通过实际 G1 测试确认 RPC 开销、是否爆音和缓存行为。

## 16. 主循环伪代码

```python
async def run_dialogue(app):
    while not app.stopping:
        app.state.set("LISTENING")
        utterance = await app.vad.next_utterance()

        if not utterance.is_valid:
            continue

        turn = Turn.new(utterance)
        app.state.set("THINKING")

        try:
            result = await app.dialogue.ask(
                pcm16=utterance.pcm,
                history=app.history,
                turn_id=turn.id,
            )
        except RecoverableMimoError:
            await app.speaker.play_local_asset("network_error_16k.pcm")
            await app.cooldown()
            continue

        if not result.heard_speech:
            continue

        app.history.add(result.transcript, result.reply)
        app.state.set("SYNTHESIZING")

        try:
            async for pcm24 in app.tts.stream(result.reply, turn.id):
                pcm16 = app.resampler.process(pcm24)
                if pcm16:
                    app.state.set("SPEAKING")
                    await app.speaker.enqueue(turn.id, pcm16)

            tail = app.resampler.finish()
            await app.speaker.enqueue(turn.id, tail)
            await app.speaker.drain(turn.id)
        except Exception:
            await app.speaker.stop_current()
            await app.speaker.play_local_asset("network_error_16k.pcm")

        await app.cooldown(milliseconds=300)
```

需要为 `turn_id` 做代际校验：任何迟到的 HTTP/TTS chunk 如果不属于当前轮，立即丢弃，防止旧回答在新轮次播放。

## 17. 超时、重试和降级

| 故障 | 行为 | 是否重试 |
|---|---|---|
| 麦克风 1 秒无包 | 健康告警，继续等待 | 否 |
| 麦克风 5 秒无包 | 重建 UDP socket | 最多持续恢复，不生成空轮次 |
| PCM 全零/近零 | 丢弃本轮并记录指标 | 否 |
| MiMo 401/403 | 停止请求，配置错误 | 否 |
| MiMo 429 | 0.5、1、2 秒退避 | 本轮总时间不超过 6 秒 |
| MiMo 5xx/连接重置 | 有限退避 | 最多 2 次 |
| `mimo-v2.5` JSON 无效 | 强化 JSON 提示重试 | 最多 1 次 |
| TTS 流中断 | 停止当前播放，清队列 | 最多重新合成 1 次；未播放内容才可重试 |
| `PlayStream` 非零返回码 | `PlayStop` 并清队列 | 不重放旧块 |
| speaker queue 超上限 | 取消整轮并告警 | 否 |

本地预生成三段 16 kHz PCM 提示，确保云端不可用时仍能给用户反馈：

- “网络连接暂时不可用，请稍后再试。”
- “我刚才没有听清，请再说一遍。”
- 启动成功提示音或一句简短欢迎语。

这些资产在部署时生成并校验格式，运行时不依赖云端。

## 18. 日志、指标和隐私

每轮生成随机 `turn_id`，记录以下时间戳：

```text
t_vad_start
t_vad_end
t_mimo_request_start
t_mimo_response_done
t_tts_request_start
t_tts_first_audio
t_speaker_first_chunk
t_speaker_done
```

计算：

- `vad_end → mimo_done`
- `mimo_done → tts_first_audio`
- `vad_end → speaker_first_chunk`，即用户感知首响延迟
- 本轮录音时长、TTS 音频时长、speaker queue 峰值
- UDP 字节率、零样本比例、MiMo 状态码、重试次数

日志示例只记录元数据：

```text
turn=7f2a state=done utterance_ms=2840 mimo_ms=930 tts_first_ms=410 first_sound_ms=1510
```

默认禁止：

- 保存原始 WAV/PCM。
- 记录 Base64 音频。
- 记录 API key 和请求头。
- 记录完整 transcript/reply。

只有现场调试明确开启 `SAVE_RAW_AUDIO=true` 时才保存音频，并写入受限的临时目录，设置容量和保留时间；调试结束立即关闭和清理。部署场所应明确告知用户语音会发送到云端 MiMo 服务处理。

## 19. systemd 服务建议

完成手动验收后再服务化：

```ini
[Unit]
Description=Unitree G1 MiMo Voice Dialogue
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=g1voice
Group=g1voice
WorkingDirectory=/opt/g1-voice
EnvironmentFile=/etc/g1-voice.env
ExecStart=/opt/g1-voice/.venv/bin/python -m g1_voice
Restart=on-failure
RestartSec=3
TimeoutStopSec=10
KillSignal=SIGINT

NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/var/lib/g1-voice

[Install]
WantedBy=multi-user.target
```

首次部署先不启用过强的 systemd 网络或设备隔离，确认 CycloneDDS、组播和 `AudioClient` 正常后再逐项加固。停止信号处理必须：停止读取新轮次、取消 HTTP 流、调用 `PlayStop`、关闭 UDP socket，再退出。

## 20. 验收矩阵

### 20.1 单元测试

- PCM 长度奇偶、20 ms 帧切分和跨 UDP 包拼接。
- WAV 头字段：1 channel、16 kHz、16-bit PCM。
- VAD 前置缓冲、最短语音、结束静音和 20 秒上限。
- MiMo JSON 正常、字段缺失、额外字段、超长字段和非法 JSON。
- 24 kHz → 16 kHz 重采样时长和连续性。
- 状态机不允许从 `SPEAKING` 直接产生新轮次。
- 迟到 `turn_id` 的 TTS chunk 必须被丢弃。

### 20.2 API 集成测试

- 普通话短句、长句、问句。
- 中英文混合。
- 空白 WAV、全零 WAV、只有背景噪声。
- `mimo-v2.5` 返回的是回答而不是只转写。
- `mimo-v2.5-tts` 输出可连续拼接的 24 kHz PCM16LE。
- 人为注入 401、429、超时、断流和 JSON 错误。

### 20.3 真机验收

| 项目 | 通过标准 |
|---|---|
| 麦克风 | 连续 5 秒数据非零，说话 RMS 明显高于静音 |
| 扬声器 | 官方 16 kHz 测试音清楚，无 RPC 错误 |
| 单轮闭环 | transcript 基本正确，reply 合理，TTS 内容一致 |
| 连续对话 | 20 轮无自问自答、无旧回答串轮 |
| 延迟 | 初版目标：`vad_end → first_sound` P50 ≤ 3.5 秒，P95 ≤ 6 秒；实测记录，不伪报 |
| 长稳 | 连续 30 分钟，内存和队列不持续增长 |
| 断网 | 恢复网络后服务自动恢复，不播放过期回答 |
| 隐私 | 默认无 WAV/PCM/Base64/转录落盘 |
| 安全 | 无运动依赖、运动 Topic、动作工具或控制器进程 |

上述延迟是工程目标，不是厂商 SLA。需要分别记录 MiMo 理解、TTS 首包和 G1 播放三段耗时，才能判断优化位置。

## 21. 常见问题定位顺序

### 完全收不到麦克风包

1. `ip -br addr` 核对 `G1_LOCAL_IP`。
2. `tcpdump` 核对组播是否到达指定网卡。
3. 核对是否加入 `239.168.123.161:5555`。
4. 核对 G1 固件、板载 voice service 和当前语音模式。
5. 临时 USB 麦克风只用于隔离故障，不代表 G1 麦克风验收通过。

### 收到包但内容全零

先保存 5 秒原始样本并计算零样本比例，排除字节序或错误网卡；若确实接近 100% 零，优先查 G1 firmware/voice service 状态，不要修改 MiMo 代码。

### MiMo 能转写但不回答

- 确认调用的是 `mimo-v2.5` 而不是 `mimo-v2.5-asr`。
- 当前音频 content 后必须附加“直接回答”的文本指令。
- system prompt 明确区分 `transcript` 和 `reply`。
- 显式关闭 thinking，并读取 `message.content`。

### TTS 音速或音调异常

- 确认 MiMo 输出按 24 kHz PCM16LE 解释。
- 确认 G1 输入已经重采样为 16 kHz，而不是只修改 WAV header。
- 确认单声道、每样本 2 字节、little-endian。

### 每个 TTS 块边界咔哒

- 不要逐块重新初始化重采样器。
- 检查 Base64 块是否保持偶数字节。
- 检查扬声器块是否从 PCM16 样本边界切分。

### 机器人开始自问自答

- 检查 `SPEAKING` 和 `COOLDOWN` 是否仍在向 VAD 提交帧。
- 提高 cooldown 到 500 ms。
- 第一版不要尝试边播边听；需要打断时必须先做 AEC。

## 22. 完成定义

只有同时满足以下条件，才算“G1 MiMo 语音对话二次开发”完成：

- G1 原生麦克风 5 秒录音验收通过，不是仅使用开发电脑麦克风。
- `mimo-v2.5` 直接接收本轮音频并返回合法的 `transcript/reply` JSON。
- 没有调用 `mimo-v2.5-asr` 或额外文字大模型。
- `mimo-v2.5-tts` 使用流式 PCM16 输出。
- 24 kHz → 16 kHz 使用有状态流式重采样。
- G1 `PlayStream` 连续播放无明显爆音、变速或截断。
- 半双工状态机连续完成 20 轮对话，不自听自答。
- 30 分钟运行无未受控队列、内存持续增长或过期回答。
- 断网、429、超时、无效 JSON、TTS 断流都有可验证降级。
- API key 不进入仓库和日志，原始语音默认不落盘。
- 工程中不存在运动客户端、运动 Topic、动作函数或运动模型依赖。
- 实测延迟、失败率和剩余限制有日志证据。

## 23. 官方依据

- [Unitree SDK2 G1 C++ 音频示例：麦克风组播、16 kHz PCM 和 `rt/audio_msg`](https://github.com/unitreerobotics/unitree_sdk2/blob/main/example/g1/audio/g1_audio_client_example.cpp)
- [Unitree SDK2 Python `AudioClient`：`TtsMaker`、`PlayStream`、`PlayStop`](https://github.com/unitreerobotics/unitree_sdk2_python/blob/master/unitree_sdk2py/g1/audio/g1_audio_client.py)
- [Unitree 官方 G1 WAV 播放示例：16 kHz 单声道要求](https://github.com/unitreerobotics/unitree_sdk2_python/blob/master/example/g1/audio/g1_audio_client_play_wav.py)
- [Unitree 官方 Python PCM 分块播放辅助代码](https://github.com/unitreerobotics/unitree_sdk2_python/blob/master/example/g1/audio/wav.py)
- [Xiaomi MiMo 模型列表：`mimo-v2.5`、`mimo-v2.5-tts`](https://mimo.mi.com/docs/zh-CN/quick-start/summary/model)
- [Xiaomi MiMo `mimo-v2.5` 音频理解](https://mimo.mi.com/docs/en-US/quick-start/usage-guide/multimodal-understanding/audio-understanding)
- [Xiaomi MiMo 结构化 JSON 输出](https://mimo.mi.com/docs/zh-CN/quick-start/usage-guide/text-generation/structured-output)
- [Xiaomi MiMo V2.5 TTS：流式 24 kHz PCM16LE](https://mimo.mi.com/docs/zh-CN/usage-guide/speech-synthesis)
- [Unitree SDK2 Python 安装说明](https://github.com/unitreerobotics/unitree_sdk2_python)
- [G1 麦克风组播全零/超时的社区问题记录，作为固件排障参考而非普遍结论](https://github.com/unitreerobotics/unitree_sdk2_python/issues/143)

