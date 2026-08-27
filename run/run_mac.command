#!/bin/bash
# G1 29-DoF · macOS 运行入口
# 双击本文件即可运行（Finder 里若提示无法打开，先执行 chmod +x run/run_mac.command）
set -u
cd "$(dirname "$0")/.." || exit 1
ROOT="$PWD"
VENV="$ROOT/run/.venv"
CONTAINER="g1-mujoco-dev"
MIRROR="https://pypi.tuna.tsinghua.edu.cn/simple"

say()  { printf '\n\033[1m%s\033[0m\n' "$*"; }
warn() { printf '\033[33m%s\033[0m\n' "$*"; }
die()  { printf '\033[31m%s\033[0m\n' "$*"; exit 1; }

say "G1 29-DoF · macOS 运行入口"
echo "仓库：$ROOT"

# ── 依赖：Python 3 ──────────────────────────────────────────────
PY=$(command -v python3 || true)
[ -z "$PY" ] && die "没有找到 python3。装一个：brew install python@3.11，或从 python.org 下载。"
echo "Python：$($PY --version) （$PY）"

setup_venv() {
  if [ ! -x "$VENV/bin/python" ]; then
    say "首次运行，建虚拟环境 run/.venv …"
    "$PY" -m venv "$VENV" || die "创建虚拟环境失败。"
  fi
  if ! "$VENV/bin/python" -c 'import mujoco' 2>/dev/null; then
    say "安装 mujoco（国内走清华源，失败自动回退官方源）…"
    "$VENV/bin/python" -m pip install -q --upgrade pip >/dev/null 2>&1
    "$VENV/bin/python" -m pip install -q -i "$MIRROR" mujoco \
      || "$VENV/bin/python" -m pip install -q mujoco \
      || die "mujoco 安装失败。检查网络后重试。"
  fi
  echo "MuJoCo：$("$VENV/bin/python" -c 'import mujoco; print(mujoco.__version__)')"
}

# ── 模式 1：本机查看模型 ────────────────────────────────────────
view_model() {
  setup_venv
  # macOS 上 MuJoCo 查看器必须跑在 mjpython 里（Cocoa 要求主线程）
  local RUNNER="$VENV/bin/mjpython"
  [ -x "$RUNNER" ] || RUNNER="$VENV/bin/python"
  "$RUNNER" "$ROOT/run/_view_model.py" "$@"
}

# ── 模式 2：容器里跑完整演示 ────────────────────────────────────
run_demo() {
  local DEMO="${1:-}" SECS="${2:-40}"
  command -v docker >/dev/null 2>&1 \
    || die "没有 docker。装 colima（免费、无需管理员密码）：brew install colima docker docker-compose"

  if ! docker info >/dev/null 2>&1; then
    warn "Docker 守护进程没在跑。"
    if command -v colima >/dev/null 2>&1; then
      say "启动 colima …（首次会比较久）"
      colima start --cpu 6 --memory 12 --disk 60 --vm-type vz --mount-type virtiofs \
        || die "colima 启动失败。"
    else
      die "请先启动 Docker，或安装 colima：brew install colima"
    fi
  fi

  if ! docker ps -a --format '{{.Names}}' | grep -qx "$CONTAINER"; then
    warn "容器 $CONTAINER 不存在——完整控制链需要先按文档搭一次环境。"
    echo
    echo "  控制器是 Linux ELF（unitree_sdk2 的 DDS 库 + ONNX Runtime），Darwin 上链接不了，"
    echo "  所以要在 Ubuntu 22.04 容器里跑。完整步骤见："
    echo "    docs/01_macos_environment.md   容器与显示栈"
    echo "    docs/02_build_from_source.md   下载、依赖与编译顺序"
    echo "    docs/03_source_change_spec.md  逐文件源码改造规格"
    echo "    docs/04_run_acceptance_troubleshooting.md  运行与验收"
    echo
    echo "  环境搭好之前，用本脚本的 [1] 在本机直接看模型与三个场景。"
    return 1
  fi

  docker ps --format '{{.Names}}' | grep -qx "$CONTAINER" || {
    say "启动容器 …"; docker start "$CONTAINER" >/dev/null || die "容器启动失败。"; }

  if ! docker exec "$CONTAINER" pgrep -x Xvfb >/dev/null 2>&1; then
    say "拉起显示栈（Xvfb 1280x720 + openbox + x11vnc + noVNC）…"
    docker exec -d -u unitree "$CONTAINER" bash -lc 'bash /workspace/start_display.sh' 2>/dev/null
    sleep 4
  fi

  if [ -z "$DEMO" ]; then
    echo
    echo "  [1] walk    正常走步   0.35 m/s"
    echo "  [2] fast    快走       0.70 m/s（无腾空相，不能叫跑步）"
    echo "  [3] stairs  上台阶     四级、总高 14 cm"
    echo "  [4] dance   官方舞蹈   dance1_subject2"
    read -r -p $'\n选一个 [1-4]，直接回车用 1： ' c
    case "${c:-1}" in 1) DEMO=walk;; 2) DEMO=fast;; 3) DEMO=stairs;; 4) DEMO=dance;;
                      *) warn "无效选择，用 walk。"; DEMO=walk;; esac
  fi

  say "跑 $DEMO，墙钟 ${SECS}s（其中约 10 s 是 DDS 连接与站稳）"
  echo "浏览器看画面： http://127.0.0.1:6080/vnc.html?autoconnect=true&resize=scale"
  echo
  docker exec -u unitree -e DISPLAY=:99 -e LIBGL_ALWAYS_SOFTWARE=1 \
    -e XDG_RUNTIME_DIR=/tmp/runtime-unitree "$CONTAINER" \
    bash /workspace/run_demo.sh "$DEMO" "$SECS"

  say "遥测分析"
  docker exec "$CONTAINER" bash -lc \
    "python3 /logs/analyze.py \$(ls -t /logs/*_${DEMO}_sim.log | head -1)"
  echo
  warn "提醒：截图、录屏等高负载任务与仿真同时跑会抢 CPU，同样的策略会跑到跌倒。"
  warn "判定策略回归之前，先用默认窗口、单独重跑一遍。"
}

# ── 菜单 ────────────────────────────────────────────────────────
case "${1:-}" in
  view)  shift; view_model "$@"; exit $?;;
  demo)  shift; run_demo "$@";  exit $?;;
esac

cat <<'MENU'

  [1] 在本机查看模型与场景     不需要 Docker，装个 mujoco 就能开窗口
  [2] 跑完整演示（容器）       走步 / 快走 / 上台阶 / 跳舞，需要已搭好的容器
  [3] 只校验模型能加载         不开窗口，适合确认文件完整
  [q] 退出

MENU
read -r -p "选一个： " choice
case "${choice:-1}" in
  1) view_model ;;
  2) run_demo ;;
  3) setup_venv; "$VENV/bin/python" "$ROOT/run/_view_model.py" --scene scene_29dof.xml --check ;;
  q|Q) exit 0 ;;
  *) warn "无效选择。" ; exit 1 ;;
esac

echo
read -r -p "按回车关闭…" _
