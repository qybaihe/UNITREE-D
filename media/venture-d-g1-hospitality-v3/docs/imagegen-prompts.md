# ImageGen 关键帧制作记录

模式：`ads-marketing` 为主，人物连续镜头使用 `identity-preserve` 思路，机器人偏差使用 `precise-object-edit` 思路重制。所有图片均为 1672 × 941、16:9 横屏，无模型生成文字。

## 连续性母版

- 人物母版：`K01_greeting_master.png`。固定五位中国成年客人及服装。
- 机器人结构：Unitree G1 官方产品图；约 130 cm，窄黑头罩、蓝色 U 形灯带、白色圆角胸壳、黑色腰部结构、白色分段四肢、黑色圆形膝盖与低矮黑脚。
- 行李与后筐：全片只有一只浅棕色软包；开放式黑色被动筐固定在后腰。
- 空间：黑曜石、深胡桃木、拉丝铜、暖琥珀；生日段以前不出现庆生装饰。

## K00–K09

| 帧 | 文件 | 生成意图 | 行李状态 |
|---|---|---|---|
| K00 | `K00_arrival_wide.png` | 五位客人从夜色进入，G1 在门内等待 | 男客人手提 |
| K01 | `K01_greeting_master.png` | 建立五人正脸与 G1 迎宾空手手势 | 男客人手提；后筐空 |
| K02 | `K02_guest_loads_bag.png` | 只有男客人双手把唯一软包放进后筐 | 半入筐 |
| K03 | `K03_route_gesture.png` | 行李装好，G1 空手指路并起步 | 后筐载物 |
| K04 | `K04_stair_ascent_start.png` | 到达宽楼梯，G1 踏上第一阶 | 后筐载物 |
| K05 | `K05_second_floor_corridor.png` | 二楼落地，继续向包间引导 | 后筐载物 |
| K06 | `K06_guest_unloads_bag.png` | 男客人自行取包并放上行李凳 | 转移到行李凳 |
| K07 | `K07_birthday_reveal.png` | 预订触发生日氛围，蛋糕已在桌上 | 行李凳 |
| K08 | `K08_birthday_dance_hero.png` | G1 双臂空置完成稳定生日舞 | 行李凳 |
| K09 | `K09_brand_tableau.png` | 舞后安静收束，为片尾字标留空间 | 行李凳 |

## 每张图共同的负面约束

```text
exactly one robot, exactly five adult Chinese guests, exactly one light-tan soft travel bag; no additional luggage, no service staff, no duplicated people or limbs; robot never holds, grips, receives, lifts, transfers or places any object; both robot arms/end effectors remain empty; no readable text, logo, captions, subtitles, face-recognition UI, sci-fi hologram, balloon or confetti.
```

生成原图保留在 Codex 会话的 `generated_images` 目录，本目录中的 PNG 是项目绑定副本。关键帧的完整长提示词已等价固化在 `manifests/seedance-v3.json` 的连续性说明中；重新生成时应从上一张已批准的 PNG 继续，而不是只用文字重抽角色。

