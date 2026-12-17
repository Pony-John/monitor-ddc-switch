# monitor-ddc-switch

通过 DDC/CI 协议给显示器发送 VCP 指令，切换显示器输入源（DP / HDMI）。同一台 AOC Q24G2 显示器在双系统环境下分别使用：

- **麒麟 V10（Linux）**：脚本运行在麒麟上，通过 I2C 直连显示器，把输入源切到 **DP**（供 Win11 一侧使用）。
- **Win11（Windows）**：脚本运行在 Windows 上，通过系统显示器 API 把输入源切到 **HDMI**（供麒麟一侧使用）。

两套脚本目标系统不同、实现路径不同，分别存放在 `linux/` 与 `windows/` 子目录下，各自在对应环境中编译运行。

## 目录结构

```
monitor-ddc-switch/
├── linux/                    # 麒麟 V10 环境（I2C / DDC）
│   ├── setvcp.c              # 【主用】设置 VCP 0x60 → DP (0x0F)
│   ├── setvcp                # 编译产物
│   ├── getvcp.c              # 辅助：读取当前 VCP 0x60 输入源
│   ├── getvcp                # 编译产物
│   └── old/                  # 早期调试版本与测试日志（存档参考）
└── windows/                  # Win11 环境（Windows API）
    ├── dxva2_set.cpp         # 【主用】通过 DXVA2 物理显示器接口设置 VCP 0x60 → HDMI (0x11)
    ├── dxva2_set.exe         # 编译产物
    ├── getvcp_adl.cpp        # 辅助：经 AMD ADL 读取当前输入源（ADL 路线）
    ├── getvcp_adl.exe        # 编译产物
    ├── adl_probe.cpp         # 调试工具：枚举 AMD 显卡与显示设备（ADL 路线）
    ├── adl_probe.exe         # 编译产物
    └── adl-sdk/              # AMD ADL 头文件（仅头文件，已归档的技术路线）
```

## 背景与硬件

- 显示器：AOC Q24G2
- 场景：一台显示器在麒麟 V10（HDMI）与 Win11（DP）之间切换输入源。
- DDC/CI 关键参数：
  - I2C 设备地址：`0x37`
  - VCP 输入源码：`0x60`
  - 取值：`0x0F` = DP，`0x11` = HDMI

## Linux（麒麟 V10）

### setvcp.c —— 设置输入源到 DP（主用）

直接打开 I2C 总线 `/dev/i2c-5`，向显示器 `0x37` 地址写入一条 **Set VCP Feature** 指令：

- 请求帧：`51 84 03 60 00 0F <校验和>`
  - `0x84`：Set VCP Feature 操作码
  - `0x60`：输入源 VCP 码
  - `0x0F`：DP
- 校验和：以 `0x6E` 为种子，与帧前 6 字节逐字节异或。
- 写入后等待 200ms，观察显示器切换结果。

编译与运行（需 root 访问 I2C 设备）：

```bash
gcc -o setvcp setvcp.c
sudo ./setvcp
```

### getvcp.c —— 读取当前输入源（辅助）

向显示器发送 **Get VCP Feature** 请求（`51 82 01 60 <校验和>`），重试最多 5 次读取应答，解析应答帧中的当前值并判定为 DP / HDMI / 未知。仅用于调试核对当前输入源，不参与切换动作。

### old/ —— 早期调试存档

存放最早一批直接读写 SMBus / I2C 原始报文的实验版本、验证程序与测试日志，仅作追溯参考，不再维护。

## Windows（Win11）

### dxva2_set.cpp —— 设置输入源到 HDMI（主用）

使用 Windows 显示器配置 API（`physicalmonitorenumerationapi.h` / `lowlevelmonitorconfigurationapi.h`，即 DXVA2 显示器接口）：

1. `MonitorFromPoint` 取主显示器句柄；
2. `GetPhysicalMonitorsFromHMONITOR` 枚举物理显示器；
3. 对每台物理显示器调用 `SetVCPFeature`，写入 `VCP 0x60 = 0x11`（HDMI）。

编译（MSVC / MinGW，链接显示器配置库）：

```powershell
cl dxva2_set.cpp
# 或 MinGW:
g++ dxva2_set.cpp -o dxva2_set.exe -luser32
```

运行：

```powershell
.\dxva2_set.exe
```

### ADL 路线（已放弃，仅存档）

`getvcp_adl.cpp`、`adl_probe.cpp` 以及 `adl-sdk/` 属于早期调研 **AMD ADL（ATI 显示库）** 的尝试路线：

- 通过 `atiadlxx.dll` 动态加载 ADL 接口，枚举显卡与显示设备，并尝试用 `ADL2_Display_DDCBlockAccess_Get` 走 DDC 通道读取 VCP 0x60。
- 该路线依赖 AMD 显卡驱动与 ADL 运行库，且接口偏底层、兼容性不确定，**最终未采用**；Windows 侧切换改用上面的 DXVA2 物理显示器接口实现。
- `adl-sdk/` 仅保留 ADL 官方头文件（`adl_sdk.h`、`adl_defines.h`、`adl_structures.h`）与归档说明，ADL 本身已被 AMD 标记弃用，新项目建议考虑 ADLX。

> 说明：`getvcp_adl.cpp` 与 `adl_probe.cpp` 只做枚举/读取探测，不执行切换；ADL 路线下未实现可用的设置（set）脚本。

## 备注

- 两套脚本只分别操作各自子目录下的文件，日常提交互不影响；根目录 README 为两边共享，修改前先 `git pull`。
- 仓库内保留了已编译的二进制（`setvcp`、`getvcp`、`.exe`），方便直接运行；如需清理可按环境自行删除后重新编译。
