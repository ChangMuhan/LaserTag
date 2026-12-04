# 枪端 Wi-Fi 集成说明

本分支已更新为枪靶成对联调版本。请使用以下两份同步维护的文档：

- [README：接线、热点配置、Windows CCS 导入与实机验收](../README.md)
- [双端协议与时序：CONFIG / RESET / ARM / READY / SHOT / RESULT / STOP](DUAL_END_INTEGRATION.md)

枪端 Wi-Fi 保持 PB0/PB1 的 UART1，DFPlayer 保持 PE5 的 UART5，PD2 为震动驱动。靶端 ESP 改用 PC6/PC7 的 UART3，避免与靶端屏幕和音效串口冲突。

默认网络是靶端创建 `LaserTag_AP`、枪端连接，非 iPhone 热点。物理激光输出仍需在枪端经 READY 许可后的射击分支中按实际接线实现。
