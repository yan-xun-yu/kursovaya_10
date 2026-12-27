# Курсовая работа — Вариант 10
## Цифровой делитель частоты с программируемым коэффициентом деления
### 数字分频器（可编程分频比） — STM32F429ZI / NUCLEO-144

---

## 1. 功能（按任务书 6 条要求）

| 任务书要求 | 实现方式 |
|---|---|
| ① 用定时器计输入脉冲 | **TIM2** 配置为**外部时钟模式 2**，对 **PA0 (ETR)** 的上升沿计数 |
| ② 计满 N 个脉冲后产生输出 | TIM2 的 `ARR = N-1`，溢出（每 N 个脉冲）→ 翻转 **PB14** |
| ③ 电位器改分频比 | **ADC1_IN1 (PA1)** 读电位器，0..4095 → N = 1..8 |
| ④ 输出状态送 LED | PB14 接 LED（串 330Ω 到 GND） |
| ⑤ 计数复位按键 | **PC13**（板载 B1）按下 → `TIM2->CNT = 0` |
| ⑥ 第二种模式（每 2/4 个脉冲） | **PC0** 按键循环：`0`=电位器比值，`1`=固定 ÷2，`2`=固定 ÷4 |

## 2. 输出频率

```
f_out = f_in / (2*N)
```

> 每 N 个输入脉冲翻转一次输出，完整周期 = 2N 个输入脉冲。

当前测试信号 `f_in = 100 Hz`（TIM4 生成），因此：

| N | 1 | 2 | 3 | 4 | 8 |
|---|---|---|---|---|---|
| f_out (Hz) | 50 | 25 | 16.7 | 12.5 | 6.25 |

> 想看得更清楚可把 `tim4_init()` 里的 `ARR` 改大（降低 `f_in`），LED 闪烁会更慢、更明显。

## 3. 接线表（见 `schematic_variant10.png`）

| MCU 引脚 | 复用功能 | 连接到 |
|---|---|---|
| **PB6** | TIM4_CH1 | 测试信号输出（~100 Hz），**跳线到 PA0** |
| **PA0** | TIM2_ETR | 计数输入（接 PB6 或外部信号源） |
| **PA1** | ADC1_IN1 | 电位器**中间抽头**（两端分别接 3V3 / GND） |
| **PB14** | GPIO 输出 | LED → 330Ω → GND |
| **PC13** | 输入（下拉） | 板载按键 B1（高电平=按下） |
| **PC0** | 输入（上拉） | 外接按键 → GND（低电平=按下） |

```
电位器：3V3 ──[10к]── ● ──[10к]── GND
                     └── PA1 (ползунок)
```

## 4. 软件架构（`main.c`）

```
gpio_init()  →  PB14 输出 / PC13 下拉输入 / PC0 上拉输入
adc_init()   →  ADC1 单次转换, 通道1 (PA1)
tim4_init()  →  PSC=15, ARR=9999 → 100 Hz 方波输出到 PB6
tim2_init()  →  外部时钟模式 2 (ETR), ARR=N-1, 对 PA0 计数

主循环:
   if (TIM2 更新标志) → 清标志 + 翻转 PB14      ← 分频动作
   读 ADC(或固定模式) → apply_coeff() 更新 TIM2->ARR
   PC13 按下 → TIM2->CNT = 0                      ← 计数复位
   PC0 按下 → mode = (mode+1) % 3                 ← 模式切换
```

## 5. 构建与烧录

复用已验证的工具链与脚本（Windows）：

```
build.bat    # 编译 → blink_red_led.hex / .bin
flash.bat    # 经 ST-LINK (OpenOCD) 烧录
```

或 VS Code 里 `Ctrl+Shift+B`（编译）/ `Tasks: Run Task` → `flash (build + flash)`。

> 注意：`build.bat` / `flash.bat` 里的工具链路径（`D:\tools\...`）和本工程一致，可直接用。

## 6. 关键点 / 注意事项

