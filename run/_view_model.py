#!/usr/bin/env python3
"""在本机 MuJoCo 查看器里打开 G1 29-DoF 模型与三个场景。

跨平台：macOS / Windows / Linux 都能直接跑，不需要 Docker，也不需要控制器。
这一步只加载和查看模型；要跑五项演示的完整控制链，见 run/README.md 的「完整演示」。
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SUBMISSION = os.path.normpath(os.path.join(HERE, '..', 'mujuco', 'g1_29dof_submission'))

SCENES = {
    '1': ('scene_29dof.xml', '平地场景 —— 正常走步 / 快走 / 跳舞'),
    '2': ('scene_29dof_stairs.xml', '上台阶场景 —— 四级、每级 3.5 cm、总高 14 cm'),
    '3': ('scene_29dof_downstairs.xml', '下台阶场景 —— 四级下降、总降 14 cm'),
    '4': ('g1_29dof.xml', '仅本体模型 —— 29 个执行关节，无灵巧手'),
}


def pick_scene() -> str:
    print('\n可选场景：')
    for k, (f, desc) in SCENES.items():
        print(f'  [{k}] {desc}')
    while True:
        c = input('\n选一个 [1-4]，直接回车用 1： ').strip() or '1'
        if c in SCENES:
            return SCENES[c][0]
        print('  只能输入 1 到 4。')


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument('--scene', help='场景文件名，省略则进入交互选择')
    ap.add_argument('--check', action='store_true', help='只校验模型能加载，不开窗口')
    args = ap.parse_args()

    try:
        import mujoco
    except ImportError:
        print('没有装 mujoco。先跑同目录的 run_mac.command 或 run_windows.bat，'
              '它们会建好虚拟环境并安装依赖。')
        return 1

    if not os.path.isdir(SUBMISSION):
        print(f'找不到模型目录：{SUBMISSION}')
        print('请在仓库根目录下运行本脚本，且 mujuco/g1_29dof_submission/ 必须完整。')
        return 1

    scene = args.scene or pick_scene()
    path = os.path.join(SUBMISSION, scene)
    if not os.path.isfile(path):
        print(f'场景文件不存在：{path}')
        return 1

    print(f'\nMuJoCo {mujoco.__version__}　加载 {scene} …')
    try:
        model = mujoco.MjModel.from_xml_path(path)
    except Exception as e:                                    # noqa: BLE001
        print(f'加载失败：{e}')
        print('最常见原因：meshes/ 目录缺失或文件名大小写被改过。'
              '模型按相对路径读取 meshes/*.STL，必须保留整个目录结构。')
        return 1

    n_act = model.nu
    print(f'✓ 加载成功　执行关节 {n_act} 个　body {model.nbody} 个　geom {model.ngeom} 个')
    if n_act != 29 and scene != 'g1_23dof.xml':
        print(f'  注意：执行关节应为 29 个，实际 {n_act} 个。')

    if args.check:
        return 0

    print('\n打开查看器。鼠标左键旋转 · 右键平移 · 滚轮缩放 · 空格暂停/继续 · Esc 退出。')
    print('这里没有控制器接管，机器人会在重力下自然倒下——属于预期，不是模型有问题。')
    try:
        import mujoco.viewer
        data = mujoco.MjData(model)
        mujoco.viewer.launch(model, data)
    except Exception as e:                                    # noqa: BLE001
        print(f'查看器启动失败：{e}')
        if sys.platform == 'darwin':
            print('macOS 上如果报线程相关错误，改用： mjpython -m mujoco.viewer --mjcf=' + path)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
