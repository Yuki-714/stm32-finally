# STM32 四路循迹小车

STM32F103C8T6，Keil ARM Compiler 5，STM32F10x 标准外设库。

## 工程结构

- User/main.c：初始化和主循环。
- Hardware/Motor.c：TIM2、TIM4 四电机 PWM 驱动。
- Hardware/Car.c：停车、直行、左右转弯动作。
- Hardware/Track.c：四路红外传感器读取和循迹判断。
- Start/：启动文件和 CMSIS。
- Library/：STM32 标准外设库。

使用 Keil 打开 Project.uvprojx 编译；源码文件保留备份时的原始编码。

## 传感器接线

从车头方向看，由左到右为 S1=PB1、S2=PB0、S3=PB4、S4=PB5。
当前程序按白色输出1、黑色输出0判断。

## 当前行为

居中时直行，偏离时通过左右轮差速纠偏。四路全白时，按上次纠偏方向继续找线；其他未匹配组合直接前进。这是当前源码的备份，不包含后续超声波实验代码。

## 第三方代码

Library/ 和 Start/ 中的 ST、Arm 文件保留各自原有的版权及许可声明。
