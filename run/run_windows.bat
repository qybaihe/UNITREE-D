@echo off
setlocal EnableDelayedExpansion
REM G1 29-DoF - Windows 运行入口
REM 双击本文件即可运行；也可以在 cmd 里 run\run_windows.bat view / demo

chcp 65001 >nul 2>&1
cd /d "%~dp0.."
set "ROOT=%CD%"
set "VENV=%ROOT%\run\.venv"
set "CONTAINER=g1-mujoco-dev"
set "MIRROR=https://pypi.tuna.tsinghua.edu.cn/simple"

echo.
echo   G1 29-DoF - Windows 运行入口
echo   仓库：%ROOT%
echo.

REM ---- 找 Python ----------------------------------------------------
set "PY="
where py >nul 2>&1 && set "PY=py -3"
if not defined PY (where python >nul 2>&1 && set "PY=python")
if not defined PY (
  echo [错误] 没有找到 Python 3。
  echo        从 https://www.python.org/downloads/ 安装，安装时勾选 "Add python.exe to PATH"。
  goto :end
)
for /f "delims=" %%v in ('%PY% --version 2^>^&1') do echo   Python：%%v

if "%~1"=="view" goto :view
if "%~1"=="demo" goto :demo
if "%~1"=="check" goto :check

echo.
echo   [1] 在本机查看模型与场景     不需要 Docker，装个 mujoco 就能开窗口
echo   [2] 跑完整演示（容器）       走步 / 快走 / 上台阶 / 跳舞，需要 Docker Desktop + 已搭好的容器
echo   [3] 只校验模型能加载         不开窗口，适合确认文件完整
echo   [q] 退出
echo.
set /p CHOICE=选一个：
if /i "%CHOICE%"=="q" goto :end
if "%CHOICE%"=="2" goto :demo
if "%CHOICE%"=="3" goto :check
goto :view

REM ---- 建虚拟环境 ---------------------------------------------------
:setup
if not exist "%VENV%\Scripts\python.exe" (
  echo.
  echo   首次运行，建虚拟环境 run\.venv ...
  %PY% -m venv "%VENV%" || (echo [错误] 创建虚拟环境失败。& exit /b 1)
)
"%VENV%\Scripts\python.exe" -c "import mujoco" >nul 2>&1
if errorlevel 1 (
  echo   安装 mujoco（国内走清华源，失败自动回退官方源）...
  "%VENV%\Scripts\python.exe" -m pip install -q --upgrade pip >nul 2>&1
  "%VENV%\Scripts\python.exe" -m pip install -q -i %MIRROR% mujoco
  if errorlevel 1 "%VENV%\Scripts\python.exe" -m pip install -q mujoco
  if errorlevel 1 (echo [错误] mujoco 安装失败，检查网络后重试。& exit /b 1)
)
for /f "delims=" %%v in ('"%VENV%\Scripts\python.exe" -c "import mujoco;print(mujoco.__version__)"') do echo   MuJoCo：%%v
exit /b 0

REM ---- 模式 1：查看模型 ---------------------------------------------
:view
call :setup || goto :end
echo.
"%VENV%\Scripts\python.exe" "%ROOT%\run\_view_model.py"
goto :end

:check
call :setup || goto :end
echo.
"%VENV%\Scripts\python.exe" "%ROOT%\run\_view_model.py" --scene scene_29dof.xml --check
goto :end

REM ---- 模式 2：容器完整演示 -----------------------------------------
:demo
where docker >nul 2>&1
if errorlevel 1 (
  echo.
  echo [错误] 没有找到 docker。
  echo        Windows 上装 Docker Desktop 并开启 WSL 2 后端：
  echo          https://docs.docker.com/desktop/install/windows-install/
  goto :end
)
docker info >nul 2>&1
if errorlevel 1 (
  echo.
  echo [错误] Docker 守护进程没在跑。先启动 Docker Desktop，等鲸鱼图标变绿再重试。
  goto :end
)

docker ps -a --format "{{.Names}}" | findstr /x "%CONTAINER%" >nul 2>&1
if errorlevel 1 (
  echo.
  echo   容器 %CONTAINER% 不存在 —— 完整控制链需要先按文档搭一次环境。
  echo.
  echo   控制器是 Linux ELF（unitree_sdk2 的 DDS 库 + ONNX Runtime），
  echo   必须跑在 Ubuntu 22.04 容器里。Windows 上用 Docker Desktop + WSL 2 后端，
  echo   容器架构选 linux/amd64（Intel/AMD）；步骤见：
  echo     docs\01_macos_environment.md   容器与显示栈（Windows 同样适用，只是宿主换成 Docker Desktop）
  echo     docs\02_build_from_source.md   下载、依赖与编译顺序
  echo     docs\03_source_change_spec.md  逐文件源码改造规格
  echo     docs\04_run_acceptance_troubleshooting.md  运行与验收
  echo.
  echo   环境搭好之前，用本脚本的 [1] 在本机直接看模型与三个场景。
  goto :end
)

docker ps --format "{{.Names}}" | findstr /x "%CONTAINER%" >nul 2>&1
if errorlevel 1 (
  echo   启动容器 ...
  docker start %CONTAINER% >nul || (echo [错误] 容器启动失败。& goto :end)
)

docker exec %CONTAINER% pgrep -x Xvfb >nul 2>&1
if errorlevel 1 (
  echo   拉起显示栈（Xvfb 1280x720 + openbox + x11vnc + noVNC）...
  docker exec -d -u unitree %CONTAINER% bash -lc "bash /workspace/start_display.sh"
  timeout /t 4 /nobreak >nul
)

echo.
echo   [1] walk    正常走步   0.35 m/s
echo   [2] fast    快走       0.70 m/s（无腾空相，不能叫跑步）
echo   [3] stairs  上台阶     四级、总高 14 cm
echo   [4] dance   官方舞蹈   dance1_subject2
echo.
set "DEMO=walk"
set /p D=选一个 [1-4]，直接回车用 1：
if "%D%"=="2" set "DEMO=fast"
if "%D%"=="3" set "DEMO=stairs"
if "%D%"=="4" set "DEMO=dance"

set "SECS=40"
echo.
echo   跑 %DEMO%，墙钟 %SECS%s（其中约 10 s 是 DDS 连接与站稳）
echo   浏览器看画面： http://127.0.0.1:6080/vnc.html?autoconnect=true^&resize=scale
echo.
docker exec -u unitree -e DISPLAY=:99 -e LIBGL_ALWAYS_SOFTWARE=1 -e XDG_RUNTIME_DIR=/tmp/runtime-unitree %CONTAINER% bash /workspace/run_demo.sh %DEMO% %SECS%

echo.
echo   遥测分析
docker exec %CONTAINER% bash -lc "python3 /logs/analyze.py $(ls -t /logs/*_%DEMO%_sim.log | head -1)"
echo.
echo   提醒：截图、录屏等高负载任务与仿真同时跑会抢 CPU，同样的策略会跑到跌倒。
echo   判定策略回归之前，先用默认窗口、单独重跑一遍。

:end
echo.
pause
endlocal