- **输入信号**：默认由 **TIM4 在 PB6 产生 100 Hz** 方波做自测；也可断开跳线，把外部信号源接到 **PA0** 做真实外部计数。
- **TIM2 外部时钟模式**：`SMCR = ECE`（外部时钟模式 2），ETR 上升沿计数；PA0 需配成 AF1。
- **分频比动态修改**：`apply_coeff()` 在改变 `ARR` 时会同时清 `CNT`，避免计数跳变。
- **电位器映射**：`N = 1 + adc*7/4095`（1..8）。
- **PC13 极性**：本板 B1 为**高电平有效**（外部下拉），已按此配置。
- **PC0 极性**：外接按键为**低电平有效**（内部上拉）。

## 7. 文件清单

| 文件 | 说明 |
|---|---|
| `main.c` | 固件源码（CMSIS 裸机） |
| `schematic_variant10.png` | 接线原理图 |
| `make_schematic.py` | 原理图生成脚本 |
| `cmsis/` | CMSIS 设备/内核头文件 |
| `startup_stm32f429.s` / `STM32F429ZITx_FLASH.ld` | 启动文件 / 链接脚本 |
| `build.bat` / `flash.bat` | 构建 / 烧录脚本 |

## 8. MCUViewer / STMViewer 实时观测

固件已导出 6 个全局 `volatile` 变量（`-g` 编译，`blink_red_led.elf` 中含符号与调试信息）：

| 变量 | 含义 | 范围 |
|---|---|---|
| `g_in_level` | 输入信号电平 (PB6) | 0/1 |
| `g_out_level` | 输出信号电平 (PB14) | 0/1 |
| `g_coeff` | 当前分频比 | 1..8 |
| `g_mode` | 当前模式 | 0/1/2 |
| `g_adc_raw` | 电位器 ADC 原始值 | 0..4095 |
| `g_heartbeat` | 心跳计数（递增说明程序在跑） | 递增 |
| `g_coeff_cand` | 滤波后的候选分频比（滤波中间量） | 1..8 |

使用步骤：
1. 先 `flash.bat` 烧录（OpenOCD 烧完会自动退出）。
2. 打开 MCUViewer，连接方式选 **ST-LINK (SWD)**，目标 STM32F429。
3. 加载 ELF：`D:\phone\kursovaya_10\blink_red_led.elf`。
4. 添加上述变量到曲线视图，设置采样率（如 1000 Hz）开始观测。
5. 建议同时看 `g_in_level`（输入 100 Hz）与 `g_out_level`（输出），以及 `g_coeff`（分频比变化）。

工程文件：`kursovaya_10.mcuv`（组 `wave` = g_in_level/g_out_level；组 `monitor` = g_coeff/g_mode/g_adc_raw/g_heartbeat）。

### 电位器滤波（防抖）

- ADC 连续转换 **16 次取平均**，再指数平滑（每轮 `sm += (avg-sm)>>4`，时间常数约 16 ms）
- **迟滞带 ±110**（ADC 码，约 0.09 V）：只有平滑值越过当前分频比区间边界 ±110 才切换 `g_coeff`
- 目的：避免 ADC 抖动使 `g_coeff` 反复变化，`apply_coeff()` 反复清零 `TIM2->CNT` 导致 TIM2 永不溢出、输出不翻转
- **N=1 特例**：`ARR=0` 时 TIM2 不计数，改用 `ARR=1` 并检测 `TIM2->CNT` 每脉冲翻转（`process_tim2`）

## 9. 报告素材（截图）

| 文件 | 内容 |
|---|---|
| `mcuviewer_wave.png` | 输入/输出波形：`g_in_level` 100.25 Hz、`g_out_level` 25.07 Hz，比值 4 = 2N（N=2） |
| `mcuviewer_pot_sweep.png` | 转电位器：`g_adc_raw` 约 3200→1250→3200，`g_coeff` 6↔3 同步变化（N=1+adc·7/4095） |
| `mcuviewer_pot.png` | monitor 组（adc / control / heartbeat）实时曲线 |
| `mcuviewer_configured.png` | 初期配置（4 图布局，旧版） |

> 截图时间 2026-12-28；MCUViewer 采样 393 Hz（monitor 组）/ 766 Hz（wave 组）。波形图为 ST-LINK SWD 调试读数，不是示波器实测。
