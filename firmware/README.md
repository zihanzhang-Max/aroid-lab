# 固件研发

## 当前归档基线 V0.5.3（Archived）

[完整脱敏源码与说明](archive/v0.5.3/README.md)。保留历史采集、校正、MQTT、本地监测和手动控制；仅调整 AP 密码为本地配置。历史编译结果不代表公开版重新编译或实物验收。腾讯云 V0.6.0 尚未整合，[HTTPS 适配器](../cloud/wechat/v0.7/firmware/CloudTransport.h) 不是完整固件。

## 历史固件 V0.1.0（Archived）

原始监测固件已归档为公开脱敏副本：[AroidController V0.1.0](archive/v0.1.0/AroidController/README.md)。

- [主程序 AroidController.ino](archive/v0.1.0/AroidController/AroidController.ino)
- [内置网页 webpage.h](archive/v0.1.0/AroidController/webpage.h)

原始ZIP与独立INO一致；网页源文件与原ZIP逐字节一致，INO仅替换热点初始密码及注释。烧录前自行设置独立强密码，禁止提交真实凭据。
历史版使用 SHT30 0x44/0x45 直连，未适配当前MVP-01 PCA9548A 双0x44分通道采集。不包含执行器控制；本次归档未重新编译、烧录或验证。不是新Release。

关联 [FW-01 / Issue #15](https://github.com/zihanzhang-Max/aroid-lab/issues/15)。

## 后续研发设计

沿用 Arduino/C++，复用成熟控制库（PID_v1候选，先PI）。建议按 Arduino sketch 入口、Config、Sensors、Environment、TemperatureControl、HumidityControl、VentilationControl、LightingControl、Coordinator、Actuators、SafetyManager、DataLogger、Storage、WebServer 拆分。实际目录待源码导入后确定。

- 非阻塞采集与任务调度；OneWire异步测温；I²C通道逐个选通。
- 控制器本地运行，断网不影响本地安全控制；NVS存配置、有限历史缓存。
- 自动、手动、监测模式均遵守安全联锁。
- 版本发布记录源码提交、库版本、硬件版本、参数、编译Flash/RAM及测试结果。
- Wi-Fi凭据、私有URL及令牌禁止提交；使用本地配置。
- PTC在硬件安全前置条件验证之前保持禁用。

下一步：基于归档源码创建独立MVP-01适配分支，完成PCA9548A分通道采集、网页错误提示更新及编译/实物验证；保留历史版本不覆盖。
