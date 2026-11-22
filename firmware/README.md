# firmware/ —— Keil MDK5 工程(stm32_driver)

**状态:M1 编译通过(2026-11-22,ArmClang V6.16,0 Error / 4 Warning——均为库文件与包文件固有噪音)。**
芯片 STM32F103C8(64K Flash / 20K RAM),标准库 V3.5,启动文件走 RTE 组件(DFP 2.3.0)。

## 目录结构(实际)

```
firmware/
├── User/        main.c:led_change 测试程序(整组/轮流翻转,串口打印步骤)
├── Driver/      led / delay(DWT) / fan(PWM 调速) / servo(开窗) / stepper(窗帘 28BYJ-48,非阻塞步进引擎) / uart / dht11 / esp8266 / mqtt
├── System/      stm32f10x_conf.h(assert_param + 按需包含外设头)
├── Lib/
│   ├── inc/     标准库头文件(芯片/CMSIS 头由 DFP 包经 RTE 提供)
│   └── src/     仅编进用到的:gpio.c rcc.c usart.c(用到新外设再加)
└── Project/
    ├── stm32_driver.uvprojx     MDK 工程(AC6,STM32F10X_MD,USE_STDPERIPH_DRIVER)
    ├── stm32_driver.uvoptx      调试器已配 ST-Link
    └── RTE/Device/STM32F103C8/  startup_stm32f10x_md.s + system_stm32f10x.c(RTE 实例)
```

## 命令行编译

```powershell
& 'D:\keil\UV4\UV4.exe' -b 'D:\ai-home\firmware\Project\stm32_driver.uvprojx' -j0 -o build.log
Get-Content D:\ai-home\firmware\Project\build.log -Raw    # 0 Error 即通过
```

产物:`Project/Objects/stm32_driver.axf` + `.hex`(已被 .gitignore 忽略)。

## 移植来源

网络层/组包层/DHT11 延时从植保项目实跑代码移植(F4→F1 改动点见
`D:\knowledge\实战项目-全屋智能\02-STM32主控端固件.md` 的对照表)。
