Blazer_FOC_Tripod — 云台电机驱动主工程
==========================================

硬件平台: N32G455
系统时钟: 144 MHz (HSE 8MHz + PLL ×36)

功能模块:
  Hardware/
    led/    — PC13 板载 LED (GPIO 推挽输出, 低电平亮)
    tim/    — TIM5 通用定时器 (1ms 滴答, 非阻塞计时)
    uart/   — (待实现)
    adc/    — (待实现)
    pwm/    — (待实现)
    spi/    — (待实现)
  Control/  — FOC 算法 (待实现)
  System/    — delay 阻塞延时 (调试/初始化备用)

参考文档:
  - 云台电机驱动部分定义与说明.md
  - Nations.N32G45x_Library.2.6.0
