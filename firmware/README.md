# 固件研发

## 当前候选：V0.3.1（MVP-01）

[AroidController V0.3.1 工程与验证说明](mvp01/AroidController/README.md)。基于 V0.2.0 的 PCA9548A 三路监测固件，增加可选 MQTT/TLS 遥测；本地 AP/Web 监测独立运行。固定本地热点为 Aroid-Monitor，密码为 aroid2026。不启用任何执行器输出。

ESP32-C3 运行日志已确认 PCA9548A 及 CH0/CH1/CH2 传感器 ACK，且持续输出读数。设备端 MQTT/TLS 连通性仍以设备日志中的连接成功及遥测发送记录为准。详见工程目录内 BUILD_STATUS.txt。

## 中间版本：V0.2.0

V0.2.0 是 PCA9548A 三路监测适配的中间候选版本，保留本地 Web 和数据功能，不接执行器。当前工程已由 V0.3.1 延续，不再作为最新工程入口。

## 历史固件 V0.1.0（Archived）

原始监测固件归档为公开脱敏副本：[AroidController V0.1.0](archive/v0.1.0/AroidController/README.md)。

- [主程序 AroidController.ino](archive/v0.1.0/AroidController/AroidController.ino)
- [内置网页 webpage.h](archive/v0.1.0/AroidController/webpage.h)

历史版使用 SHT30 0x44/0x45 直连，未适配当前 MVP-01 PCA9548A 双 0x44 分通道采集。不包含执行器控制。

## 后续研发边界

- MVP-01 继续完成传感器采集、数据质量、本地 Web 监测及云端遥测验证。
- MVP-02 再单独引入执行器及控制逻辑；PTC 在硬件安全前置条件验证之前保持禁用。
- Wi-Fi 凭据、私有 URL、MQTT 密码、CA 证书和私钥禁止提交；使用本地 secrets.h。
- 版本发布记录源码提交、库版本、硬件版本、参数、编译结果及实物测试证据。
