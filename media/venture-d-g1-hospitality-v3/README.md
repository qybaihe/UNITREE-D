# 火星 VentureD × Unitree G1 迎宾服务概念片 v3

本目录是 16:9 横屏宣传片的完整可复用制作包。核心链路为：五位客人抵达 → G1 迎宾 → 客人自行把唯一行李放入后腰被动筐 → G1 空手指路并带队上二楼 → 客人自行取包并放到行李凳 → 预订系统触发生日欢迎 → G1 空手完成生日舞。

![十个连续关键帧](images/keyframes-contact-sheet.jpg)

## 先看这些

- `video/venture-d-g1-hospitality-v3-brand.mp4`：推荐审片版，75 秒，含中文旁白、原创氛围声、中文软字幕和品牌片尾。
- `video/venture-d-g1-hospitality-v3-clean.mp4`：75 秒无音轨母版，便于继续调色、配音或改字幕。
- `docs/creative-treatment.md`：创意定位、节奏、文案气质与视觉规则。
- `docs/narration-and-shotlist.md`：75 秒母版的逐秒镜头、旁白、字幕和音效规划。
- `manifests/seedance-v3.json`：9 个 Seedance 任务的首尾帧、提示词和生成参数。
- `docs/imagegen-prompts.md`：10 张关键帧的生成方法与连续性锁定项。
- `images/keyframes-contact-sheet.jpg`：一页审阅全部叙事边界帧。

## 目录结构

```text
venture-d-g1-hospitality-v3/
├── README.md
├── audio/                         # 中文旁白与原创科技氛围声
├── clips/                         # C01–C09 Seedance 原始片段及 QA 抽帧
├── video/                         # 75 秒 1080p 横屏成片
├── subtitles/                     # 旁白与字幕
├── manifests/
│   └── seedance-v3.json
├── docs/
│   ├── creative-treatment.md
│   ├── imagegen-prompts.md
│   ├── narration-and-shotlist.md
│   ├── qa-report.md
│   └── SHA256SUMS
└── images/
    ├── keyframes/                 # K00–K09，相邻片段共享边界帧
    ├── technical/                 # 数字沙盘、MuJoCo 与轨迹插片
    ├── g1-rear-basket-reference.png
    ├── keyframes-contact-sheet.jpg
    └── venture-d-wordmark.png
```

## 不能被生成模型改写的边界

- 全片始终是一台 Unitree G1、五位中国成年客人、一只浅棕色软旅行包。
- 后腰筐是无动力、开放式被动容器。它不是宇树原厂配件，也没有侧托盘、夹具、门或执行机构。
- 只有驼色夹克男客人接触行李；G1 不拿、不抓、不接、不放任何物品。
- G1 双臂和末端只用于欢迎、指路、平衡和舞蹈，始终空置。
- 生日信息来自预订记录或顾客授权，不表现未经授权的人脸身份识别。
- 楼梯、带载、导航与生日舞属于概念演示；真实部署必须完成结构、安全、负载和现场测试。

## 品牌写法

中文统一写作“火星 VentureD 餐厅”；英文画面字标使用 `VENTURE D`。不再使用 “Winter D”。

## 成片规格

- 画面：H.264，1920 × 1080，24 fps，16:9，75.00 秒。
- 品牌版音频：AAC，48 kHz，立体声；综合响度约 −13.9 LUFS，真峰值约 −1.4 dBFS。
- 字幕：MP4 内嵌 `mov_text` 中文软字幕，并保留独立 SRT。
- 原始 Seedance 片段：C01–C09，均为 1280 × 720、24 fps、约 5.06 秒，保留模型原生音轨。

完整质检结论见 `docs/qa-report.md`；主要文件校验值见 `docs/SHA256SUMS`。

