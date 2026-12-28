# 版本与许可

LOZ5I3I4 0.5.0 RC3 是独立修改的 TX16S MK3 项目。与 RadioMaster、EdgeTX、Betaflight 和 ExpressLRS 项目均无官方发布或认证关系。各项目名、产品名和标志归相应权利人所有。模拟界面使用示例数据。

- 本固件和原生模拟器基于 [EdgeTX](https://github.com/EdgeTX/edgetx/tree/d218bfefc2f8ab84aba8577e58529126fe724fa5)，沿用原项目许可及各文件头。LOZ5I3I4 自编的固件界面、协议层、模拟器扩展和网页代码按 GPL-2.0-or-later 提供。许可全文见 [EdgeTX-GPL2.txt](licenses/EdgeTX-GPL2.txt)。源码归档名为 `LOZ5I3I4-MK3-RC3-Source.zip`。转交二进制时请一并提供对应源代码、构建说明和许可。
- 修改包括中文触屏界面与开关机资源、主题、遥测镜像和 MSP 交互、脚本工具目录、原生设置入口、PC 虚拟设备及自动测试。硬件代码受 MK3 构建条件限制。未经真实硬件测试，按现状提供，不附适航性、可用性或安全保证。
- 字体为 Kanit、Noto Sans CJK SC，字体许可见 [Kanit](licenses/Kanit-OFL.txt) 与 [Noto](licenses/Noto-OFL.txt)。EdgeTX 源码树内第三方组件保留各自的许可和版权信息。
- 界面与协议参考 [Betaflight App](https://betaflight.com/docs/wiki/app)、[Configurator 源码](https://github.com/betaflight/betaflight-configurator/tree/7fd0578f1c3d6d37e0b866db8249729664662a64)、[Betaflight Lua](https://github.com/betaflight/betaflight-tx-lua-scripts/tree/4c99b2e2e05b5d4ea68d95db4984a9087714ffad) 及 [Betaflight 固件](https://github.com/betaflight/betaflight)。未将官方网页应用或飞控可执行代码打进遥控器。
- 独立主机互通测试适配器 `rc-tests/interop.cpp` 与 `interop_adapter.h` 按 GPL-3.0-or-later 提供，见 [GPL-3.txt](licenses/GPL-3.txt)。各版本上游遥测测试源可按测试脚本中的校验值取得，未随固件或模拟器分发。
- 四张原始透明机型示意图使用内置 imagegen 创建，保留在源码包的 `design/models`，提示词见 [PROMPTS.md](design/models/PROMPTS.md)。图片用于示意机型，不能作为零部件装配、结构或安全依据。启动曲线、系统标记和图标在 `design/art.mjs` 中定义。

- RC3 使用 EdgeTX 2.12.6 对应的原版 TX16S MK3 引导区，来源与构建方法见源码包 BUILD.md。该区域的上游源码位于同版本 EdgeTX 仓库的 radio/src/bootloader 及相关驱动中。
- 2026-12-28 的 RC3 对原版桌面增加可拖动的返回 LOZ5I3I4 按钮，更新版本提示和 Windows 模拟器。沿用上版的飞控设置和协议逻辑。所有实际生效的飞控写入需要用户在遥控器上另外操作。
- 参数名与协议标识参照 Betaflight 各固定标签下的 cli/settings.c、fc/parameter_names.h 和 msp/msp.c。独立测试适配代码 rc-tests/handlers.cpp 按 GPL-3.0-or-later 提供。处理分支只在开发者运行 handlers.py 的本地测试过程中载入。运行测试前可检查源码包中的下载地址和散列。
