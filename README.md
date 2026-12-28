# LOZ5I3I4 · TX16S MK3

![LOZ5I3I4 的 3D 示意图，屏幕来自 RC3 模拟器](docs/LOZ5I3I4.jpg)

**给穿越机飞手做的 EdgeTX 中文触屏固件。** 开机看机模、动力电池和链路。飞前检查和常用脚本放在底栏，短按 TELE 打开 Betaflight 地面站。原版 EdgeTX 桌面与完整设置仍在。

> [!WARNING]
> **0.5.0 RC3 仅供全拆桨台架测试，请勿实飞。** 只支持 RadioMaster TX16S MK3，板号必须是 `tx16smk3`。完整 UF2 会写入主程序和引导区。本版尚未完成真实设备启动、无线写入、射频时序、失控保护与回退验证。只想看效果时，先用 Windows 模拟器。
>
> **Bench preview only. Remove all propellers. Do not fly.** TX16S MK3 only. The full UF2 replaces both application and bootloader. Device, RF, failsafe and recovery testing are pending. [Read in English](docs/EN.md).

## 选你需要的文件

| 目标 | 文件 | 拿到以后 |
|---|---|---|
| 先看界面、试功能 | [Windows x64 模拟器与离线指南](https://github.com/L0251314/LOZ5I3I4/releases/download/v0.5.0-rc3/LOZ5I3I4-MK3-RC3-Windows-x64.zip) | 完整解压，打开 Windows 文件夹里的 EXE。自带模拟飞控，无需接设备。 |
| 在 MK3 上做拆桨测试 | [直接下载 RC3 实验固件 UF2](https://github.com/L0251314/LOZ5I3I4/releases/download/v0.5.0-rc3/LOZ5I3I4-MK3-RC3-EXPERIMENTAL.uf2) | 不用编译。务必先读[备份、刷写和恢复](docs/真机测试与恢复.md)。复制到引导盘即开始升级。 |
| 自己构建和开发 | [对应完整源码包](https://github.com/L0251314/LOZ5I3I4/releases/download/v0.5.0-rc3/LOZ5I3I4-MK3-RC3-Source.zip) | 解压到短路径，按 [BUILD.md](BUILD.md) 构建。也可以直接克隆这个仓库。 |

[本版说明与全部文件](https://github.com/L0251314/LOZ5I3I4/releases/tag/v0.5.0-rc3) · [校验清单](RELEASE-SHA256SUMS.txt) · [支持范围](支持范围.md) · [电脑端验证](docs/验证记录.md) · [许可与来源](NOTICE.md)

固件大小为 **11,930,112 字节**。请核对 SHA-256。其他代的 TX16S、MKII、TX15 不能使用本文件。

```text
daff5633ec5b90047a28e5979cfbd0754ba83d1cc7122b6f12c8e5566b8687fe
```

## 你会用到的几个入口

| 飞行首页 | 飞行工具 |
|---|---|
| ![飞控联动首页](docs/rc3case_linked.png) | ![飞行工具](docs/radio_flight.png) |
| 顶栏是遥控器电压。大号电压、单节均值、电流和链路需要可用回传。 | 飞前核对、计时、通道、逻辑监视、脚本和遥测仪表。 |
| **个性化** | **标准桌面** |
| ![选择主题](docs/radio_style.png) | ![原版标准桌面与返回按钮](docs/rc3_return_orig.png) |
| SYS → 个性化，选主题与首页布局，点保存设置。 | SYS → 标准桌面。底部「返回 LOZ5I3I4」可拖动，轻点回首页。长按 TELE 也可切回。 |
| **Betaflight 地面站** | **模式与开关** |
| ![地面站分类](docs/rc3case_index.png) | ![识别辅助通道](docs/rc3case_learned.png) |
| 短按 TELE，或点底栏 Betaflight。右上角的方格打开全部页面。 | 选普通模式，拨动识别，核对 AUX、范围和逻辑，再决定是否写入。 |

以上使用本项目的模拟器画面与模拟数据。MDL 进入模型，RTN 返回。原生高级设置照常保留。这个版本没有黑匣子读取或自动调参功能。

## 第一次试用

先用 Windows 版完成一次模拟操作。选 4.5 模拟飞控，按 F1，打开右上角方格，进入「模式 → 开关范围 → 新增模式范围」。选择一个普通模式，点「拨动识别」，看到提示后按数字键 6。核对 AUX 6 和选定区间。F8 切换模拟断线，Esc 返回，F3 打开系统。

真机需要内置 CRSF 和可用的双向 MSP 转发。只有 2.4 GHz 或能显示链路质量，并不保证能读飞控。支持范围取决于 Betaflight 版本、接收机、接线、回传带宽和飞控的实际响应。当前有 MSP API 1.45 至 1.49 的五组主机测试。受保护、未知或无法核对的字段会限制写入。分类和候选参数数量无法代表实机可写比例。

**先备份，断电拆下全部桨叶，再固定机体。** 使用时保持未解锁。临时写入可能立即生效，退出不会撤销。确认回读一致后，再单独决定是否保存整份配置。断线或回读不符时不要重试写入，改用有线地面站核查。不要公开自己的飞控备份、绑定资料或位置数据。

## 代码与反馈

- [中文触控界面与地面站](mk3src/radio/src/gui/colorlcd/loz) · [原生桌面入口](mk3src/radio/src/gui/colorlcd/mainview/view_main.cpp) · [主机测试](rc-tests) · [界面素材](design)
- [报告问题](https://github.com/L0251314/LOZ5I3I4/issues/new) 时请说明遥控器版本、BF 与 MSP 版本、接收机型号、包率、回传比例、操作步骤和预期结果，区分无响应、只读、回读差异或重启后未保存。
- 基于 [EdgeTX 2.12.6](https://github.com/EdgeTX/edgetx/tree/d218bfefc2f8ab84aba8577e58529126fe724fa5) 独立修改，遵循 [GPL v2](LICENSE) 和各文件的许可。第三方代码、字体、测试工具与素材见 [NOTICE.md](NOTICE.md)。转发二进制时请同时提供匹配的完整源码、构建脚本及许可。
- 项目与 RadioMaster、EdgeTX、Betaflight、ExpressLRS 均无官方发布或认证关系。
