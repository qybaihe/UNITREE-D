# G1-EDU 数字沙盘与定位二次开发文档包

更新时间：2026-08-27  
目标机器人：Unitree G1-EDU，29DoF  
文档状态：方案阶段，场地尺寸与部分真机版本信息待补充

本目录描述以下目标的可实施方案：操作员继续使用 G1 手持遥控器控制机器人完成直行、上台阶、下台阶、继续前进和舞蹈；电脑网页同步显示固定场地、机器人位置、朝向、姿态、轨迹、动作阶段和定位质量。

## 阅读顺序

1. [G1_EDU_SANDTABLE_LOCALIZATION_PLAN.md](./G1_EDU_SANDTABLE_LOCALIZATION_PLAN.md)：总体设计、接口、实施步骤、真机安全边界与阶段验收。
2. [robot_and_service_inventory.template.yaml](./robot_and_service_inventory.template.yaml)：真机型号、固件、服务版本、传感器和 DDS 话题探测记录。
3. [course_parameters.template.yaml](./course_parameters.template.yaml)：真实场地和楼梯的待测参数。所有 `null` 都是待补未知量，不允许由开发人员猜测。
4. [telemetry_message.schema.json](./telemetry_message.schema.json)：PC2 数据桥向网页发送的统一遥测消息 JSON Schema。
5. [ACCEPTANCE_CHECKLIST.md](./ACCEPTANCE_CHECKLIST.md)：仿真、平地真机、绝对定位、网页和楼梯真机的分级验收清单。

## 必须保留的边界

- 第一版网页是只读展示端，不发送运动、电机或模式切换指令。
- 手持遥控器与网页显示链路互相独立；网页刷新、崩溃或断网不得影响机器人。
- 现有 MuJoCo 上下楼仅验证了四级、每级 3.5 cm、总高 14 cm 的保守几何，不代表真实建筑楼梯可通行。
- 宇树当前 G1 遥控说明明确提示普通行走模式未部署爬楼梯功能。真实上下楼是独立的运动策略研发任务，不能作为网页开发的顺带功能。
- 真机控制不得通过删除现有 `--simulation-only`、loopback 或 DDS domain 安全限制来实现；应建立独立的真机控制程序和放行流程。
- 本定位系统首先服务于演示可视化，不作为防碰撞、楼梯安全或自主导航的安全定位源。

## 与既有交付的关系

- 仿真基线：[../docs/00_verified_baseline.md](../docs/00_verified_baseline.md)
- 源码改造记录：[../docs/03_source_change_spec.md](../docs/03_source_change_spec.md)
- 仿真运行验收：[../docs/04_run_acceptance_troubleshooting.md](../docs/04_run_acceptance_troubleshooting.md)

既有仿真日志和 `[telemetry]` 输出应首先接入网页回放模式；网页和数据协议通过后，再连接 G1-EDU 真机的只读 DDS 话题。
