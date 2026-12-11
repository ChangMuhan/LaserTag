#ifndef PHOTORESISTOR_H
#define PHOTORESISTOR_H

#include <stdint.h>
#include <stdbool.h>

// 光敏电阻模块（AO 模拟输出）驱动
// ADC0 依次读取 PB4、PB5、PD0、PE1、PE2、PE3

void     Photoresistor_Init(void);       // 初始化 ADC
uint32_t Photoresistor_Read(void);       // 返回 PB4 最近一次有效采样值
uint32_t Photoresistor_GetThreshold(void); // 返回六路共用的固定阈值
uint32_t Photoresistor_CountHits(void);  // 每毫秒调用，返回新触发的路数（0~6）

#endif
