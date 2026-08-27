# 火星 VentureD × 宇树 G1 迎宾生日服务宣传片 v2

这是一个 16:9 横屏概念宣传媒体包，展示五位客人抵达餐厅后，由 G1 完成迎宾、预订信息确认、指路、带队上楼和生日舞的连续服务体验。

## 直接审片

- [品牌版视频](videos/venture-d-g1-hospitality-v2-brand.mp4)：推荐直接审阅，片头和片尾带确定字形的火星 VentureD 字标。
- [清洁版视频](videos/venture-d-g1-hospitality-v2-clean.mp4)：无后期字标，便于继续剪辑或重新包装。
- [全片抽帧联系表](images/final-video-contact-sheet-v2.jpg)：快速检查 40 秒叙事。

![关键帧总览](images/keyframes-contact-sheet-v2.jpg)

## 核心交互边界

- G1 使用 29DoF 外观设定，不表现灵巧手抓取能力。
- 后腰背筐只是无动力、开放式承载容器，没有侧托盘、门、夹具或转出机构。
- 驼色夹克客人自己把唯一一只软包放入背筐；抵达包间后仍由该客人自己取出并放到行李凳。
- 机器人两臂和末端始终空着，只做迎宾、指路、生日惊喜呈现和舞蹈动作。
- 生日信息来自预订系统或顾客主动授权，不表现未经授权的人脸身份识别。

## 目录结构

```text
venture-d-g1-hospitality-v2/
├── README.md
├── videos/
│   ├── venture-d-g1-hospitality-v2-brand.mp4
│   └── venture-d-g1-hospitality-v2-clean.mp4
├── images/
│   ├── final-video-contact-sheet-v2.jpg
│   ├── keyframes-contact-sheet-v2.jpg
│   ├── g1-rear-basket-design-v2.png
│   ├── hk07-guest-unloads-bag-v2.png
│   ├── hk08-guest-places-bag-v2.png
│   ├── hk09-birthday-dance-final.png
│   └── venture-d-wordmark.png
└── docs/
    ├── production-notes-and-prompts.md
    ├── qa-report.md
    └── SHA256SUMS
```

## 图片说明

| 文件 | 用途 |
|---|---|
| `keyframes-contact-sheet-v2.jpg` | 九个故事节点总览 |
| `final-video-contact-sheet-v2.jpg` | 成片抽帧检查 |
| `g1-rear-basket-design-v2.png` | 无侧托盘的后腰开放式背筐设定 |
| `hk07-guest-unloads-bag-v2.png` | 客人双手从背筐取包，机器人只引导 |
| `hk08-guest-places-bag-v2.png` | 客人把包放到行李凳，机器人只呈现蛋糕 |
| `hk09-birthday-dance-final.png` | 空手生日舞结束定格 |
| `venture-d-wordmark.png` | 透明背景概念字标 |

## 技术参数

- 时长：40.518821 秒
- 视频：H.264，1280 × 720，24 fps，16:9
- 音频：AAC，44.1 kHz，立体声
- 品牌版音频：综合响度约 −14.6 LUFS，真峰值约 −1.3 dBFS

## 使用提醒

本媒体包用于概念提案和镜头预演。背筐改装、带载楼梯、导航和舞蹈能力均需结合真实硬件、现场环境与安全测试确认；不得将概念画面直接表述为宇树原厂现成功能或原厂配件。
