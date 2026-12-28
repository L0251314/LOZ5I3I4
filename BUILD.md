# LOZ5I3I4 · TX16S MK3 · 0.5.0 RC3

该归档是从 EdgeTX [v2.12.6 / d218bfef](https://github.com/EdgeTX/edgetx/tree/d218bfefc2f8ab84aba8577e58529126fe724fa5) 移植的中文彩屏系统。构建在本机完成，不需要连接遥控器。解压到简短英文路径。编译 Embedded ARM 和 Windows 模拟器时分别使用新目录。不要把测试目录复制到遥控器。

## 目录和可追溯性

- `mk3src` 包含修改后的 EdgeTX 代码和构建依赖源码。固件 UI、协议状态机、发送调度和被动遥测位于 `radio/src/gui/colorlcd/loz`。通道和遥测挂钩在 `radio/src/pulses/crossfire.cpp` 与 `radio/src/telemetry/crossfire.cpp`。
- 接入点包括启动与关机、桌面、菜单、主题、模型和脚本页。只为 TX16S MK3 开启该界面。主任务处理界面与页面缓存。发送路径使用单生产者单消费者队列。正常派发模型号、绑定和脚本等请求后，才在符合地面条件的内部 CRSF 通道时隙中安排一片 MSP。该机制未在真实硬件测量。
- `radio/util/loz_stock_boot.py` 对官方包做大小、SHA-256、板号和启动区检查。构建只使用固定的官方 64 KiB 启动区。新的 UF2 仍会覆盖设备引导程序。禁止把生成过程里的 `.bin` 或 `.elf` 当作 MK3 更新包。
- `rc-tests` 是主机测试。模拟器在独立的虚拟存储上运行，帧消费回调只在电脑模拟驱动使用。模拟器的假飞控、遥测和输入命令均不在 ARM 目标。蓝图和图像源见 `design`。现成的图像和字库已嵌入，无需用 Node 重建。
- 协议互通测试使用未修改的上游 MSP 遥测解析文件，飞控业务函数、收发硬件和时间由测试程序提供。协议互通和模拟交互都无法验证实际射频控制。

## 编译硬件镜像

Windows x64，Python 3.12，Git for Windows，以及 Arm GNU Toolchain 14.2.Rel1 的 arm-none-eabi 版。将编译器的 bin 目录加入 PATH。在源码包根目录使用 PowerShell。若需重新构建，先从 [官方 2.12.6 固件包](https://github.com/EdgeTX/edgetx/releases/download/v2.12.6/edgetx-firmware-v2.12.6.zip) 解压原始文件 `tx16smk3-d218bfe.uf2` 到本目录，原始文件的 SHA-256 为 `3271eb1abb29bfcf6790cd2451511f38467fe59f63959a6724d6cc5e9cd51c8d`。原始开发电脑也可直接引用另存的官方镜像。此文件只作为启动区的上游构建输入。

```powershell
python -m venv .venv
$env:Path = "$PWD\.venv\Scripts;C:\Program Files\Git\usr\bin;$env:Path"
$env:PYTHONUTF8 = '1'
python -m pip install -r requirements.txt
$root = (Get-Location).Path.Replace('\','/')
$py = (Get-Command python).Source.Replace('\','/')
$env:EDGETX_VERSION_SUFFIX = 'LOZ5I3I4-RC3'
$env:LOZ_ARM = Split-Path -Parent (Split-Path -Parent (Get-Command arm-none-eabi-gcc).Source)
$env:LOZ_LINKER = "$root/mk3src/radio/src/boards/generic_stm32/linker"
$stock = "$root/tx16smk3-d218bfe.uf2"
python rc-tests/glyphs.py --check
cmake -S "$root/mk3src" -B "$root/build/arm" -G Ninja `
  "-DCMAKE_TOOLCHAIN_FILE=$root/mk3src/cmake/toolchain/arm-none-eabi.cmake" `
  -DEdgeTX_SUPERBUILD=OFF -DNATIVE_BUILD=OFF -DPCB=TX16SMK3 `
  -DTRANSLATIONS=CN -DCMAKE_BUILD_TYPE=Release -Wno-dev `
  "-DPython3_EXECUTABLE=$py" "-DLOZ_MK3_STOCK_UF2:FILEPATH=$stock"
cmake --build "$root/build/arm" --target firmware --parallel 4
python rc-tests/verify.py build/arm
python rc-tests/check_mk3.py build/arm/firmware.uf2
```

验证工具比较 ELF、UF2、主固件、固定启动区、启动向量、设备和版本、资源以及测试代码标记。日期、构建环境和编译器差异可能使重编译后的散列不同。不要使用关闭断言的 Python 运行验证。

## 电脑模拟器和回归

安装 x64 w64devkit。按实际路径调整首行。用新版本 Ninja 和英文路径，避免 Windows 目录编码问题。

```powershell
$w64 = 'C:/dev/w64devkit/bin'
$env:Path = "$root/.venv/Scripts;$w64;$env:Path"
cmake -S "$root/mk3src" -B "$root/build/win" -G Ninja `
  -DEdgeTX_SUPERBUILD=OFF -DNATIVE_BUILD=ON -DDISABLE_COMPANION=ON `
  -DPCB=TX16SMK3 -DTRANSLATIONS=CN -DALL_LANGUAGES=OFF -DCMAKE_BUILD_TYPE=Release `
  "-DCMAKE_C_COMPILER=$w64/gcc.exe" "-DCMAKE_CXX_COMPILER=$w64/g++.exe" `
  "-DCMAKE_C_FLAGS_RELEASE=-O2 -g0 -DNDEBUG -mno-ms-bitfields" `
  "-DCMAKE_CXX_FLAGS_RELEASE=-O2 -g0 -DNDEBUG -mno-ms-bitfields" `
  "-DLOZ_SIM_RUNNER:FILEPATH=$root/rc-tests/simulator.cpp" `
  "-DPython3_EXECUTABLE=$py" -Wno-dev
cmake --build "$root/build/win" --target loz-sim --parallel 4
$env:LOZ_SIM = "$root/build/win/loz-sim.exe"
& "$w64/g++.exe" -std=c++17 -O2 -Wall -Wextra -pedantic -static rc-tests/unit.cpp -o build/unit.exe
& "$root/build/unit.exe"
python rc-tests/rf_compare.py
python rc-tests/interop.py --fetch
python rc-tests/handlers.py --fetch
python rc-tests/rc2_flows.py
python rc-tests/index_flows.py
python rc-tests/walk.py 49 45 48 46 47
python rc-tests/flows.py
python rc-tests/touch.py
python rc-tests/endurance.py
python rc-tests/pagination.py
python rc-tests/palette.py
& "$w64/strip.exe" --strip-all -o build/LOZ5I3I4-MK3-RC3-Simulator.exe "$env:LOZ_SIM"
$env:LOZ_SIM = "$root/build/LOZ5I3I4-MK3-RC3-Simulator.exe"
python rc-tests/shell.py
python rc-tests/return_desktop.py
```

`handlers.py --fetch` 会下载并校验五版 `msp.c`，在本地将对应处理分支放入临时测试程序。使用模拟的配置存储和外设依赖，核对写包字段、边界、绑定信息和新版参数说明分页。`interop.py --fetch` 将下载并核对五个固定版本的上游 `telemetry/msp_shared.c`。已有源码缓存时去掉 --fetch。脚本写入本地 build 目录，在不同实验之间不要混用生成目录。核对字库使用 `python rc-tests/glyphs.py --check`，更新字库去掉 --check。只有修改原图或图标时需要 `npm install --ignore-scripts` 和 `npm run art`，编译器使用本地 Chromium 或 Edge。源码包排除了个人设备文件、构建缓存、上游预编译工具和示例飞行日志。

## RC3 导航

- 2026-12-28，在 `gui/colorlcd/mainview/view_main.cpp` 和同目录头文件中加入原版桌面独立返回键，保留长按 TELE。按钮随视图显隐、随主题着色。拖动不会执行返回。控件外观见 `loz/loz.cpp` 的 `styleReturn`，系统页和版本提示见 `loz/dashboard.inl`。原有控制和 MSP 代码不因该入口改写。
- 电脑端新增模拟触屏拖动命令和 `rc-tests/return_desktop.py`。同一存储中反复测试位置复位、主题、原版设置与切回后的页面和发送计数。

- 协议层的入口是 `mk3src/radio/src/gui/colorlcd/loz/loz_msp.h`。涉及配置块布局时查看 `loz_fields.inl`。模式与端口见 `loz_routes.inl`。参数名、分组和元数据检查分别见 `loz_legacy.inl`、`loz_catalog.inl`、`loz_settings.inl`。
- 触屏页面由同目录的 `st*.inl` 实现。增加写入功能请先补充原始读包、写包、回读和失败测试。无法验证实体设备时，保持该版本的未知布局关闭写入。
- 孤立的模拟开关、模拟传感器以及上游协议处理函数都不编入 ARM 目标。详见 `rc-tests/flight_sim.h`、`handlers.py`、`handlers.cpp`、`interop.py` 和 `rc2_flows.py`。参数索引的数据源是上述固件表，网页可以直接离线打开。该网页只用于查阅，不连接硬件。
