# nRF54L15-DK 双路 PWM LED 控制演示

本项目演示如何在 nRF54L15-DK 开发板上通过 PWM 控制外部 LED，并使用按键切换不同的 LED 模式。

## 功能简介
- **Button 0**：LED 常亮
- **Button 1**：LED 交替闪烁
- **Button 2**：LED 呼吸渐变（硬件 PWM）
- **Button 3**：LED 熄灭

## 硬件连接
- **LED1**：P1.10（板载 LED1，同样支持 PWM，用于渐变效果）
- **LED2**：P1.11 或任意可用 P1 引脚

## 主要特性
- 使用 Zephyr 的 PWM 驱动控制 LED 亮度和闪烁
- 按键中断切换 LED 工作模式
- 支持两路 PWM 输出，实现 LED 交替呼吸效果

## 代码结构
- `src/main.c`：主程序，包含 LED 控制线程和按键中断处理
- `prj.conf`、`CMakeLists.txt`：Zephyr 工程配置文件

## 编译与烧录
1. 安装 [nRF Connect SDK](https://developer.nordicsemi.com/nRF_Connect_SDK/doc/latest/nrf/installation.html) 并配置好 west 工具链。
2. 进入工程目录，编译固件：
   ```sh
   west build -b nrf54l15dk_nrf54l15_cpuapp_ns
   ```
3. 烧录到开发板：
   ```sh
   west flash
   ```

## 注意事项
- 需确保 device tree 中已正确配置 PWM20 及相关 LED 别名。
- 仅 P1 域支持 PWM 和 GPIO。

## 参考
- [Zephyr PWM API 文档](https://docs.zephyrproject.org/latest/hardware/peripherals/pwm.html)
- [nRF54L15-DK 官方资料](https://www.nordicsemi.com/Products/Development-hardware/nrf54l15-dk)
