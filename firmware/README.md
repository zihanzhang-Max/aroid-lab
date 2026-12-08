# 固件研发

当前历史固件版本 V0.1.0 曾完成基础Web监控；源代码尚未导入本仓库，本仓库不宣称已有可编译固件。

沿用 Arduino/C++，复用成熟控制库（PID_v1候选，先PI）。建议按 Arduino sketch 入口、Config、Sensors、Environment、TemperatureControl、HumidityControl、VentilationControl、LightingControl、Coordinator、Actuators、SafetyManager、DataLogger、Storage、WebServer 拆分。实际目录待源码导入后确定。

- 非阻塞采集与任务调度；OneWire异步测温；I²C通道逐个选通。
- 控制器本地运行，断网不影响本地安全控制；NVS存配置、有限历史缓存。
- 自动、手动、监测模式均遵守安全联锁。
- 版本发布记录源码提交、库版本、硬件版本、参数、编译Flash/RAM及测试结果。
- Wi-Fi凭据、私有URL及令牌禁止提交；使用本地配置。
- PTC在硬件安全前置条件验证之前保持禁用。

下一步：取得并检查历史源码（包括敏感信息），导入后进行MVP-01传感器适配及编译验证。
