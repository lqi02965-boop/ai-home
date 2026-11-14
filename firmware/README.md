# firmware/ —— Keil MDK5 工程(占位)

M1 里程碑在此目录创建 Keil 工程(STM32F103C8T6 + 标准库 V3.5),预期结构:

```
firmware/
├── User/        # main.c 主逻辑、业务调度
├── Hardware/    # 外设驱动(GPIO/USART/定时器...)+ esp8266 AT 通信层
├── System/      # delay、sys、usart(printf 重定向)
├── Lib/         # ST 标准外设库 V3.5
└── Project/     # MDK 工程文件(.uvprojx 等)
```

> 编译产物(Objects/ Listings/ 等)已在仓库根 `.gitignore` 中忽略。
